// Evolution — planet actor.

#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "Planet/EvoSphereMeshComponent.h"
#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoGroundCoverComponent.h"
#include "Planet/EvoCloudLayerComponent.h"
#include "Planet/EvoBrushPreviewComponent.h"
#include "Planet/EvoFieldArrowsComponent.h"
#include "Planet/EvoAmbientLifeComponent.h"
#include "Planet/EvoCellParticlesComponent.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoGameSetup.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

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

AEvoPlanet* AEvoPlanet::Find(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	const TActorIterator<AEvoPlanet> Planet(World);
	return Planet ? *Planet : nullptr;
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
	// Smooth sea: the material draws ripples, glints and foam.
	Water->Subdivisions = 6;
	Water->bFlatShading = false;
	Water->SetCastShadow(false);

	Atmosphere = CreateDefaultSubobject<UEvoSphereMeshComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);
	Atmosphere->Subdivisions = 4;
	Atmosphere->SetCastShadow(false);
	// Concentric shells tie in distance sorting. Draw the halo after water (0) and spray (1).
	Atmosphere->TranslucencySortPriority = 2;

	BrushPreview = CreateDefaultSubobject<UEvoBrushPreviewComponent>(TEXT("BrushPreview"));
	BrushPreview->SetupAttachment(Root);

	FieldArrows = CreateDefaultSubobject<UEvoFieldArrowsComponent>(TEXT("FieldArrows"));
	FieldArrows->SetupAttachment(Root);

	using namespace EvoPlanetPrivate;

	Vegetation = CreateDefaultSubobject<UEvoVegetationComponent>(TEXT("Vegetation"));
	GroundCover = CreateDefaultSubobject<UEvoGroundCoverComponent>(TEXT("GroundCover"));
	AmbientLife = CreateDefaultSubobject<UEvoAmbientLifeComponent>(TEXT("AmbientLife"));
	CellParticles = CreateDefaultSubobject<UEvoCellParticlesComponent>(TEXT("CellParticles"));

	CreatureRenderer = CreateDefaultSubobject<UEvoCreatureRendererComponent>(TEXT("CreatureRenderer"));

	CloudLayer = CreateDefaultSubobject<UEvoCloudLayerComponent>(TEXT("CloudLayer"));
	CloudLayer->SetupAttachment(Root);
	CloudPuffs = CreateCosmeticIsm<UInstancedStaticMeshComponent>(this, CloudLayer, TEXT("CloudPuffs"), true);
}

void AEvoPlanet::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Water->SetSphereRadius(GetWaterRadius());
	Atmosphere->SetSphereRadius(PlanetRadius * AtmosphereScale);
}

void AEvoPlanet::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	// Not in OnConstruction: after a property is edited there, the components are not in the world yet.
	const UWorld* World = GetWorld();
	const bool bEditorWorld = World && !World->IsGameWorld() && !IsRunningCommandlet();
	if (bEditorWorld && bShowEditorPreview)
	{
		BuildEditorPreview();
	}
}

void AEvoPlanet::BuildEditorPreview()
{
	FEvoGameSetup Setup;
	Setup.Seed = (PreviewLevel && PreviewLevel->Seed != 0) ? PreviewLevel->Seed : 1337;
	Setup.bWithLife = false;
	if (!Preview)
	{
		Preview = NewObject<UEvoSimulation>(this, NAME_None, RF_Transient);
	}
	Preview->StartGame(PreviewLevel, Setup);
	CachedSimulation = Preview;
	Terrain->TickComponent(0.f, LEVELTICK_ViewportsOnly, nullptr);
	if (bShowPreviewPlants)
	{
		// Sown, then grown.
		Vegetation->TickComponent(0.f, LEVELTICK_ViewportsOnly, nullptr);
		Vegetation->TickComponent(10.f, LEVELTICK_ViewportsOnly, nullptr);
	}
}

void AEvoPlanet::BeginPlay()
{
	CloudLayer->SetPuffMesh(CloudPuffs);
	CloudLayer->BuildClouds(PlanetRadius);

	// The editor preview is replaced by the live simulation.
	Terrain->ClearAllMeshSections();

	Super::BeginPlay();
}

UEvoSimulation* AEvoPlanet::GetSimulation() const
{
	if (!CachedSimulation.IsValid())
	{
		CachedSimulation = UEvoSimulation::Get(this);
	}
	return CachedSimulation.Get();
}

const FEvoHexGrid* AEvoPlanet::GetGrid() const
{
	if (const UEvoSimulation* Simulation = GetSimulation(); Simulation && Simulation->HasWorld())
	{
		return &Simulation->GetGrid();
	}
	return nullptr;
}

TConstArrayView<float> AEvoPlanet::GetAltitudes() const
{
	if (const UEvoSimulation* Simulation = GetSimulation(); Simulation && Simulation->HasWorld())
	{
		return Simulation->GetAltitudes();
	}
	return {};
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
	const FVector Dir(Grid->GetCellCenter(Cell));
	return GetActorTransform().TransformPosition(Dir * GetGroundOrWaterRadius(Dir, Cell));
}

float AEvoPlanet::GetSurfaceRadius(const FVector& LocalDir, int32 Cell) const
{
	const float Radius = Terrain ? Terrain->GetSurfaceRadius(LocalDir, Cell) : -1.f;
	if (Radius > 0.f)
	{
		return Radius;
	}
	const TConstArrayView<float> Altitudes = GetAltitudes();
	return Altitudes.IsValidIndex(Cell) ? AltitudeToRadius(Altitudes[Cell]) : PlanetRadius;
}

int32 AEvoPlanet::GetSurfaceVersion() const
{
	return Terrain ? Terrain->GetSurfaceVersion() : 0;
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
		Radius = Altitudes.IsValidIndex(Cell) ? GetGroundOrWaterRadius(Hit.GetSafeNormal(), Cell) : GetWaterRadius();
	}

	OutCell = Cell;
	OutLocation = ActorTransform.TransformPosition(Hit);
	return Cell != INDEX_NONE;
}

void AEvoPlanet::SetHeatmapLayer(int32 LayerIndex)
{
	Terrain->SetHeatmapLayer(LayerIndex);
	// The sea would hide the map underneath: maps show the sea floor cells instead.
	Water->SetVisibility(Terrain->GetHeatmapLayer() == 0);
}

int32 AEvoPlanet::GetHeatmapLayer() const
{
	return Terrain->GetHeatmapLayer();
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

void AEvoPlanet::ShowFootprint(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, FLinearColor Color, const TMap<int32, FLinearColor>& Marks)
{
	BrushPreview->ShowCells(Cells, Weights, Color, &Marks);
}

void AEvoPlanet::HideBrush()
{
	BrushPreview->Hide();
}

bool AEvoPlanet::GetCreatureLocation(int32 CreatureId, FVector& OutLocation) const
{
	return CreatureRenderer->GetCreatureLocation(CreatureId, OutLocation);
}
