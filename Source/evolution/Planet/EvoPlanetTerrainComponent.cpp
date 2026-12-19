// Evolution — faceted planet terrain.

#include "Planet/EvoPlanetTerrainComponent.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace EvoTerrainPrivate
{
	static float Hash01(uint32 X)
	{
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return float(X & 0xFFFFFF) / float(0xFFFFFF);
	}

	static float SmoothRange(float Value, float From, float To)
	{
		const float T = FMath::Clamp((Value - From) / (To - From), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
}

FLinearColor FEvoColorRamp::Evaluate(float Value) const
{
	if (Stops.Num() == 0)
	{
		return FLinearColor::Black;
	}
	if (Stops.Num() == 1)
	{
		return Stops[0];
	}
	const float T = FMath::Clamp((Value - Min) / FMath::Max(Max - Min, KINDA_SMALL_NUMBER), 0.f, 1.f) * (Stops.Num() - 1);
	const int32 Index = FMath::Min(FMath::FloorToInt(T), Stops.Num() - 2);
	return FLinearColor::LerpUsingHSV(Stops[Index], Stops[Index + 1], T - Index);
}

UEvoPlanetTerrainComponent::UEvoPlanetTerrainComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	bUseAsyncCooking = false;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);

	TemperatureRamp.Min = -30.f;
	TemperatureRamp.Max = 45.f;
	TemperatureRamp.Stops = {
		FLinearColor(0.05f, 0.10f, 0.55f), FLinearColor(0.10f, 0.45f, 0.90f), FLinearColor(0.55f, 0.85f, 0.85f),
		FLinearColor(0.95f, 0.90f, 0.45f), FLinearColor(0.95f, 0.45f, 0.10f), FLinearColor(0.65f, 0.05f, 0.05f) };

	HumidityRamp.Stops = { FLinearColor(0.70f, 0.45f, 0.15f), FLinearColor(0.75f, 0.75f, 0.45f), FLinearColor(0.20f, 0.60f, 0.55f), FLinearColor(0.05f, 0.25f, 0.80f) };

	FoodRamp.Stops = { FLinearColor(0.25f, 0.20f, 0.17f), FLinearColor(0.55f, 0.55f, 0.15f), FLinearColor(0.15f, 0.80f, 0.20f) };

	DensityRamp.Max = 6.f;
	DensityRamp.Stops = { FLinearColor(0.08f, 0.08f, 0.12f), FLinearColor(0.45f, 0.10f, 0.55f), FLinearColor(0.95f, 0.30f, 0.35f), FLinearColor(1.00f, 0.90f, 0.35f) };
}

void UEvoPlanetTerrainComponent::OnRegister()
{
	Super::OnRegister();
	if (Chunks.Num() != FEvoHexGrid::NumChunks)
	{
		Chunks.SetNum(FEvoHexGrid::NumChunks);
	}
}

AEvoPlanet* UEvoPlanetTerrainComponent::GetPlanet() const
{
	return Cast<AEvoPlanet>(GetOwner());
}

void UEvoPlanetTerrainComponent::EnsureMaterialInstance()
{
	if (MaterialInstance)
	{
		return;
	}
	if (UMaterialInterface* Base = GetMaterial(0))
	{
		MaterialInstance = Cast<UMaterialInstanceDynamic>(Base);
		if (!MaterialInstance)
		{
			MaterialInstance = UMaterialInstanceDynamic::Create(Base, this);
		}
	}
}

void UEvoPlanetTerrainComponent::SetHeatmapMode(EEvoHeatmapMode Mode)
{
	if (Mode == HeatmapMode)
	{
		return;
	}
	HeatmapMode = Mode;
	bColorsDirty = true;
	EnsureMaterialInstance();
	if (MaterialInstance)
	{
		MaterialInstance->SetScalarParameterValue(HeatmapParameterName, Mode == EEvoHeatmapMode::None ? 0.f : 1.f);
	}
}

void UEvoPlanetTerrainComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AEvoPlanet* Planet = GetPlanet();
	UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}

	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const TConstArrayView<float> Altitudes = Simulation->GetAltitudes();

	if (BuiltWorldGeneration != Simulation->GetWorldGeneration())
	{
		ClearAllMeshSections();
		Chunks.Reset();
		Chunks.SetNum(FEvoHexGrid::NumChunks);
		BuiltChunkVersions.Init(INDEX_NONE, FEvoHexGrid::NumChunks);
		BuiltWorldGeneration = Simulation->GetWorldGeneration();
	}

	TArray<int32, TInlineAllocator<FEvoHexGrid::NumChunks>> DirtyChunks;
	for (int32 Chunk = 0; Chunk < FEvoHexGrid::NumChunks; ++Chunk)
	{
		if (BuiltChunkVersions[Chunk] != Simulation->GetChunkVersion(Chunk))
		{
			DirtyChunks.Add(Chunk);
		}
	}
	if (DirtyChunks.Num() > 0)
	{
		ComputeCornerRadii(Grid, Altitudes);
		for (const int32 Chunk : DirtyChunks)
		{
			BuildChunkGeometry(Chunk, Grid, Altitudes);
			BuiltChunkVersions[Chunk] = Simulation->GetChunkVersion(Chunk);
		}
		bColorsDirty = true;
	}

	ColorTimer -= DeltaTime;
	if (bColorsDirty || (ColorTimer <= 0.f && Simulation->GetStepCount() != LastColoredStep))
	{
		ColorTimer = ColorRefreshInterval;
		LastColoredStep = Simulation->GetStepCount();
		ComputeCellColors();
		ApplyColors(true);
		bColorsDirty = false;
	}
}

void UEvoPlanetTerrainComponent::ComputeCornerRadii(const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes)
{
	const AEvoPlanet* Planet = GetPlanet();
	CornerRadius.SetNumUninitialized(Grid.NumCorners());
	for (int32 Corner = 0; Corner < Grid.NumCorners(); ++Corner)
	{
		const FIntVector& Cells = Grid.GetCornerCells(Corner);
		CornerRadius[Corner] = (Planet->AltitudeToRadius(Altitudes[Cells.X]) + Planet->AltitudeToRadius(Altitudes[Cells.Y]) + Planet->AltitudeToRadius(Altitudes[Cells.Z])) / 3.f;
	}
}

void UEvoPlanetTerrainComponent::BuildChunkGeometry(int32 Chunk, const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes)
{
	const AEvoPlanet* Planet = GetPlanet();
	FChunkMesh& Mesh = Chunks[Chunk];
	Mesh.Positions.Reset();
	Mesh.Normals.Reset();
	Mesh.UVs.Reset();
	Mesh.Triangles.Reset();
	Mesh.VertexCell.Reset();
	Mesh.VertexCorner.Reset();
	Mesh.FacetShade.Reset();

	auto AddVertex = [&Mesh](const FVector& Position, const FVector& Normal, const FVector2D& UV, int32 Cell, int32 Corner, float Shade)
	{
		Mesh.Triangles.Add(Mesh.Positions.Num());
		Mesh.Positions.Add(Position);
		Mesh.Normals.Add(Normal);
		Mesh.UVs.Add(UV);
		Mesh.VertexCell.Add(Cell);
		Mesh.VertexCorner.Add(Corner);
		Mesh.FacetShade.Add(Shade);
	};

	for (const int32 Cell : Grid.GetChunkCells(Chunk))
	{
		const FVector Outward = FVector(Grid.GetCellCenter(Cell));
		const FVector CenterPos = Outward * Planet->AltitudeToRadius(Altitudes[Cell]);
		const TConstArrayView<int32> Corners = Grid.GetCellCorners(Cell);
		const int32 Count = Corners.Num();

		for (int32 K = 0; K < Count; ++K)
		{
			int32 CornerA = Corners[K];
			int32 CornerB = Corners[(K + 1) % Count];
			FVector PosA = FVector(Grid.GetCorner(CornerA)) * CornerRadius[CornerA];
			FVector PosB = FVector(Grid.GetCorner(CornerB)) * CornerRadius[CornerB];

			// Unreal front faces: the geometric cross product points away from the viewer.
			FVector Cross = FVector::CrossProduct(PosA - CenterPos, PosB - CenterPos);
			if ((Cross | Outward) > 0.f)
			{
				Swap(CornerA, CornerB);
				Swap(PosA, PosB);
				Cross = -Cross;
			}
			const FVector Normal = (-Cross).GetSafeNormal();
			const float Shade = 1.f + FacetJitter * (EvoTerrainPrivate::Hash01(uint32(Cell) * 7919u + uint32(K) * 104729u) * 2.f - 1.f);

			AddVertex(CenterPos, Normal, FVector2D(0.f, 0.f), Cell, INDEX_NONE, Shade);
			AddVertex(PosA, Normal, FVector2D(1.f, 0.f), Cell, CornerA, Shade);
			AddVertex(PosB, Normal, FVector2D(1.f, 1.f), Cell, CornerB, Shade);
		}
	}
	Mesh.Colors.SetNumZeroed(Mesh.Positions.Num());
}

void UEvoPlanetTerrainComponent::ComputeCellColors()
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}

	const int32 N = Simulation->GetNumCells();
	const TArray<float>& Altitudes = Simulation->GetAltitudes();
	const TArray<float>& Temperatures = Simulation->GetTemperatures();
	const TArray<float>& Humidities = Simulation->GetHumidities();
	const TArray<float>& Biomass = Simulation->GetBiomass();
	const TArray<uint8>& Biomes = Simulation->GetBiomes();
	const TArray<uint16>& Counts = Simulation->GetCreatureCounts();
	const UEvoBiomeSet* BiomeSet = Simulation->GetBiomeSet();
	const float MaxB = Simulation->GetMaxBiomass();

	CellColors.SetNumUninitialized(N);
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		const bool bWater = Altitudes[Cell] < 0.f;
		FLinearColor Color;
		switch (HeatmapMode)
		{
		case EEvoHeatmapMode::Temperature:
			Color = TemperatureRamp.Evaluate(Temperatures[Cell]);
			break;
		case EEvoHeatmapMode::Humidity:
			Color = bWater ? HeatmapWaterColor : HumidityRamp.Evaluate(Humidities[Cell]);
			break;
		case EEvoHeatmapMode::Food:
			Color = bWater ? HeatmapWaterColor : FoodRamp.Evaluate(Biomass[Cell] / MaxB);
			break;
		case EEvoHeatmapMode::Density:
			Color = bWater ? HeatmapWaterColor : DensityRamp.Evaluate(Counts[Cell]);
			break;
		case EEvoHeatmapMode::None:
		default:
		{
			if (bWater)
			{
				Color = FLinearColor::LerpUsingHSV(BiomeSet->ShallowSeabedColor, BiomeSet->DeepSeabedColor, FMath::Clamp(-Altitudes[Cell] * 1.4f, 0.f, 1.f));
			}
			else
			{
				const FEvoBiomeDefinition& Def = BiomeSet->Get(static_cast<EEvoBiome>(Biomes[Cell]));
				const float Food = FMath::Clamp(Biomass[Cell] / (MaxB * 0.8f), 0.f, 1.f);
				Color = FMath::Lerp(Def.BareColor, Def.LushColor, Food);
				// Small per-cell variation: brightness and a warm/cool shift.
				const float Variation = EvoTerrainPrivate::Hash01(uint32(Cell) * 2654435761u) * 2.f - 1.f;
				Color *= 1.f + CellJitter * Variation;
				Color.R *= 1.f + CellJitter * 0.5f * Variation;
				Color.B *= 1.f - CellJitter * 0.5f * Variation;
				const float Frost = 1.f - EvoTerrainPrivate::SmoothRange(Temperatures[Cell], FrostFullTemperature, FrostStartTemperature);
				Color = FMath::Lerp(Color, FrostColor, Frost * 0.85f);
			}
			break;
		}
		}
		CellColors[Cell] = Color;
	}
}

void UEvoPlanetTerrainComponent::ApplyColors(bool bAllChunks)
{
	const AEvoPlanet* Planet = GetPlanet();
	const FEvoHexGrid* Grid = Planet ? Planet->GetGrid() : nullptr;
	if (!Grid || CellColors.Num() != Grid->Num())
	{
		return;
	}

	TArray<FLinearColor> CornerColors;
	CornerColors.SetNumUninitialized(Grid->NumCorners());
	for (int32 Corner = 0; Corner < Grid->NumCorners(); ++Corner)
	{
		const FIntVector& Cells = Grid->GetCornerCells(Corner);
		CornerColors[Corner] = (CellColors[Cells.X] + CellColors[Cells.Y] + CellColors[Cells.Z]) / 3.f;
	}

	for (int32 Chunk = 0; Chunk < Chunks.Num(); ++Chunk)
	{
		FChunkMesh& Mesh = Chunks[Chunk];
		if (Mesh.Positions.Num() == 0)
		{
			continue;
		}
		for (int32 V = 0; V < Mesh.Positions.Num(); ++V)
		{
			const int32 Corner = Mesh.VertexCorner[V];
			const FLinearColor Base = Corner == INDEX_NONE ? CellColors[Mesh.VertexCell[V]] : CornerColors[Corner];
			FLinearColor Shaded = Base * Mesh.FacetShade[V];
			Shaded.A = 1.f;
			Mesh.Colors[V] = Shaded;
		}
		SubmitChunk(Chunk);
	}
}

void UEvoPlanetTerrainComponent::SubmitChunk(int32 Chunk)
{
	FChunkMesh& Mesh = Chunks[Chunk];
	static const TArray<FProcMeshTangent> NoTangents;
	if (!Mesh.bCreated || GetNumSections() <= Chunk || GetProcMeshSection(Chunk) == nullptr || GetProcMeshSection(Chunk)->ProcVertexBuffer.Num() != Mesh.Positions.Num())
	{
		CreateMeshSection_LinearColor(Chunk, Mesh.Positions, Mesh.Triangles, Mesh.Normals, Mesh.UVs, Mesh.Colors, NoTangents, false, false);
		EnsureMaterialInstance();
		if (MaterialInstance)
		{
			SetMaterial(Chunk, MaterialInstance);
		}
		Mesh.bCreated = true;
	}
	else
	{
		UpdateMeshSection_LinearColor(Chunk, Mesh.Positions, Mesh.Normals, Mesh.UVs, Mesh.Colors, NoTangents, false);
	}
}

void UEvoPlanetTerrainComponent::BuildPreview(const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes)
{
	ClearAllMeshSections();
	Chunks.Reset();
	Chunks.SetNum(FEvoHexGrid::NumChunks);
	MaterialInstance = nullptr;

	ComputeCornerRadii(Grid, Altitudes);
	for (int32 Chunk = 0; Chunk < FEvoHexGrid::NumChunks; ++Chunk)
	{
		BuildChunkGeometry(Chunk, Grid, Altitudes);
	}

	// Simple altitude / latitude colouring: enough to judge the relief in the editor.
	const UEvoBiomeSet* BiomeSet = GetDefault<UEvoBiomeSet>();
	CellColors.SetNumUninitialized(Grid.Num());
	for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
	{
		const float Altitude = Altitudes[Cell];
		const float Latitude = FMath::Abs(Grid.GetLatitude(Cell));
		FLinearColor Color;
		if (Altitude < 0.f)
		{
			Color = FLinearColor::LerpUsingHSV(BiomeSet->ShallowSeabedColor, BiomeSet->DeepSeabedColor, FMath::Clamp(-Altitude * 1.4f, 0.f, 1.f));
		}
		else if (Latitude > 68.f || Altitude > 0.8f)
		{
			Color = BiomeSet->Get(EEvoBiome::Ice).BareColor;
		}
		else if (Altitude > 0.6f)
		{
			Color = BiomeSet->Get(EEvoBiome::Mountain).BareColor;
		}
		else if (Altitude < 0.05f)
		{
			Color = BiomeSet->Get(EEvoBiome::Coast).BareColor;
		}
		else
		{
			Color = FMath::Lerp(BiomeSet->Get(EEvoBiome::Plain).LushColor, BiomeSet->Get(EEvoBiome::Plain).BareColor, Altitude);
		}
		CellColors[Cell] = Color;
	}
	ApplyColors(true);
}
