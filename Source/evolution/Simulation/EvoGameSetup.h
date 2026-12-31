// Evolution — how a game was started and how it ended, and the shaped planet it may start from.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoPlanetGenParams.h"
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
	/** Living species and animals that day (below 0: not known, before version 19). The planet goes on living afterwards. */
	UPROPERTY() int32 EndSpecies = -1;
	UPROPERTY() int32 EndIndividuals = -1;

	/**
	 * Version 19: a planet made with the sliders of a new game. All its parameters, not only those of the sliders: the world it was made from can change later without
	 * changing a game already begun. False: the planet of the world chosen, as before.
	 */
	UPROPERTY() bool bOwnPlanet = false;
	UPROPERTY() FEvoPlanetGenParams Planet;

	/** What tells its planet from the others of the same seed and world: a relief shaped by the player, sliders (0: neither). */
	uint32 GetPrint() const { return MakePrint(ModelPrint, bOwnPlanet, Planet); }
	/** The one way to work it out: records are written and found again under it. */
	static uint32 MakePrint(uint32 ModelPrint, bool bOwnPlanet, const FEvoPlanetGenParams& Planet) { return ModelPrint + (bOwnPlanet ? Planet.Print() : 0u); }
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
	/** Version 21 (older models: it rained the same everywhere). */
	UPROPERTY() TArray<float> Rainfall;
	UPROPERTY() TArray<float> Fertility;
	UPROPERTY() TArray<FEvoModelLayer> Factors;
	/** World of the level it was shaped from (its climate rules), or the sliders it was made with (version 19). */
	UPROPERTY() FName World;
	UPROPERTY() bool bOwnPlanet = false;
	UPROPERTY() FEvoPlanetGenParams Planet;
	/**
	 * Levers of the world: sky and calendar (0 or below: the config's) and the lasting layers per cell "Wind",
	 * "Weather" and "Ground.<kind>" (absent: untouched). Neutral levers leave the print as it was before them.
	 */
	UPROPERTY() float SeasonTilt = -1.f;
	UPROPERTY() float DaySeconds = 0.f;
	UPROPERTY() float YearSeconds = 0.f;
	UPROPERTY() TArray<FEvoModelLayer> Levers;

	bool IsSet() const { return GridSubdivisions > 0 && !Altitude.IsEmpty(); }
	uint32 Print() const;
};
