// Evolution — what is drawn around the animals for whoever watches them.

#include "Creatures/EvoCreatureSigns.h"
#include "Core/EvoOptions.h"
#include "Creatures/EvoCreatureEffects.h"
#include "Creatures/EvoCreatureLook.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace EvoCreatureSignsPrivate
{
	const FTransform Hidden(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	constexpr int32 MaxMarkers = 800;
	/** Between two cells of a route. */
	constexpr int32 MarkersPerStep = 3;
}

void FEvoCreatureSigns::Build(AEvoPlanet& Planet, TConstArrayView<FEvoCreatureLook> Looks)
{
	if (Routes)
	{
		Routes->DestroyComponent();
		Routes = nullptr;
	}
	const FEvoCreatureLook* Look = Looks.FindByPredicate([](const FEvoCreatureLook& One) { return One.IsValid() && One.Set->RouteMarkerMesh; });
	if (!Look)
	{
		return;
	}
	Routes = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::Particles, Look->Set->RouteMarkerMesh, Look->Set->RouteMarkerMaterial, 4, false, false);
	Routes->RegisterComponent();
	TArray<FTransform> Pool;
	Pool.Init(EvoCreatureSignsPrivate::Hidden, EvoCreatureSignsPrivate::MaxMarkers);
	Routes->AddInstances(Pool, false, false, false);
}

void FEvoCreatureSigns::Clear()
{
	if (Ring)
	{
		Ring->DestroyComponent();
		Ring = nullptr;
	}
	if (Routes)
	{
		Routes->DestroyComponent();
		Routes = nullptr;
	}
}

void FEvoCreatureSigns::UpdateRing(AEvoPlanet& Planet, const FEvoCreature* Followed, const FEvoCreatureLook* Look, const FEvoEmitter* Place, float Spacing)
{
	const UEvoCreatureVisualSet* Set = Look ? Look->Set.Get() : nullptr;
	// At night an animal without night vision sees one ring of cells less (as in the simulation's choice of destination).
	if (!Followed || !Place || !Set || !Set->PerceptionRingMesh || !Planet.GetSimulation()->IsCellNight(Followed->Cell))
	{
		if (Ring)
		{
			Ring->SetVisibility(false);
		}
		return;
	}
	if (!Ring)
	{
		Ring = NewObject<UStaticMeshComponent>(&Planet, NAME_None, RF_Transient);
		Ring->SetupAttachment(Planet.GetRootComponent());
		Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ring->SetCastShadow(false);
		Ring->RegisterComponent();
	}
	if (Ring->GetStaticMesh() != Set->PerceptionRingMesh)
	{
		Ring->SetStaticMesh(Set->PerceptionRingMesh);
		RingMaterial = Set->PerceptionRingMaterial ? UMaterialInstanceDynamic::Create(Set->PerceptionRingMaterial, Ring) : nullptr;
		if (RingMaterial)
		{
			Ring->SetMaterial(0, RingMaterial);
		}
	}
	const int32 Rings = FMath::Max(1, Followed->Phenotype.VisionRings - (UEvoSimulation::HasAbility(*Followed, EEvoAdaptation::NightVision) ? 0 : 1));
	const float Radius = Rings * Spacing * 0.92f;
	const float Scale = Radius / FMath::Max(Set->PerceptionRingMeshRadius, 1.f);
	if (RingMaterial)
	{
		RingMaterial->SetVectorParameterValue(TEXT("Color"), Set->PerceptionRingColor);
		RingMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.75f + 0.25f * FMath::Sin(Planet.GetWorld()->GetTimeSeconds() * 2.5f));
	}
	Ring->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromZ(Place->Up).ToQuat(), Place->Ground + Place->Up * (0.03f * Spacing), FVector(Scale, Scale, 1.f)));
	Ring->SetVisibility(true);
}

void FEvoCreatureSigns::UpdateRoutes(const AEvoPlanet& Planet, const UEvoSimulation& Simulation, TConstArrayView<FEvoCreatureLook> Looks, float Spacing, bool bShown)
{
	using namespace EvoCreatureSignsPrivate;
	const int32 MarkersBefore = Markers;
	Markers = 0;
	if (!Routes)
	{
		return;
	}
	const FEvoHexGrid& Grid = *Planet.GetGrid();
	const float Now = Simulation.GetSimTime();
	const float Time = Planet.GetWorld()->GetTimeSeconds();
	const int32 Pool = Routes->GetInstanceCount();
	TArray<FTransform> Transforms;
	TArray<float> Colors;
	auto FindGround = [&](int32 Cell)
	{
		const FVector Dir(Grid.GetCellCenter(Cell));
		return Dir * (Planet.GetGroundOrWaterRadius(Dir, Cell) + 0.02f * Spacing);
	};
	// The last migration of each species, along the path its group really took: a pulse runs from departure to arrival.
	for (const FEvoSpecies& Species : Simulation.GetAllSpecies())
	{
		const UEvoCreatureVisualSet* Set = Looks.IsValidIndex(Species.Archetype) ? Looks[Species.Archetype].Set.Get() : nullptr;
		if (!bShown || Species.bExtinct || !Set || Species.Ecology.Routes.IsEmpty())
		{
			continue;
		}
		const FEvoRoute& Route = Species.Ecology.Routes.Last();
		const float Age = Now - Route.Time;
		if (Age < 0.f || Age > Set->RouteSeconds || Route.Cells.Num() < 2)
		{
			continue;
		}
		FLinearColor Lineage = FLinearColor(Species.MeanHue * 360.f, 0.6f, 0.9f).HSVToLinearRGB();
		UEvoOptions::MapHue(Species.MeanHue, Lineage);
		const FLinearColor Color = FMath::Lerp(Set->RouteColor, Lineage, 0.35f);
		const float Fade = 1.f - Age / Set->RouteSeconds;
		for (int32 Leg = 0; Leg + 1 < Route.Cells.Num(); ++Leg)
		{
			if (!Grid.IsValidCell(Route.Cells[Leg]) || !Grid.IsValidCell(Route.Cells[Leg + 1]))
			{
				continue;
			}
			const FVector From = FindGround(Route.Cells[Leg]);
			const FVector To = FindGround(Route.Cells[Leg + 1]);
			for (int32 K = 0; K < MarkersPerStep && Transforms.Num() < Pool; ++K)
			{
				const float Step = Leg * MarkersPerStep + K;
				const FVector Place = FMath::Lerp(From, To, K / float(MarkersPerStep));
				const float Pulse = 0.55f + 0.45f * FMath::Sin(Time * 3.f - Step * 0.7f);
				const float Size = Set->RouteMarkerSize * Spacing * Pulse * Fade / 100.f;
				Transforms.Add(FTransform(FRotationMatrix::MakeFromZ(Place.GetSafeNormal()).ToQuat(), Place, FVector(Size)));
				Colors.Append({ Color.R, Color.G, Color.B, 1.f });
			}
		}
	}
	Markers = Transforms.Num();
	if (Markers == 0 && MarkersBefore == 0)
	{
		return;
	}
	while (Transforms.Num() < Pool)
	{
		Transforms.Add(Hidden);
	}
	Colors.SetNumZeroed(Pool * 4);
	if (Pool > 0)
	{
		Routes->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
		Routes->SetCustomData(0, Pool - 1, Colors, true);
	}
}
