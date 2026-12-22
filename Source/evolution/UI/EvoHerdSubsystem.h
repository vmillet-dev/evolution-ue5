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
	/** Its cell closest to the middle of the animals, and that middle (from the centre of the planet): always among them. */
	int32 Cell = INDEX_NONE;
	FVector3f Middle = FVector3f::UpVector;
};

/**
 * Groups the living into herds: the animals of a species around a place, no farther than a view takes in. A species that covers a whole
 * continent has several. A herd is followed from one count to the next: it keeps its place in the list for a few animals more or less.
 * Lone wanderers are not herds, unless the species has so few animals that each of them counts. One species is looked at per frame, so that the grouping costs nothing noticeable and is a fraction of a second old at most.
 * Observation only: reads the simulation, draws nothing.
 */
UCLASS()
class EVOLUTION_API UEvoHerdSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoHerdSubsystem* Get(const UObject* WorldContextObject);

	/** Herds of a species, the largest first (two neighbours only change places when one is clearly larger). */
	TConstArrayView<FEvoHerd> GetHerds(int32 SpeciesId) const;
	/** Herds of every living species. */
	const TMap<int32, TArray<FEvoHerd>>& GetAll() const { return Herds; }

	/** Smallest group shown; a species of at most so many animals shows all of them. */
	static constexpr int32 MinHerd = 3;
	static constexpr int32 FewAnimals = 15;
	/** Cells from the middle of a herd to its last animals: few animals, then a species of a thousand (fifty herds would lead nowhere). */
	static constexpr float Reach = 3.5f;
	static constexpr float WideReach = 5.5f;
	/** Two herds whose middles are closer than this share of the reach are one. */
	static constexpr float Joined = 0.7f;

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
	/** Kept from one species to the next for their memory: animals per cell, cells with animals and the herd of each. */
	TArray<int32> CellCounts;
	TArray<int32> Occupied;
	TArray<int32> Owners;
};
