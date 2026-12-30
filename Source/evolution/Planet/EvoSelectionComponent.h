// Evolution — what the player is looking at.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvoSelectionComponent.generated.h"

class AEvoOrbitCameraPawn;
class AEvoPlanet;

DECLARE_MULTICAST_DELEGATE_OneParam(FEvoSpeciesInspected, int32 /* SpeciesId */);

/**
 * What the player is looking at: the cell under the mouse, the animal whose card is open, the species they inspect, and how the camera goes there. Belongs to their
 * controller. Nothing of it reaches the simulation or a save.
 */
UCLASS()
class EVOLUTION_API UEvoSelectionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Of whoever plays on this planet. Null in the main menu: nobody does. */
	static UEvoSelectionComponent* Get(const UObject* WorldContextObject);

	AEvoPlanet* GetPlanet() const;
	AEvoOrbitCameraPawn* GetCamera() const;

	// ---------------------------------------------------------------- Places

	/** Reads the cell under the mouse. bOnWorld: nothing of the interface stands before it. */
	void ReadMouse(bool bOnWorld);

	/** INDEX_NONE: the mouse is over the sky or the interface. */
	int32 GetHoveredCell() const { return HoveredCell; }

	/** The cell in the middle of the screen, whatever stands in front of it (INDEX_NONE without a planet). */
	int32 GetFocusCell() const;

	/** Flies there. Going elsewhere is leaving the animal met here. */
	void FocusCell(int32 Cell);

	// ---------------------------------------------------------------- Animals

	/** The animal whose card is open beside it (INDEX_NONE: none). */
	int32 GetSelectedCreature() const { return SelectedCreature; }
	void SelectCreature(int32 CreatureId);

	/** Flies close to an animal and opens its card. */
	void VisitCreature(int32 CreatureId);

	/** The same, and the camera goes with it. */
	void FollowCreature(int32 CreatureId);
	void StopFollowing();
	int32 GetFollowedCreature() const;

	// ---------------------------------------------------------------- Maps

	/** Map painted on the planet: index in UEvoSimulation::GetHeatmapLayers (0: its biomes). */
	int32 GetMap() const;
	void ShowMap(int32 LayerIndex);
	/** The next one in the order of the tray of the lenses. */
	void ShowNextMap();

	// ---------------------------------------------------------------- Species

	int32 GetInspectedSpecies() const { return InspectedSpecies; }
	void SetInspectedSpecies(int32 SpeciesId);
	FEvoSpeciesInspected OnSpeciesInspected;

	/** Another world: species, animals and cells of the previous one have other numbers here, or none. Its most numerous species is inspected. */
	void StartOver();

private:
	int32 HoveredCell = INDEX_NONE;
	int32 SelectedCreature = INDEX_NONE;
	int32 InspectedSpecies = 0;
	mutable TWeakObjectPtr<AEvoPlanet> CachedPlanet;
};
