// Evolution — what is drawn around the animals for whoever watches them.

#pragma once

#include "CoreMinimal.h"
#include "EvoCreatureSigns.generated.h"

class AEvoPlanet;
class UEvoSimulation;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
struct FEvoCreature;
struct FEvoCreatureLook;
struct FEvoEmitter;

/** How far the followed animal perceives at night, and the path of the last migration of each species. */
USTRUCT()
struct FEvoCreatureSigns
{
	GENERATED_BODY()

	void Build(AEvoPlanet& Planet, TConstArrayView<FEvoCreatureLook> Looks);
	void Clear();

	/** Followed: the animal, its look and where it is drawn (null: no ring). Spacing: between two cells. */
	void UpdateRing(AEvoPlanet& Planet, const FEvoCreature* Followed, const FEvoCreatureLook* Look, const FEvoEmitter* Place, float Spacing);
	/** bShown: false while the player takes a picture. */
	void UpdateRoutes(const AEvoPlanet& Planet, const UEvoSimulation& Simulation, TConstArrayView<FEvoCreatureLook> Looks, float Spacing, bool bShown);

	int32 CountMarkers() const { return Markers; }

private:
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Ring;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

	/** One pool of markers for every species, from the first look that defines them. */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Routes;

	int32 Markers = 0;
};
