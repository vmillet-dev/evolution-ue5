// Evolution — where the animals are: herds, for the marks of the interface.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvoHerdSubsystem.generated.h"

/** Animals of one species that live close together. */
struct FEvoHerd
{
	int32 SpeciesId = INDEX_NONE;
	int32 Count = 0;
	/** Its cell closest to the middle of the animals, and that middle (from the centre of the planet). */
	int32 Cell = INDEX_NONE;
	FVector3f Middle = FVector3f::UpVector;
};

/**
 * Groups the living into herds: animals of a species joined by steps of at most two cells. Lone wanderers are not herds, but a species always
 * has one. One species is looked at per frame, so that the grouping costs nothing noticeable and is a fraction of a second old at most.
 * Observation only: reads the simulation, draws nothing.
 */
UCLASS()
class EVOLUTION_API UEvoHerdSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoHerdSubsystem* Get(const UObject* WorldContextObject);

	/** Herds of a species, the largest first. */
	TConstArrayView<FEvoHerd> GetHerds(int32 SpeciesId) const;
	/** Herds of every living species. */
	const TMap<int32, TArray<FEvoHerd>>& GetAll() const { return Herds; }

	/** Smallest group shown, unless it is the only one of its species. */
	static constexpr int32 MinHerd = 3;

	UFUNCTION()
	void Clear() { Herds.Reset(); Next = 0; }

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoHerdSubsystem, STATGROUP_Tickables); }

	/** Milliseconds of the last grouping (one species). */
	float GetLastMs() const { return LastMs; }

private:
	void Group(int32 SpeciesId);

	TMap<int32, TArray<FEvoHerd>> Herds;
	int32 Next = 0;
	float LastMs = 0.f;
	/** Kept from one species to the next for their memory: animals per cell, cells reached. */
	TArray<int32> CellCounts;
	TArray<int32> Occupied;
};
