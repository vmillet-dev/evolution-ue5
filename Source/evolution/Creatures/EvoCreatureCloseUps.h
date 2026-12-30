// Evolution — Blueprint actors in place of the animals closest to the camera.

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "EvoCreatureCloseUps.generated.h"

class AEvoCreatureActor;
struct FEvoCreature;
struct FEvoCreatureLook;
struct FEvoCreaturePlacement;
struct FEvoCreaturePose;

/** Shown for the looks that name a class (UEvoCreatureVisualSet::CloseUpActorClass), a few at a time, and lent from one animal to the next. */
USTRUCT()
struct FEvoCreatureCloseUps
{
	GENERATED_BODY()

	void Build(TConstArrayView<FEvoCreatureLook> Looks);
	void BeginFrame();
	/** Camera: in the world. False: this animal is too far, or the actors are all taken; its instances draw it. */
	bool Show(const FEvoCreature& Creature, const FEvoCreatureLook& Look, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, const FVector& Camera, float DeltaTime);
	/** Puts away those of the animals that were not shown this frame. */
	void EndFrame();

private:
	AEvoCreatureActor* Take(UClass* Class, UWorld& World);

	/** Indexed by archetype: the class, and how many are shown this frame. */
	UPROPERTY(Transient)
	TArray<TSubclassOf<AEvoCreatureActor>> Classes;
	TArray<int32> Used;

	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<AEvoCreatureActor>> Active;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AEvoCreatureActor>> Free;

	TSet<int32> Shown;
};
