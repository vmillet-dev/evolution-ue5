// Evolution — arrows of the wind over the wind map.

#include "Planet/EvoFieldArrowsComponent.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "Simulation/EvoSimulation.h"
#include "Materials/MaterialInterface.h"

UEvoFieldArrowsComponent::UEvoFieldArrowsComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	bUseAsyncCooking = false;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	// Over the terrain and the sea, under the brush preview.
	TranslucencySortPriority = 8;
	ArrowMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Materials/M_FieldArrows.M_FieldArrows")));
}

void UEvoFieldArrowsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_DrawFieldArrows);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	SinceBuild += DeltaTime;
	Refresh(false);
}

void UEvoFieldArrowsComponent::Refresh(bool bForce)
{
	const AEvoPlanet* Planet = Cast<AEvoPlanet>(GetOwner());
	const UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	const UEvoPlanetTerrainComponent* Terrain = Planet ? Planet->GetTerrain() : nullptr;
	const bool bWindMap = Simulation && Simulation->HasWorld() && Terrain && Terrain->GetActiveLayer().Source == EEvoHeatmapSource::WorldField
		&& Terrain->GetActiveLayer().FactorIndex / 16 == static_cast<int32>(EEvoFieldMap::Wind);
	if (!bWindMap)
	{
		Hide();
		return;
	}
	const int64 WindStep = Simulation->GetFieldStep(EEvoWorldField::Wind);
	const bool bChanged = !bShown || WindStep != BuiltWindStep || Simulation->GetTerrainVersion() != BuiltTerrainVersion
		|| Simulation->GetWorldGeneration() != BuiltWorldGeneration || Simulation->GetExperimentVersion() != BuiltLeverVersion;
	if (!bChanged || (!bForce && bShown && SinceBuild < MinRebuildInterval)) { return; }
	BuiltWindStep = WindStep;
	BuiltTerrainVersion = Simulation->GetTerrainVersion();
	BuiltWorldGeneration = Simulation->GetWorldGeneration();
	BuiltLeverVersion = Simulation->GetExperimentVersion();
	SinceBuild = 0.f;
	Build();
}

void UEvoFieldArrowsComponent::Hide()
{
	if (bShown)
	{
		ClearAllMeshSections();
		bShown = false;
		ArrowCount = 0;
	}
}

void UEvoFieldArrowsComponent::Build()
{
	const AEvoPlanet* Planet = Cast<AEvoPlanet>(GetOwner());
	const UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	const FEvoHexGrid* Grid = Planet ? Planet->GetGrid() : nullptr;
	if (!Grid || !Simulation) { Hide(); return; }
	const FEvoWorldFields& W = Simulation->GetWorldFields();
	if (W.Wind.Num() != Grid->Num()) { Hide(); return; }

	const float Spacing = Planet->GetCellSpacing();
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Indices;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	Positions.Reserve(Grid->Num() * 7);
	ArrowCount = 0;
	for (int32 Cell = 0; Cell < Grid->Num(); ++Cell)
	{
		const FVector3f Wind = W.Wind[Cell];
		const float Speed = Wind.Size();
		if (Speed < CalmSpeed) { continue; }
		const FVector Up = FVector(Grid->GetCellCenter(Cell));
		// Tangent frame of the cell: forward along the wind, right across it.
		FVector Forward = FVector(Wind) - Up * (FVector(Wind) | Up);
		if (!Forward.Normalize()) { continue; }
		const FVector Right = (Up ^ Forward).GetSafeNormal();
		const float Strength = FMath::Clamp(Speed / FMath::Max(0.01f, FullSpeed), 0.f, 1.f);
		const float Length = Spacing * FMath::Lerp(MinLength, LengthAtFull, Strength);
		const float Shaft = Spacing * Width * (0.65f + 0.35f * Strength);
		const float Head = Length * HeadLength;
		const float Base = Length * 0.5f - Head;
		FLinearColor Color = FMath::Lerp(CalmColor, StrongColor, Strength);
		// Points of the arrow in the tangent plane (along, across), lifted onto the drawn ground or the sea.
		const float Radius = Planet->GetGroundOrWaterRadius(Up, Cell);
		auto Lift = [&](float Along, float Across)
		{
			const FVector Dir = (Up * Radius + Forward * Along + Right * Across).GetSafeNormal();
			return Dir * (FMath::Max(Planet->GetGroundOrWaterRadius(Dir, Cell), Radius) + SurfaceOffset);
		};
		const float Tail = -Length * 0.5f;
		// The dark rim first, then the arrow over it (translucent triangles blend in the order of the indices).
		const float Rim = Spacing * RimWidth;
		for (int32 Layer = 0; Layer < 2; ++Layer)
		{
			const float Grow = Layer == 0 ? Rim : 0.f;
			const float HalfShaft = Shaft * 0.5f + Grow, HalfHead = Shaft * HeadWidth * 0.5f + Grow * 1.8f;
			const float Start = Tail - Grow, Tip = Length * 0.5f + Grow * 2.2f;
			const FVector2f Points[7] = { { Start, -HalfShaft }, { Start, HalfShaft }, { Base, HalfShaft }, { Base, -HalfShaft },
				{ Base - Grow, -HalfHead }, { Base - Grow, HalfHead }, { Tip, 0.f } };
			const int32 First = Positions.Num();
			for (const FVector2f& P : Points)
			{
				Positions.Add(Lift(P.X, P.Y) - Up * (Layer == 0 ? 1.f : 0.f));
				Normals.Add(Up);
				UVs.Add(FVector2D((P.X - Tail) / FMath::Max(1.f, Length), 0.5f + P.Y / FMath::Max(1.f, Shaft * HeadWidth)));
				Colors.Add(Layer == 0 ? FLinearColor(RimColor.R, RimColor.G, RimColor.B, RimColor.A * Color.A) : Color);
			}
			auto Triangle = [&](int32 A, int32 B, int32 C)
			{
				// Front faces towards the sky (UE: the geometric cross product points away from the viewer).
				if ((FVector::CrossProduct(Positions[First + B] - Positions[First + A], Positions[First + C] - Positions[First + A]) | Up) > 0.f) { Swap(B, C); }
				Indices.Append({ First + A, First + B, First + C });
			};
			Triangle(0, 1, 2);
			Triangle(0, 2, 3);
			Triangle(4, 5, 6);
		}
		++ArrowCount;
	}
	ClearAllMeshSections();
	if (Positions.IsEmpty())
	{
		bShown = true;
		return;
	}
	CreateMeshSection_LinearColor(0, Positions, Indices, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false, false);
	UMaterialInterface* Material = GetMaterial(0);
	if (!Material)
	{
		Material = ArrowMaterial.LoadSynchronous();
		// Before the content step made it: the translucent cells of the brush preview read the same vertex colours.
		if (!Material) { Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_BrushPreview.M_BrushPreview")); }
	}
	if (Material) { SetMaterial(0, Material); }
	bShown = true;
}
