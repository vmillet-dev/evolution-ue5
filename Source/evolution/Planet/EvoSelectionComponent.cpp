// Evolution — what the player is looking at.

#include "Planet/EvoSelectionComponent.h"
#include "Planet/EvoLensSet.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace EvoSelectionPrivate
{
	/** Heights the camera takes over a place and beside an animal (fraction of the radius of the planet). */
	constexpr float PlaceAltitude = 0.3f;
	constexpr float AnimalAltitude = 0.14f;
}

UEvoSelectionComponent* UEvoSelectionComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	return Player ? Player->FindComponentByClass<UEvoSelectionComponent>() : nullptr;
}

AEvoPlanet* UEvoSelectionComponent::GetPlanet() const
{
	if (!CachedPlanet.IsValid())
	{
		CachedPlanet = AEvoPlanet::Find(this);
	}
	return CachedPlanet.Get();
}

AEvoOrbitCameraPawn* UEvoSelectionComponent::GetCamera() const
{
	const APlayerController* Player = GetOwner<APlayerController>();
	return Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr;
}

void UEvoSelectionComponent::ReadMouse(bool bOnWorld)
{
	HoveredCell = INDEX_NONE;
	const AEvoPlanet* Planet = GetPlanet();
	const APlayerController* Player = GetOwner<APlayerController>();
	FVector Origin, Direction;
	if (bOnWorld && Planet && Player && Player->DeprojectMousePositionToWorld(Origin, Direction))
	{
		FVector Hit;
		Planet->TraceCell(Origin, Direction, HoveredCell, Hit);
	}
}

int32 UEvoSelectionComponent::GetFocusCell() const
{
	const AEvoPlanet* Planet = GetPlanet();
	const AEvoOrbitCameraPawn* Camera = GetCamera();
	if (!Planet || !Camera || !Planet->GetGrid())
	{
		return INDEX_NONE;
	}
	return Planet->GetGrid()->FindNearestCell(FVector3f(Planet->GetActorTransform().InverseTransformVectorNoScale(Camera->GetFocusDirection())));
}

void UEvoSelectionComponent::FocusCell(int32 Cell)
{
	const AEvoPlanet* Planet = GetPlanet();
	AEvoOrbitCameraPawn* Camera = GetCamera();
	if (Planet && Camera && Planet->GetGrid() && Planet->GetGrid()->IsValidCell(Cell))
	{
		SelectCreature(INDEX_NONE);
		Camera->FocusOnLocation(Planet->GetCellWorldPosition(Cell), EvoSelectionPrivate::PlaceAltitude);
	}
}

void UEvoSelectionComponent::SelectCreature(int32 CreatureId)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const FEvoCreature* Creature = Simulation ? Simulation->FindCreature(CreatureId) : nullptr;
	SelectedCreature = Creature ? CreatureId : INDEX_NONE;
	// The camera never stays tied to an animal whose card is closed.
	if (GetFollowedCreature() != SelectedCreature || !Creature)
	{
		StopFollowing();
	}
	if (Creature)
	{
		SetInspectedSpecies(Creature->SpeciesId);
	}
}

void UEvoSelectionComponent::VisitCreature(int32 CreatureId)
{
	FVector Location;
	const AEvoPlanet* Planet = GetPlanet();
	if (!Planet || !Planet->GetCreatureLocation(CreatureId, Location))
	{
		return;
	}
	// The card first: opening it lets go of the animal of before.
	SelectCreature(CreatureId);
	if (AEvoOrbitCameraPawn* Camera = GetCamera())
	{
		Camera->VisitCreature(CreatureId, EvoSelectionPrivate::AnimalAltitude);
	}
}

void UEvoSelectionComponent::FollowCreature(int32 CreatureId)
{
	if (AEvoOrbitCameraPawn* Camera = GetCamera())
	{
		Camera->FollowCreature(CreatureId);
	}
	SelectCreature(CreatureId);
}

void UEvoSelectionComponent::StopFollowing()
{
	if (AEvoOrbitCameraPawn* Camera = GetCamera())
	{
		Camera->StopFollowing();
	}
}

int32 UEvoSelectionComponent::GetFollowedCreature() const
{
	const AEvoOrbitCameraPawn* Camera = GetCamera();
	return Camera ? Camera->GetFollowedCreature() : INDEX_NONE;
}

int32 UEvoSelectionComponent::GetMap() const
{
	const AEvoPlanet* Planet = GetPlanet();
	return Planet ? Planet->GetHeatmapLayer() : 0;
}

void UEvoSelectionComponent::ShowMap(int32 LayerIndex)
{
	if (AEvoPlanet* Planet = GetPlanet())
	{
		Planet->SetHeatmapLayer(LayerIndex);
	}
}

void UEvoSelectionComponent::ShowNextMap()
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	if (Simulation && Simulation->HasWorld())
	{
		ShowMap(UEvoLensSet::Get().GetNext(Simulation->GetHeatmapLayers(), GetMap()));
	}
}

void UEvoSelectionComponent::SetInspectedSpecies(int32 SpeciesId)
{
	if (SpeciesId != InspectedSpecies)
	{
		InspectedSpecies = SpeciesId;
		OnSpeciesInspected.Broadcast(SpeciesId);
	}
}

void UEvoSelectionComponent::StartOver()
{
	StopFollowing();
	SelectedCreature = HoveredCell = INDEX_NONE;
	int32 Shown = 0, Most = 0;
	if (const UEvoSimulation* Simulation = UEvoSimulation::Get(this))
	{
		for (const FEvoSpecies& Species : Simulation->GetAllSpecies())
		{
			if (!Species.bExtinct && Species.Population > Most)
			{
				Most = Species.Population;
				Shown = Species.Id;
			}
		}
	}
	SetInspectedSpecies(Shown);
}
