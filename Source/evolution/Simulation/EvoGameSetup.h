// Evolution — how a game was started (phase 6B3) and how it ended (phase 6F), and the shaped planet it may start from.

#pragma once

#include "CoreMinimal.h"
#include "EvoGameSetup.generated.h"

UENUM()
enum class EEvoGameOutcome : uint8
{
	Running,
	Won,
	Lost
};

UENUM()
enum class EEvoLossReason : uint8
{
	None,
	/** The time allowed ran out before the goals were reached. */
	Time,
	/** The lineage to preserve died out. */
	Lineage,
	/** Nothing lives any more. */
	Extinction
};

/** What the player chose before the start. Saved with the game: starting again gives the same planet. */
USTRUCT()
struct EVOLUTION_API FEvoGameSetup
{
	GENERATED_BODY()

	/** Tells one game from another in the records (never read by the simulation). */
	UPROPERTY() int64 GameId = 0;
	/** 0: the seed of the level. */
	UPROPERTY() int32 Seed = 0;
	/** One of the starting worlds of the level (none: the planet of the level itself). */
	UPROPERTY() FName World;
	UPROPERTY() bool bWithLife = true;
	/** No research tree: every gene and every tool from the start. */
	UPROPERTY() bool bFreeEvolution = false;
	/** Model of planet it starts from (empty: none) and the print of its relief, which names it in the records. */
	UPROPERTY() FString ModelName;
	UPROPERTY() uint32 ModelPrint = 0;

	UPROPERTY() EEvoGameOutcome Outcome = EEvoGameOutcome::Running;
	UPROPERTY() EEvoLossReason Reason = EEvoLossReason::None;
	/** Simulated seconds when the challenge was decided. */
	UPROPERTY() float EndTime = 0.f;
};

USTRUCT()
struct EVOLUTION_API FEvoModelLayer
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() TArray<float> Values;
};

/** A shaped planet without its life: relief, sea, and the settings of climate and soil that last. Never the weather of the moment. */
USTRUCT()
struct EVOLUTION_API FEvoPlanetModel
{
	GENERATED_BODY()

	UPROPERTY() int32 GridSubdivisions = 0;
	UPROPERTY() float SeaLevel = 0.f;
	UPROPERTY() TArray<float> Altitude;
	UPROPERTY() TArray<float> Ground;
	UPROPERTY() TArray<float> TemperatureOffset;
	UPROPERTY() TArray<float> HumiditySetting;
	UPROPERTY() TArray<float> Fertility;
	UPROPERTY() TArray<FEvoModelLayer> Factors;
	/** World of the level it was shaped from (its climate rules). */
	UPROPERTY() FName World;

	bool IsSet() const { return GridSubdivisions > 0 && !Altitude.IsEmpty(); }
	uint32 Print() const;
};
