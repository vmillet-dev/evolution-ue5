// Evolution — faceted planet terrain.

#include "Planet/EvoPlanetTerrainComponent.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Ecology/EvoFoodResource.h"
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

UEvoPlanetTerrainComponent::UEvoPlanetTerrainComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	bUseAsyncCooking = false;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);

	FoodRamp.Stops = { FLinearColor(0.25f, 0.20f, 0.17f), FLinearColor(0.55f, 0.55f, 0.15f), FLinearColor(0.15f, 0.80f, 0.20f) };

	DensityRamp.Max = 6.f;
	DensityRamp.Stops = { FLinearColor(0.08f, 0.08f, 0.12f), FLinearColor(0.45f, 0.10f, 0.55f), FLinearColor(0.95f, 0.30f, 0.35f), FLinearColor(1.00f, 0.90f, 0.35f) };

	PredatorRamp.Max = 3.f;
	PredatorRamp.Stops = { FLinearColor(0.08f, 0.08f, 0.10f), FLinearColor(0.55f, 0.12f, 0.10f), FLinearColor(1.00f, 0.35f, 0.15f) };

	MutationRamp.Max = 3.f;
	MutationRamp.Stops = { FLinearColor(0.08f, 0.08f, 0.14f), FLinearColor(0.35f, 0.20f, 0.70f), FLinearColor(0.85f, 0.45f, 1.00f) };
	TreeRamp.Stops = { FLinearColor(0.42f, 0.36f, 0.28f), FLinearColor(0.50f, 0.58f, 0.25f), FLinearColor(0.10f, 0.45f, 0.12f), FLinearColor(0.02f, 0.22f, 0.06f) };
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

void UEvoPlanetTerrainComponent::SetHeatmapLayer(int32 LayerIndex)
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	const TArray<FEvoHeatmapLayer> Layers = Simulation ? Simulation->GetHeatmapLayers() : TArray<FEvoHeatmapLayer>();
	HeatmapLayer = Layers.IsValidIndex(LayerIndex) ? LayerIndex : 0;
	ActiveLayer = Layers.IsValidIndex(HeatmapLayer) ? Layers[HeatmapLayer] : FEvoHeatmapLayer();
	bColorsDirty = true;
	EnsureMaterialInstance();
	if (MaterialInstance)
	{
		MaterialInstance->SetScalarParameterValue(HeatmapParameterName, ActiveLayer.Source == EEvoHeatmapSource::Biomes ? 0.f : 1.f);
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
	if (bColorsDirty || LastExperimentVersion != Simulation->GetExperimentVersion() || (ColorTimer <= 0.f && Simulation->GetStepCount() != LastColoredStep))
	{
		ColorTimer = ColorRefreshInterval;
		LastColoredStep = Simulation->GetStepCount();
		LastExperimentVersion = Simulation->GetExperimentVersion();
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
	using namespace EvoTerrainPrivate;
	const AEvoPlanet* Planet = GetPlanet();
	FChunkMesh& Mesh = Chunks[Chunk];
	Mesh.Positions.Reset();
	Mesh.Normals.Reset();
	Mesh.UVs.Reset();
	Mesh.Triangles.Reset();
	Mesh.VertexCell.Reset();
	Mesh.VertexCorner.Reset();
	Mesh.VertexKind.Reset();
	Mesh.FacetShade.Reset();

	struct FVertex
	{
		FVector Position;
		float U;
		int32 Corner;	// corner, or neighbour cell for border midpoints
		uint8 Kind;
	};

	// Emits one flat-shaded triangle facing outwards (Unreal front faces: cross product away from the viewer).
	auto AddFacet = [&Mesh](int32 Cell, FVertex A, FVertex B, FVertex C, const FVector& Outward, float Shade)
	{
		FVector Cross = FVector::CrossProduct(B.Position - A.Position, C.Position - A.Position);
		if ((Cross | Outward) > 0.f)
		{
			Swap(B, C);
			Cross = -Cross;
		}
		const FVector Normal = (-Cross).GetSafeNormal();
		for (const FVertex* V : { &A, &B, &C })
		{
			Mesh.Triangles.Add(Mesh.Positions.Num());
			Mesh.Positions.Add(V->Position);
			Mesh.Normals.Add(Normal);
			Mesh.UVs.Add(FVector2D(V->U, 0.f));
			Mesh.VertexCell.Add(Cell);
			Mesh.VertexCorner.Add(V->Corner);
			Mesh.VertexKind.Add(V->Kind);
			Mesh.FacetShade.Add(Shade);
		}
	};

	const float ReliefWorld = Planet->PlanetRadius * Planet->ReliefHeight;
	auto Bump = [&](uint32 Key, float Altitude)
	{
		// Land only: seabeds stay smooth under the water.
		return Altitude > 0.02f ? (Hash01(Key) * 2.f - 1.f) * SurfaceNoise * ReliefWorld * 0.12f : 0.f;
	};

	for (const int32 Cell : Grid.GetChunkCells(Chunk))
	{
		const FVector Outward = FVector(Grid.GetCellCenter(Cell));
		const float CellRadius = Planet->AltitudeToRadius(Altitudes[Cell]);
		const FVector CenterPos = Outward * CellRadius;
		const TConstArrayView<int32> Corners = Grid.GetCellCorners(Cell);
		const int32 Count = Corners.Num();

		for (int32 K = 0; K < Count; ++K)
		{
			const int32 CornerA = Corners[K];
			const int32 CornerB = Corners[(K + 1) % Count];
			const FVector DirA = FVector(Grid.GetCorner(CornerA));
			const FVector DirB = FVector(Grid.GetCorner(CornerB));
			const FVertex Center{ CenterPos, 0.f, INDEX_NONE, 0 };
			const FVertex VA{ DirA * CornerRadius[CornerA], 1.f, CornerA, 1 };
			const FVertex VB{ DirB * CornerRadius[CornerB], 1.f, CornerB, 1 };
			const float Shade = 1.f + FacetJitter * (Hash01(uint32(Cell) * 7919u + uint32(K) * 104729u) * 2.f - 1.f);

			if (!bSubdivide)
			{
				AddFacet(Cell, Center, VA, VB, Outward, Shade);
				continue;
			}

			// The neighbour across edge AB shares both corners.
			int32 Neighbor = Cell;
			{
				const FIntVector& CellsA = Grid.GetCornerCells(CornerA);
				const FIntVector& CellsB = Grid.GetCornerCells(CornerB);
				for (const int32 Candidate : { CellsA.X, CellsA.Y, CellsA.Z })
				{
					if (Candidate != Cell && (Candidate == CellsB.X || Candidate == CellsB.Y || Candidate == CellsB.Z))
					{
						Neighbor = Candidate;
					}
				}
			}

			// Midpoints: interior ones belong to this cell, the border one is shared (keyed by its edge).
			const uint32 EdgeKey = uint32(FMath::Min(CornerA, CornerB)) * 92821u + uint32(FMath::Max(CornerA, CornerB)) * 68917u;
			const float BorderAltitude = FMath::Min(Altitudes[Cell], Altitudes[Neighbor]);
			const FVector BorderDir = (DirA + DirB).GetSafeNormal();
			const float BorderRadius = 0.5f * (CornerRadius[CornerA] + CornerRadius[CornerB]) + Bump(EdgeKey, BorderAltitude);
			const FVertex MAB{ BorderDir * BorderRadius, 1.f, Neighbor, 3 };

			const FVector DirCA = (Outward + DirA).GetSafeNormal();
			const FVector DirCB = (Outward + DirB).GetSafeNormal();
			const FVertex MCA{ DirCA * (0.5f * (CellRadius + CornerRadius[CornerA]) + Bump(uint32(Cell) * 131u + uint32(CornerA) * 7u, Altitudes[Cell])), 0.5f, CornerA, 2 };
			const FVertex MCB{ DirCB * (0.5f * (CellRadius + CornerRadius[CornerB]) + Bump(uint32(Cell) * 131u + uint32(CornerB) * 7u, Altitudes[Cell])), 0.5f, CornerB, 2 };

			const float Shade2 = 1.f + FacetJitter * (Hash01(uint32(Cell) * 15485863u + uint32(K) * 32452843u) * 2.f - 1.f);
			AddFacet(Cell, Center, MCA, MCB, Outward, Shade);
			AddFacet(Cell, MCA, VA, MAB, Outward, Shade2);
			AddFacet(Cell, MCB, MAB, VB, Outward, Shade2 * 0.98f + 0.02f);
			AddFacet(Cell, MCA, MAB, MCB, Outward, Shade);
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
	const TArray<float>& Biomass = Simulation->GetBiomass();
	const TArray<uint16>& Predators = Simulation->GetPredatorCounts();
	const TArray<float>& Mutation = Simulation->GetMutationBoost();
	const TArray<float>& Trees = Simulation->GetTreeCover();
	const UEvoEnvironmentFactor* Factor = ActiveLayer.Source == EEvoHeatmapSource::Factor ? Simulation->GetFactor(ActiveLayer.FactorIndex) : nullptr;
	const TArray<float>* FactorValues = Factor ? &Simulation->GetFactorValues(ActiveLayer.FactorIndex) : nullptr;
	const UEvoFoodResource* FoodResource = ActiveLayer.Source == EEvoHeatmapSource::FoodResource ? Simulation->GetFood(ActiveLayer.FactorIndex) : nullptr;
	const TArray<float> Ecology = Simulation->GetEcologyMap(ActiveLayer.Source);
	const TArray<uint8>& Biomes = Simulation->GetBiomes();
	const TArray<uint16>& Counts = Simulation->GetCreatureCounts();
	const UEvoBiomeSet* BiomeSet = Simulation->GetBiomeSet();
	const float MaxB = Simulation->GetMaxBiomass();

	CellColors.SetNumUninitialized(N);
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		const bool bWater = Altitudes[Cell] < 0.f;
		FLinearColor Color;
		switch (ActiveLayer.Source)
		{
		case EEvoHeatmapSource::Factor:
			Color = (!Factor || (bWater && Factor->bNeutralOverWater)) ? HeatmapWaterColor : Factor->HeatmapRamp.Evaluate((*FactorValues)[Cell]);
			break;
		case EEvoHeatmapSource::Food:
			Color = bWater ? HeatmapWaterColor : FoodRamp.Evaluate(Biomass[Cell] / MaxB);
			break;
		case EEvoHeatmapSource::Density:
			Color = bWater && !Counts[Cell] ? HeatmapWaterColor : DensityRamp.Evaluate(Counts[Cell]);
			break;
		case EEvoHeatmapSource::Predators:
			Color = bWater && !Predators[Cell] ? HeatmapWaterColor : PredatorRamp.Evaluate(Predators[Cell]);
			break;
		case EEvoHeatmapSource::Mutation:
			Color = MutationRamp.Evaluate(Mutation[Cell]);
			break;
		case EEvoHeatmapSource::Trees:
			Color = bWater ? HeatmapWaterColor : TreeRamp.Evaluate(Trees.IsValidIndex(Cell) ? Trees[Cell] : 0.f);
			break;
		case EEvoHeatmapSource::FoodResource:
			Color = (!FoodResource || (bWater && FoodResource->Layer != EEvoHabitatLayer::Water && FoodResource->Layer != EEvoHabitatLayer::Seabed)) ? HeatmapWaterColor : FoodResource->HeatmapRamp.Evaluate(Simulation->GetFoodAmount(ActiveLayer.FactorIndex, Cell));
			break;
		case EEvoHeatmapSource::Migration:
		case EEvoHeatmapSource::Health:
			Color = bWater ? HeatmapWaterColor : FLinearColor(0.07f,0.10f,0.12f);
			if (Ecology[Cell] > 0.f)
			{
				Color = ActiveLayer.Source == EEvoHeatmapSource::Migration
					? FMath::Lerp(FLinearColor(0.f,0.43f,1.f), FLinearColor(1.f,0.75f,0.06f), Ecology[Cell])
					: (Ecology[Cell] == 1.f ? FLinearColor(1.f,0.09f,0.05f) : FLinearColor(0.65f,0.08f,1.f));
			}
			break;
		case EEvoHeatmapSource::Potential:
			// Dark: nothing to gain; teal then gold: food per occupant waiting to be used (cost of the layer included).
			Color = Ecology.IsValidIndex(Cell) ? (Ecology[Cell] < 0.5f
				? FMath::Lerp(FLinearColor(0.05f, 0.06f, 0.08f), FLinearColor(0.05f, 0.55f, 0.55f), Ecology[Cell] * 2.f)
				: FMath::Lerp(FLinearColor(0.05f, 0.55f, 0.55f), FLinearColor(1.f, 0.82f, 0.25f), Ecology[Cell] * 2.f - 1.f)) : HeatmapWaterColor;
			break;
		case EEvoHeatmapSource::Refuges:
			Color = Ecology.IsValidIndex(Cell) ? FMath::Lerp(FLinearColor(0.12f, 0.06f, 0.05f), FLinearColor(0.2f, 0.85f, 0.35f), Ecology[Cell]) : HeatmapWaterColor;
			break;
		case EEvoHeatmapSource::Famine:
			Color = bWater ? HeatmapWaterColor : (Ecology.IsValidIndex(Cell) ? FMath::Lerp(FLinearColor(0.15f, 0.65f, 0.25f), FLinearColor(0.9f, 0.12f, 0.08f), Ecology[Cell]) : HeatmapWaterColor);
			break;
		case EEvoHeatmapSource::Biomes:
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
		if (ActiveLayer.Source == EEvoHeatmapSource::Biomes)
		{
			if (const auto* Zone = Simulation->FindZoneAt(Cell))
			{
				Color = FMath::Lerp(Color, Zone->Color, Zone->CenterCell == Cell ? 0.7f : 0.28f);
				if (Simulation->GetLocalEffects(Cell).bDarkness) { Color *= 0.45f; }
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
			const int32 Cell = Mesh.VertexCell[V];
			const int32 Other = Mesh.VertexCorner[V];
			FLinearColor Base;
			switch (Mesh.VertexKind.IsValidIndex(V) ? Mesh.VertexKind[V] : (Other == INDEX_NONE ? 0 : 1))
			{
			case 1:		Base = CornerColors[Other]; break;
			case 2:		Base = (CellColors[Cell] + CornerColors[Other]) * 0.5f; break;
			case 3:		Base = (CellColors[Cell] + CellColors[Other]) * 0.5f; break;
			default:	Base = CellColors[Cell]; break;
			}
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
