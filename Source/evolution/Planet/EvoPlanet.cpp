// Evolution — planet actor.

#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanetGenerator.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "Planet/EvoSphereMeshComponent.h"
#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoCloudLayerComponent.h"
#include "Planet/EvoBrushPreviewComponent.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"

namespace EvoPlanetPrivate
{
	template <typename T>
	static T* CreateCosmeticIsm(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, bool bCastShadow)
	{
		T* Component = Owner->CreateDefaultSubobject<T>(Name);
		Component->SetupAttachment(Parent);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(bCastShadow);
		return Component;
	}
}

AEvoPlanet::AEvoPlanet()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Terrain = CreateDefaultSubobject<UEvoPlanetTerrainComponent>(TEXT("Terrain"));
	Terrain->SetupAttachment(Root);

	Water = CreateDefaultSubobject<UEvoSphereMeshComponent>(TEXT("Water"));
	Water->SetupAttachment(Root);
	Water->Subdivisions = 5;
	Water->bFlatShading = true;
	Water->SetCastShadow(false);

	Atmosphere = CreateDefaultSubobject<UEvoSphereMeshComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);
	Atmosphere->Subdivisions = 4;
	Atmosphere->SetCastShadow(false);

	BrushPreview = CreateDefaultSubobject<UEvoBrushPreviewComponent>(TEXT("BrushPreview"));
	BrushPreview->SetupAttachment(Root);

	using namespace EvoPlanetPrivate;

	Vegetation = CreateDefaultSubobject<UEvoVegetationComponent>(TEXT("Vegetation"));
	PineTrees = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("PineTrees"), true);
	RoundTrees = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("RoundTrees"), true);
	Bushes = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("Bushes"), true);

	CreatureRenderer = CreateDefaultSubobject<UEvoCreatureRendererComponent>(TEXT("CreatureRenderer"));
	CreatureBodies = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("CreatureBodies"), true);
	CreatureHeads = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("CreatureHeads"), true);
	CreatureEyes = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("CreatureEyes"), false);
	CreaturePupils = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("CreaturePupils"), false);
	CreatureEars = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("CreatureEars"), true);
	CreatureLegs = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("CreatureLegs"), true);
	CreatureTails = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, Root, TEXT("CreatureTails"), true);

	CloudLayer = CreateDefaultSubobject<UEvoCloudLayerComponent>(TEXT("CloudLayer"));
	CloudLayer->SetupAttachment(Root);
	CloudPuffs = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, CloudLayer, TEXT("CloudPuffs"), true);
}

void AEvoPlanet::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Water->SetSphereRadius(GetWaterRadius());
	Atmosphere->SetSphereRadius(PlanetRadius * AtmosphereScale);

	UWorld* World = GetWorld();
	const bool bEditorWorld = World && !World->IsGameWorld();
	if (bEditorWorld && bShowEditorPreview)
	{
		BuildEditorPreview();
	}
}

void AEvoPlanet::BuildEditorPreview()
{
	const FEvoPlanetGenParams Params = PreviewLevel ? PreviewLevel->Planet : FEvoPlanetGenParams();
	const int32 Seed = (PreviewLevel && PreviewLevel->Seed != 0) ? PreviewLevel->Seed : 1337;

	if (!PreviewGrid.IsValid() || PreviewGrid->GetSubdivisions() != Params.GridSubdivisions)
	{
		PreviewGrid = MakeShared<FEvoHexGrid>();
		PreviewGrid->Generate(Params.GridSubdivisions);
	}
	EvoPlanetGenerator::GenerateAltitudes(*PreviewGrid, Params, Seed, PreviewAltitudes);
	Terrain->BuildPreview(*PreviewGrid, PreviewAltitudes);
}

void AEvoPlanet::BeginPlay()
{
	// Hand the instanced meshes to the logic components (kept in the actor so they are editable in Blueprint).
	Vegetation->SetMeshes(PineTrees, RoundTrees, Bushes);

	FEvoCreaturePartMeshes CreatureParts;
	CreatureParts.Bodies = CreatureBodies;
	CreatureParts.Heads = CreatureHeads;
	CreatureParts.Eyes = CreatureEyes;
	CreatureParts.Pupils = CreaturePupils;
	CreatureParts.Ears = CreatureEars;
	CreatureParts.Legs = CreatureLegs;
	CreatureParts.Tails = CreatureTails;
	CreatureRenderer->SetPartMeshes(CreatureParts);

	CloudLayer->SetPuffMesh(CloudPuffs);
	CloudLayer->BuildClouds(PlanetRadius);

	// The editor preview is replaced by the live simulation.
	PreviewGrid.Reset();
	PreviewAltitudes.Reset();
	Terrain->ClearAllMeshSections();

	Super::BeginPlay();
}

UEvoSimulationSubsystem* AEvoPlanet::GetSimulation() const
{
	if (!CachedSimulation.IsValid())
	{
		CachedSimulation = UEvoSimulationSubsystem::Get(this);
	}
	return CachedSimulation.Get();
}

const FEvoHexGrid* AEvoPlanet::GetGrid() const
{
	if (const UEvoSimulationSubsystem* Simulation = GetSimulation(); Simulation && Simulation->HasWorld())
	{
		return &Simulation->GetGrid();
	}
	return PreviewGrid.Get();
}

TConstArrayView<float> AEvoPlanet::GetAltitudes() const
{
	if (const UEvoSimulationSubsystem* Simulation = GetSimulation(); Simulation && Simulation->HasWorld())
	{
		return Simulation->GetAltitudes();
	}
	return PreviewAltitudes;
}

float AEvoPlanet::AltitudeToRadius(float Altitude) const
{
	if (Altitude >= 0.f)
	{
		return PlanetRadius * (1.f + LandBaseHeight + ReliefHeight * Altitude);
	}
	return PlanetRadius * (1.f + SeaDepth * Altitude);
}

FVector AEvoPlanet::GetCellWorldPosition(int32 Cell) const
{
	const FEvoHexGrid* Grid = GetGrid();
	const TConstArrayView<float> Altitudes = GetAltitudes();
	if (!Grid || !Grid->IsValidCell(Cell) || !Altitudes.IsValidIndex(Cell))
	{
		return GetActorLocation();
	}
	const float Radius = FMath::Max(AltitudeToRadius(Altitudes[Cell]), GetWaterRadius());
	return GetActorTransform().TransformPosition(FVector(Grid->GetCellCenter(Cell)) * Radius);
}

FVector AEvoPlanet::GetCellNormal(int32 Cell) const
{
	const FEvoHexGrid* Grid = GetGrid();
	if (!Grid || !Grid->IsValidCell(Cell))
	{
		return FVector::UpVector;
	}
	return GetActorTransform().TransformVectorNoScale(FVector(Grid->GetCellCenter(Cell)));
}

float AEvoPlanet::GetCellSpacing() const
{
	const FEvoHexGrid* Grid = GetGrid();
	return Grid ? PlanetRadius * Grid->GetMeanCellAngle() : PlanetRadius * 0.07f;
}

bool AEvoPlanet::TraceCell(const FVector& Origin, const FVector& Direction, int32& OutCell, FVector& OutLocation) const
{
	OutCell = INDEX_NONE;
	const FEvoHexGrid* Grid = GetGrid();
	const TConstArrayView<float> Altitudes = GetAltitudes();
	if (!Grid || Grid->Num() == 0)
	{
		return false;
	}

	const FTransform& ActorTransform = GetActorTransform();
	const FVector LocalOrigin = ActorTransform.InverseTransformPosition(Origin);
	const FVector LocalDir = ActorTransform.InverseTransformVectorNoScale(Direction).GetSafeNormal();

	// Intersect the sphere at the local terrain height, refining a few times.
	float Radius = GetWaterRadius();
	int32 Cell = INDEX_NONE;
	FVector Hit = FVector::ZeroVector;
	for (int32 Iteration = 0; Iteration < 4; ++Iteration)
	{
		const float B = FVector::DotProduct(LocalOrigin, LocalDir);
		const float C = LocalOrigin.SizeSquared() - Radius * Radius;
		const float Discriminant = B * B - C;
		if (Discriminant < 0.f)
		{
			if (Iteration == 0)
			{
				return false;
			}
			break;
		}
		const float T = -B - FMath::Sqrt(Discriminant);
		if (T < 0.f)
		{
			return false;
		}
		Hit = LocalOrigin + LocalDir * T;
		Cell = Grid->FindNearestCell(FVector3f(Hit.GetSafeNormal()), Cell);
		Radius = FMath::Max(AltitudeToRadius(Altitudes[Cell]), GetWaterRadius());
	}

	OutCell = Cell;
	OutLocation = ActorTransform.TransformPosition(Hit);
	return Cell != INDEX_NONE;
}

void AEvoPlanet::SetHeatmapMode(EEvoHeatmapMode Mode)
{
	Terrain->SetHeatmapMode(Mode);
	// The sea would hide the map underneath: maps show the sea floor cells instead.
	Water->SetVisibility(Mode == EEvoHeatmapMode::None);
}

EEvoHeatmapMode AEvoPlanet::GetHeatmapMode() const
{
	return Terrain->GetHeatmapMode();
}

void AEvoPlanet::ShowBrush(int32 CenterCell, float RadiusCells, FLinearColor Color)
{
	const FEvoHexGrid* Grid = GetGrid();
	if (!Grid || !Grid->IsValidCell(CenterCell))
	{
		HideBrush();
		return;
	}
	TArray<int32> Cells;
	TArray<float> Weights;
	Grid->GatherCellsInRadius(CenterCell, RadiusCells, Cells, Weights);
	BrushPreview->ShowCells(Cells, Weights, Color);
}

void AEvoPlanet::HideBrush()
{
	BrushPreview->Hide();
}

bool AEvoPlanet::GetCreatureLocation(int32 CreatureId, FVector& OutLocation) const
{
	return CreatureRenderer->GetCreatureLocation(CreatureId, OutLocation);
}
