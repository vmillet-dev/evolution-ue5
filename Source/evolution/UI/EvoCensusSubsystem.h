// Evolution — what the interface counts: the living of each species, where their number goes, and the last minute of the planet.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvoCensusSubsystem.generated.h"

/** A living species as the interface shows it, counted on its animals: the statistics of the simulation can be a second old. */
struct FEvoSpeciesReading
{
	int32 SpeciesId = INDEX_NONE;
	int32 Count = 0;
	/** Change over the last minute of the planet (or since the species appeared), and its direction once small moves are left out. */
	int32 Change = 0;
	int32 Trend = 0;
	/** Few are left compared with its best days, and the worst is not behind it. */
	bool bDanger = false;
};

/** What happened over the last minute of the planet. */
struct FEvoPlanetMinute
{
	float Seconds = 0.f;
	int32 Births = 0;
	int32 Deaths = 0;
	/** Animals placed by the player, or by the level. */
	int32 Released = 0;
	int32 Extinctions = 0;
	float GrassBefore = 0.f;
	float GrassNow = 0.f;
};

/**
 * One count for the whole interface: the line of the species, the goal, the cards and the book never give two numbers for the same herd.
 * Observation only: reads the simulation, draws nothing. Read again on demand, also while the game is paused.
 */
UCLASS()
class EVOLUTION_API UEvoCensusSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoCensusSubsystem* Get(const UObject* WorldContextObject);

	/** Living species, the most numerous first. */
	const TArray<FEvoSpeciesReading>& GetLiving();
	const FEvoSpeciesReading* Find(int32 SpeciesId);
	/** The adult closest to the average of its species (kept for a few seconds): the one its portrait shows. Null when nobody is left. */
	const struct FEvoCreature* FindModel(int32 SpeciesId);
	/** Counts now, for readers that must agree to the unit. */
	void Recount();

	FEvoPlanetMinute GetLastMinute();
	/** Most species and most animals seen at once on this planet. */
	int32 GetBestSpecies() const;
	int32 GetBestIndividuals() const;

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Seconds of the planet a change is measured over. */
	static constexpr float Window = 60.f;

private:
	UFUNCTION() void Forget();
	UFUNCTION() void Sample();

	struct FSample
	{
		float Time = 0.f;
		int32 Individuals = 0;
		int32 Births = 0;
		int32 Deaths = 0;
		int32 Extinctions = 0;
		double Grass = 0.;
	};

	struct FModel { int32 CreatureId = INDEX_NONE; double Until = 0.; };
	TMap<int32, FModel> Models;
	TArray<FEvoSpeciesReading> Living;
	/** Species in danger at the last count: one does not leave this state for an animal more. */
	TSet<int32> Endangered;
	TArray<int32> Counts;
	TArray<FSample> Samples;
	double CountedAt = -1.;
	int32 BestSpecies = 0;
	int32 BestIndividuals = 0;
};
