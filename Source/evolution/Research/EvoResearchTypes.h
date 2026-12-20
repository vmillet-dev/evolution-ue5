// Evolution — saved state of the research of one planet (phase 6C).

#pragma once

#include "CoreMinimal.h"
#include "EvoResearchTypes.generated.h"

/** Unlocked is not acquired: where a trait opened by research stands among the living (unlocked, appeared, handed down). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoTraitSpread
{
	GENERATED_BODY()

	/** Gene or module Id. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") FName Trait;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float UnlockedTime = 0.f;
	/** First birth carrying it (negative: not yet). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") float AppearedTime = -1.f;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 FirstCreature = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 FirstSpecies = INDEX_NONE;
	/** Births carrying it, and among them those with at least one parent that already did. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Births = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Inherited = 0;
	/** Living carriers at the last count, and the most there ever were. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Living = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Peak = 0;
	/** 10 %, 50 % of the living already announced. */
	UPROPERTY() int32 Announced = 0;
};

USTRUCT()
struct EVOLUTION_API FEvoResearchState
{
	GENERATED_BODY()

	/** True only in games played with the tree (older saves and free evolution: every gene is possible). */
	UPROPERTY() bool bActive = false;
	/** Nodes in the order they were acquired, with their time. */
	UPROPERTY() TArray<FName> Nodes;
	UPROPERTY() TArray<float> NodeTimes;
	UPROPERTY() TArray<FName> Milestones;
	UPROPERTY() TArray<float> MilestoneTimes;
	/** Seconds each milestone in progress has held. */
	UPROPERTY() TMap<FName, float> Held;
	/** Choices earned and not used yet. */
	UPROPERTY() int32 Choices = 0;
	/** Most choices this game allows (challenges; 0 = the whole tree). */
	UPROPERTY() int32 MaxChoices = 0;
	UPROPERTY() int32 ChoicesMade = 0;
	UPROPERTY() TArray<FEvoTraitSpread> Traits;
	UPROPERTY() int32 LastEventId = INDEX_NONE;
	UPROPERTY() int32 ObjectivesDone = 0;

	/** Records of the planet, kept after a fall. */
	UPROPERTY() int32 BestSpecies = 0;
	UPROPERTY() int32 BestIndividuals = 0;
};

/** The living world counted the way the milestones do. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoLifeCensus
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Individuals = 0;
	/** Born on the planet (the others were released or placed at the start). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Natives = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 Species = 0;
	/** Living species born by speciation; the others were introduced. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 EvolvedSpecies = 0;
	/** The same with at least MinMembers individuals. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 CountedSpecies = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Evolution") int32 CountedEvolved = 0;
};
