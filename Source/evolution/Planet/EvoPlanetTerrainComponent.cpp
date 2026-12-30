// Evolution — smooth planet terrain.

#include "Planet/EvoPlanetTerrainComponent.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoLensSet.h"
#include "Planet/EvoSphereMeshComponent.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Ecology/EvoFoodResource.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Async/ParallelFor.h"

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
	FieldRamp.Stops = { FLinearColor(0.03f, 0.04f, 0.08f), FLinearColor(0.05f, 0.42f, 0.55f), FLinearColor(0.95f, 0.85f, 0.35f), FLinearColor(1.f, 1.f, 0.95f) };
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
	if (!MaterialInstance)
	{
		if (UMaterialInterface* Base = GetMaterial(0))
		{
			MaterialInstance = Cast<UMaterialInstanceDynamic>(Base);
			if (!MaterialInstance)
			{
				MaterialInstance = UMaterialInstanceDynamic::Create(Base, this);
			}
		}
	}
	// The material places beaches, rock and snow from the height above the sea and the slope.
	if (const AEvoPlanet* Planet = GetPlanet(); Planet && MaterialInstance)
	{
		MaterialInstance->SetScalarParameterValue(TEXT("PlanetRadius"), Planet->PlanetRadius);
		MaterialInstance->SetScalarParameterValue(TEXT("WaterRadius"), Planet->GetWaterRadius());
		MaterialInstance->SetScalarParameterValue(TEXT("ReliefWorld"), Planet->PlanetRadius * Planet->ReliefHeight);
		MaterialInstance->SetVectorParameterValue(TEXT("PlanetCenter"), FLinearColor(GetComponentLocation()));
		// The swash on the beaches follows the swell and the breakers of the water material: one place to tune them.
		const UMaterialInterface* WaterMaterial = Planet->GetWater() ? Planet->GetWater()->GetMaterial(0) : nullptr;
		if (WaterMaterial)
		{
			const TPair<const TCHAR*, const TCHAR*> Shared[] = { { TEXT("WaveAmplitude"), TEXT("SwellAmplitude") }, { TEXT("ShoreWaveSpeed"), TEXT("ShoreWaveSpeed") },
				{ TEXT("ShoreWaveNear"), TEXT("ShoreWaveNear") }, { TEXT("ShoreWaveFar"), TEXT("ShoreWaveFar") } };
			for (const TPair<const TCHAR*, const TCHAR*>& Pair : Shared)
			{
				float Value = 0.f;
				if (WaterMaterial->GetScalarParameterValue(FHashedMaterialParameterInfo(FName(Pair.Key)), Value))
				{
					MaterialInstance->SetScalarParameterValue(FName(Pair.Value), Value);
				}
			}
		}
	}
}

float UEvoPlanetTerrainComponent::GetSurfaceRadius(const FVector& LocalDir, int32 Cell) const
{
	return Surface.IsValid() ? Surface.Evaluate(FVector3f(LocalDir), Cell) : -1.f;
}

bool UEvoPlanetTerrainComponent::SampleCell(int32 Cell, float Sector, float A, float B, FVector& OutPosition, FVector& OutNormal, FLinearColor& OutColor) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const FEvoHexGrid* Grid = Planet ? Planet->GetGrid() : nullptr;
	if (!Grid || !CellFirstVertex.IsValidIndex(Cell) || CellFirstVertex[Cell] == INDEX_NONE || !Chunks.IsValidIndex(Grid->GetChunk(Cell)))
	{
		return false;
	}
	const FChunkMesh& Mesh = Chunks[Grid->GetChunk(Cell)];
	const int32 N = Mesh.Subdivisions;
	const int32 Count = Grid->GetCellCorners(Cell).Num();
	const int32 PerFan = (N + 1) * (N + 2) / 2;
	const int32 Fan = CellFirstVertex[Cell] + FMath::Clamp(FMath::FloorToInt(Sector * Count), 0, Count - 1) * PerFan;
	if (N < 1 || Fan + PerFan > Mesh.Positions.Num() || Mesh.Colors.Num() != Mesh.Positions.Num())
	{
		return false;
	}
	// Uniform point of the fan triangle (centre, corner A, corner B), then the small triangle of the subdivided grid holding it.
	if (A + B > 1.f) { A = 1.f - A; B = 1.f - B; }
	const float GA = (A + B) * N;	// row: 0 at the centre, N on the cell edge
	const float GB = B * N;			// position along the row
	const int32 I = FMath::Clamp(FMath::FloorToInt(GA), 0, N - 1);
	const int32 J = FMath::Clamp(FMath::FloorToInt(GB), 0, I);
	const float FA = FMath::Clamp(GA - I, 0.f, 1.f), FB = FMath::Clamp(GB - J, 0.f, 1.f);
	auto Vertex = [Fan](int32 Row, int32 Col) { return Fan + Row * (Row + 1) / 2 + Col; };
	int32 V[3];
	float W[3];
	if (FB <= FA || J >= I)
	{
		V[0] = Vertex(I, J); V[1] = Vertex(I + 1, J); V[2] = Vertex(I + 1, J + 1);
		W[0] = 1.f - FA; W[1] = FA - FMath::Min(FB, FA); W[2] = FMath::Min(FB, FA);
	}
	else
	{
		V[0] = Vertex(I, J); V[1] = Vertex(I + 1, J + 1); V[2] = Vertex(I, J + 1);
		W[0] = 1.f - FB; W[1] = FA; W[2] = FB - FA;
	}
	OutPosition = Mesh.Positions[V[0]] * W[0] + Mesh.Positions[V[1]] * W[1] + Mesh.Positions[V[2]] * W[2];
	OutNormal = (Mesh.Normals[V[0]] * W[0] + Mesh.Normals[V[1]] * W[1] + Mesh.Normals[V[2]] * W[2]).GetSafeNormal();
	OutColor = Mesh.Colors[V[0]] * W[0] + Mesh.Colors[V[1]] * W[1] + Mesh.Colors[V[2]] * W[2];
	return true;
}

void UEvoPlanetTerrainComponent::SetHeatmapLayer(int32 LayerIndex)
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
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
	UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}

	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const TConstArrayView<float> Altitudes = Simulation->GetAltitudes();

	if (BuiltWorldGeneration != Simulation->GetWorldGeneration())
	{
		// Another planet of as many cells: the sections stay, their vertices move.
		if (Chunks.Num() != FEvoHexGrid::NumChunks || CellFirstVertex.Num() != Grid.Num())
		{
			ClearAllMeshSections();
			Chunks.Reset();
			Chunks.SetNum(FEvoHexGrid::NumChunks);
			CellFirstVertex.Reset();
		}
		BuiltChunkVersions.Init(INDEX_NONE, FEvoHexGrid::NumChunks);
		PreviousCellRadius.Reset();
		BuiltWorldGeneration = Simulation->GetWorldGeneration();
	}

	bool bReliefChanged = false;
	for (int32 Chunk = 0; Chunk < FEvoHexGrid::NumChunks; ++Chunk)
	{
		if (BuiltChunkVersions[Chunk] != Simulation->GetChunkVersion(Chunk))
		{
			bReliefChanged = true;
			BuiltChunkVersions[Chunk] = Simulation->GetChunkVersion(Chunk);
		}
	}
	if (bReliefChanged)
	{
		// The smooth surface reaches two rings around a changed cell: rebuild every chunk it touched.
		TArray<int32> DirtyChunks;
		RebuildSurface(Grid, Altitudes, &DirtyChunks);
		if (CellFirstVertex.Num() != Grid.Num())
		{
			CellFirstVertex.Init(INDEX_NONE, Grid.Num());
		}
		BuildChunks(DirtyChunks, Grid);
		bColorsDirty = true;
	}

	// Every chunk of a refresh shows the same moment: the cell colours stay as they are until the last one is sent.
	ColorTimer -= DeltaTime;
	const bool bAtOnce = bColorsDirty || LastExperimentVersion != Simulation->GetExperimentVersion();
	if (bAtOnce || (NextColorChunk == INDEX_NONE && ColorTimer <= 0.f && Simulation->GetStepCount() != LastColoredStep))
	{
		ColorTimer = ColorRefreshInterval;
		LastColoredStep = Simulation->GetStepCount();
		LastExperimentVersion = Simulation->GetExperimentVersion();
		ComputeCellColors();
		bColorsDirty = false;
		NextColorChunk = 0;
		ColorChunkShare = bAtOnce ? Chunks.Num() : 0.f;
	}
	if (NextColorChunk != INDEX_NONE)
	{
		ColorChunkShare += ColorRefreshSpread > 0.f ? Chunks.Num() * DeltaTime / ColorRefreshSpread : Chunks.Num();
		const int32 Last = FMath::Min(Chunks.Num(), NextColorChunk + FMath::FloorToInt(ColorChunkShare));
		ColorChunkShare -= Last - NextColorChunk;
		ApplyColors(NextColorChunk, Last);
		NextColorChunk = Last < Chunks.Num() ? Last : INDEX_NONE;
	}
}

FEvoTerrainSurfaceSettings UEvoPlanetTerrainComponent::GetSurfaceSettings() const
{
	FEvoTerrainSurfaceSettings Settings;
	Settings.SmoothRadius = SmoothRadius;
	Settings.DetailAmplitude = DetailAmplitude;
	Settings.DetailFrequency = DetailFrequency;
	Settings.MountainDetail = MountainDetail;
	return Settings;
}

void UEvoPlanetTerrainComponent::RebuildSurface(const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes, TArray<int32>* OutDirtyChunks)
{
	const AEvoPlanet* Planet = GetPlanet();
	TArray<float> CellRadius;
	CellRadius.SetNumUninitialized(Grid.Num());
	for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
	{
		CellRadius[Cell] = Planet->AltitudeToRadius(Altitudes[Cell]);
	}
	Surface.Build(Grid, CellRadius, Planet->PlanetRadius, Planet->AltitudeToRadius(0.f), Planet->PlanetRadius * Planet->ReliefHeight, Planet->GetWaterRadius(), GetSurfaceSettings());

	if (OutDirtyChunks)
	{
		// A vertex depends on the cells of its cell's support (two rings), and the solved controls spread a
		// change one ring further: chunks within three rings of a changed cell are rebuilt.
		uint32 Mask = 0;
		const bool bAll = PreviousCellRadius.Num() != Grid.Num();
		if (!bAll)
		{
			for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
			{
				if (!FMath::IsNearlyEqual(CellRadius[Cell], PreviousCellRadius[Cell], 0.01f))
				{
					for (const int32 Other : Surface.GetSupport(Cell))
					{
						Mask |= 1u << Grid.GetChunk(Other);
						for (const int32 Next : Grid.GetNeighbors(Other))
						{
							Mask |= 1u << Grid.GetChunk(Next);
						}
					}
				}
			}
		}
		PreviousCellRadius = CellRadius;
		OutDirtyChunks->Reset();
		for (int32 Chunk = 0; Chunk < FEvoHexGrid::NumChunks; ++Chunk)
		{
			if (bAll || (Mask & (1u << Chunk)))
			{
				OutDirtyChunks->Add(Chunk);
			}
		}
	}
}

void UEvoPlanetTerrainComponent::BuildChunks(TConstArrayView<int32> Dirty, const FEvoHexGrid& Grid)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_BuildTerrain);
	const int32 N = FMath::Clamp(CellSubdivisions, 1, 8), PerFan = (N + 1) * (N + 2) / 2;
	const float NormalStep = Grid.GetMeanCellAngle() * 0.5f / N * 0.5f;
	constexpr int32 GroupSize = 16;
	struct FGroup { int32 Chunk, From, To, Vertex, Index; };
	TArray<FGroup> Groups;

	// Where each cell writes: its fans follow those of the cells before it.
	for (const int32 Chunk : Dirty)
	{
		FChunkMesh& Mesh = Chunks[Chunk];
		Mesh.Subdivisions = N;
		const TConstArrayView<int32> Cells = Grid.GetChunkCells(Chunk);
		int32 Vertices = 0, Indices = 0;
		for (int32 I = 0; I < Cells.Num(); ++I)
		{
			if (I % GroupSize == 0) { Groups.Add({ Chunk, I, FMath::Min(I + GroupSize, Cells.Num()), Vertices, Indices }); }
			if (CellFirstVertex.IsValidIndex(Cells[I])) { CellFirstVertex[Cells[I]] = Vertices; }
			const int32 Count = Grid.GetCellCorners(Cells[I]).Num();
			Vertices += Count * PerFan;
			Indices += Count * N * N * 3;
		}
		Mesh.Positions.SetNumUninitialized(Vertices);
		Mesh.Normals.SetNumUninitialized(Vertices);
		Mesh.UVs.SetNumUninitialized(Vertices);
		Mesh.VertexCells.SetNumUninitialized(Vertices);
		Mesh.VertexWeights.SetNumUninitialized(Vertices);
		Mesh.Triangles.SetNumUninitialized(Indices);
		Mesh.Colors.SetNumZeroed(Vertices);
		Mesh.bGeometryChanged = true;
	}

	ParallelFor(Groups.Num(), [&](int32 G)
	{
		const FGroup& Group = Groups[G];
		FChunkMesh& Mesh = Chunks[Group.Chunk];
		const TConstArrayView<int32> ChunkCells = Grid.GetChunkCells(Group.Chunk);
		int32 Vertex = Group.Vertex, Index = Group.Index;
		TArray<int32, TInlineAllocator<16>> Row;	// first vertex of each row
		for (int32 I = Group.From; I < Group.To; ++I)
		{
			const int32 Cell = ChunkCells[I];
			const FVector3f DirC = Grid.GetCellCenter(Cell);
			const TConstArrayView<int32> Corners = Grid.GetCellCorners(Cell);
			const int32 Count = Corners.Num();
			for (int32 K = 0; K < Count; ++K)
			{
				const FVector3f DirA = Grid.GetCorner(Corners[K]);
				const FVector3f DirB = Grid.GetCorner(Corners[(K + 1) % Count]);
				// Unreal front faces: the geometric cross product points away from the viewer.
				const bool bFlip = FVector3f::DotProduct(FVector3f::CrossProduct(DirA - DirC, DirB - DirC), DirC) > 0.f;

				// Rows from the centre (a = 0) to the cell edge (a = N); b walks from corner A to corner B.
				Row.Reset();
				for (int32 A = 0; A <= N; ++A)
				{
					Row.Add(Vertex);
					for (int32 B = 0; B <= A; ++B, ++Vertex)
					{
						const float WC = float(N - A) / N;
						const float WA = float(A - B) / N;
						const float WB = float(B) / N;
						const FVector3f Dir = (DirC * WC + DirA * WA + DirB * WB).GetSafeNormal();
						const float Radius = Surface.Evaluate(Dir, Cell);
						Mesh.Positions[Vertex] = FVector(Dir * Radius);
						Mesh.Normals[Vertex] = FVector(Surface.EvaluateNormal(Dir, Cell, Radius, NormalStep));
						Mesh.UVs[Vertex] = FVector2D(1.f - WC, 0.f);
						Surface.TopWeights(Dir, Cell, Mesh.VertexCells[Vertex], Mesh.VertexWeights[Vertex]);
					}
				}
				auto AddTriangle = [&Mesh, &Index, bFlip](int32 I0, int32 I1, int32 I2)
				{
					Mesh.Triangles[Index++] = I0;
					Mesh.Triangles[Index++] = bFlip ? I2 : I1;
					Mesh.Triangles[Index++] = bFlip ? I1 : I2;
				};
				for (int32 A = 0; A < N; ++A)
				{
					for (int32 B = 0; B <= A; ++B)
					{
						AddTriangle(Row[A] + B, Row[A + 1] + B, Row[A + 1] + B + 1);
						if (B < A)
						{
							AddTriangle(Row[A] + B, Row[A + 1] + B + 1, Row[A] + B + 1);
						}
					}
				}
			}
		}
	});
}

uint32 UEvoPlanetTerrainComponent::GetGeometryPrint() const
{
	uint32 Out = 0;
	auto Add = [&Out](const auto& Values) { Out = FCrc::MemCrc32(Values.GetData(), Values.Num() * Values.GetTypeSize(), Out); };
	for (const FChunkMesh& Mesh : Chunks) { Add(Mesh.Positions); Add(Mesh.Normals); Add(Mesh.UVs); Add(Mesh.Triangles); Add(Mesh.VertexCells); Add(Mesh.VertexWeights); }
	return Out;
}

FLinearColor UEvoPlanetTerrainComponent::GetNaturalGround(const UEvoSimulation& Simulation, int32 Cell, float& OutSnow) const
{
	const FEvoBiomeDefinition& Def = Simulation.GetBiomeSet()->Get(static_cast<EEvoBiome>(Simulation.GetBiomes()[Cell]));
	const float Food = FMath::Clamp(Simulation.GetBiomass()[Cell] / (Simulation.GetMaxBiomass() * 0.8f), 0.f, 1.f);
	FLinearColor Color = FMath::Lerp(Def.BareColor, Def.LushColor, Food);
	// Small per-cell variation: brightness and a warm/cool shift.
	const float Variation = EvoTerrainPrivate::Hash01(uint32(Cell) * 2654435761u) * 2.f - 1.f;
	Color *= 1.f + CellJitter * Variation;
	Color.R *= 1.f + CellJitter * 0.5f * Variation;
	Color.B *= 1.f - CellJitter * 0.5f * Variation;
	// Snow cover follows the temperature (the material keeps rock on steep slopes).
	OutSnow = 1.f - EvoTerrainPrivate::SmoothRange(Simulation.GetTemperatures()[Cell], FrostFullTemperature, FrostStartTemperature);
	return Color;
}

bool UEvoPlanetTerrainComponent::GetRamp(const FEvoHeatmapLayer& Layer, FEvoColorRamp& OutRamp, bool& bOutOverRelief) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld()) { return false; }
	OutRamp = FEvoColorRamp();
	bOutOverRelief = false;
	switch (Layer.Source)
	{
	case EEvoHeatmapSource::Factor: if (const UEvoEnvironmentFactor* Factor = Simulation->GetFactor(Layer.FactorIndex)) { OutRamp = Factor->HeatmapRamp; } break;
	case EEvoHeatmapSource::FoodResource: if (const UEvoFoodResource* Food = Simulation->GetFood(Layer.FactorIndex)) { OutRamp = Food->HeatmapRamp; } break;
	case EEvoHeatmapSource::Food: OutRamp = FoodRamp; break;
	case EEvoHeatmapSource::Trees: OutRamp = TreeRamp; break;
	case EEvoHeatmapSource::Density: OutRamp = DensityRamp; break;
	case EEvoHeatmapSource::Predators: OutRamp = PredatorRamp; break;
	case EEvoHeatmapSource::Mutation: OutRamp = MutationRamp; break;
	case EEvoHeatmapSource::Migration:
	case EEvoHeatmapSource::Potential:
	case EEvoHeatmapSource::Refuges:
	case EEvoHeatmapSource::Famine: OutRamp = FieldRamp; break;
	case EEvoHeatmapSource::WorldField:
	{
		const EEvoFieldMap Map = static_cast<EEvoFieldMap>(Layer.FactorIndex / 16);
		if (Map == EEvoFieldMap::Weather || Map == EEvoFieldMap::Substrate) { return false; }
		const int32 Heat = Map == EEvoFieldMap::FeltTemperature ? Simulation->FindFactor(TEXT("Temperature")) : INDEX_NONE;
		OutRamp = Heat != INDEX_NONE && Simulation->GetFactor(Heat) ? Simulation->GetFactor(Heat)->HeatmapRamp : FieldRamp;
		break;
	}
	default: return false;
	}
	if (const FEvoLensDefinition* Lens = UEvoLensSet::Get().Find(Layer.Id); Lens && Lens->Colours.Num() > 1)
	{
		OutRamp.Stops = Lens->Colours;
		bOutOverRelief = Lens->bOverRelief;
	}
	return OutRamp.Stops.Num() > 1;
}

void UEvoPlanetTerrainComponent::ComputeCellColors()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_ColourCells);
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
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
	const UEvoLensSet& Lenses = UEvoLensSet::Get();
	FEvoColorRamp Ramp;
	bool bOverRelief = false;
	const bool bRamp = GetRamp(ActiveLayer, Ramp, bOverRelief);
	const FEvoWorldFields& Fields = Simulation->GetWorldFields();
	const EEvoFieldMap FieldMap = static_cast<EEvoFieldMap>(ActiveLayer.FactorIndex / 16);

	CellColors.SetNumUninitialized(N);
	CellSnow.SetNumZeroed(N);
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		const bool bWater = Altitudes[Cell] < 0.f;
		// A map keeps the relief in grey: a place without anything to show stays readable.
		const FLinearColor Relief = Lenses.GetRelief(Altitudes[Cell]);
		auto Read = [&](float Value) { return !bRamp ? Relief : bOverRelief ? Ramp.EvaluateOver(Relief, Value) : Ramp.Evaluate(Value); };
		FLinearColor Color = Relief;
		switch (ActiveLayer.Source)
		{
		case EEvoHeatmapSource::Factor:
			if (Factor && !(bWater && Factor->bNeutralOverWater)) { Color = Read((*FactorValues)[Cell]); }
			break;
		case EEvoHeatmapSource::Food:
			if (!bWater) { Color = Read(Biomass[Cell] / MaxB); }
			break;
		case EEvoHeatmapSource::Density:
			if (Counts[Cell]) { Color = Read(Counts[Cell]); }
			break;
		case EEvoHeatmapSource::Predators:
			if (Predators[Cell]) { Color = Read(Predators[Cell]); }
			break;
		case EEvoHeatmapSource::Mutation:
			Color = Read(Mutation[Cell]);
			break;
		case EEvoHeatmapSource::Trees:
			if (!bWater && Trees.IsValidIndex(Cell)) { Color = Read(Trees[Cell]); }
			break;
		case EEvoHeatmapSource::FoodResource:
			if (FoodResource && (!bWater || FoodResource->Layer == EEvoHabitatLayer::Water || FoodResource->Layer == EEvoHabitatLayer::Seabed)) { Color = Read(Simulation->GetFoodAmount(ActiveLayer.FactorIndex, Cell)); }
			break;
		case EEvoHeatmapSource::Migration:
			// From the departure to the arrival: 0 is a place no journey went through.
			if (bRamp && Ecology[Cell] > 0.f) { Color = FMath::Lerp(Ramp.Stops[0], Ramp.Stops.Last(), Ecology[Cell]); }
			break;
		case EEvoHeatmapSource::Health:
			if (Ecology[Cell] > 0.f && IllnessColors.Num() > 1) { Color = IllnessColors[Ecology[Cell] == 1.f ? 0 : 1]; }
			break;
		case EEvoHeatmapSource::Potential:
		case EEvoHeatmapSource::Refuges:
			if (Ecology.IsValidIndex(Cell)) { Color = Read(Ecology[Cell]); }
			break;
		case EEvoHeatmapSource::Famine:
			if (!bWater && Ecology.IsValidIndex(Cell)) { Color = Read(Ecology[Cell]); }
			break;
		case EEvoHeatmapSource::WorldField:
			// Fields of the world: over land and sea alike (the wind and the weather cross the coasts).
			if (!Fields.Daylight.IsValidIndex(Cell)) { break; }
			if (FieldMap == EEvoFieldMap::Weather)
			{
				if (SkyColors.Num() < 3) { break; }
				Color = FMath::Lerp(Color, SkyColors[0], Fields.Fog[Cell]);
				Color = FMath::Lerp(Color, SkyColors[1], Fields.Rain[Cell]);
				Color = FMath::Lerp(Color, SkyColors[2], Fields.Storm[Cell]);
			}
			else if (FieldMap == EEvoFieldMap::Substrate)
			{
				const TArray<FEvoSubstrateKind>& Kinds = Simulation->GetConfig()->Fields.Substrate.Kinds;
				Color = FLinearColor::Black;
				for (int32 K = 0; K < Fields.Substrate.Num() && K < Kinds.Num(); ++K) { Color += Kinds[K].MapColor * Fields.Substrate[K][Cell]; }
				if (bWater) { Color = FMath::Lerp(Color, Relief, 0.6f); }
			}
			else { Color = Read(FieldMap == EEvoFieldMap::FeltTemperature ? Fields.FeltTemperature[Cell] : Simulation->GetFieldMapValue(ActiveLayer.FactorIndex, Cell)); }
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
				Color = GetNaturalGround(*Simulation, Cell, CellSnow[Cell]);
			}
			break;
		}
		}
		if (ActiveLayer.Source == EEvoHeatmapSource::Biomes)
		{
			if (const auto* Zone = Simulation->FindZoneAt(Cell))
			{
				Color = FMath::Lerp(Color, Zone->Color, Zone->CenterCell == Cell ? 0.7f : 0.28f);
				if (Simulation->GetZoneLayers().Describe(Cell).bDarkness)
				{
					Color *= 0.45f;
				}
			}
		}
		CellColors[Cell] = Color;
	}
}

void UEvoPlanetTerrainComponent::ApplyColors(int32 FirstChunk, int32 LastChunk)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_ColourTerrain);
	const AEvoPlanet* Planet = GetPlanet();
	const FEvoHexGrid* Grid = Planet ? Planet->GetGrid() : nullptr;
	if (!Grid || CellColors.Num() != Grid->Num())
	{
		return;
	}
	if (CellSnow.Num() != CellColors.Num())
	{
		CellSnow.SetNumZeroed(CellColors.Num());
	}
	const bool bHeatmap = ActiveLayer.Source != EEvoHeatmapSource::Biomes;
	const float Sharpness = FMath::Max(1.f, HeatmapSharpness);

	ParallelFor(LastChunk - FirstChunk, [&](int32 Index)
	{
		FChunkMesh& Mesh = Chunks[FirstChunk + Index];
		Mesh.bColorsChanged |= Mesh.SentColors.Num() != Mesh.Positions.Num();
		Mesh.SentColors.SetNum(Mesh.Positions.Num());
		for (int32 V = 0; V < Mesh.Positions.Num(); ++V)
		{
			const FIntVector& Cells = Mesh.VertexCells[V];
			FVector3f W = Mesh.VertexWeights[V];
			if (bHeatmap)
			{
				// Maps read cell by cell: weights sharpened so each cell keeps its own colour up to its border.
				W = FVector3f(FMath::Pow(W.X, Sharpness), FMath::Pow(W.Y, Sharpness), FMath::Pow(W.Z, Sharpness));
				W /= FMath::Max(W.X + W.Y + W.Z, KINDA_SMALL_NUMBER);
			}
			FLinearColor Color = CellColors[Cells.X] * W.X + CellColors[Cells.Y] * W.Y + CellColors[Cells.Z] * W.Z;
			Color.A = bHeatmap ? 0.f : CellSnow[Cells.X] * W.X + CellSnow[Cells.Y] * W.Y + CellSnow[Cells.Z] * W.Z;
			Mesh.Colors[V] = Color;
			const FColor Sent = Color.ToFColor(false);
			Mesh.bColorsChanged |= Sent != Mesh.SentColors[V];
			Mesh.SentColors[V] = Sent;
		}
	});
	for (int32 Chunk = FirstChunk; Chunk < LastChunk; ++Chunk)
	{
		if (Chunks[Chunk].Positions.Num() > 0)
		{
			SubmitChunk(Chunk);
		}
	}
}

void UEvoPlanetTerrainComponent::SubmitChunk(int32 Chunk)
{
	FChunkMesh& Mesh = Chunks[Chunk];
	static const TArray<FProcMeshTangent> NoTangents;
	if (!Mesh.bCreated || GetNumSections() <= Chunk || GetProcMeshSection(Chunk) == nullptr || GetProcMeshSection(Chunk)->ProcVertexBuffer.Num() != Mesh.Positions.Num()
		|| GetProcMeshSection(Chunk)->ProcIndexBuffer.Num() != Mesh.Triangles.Num())
	{
		CreateMeshSection(Chunk, Mesh.Positions, Mesh.Triangles, Mesh.Normals, Mesh.UVs, Mesh.SentColors, NoTangents, false);
		EnsureMaterialInstance();
		if (MaterialInstance)
		{
			SetMaterial(Chunk, MaterialInstance);
		}
		Mesh.bCreated = true;
	}
	else if (Mesh.bGeometryChanged)
	{
		UpdateMeshSection(Chunk, Mesh.Positions, Mesh.Normals, Mesh.UVs, Mesh.SentColors, NoTangents);
		bReliefSent = true;
	}
	else if (Mesh.bColorsChanged)
	{
		// Empty arrays: the section keeps its normals and coordinates.
		UpdateMeshSection(Chunk, Mesh.Positions, TArray<FVector>(), TArray<FVector2D>(), Mesh.SentColors, NoTangents);
	}
	Mesh.bGeometryChanged = Mesh.bColorsChanged = false;
}

void UEvoPlanetTerrainComponent::SendRenderTransform_Concurrent()
{
	// Updating a section asks for the transform to be sent again, and the renderer then redoes the shadows of the whole planet:
	// new colours alone move nothing. To check again at each version of the engine (Docs/PERFORMANCES.md).
	const FMatrix Matrix = GetRenderMatrix();
	if (SceneProxy && SceneProxy == PlacedProxy && Matrix.Equals(PlacedMatrix, 0.0) && Bounds == PlacedBounds && !bReliefSent)
	{
		UActorComponent::SendRenderTransform_Concurrent();
		return;
	}
	PlacedProxy = SceneProxy;
	PlacedMatrix = Matrix;
	PlacedBounds = Bounds;
	bReliefSent = false;
	Super::SendRenderTransform_Concurrent();
}

void UEvoPlanetTerrainComponent::BuildPreview(const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes)
{
	ClearAllMeshSections();
	Chunks.Reset();
	Chunks.SetNum(FEvoHexGrid::NumChunks);
	MaterialInstance = nullptr;
	PreviousCellRadius.Reset();

	RebuildSurface(Grid, Altitudes, nullptr);
	CellFirstVertex.Init(INDEX_NONE, Grid.Num());
	TArray<int32> All;
	for (int32 Chunk = 0; Chunk < FEvoHexGrid::NumChunks; ++Chunk) { All.Add(Chunk); }
	BuildChunks(All, Grid);

	// Simple altitude / latitude colouring: enough to judge the relief in the editor.
	const UEvoBiomeSet* BiomeSet = GetDefault<UEvoBiomeSet>();
	CellColors.SetNumUninitialized(Grid.Num());
	CellSnow.SetNumZeroed(Grid.Num());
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
			CellSnow[Cell] = 1.f;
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
	ApplyColors(0, Chunks.Num());
}
