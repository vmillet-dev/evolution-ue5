// Evolution — optional actor representation of a creature close to the camera.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Simulation/EvoSimulationTypes.h"
#include "EvoCreatureActor.generated.h"

/**
 * Base class for close-up creature Blueprints (see UEvoCreatureVisualSet::CloseUpActorClass).
 * The renderer pools these actors, places them every frame and calls the events below: build the
 * look from the genes in OnCreatureAssigned (skeletal mesh, morph targets, materials...) and drive
 * an animation Blueprint from OnCreaturePose. Logic stays in the simulation.
 */
UCLASS(Blueprintable, Abstract)
class EVOLUTION_API AEvoCreatureActor : public AActor
{
	GENERATED_BODY()

public:
	AEvoCreatureActor();

	/** Called when the actor starts representing a creature. */
	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Creature")
	void OnCreatureAssigned(const FEvoCreatureView& View);

	/** Called every frame after the actor was moved. Speed in cells per second, Growth 0..1 (newborn..adult). */
	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Creature")
	void OnCreaturePose(float Speed, bool bWalking, bool bEating, float Growth, float DeltaSeconds);

	/** Called when the creature leaves the close-up range or dies (the actor goes back to the pool). */
	UFUNCTION(BlueprintNativeEvent, Category = "Evolution|Creature")
	void OnCreatureReleased();

	/** Value of a gene by name for the represented creature. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Creature")
	float GetGeneValue(FName GeneId) const;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution|Creature")
	FEvoCreatureView Creature;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution|Creature")
	float CreatureScale = 1.f;

	/** Set by the renderer: world size of the creature's body radius. */
	void SetCreatureScale(float InScale) { CreatureScale = InScale; }
};
