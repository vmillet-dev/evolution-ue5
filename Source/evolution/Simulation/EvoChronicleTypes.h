// Evolution — saved state of the chronicle (phase 6D): gestures of the player and what followed, firsts, eras.

#pragma once

#include "CoreMinimal.h"
#include "EvoChronicleTypes.generated.h"

/** How sure a link between a gesture and something that followed is. Never stated stronger than what was measured. */
UENUM(BlueprintType)
enum class EEvoLinkCertainty : uint8
{
	/** The systems of the simulation link them: direct effect, chain of causes, or a capacity that depends on what was changed. */
	Established		UMETA(DisplayName = "Established"),
	/** Same place, same window of time, and the rest of the planet did not change as much. */
	Hypothesis		UMETA(DisplayName = "Hypothesis"),
	/** Happened in the same window, elsewhere or like everywhere else. */
	Contemporary	UMETA(DisplayName = "Contemporary")
};

/** What is compared in the zone of a gesture, before and after. */
UENUM(BlueprintType)
enum class EEvoTracked : uint8
{
	None, Grass, Trees, Temperature, Humidity, Fertility, Water, Lands, Grazers, Hunters, Victims, Species, Event
};

/** A zone and the whole planet at one moment (sums over the cells, so that a growing zone can be added up). */
USTRUCT()
struct EVOLUTION_API FEvoZoneSample
{
	GENERATED_BODY()

	UPROPERTY() int32 Cells = 0;
	UPROPERTY() float Grass = 0.f;
	/** Grass the climate, the soil and the shade allow. */
	UPROPERTY() float GrassRoom = 0.f;
	UPROPERTY() float Trees = 0.f;
	UPROPERTY() float Temperature = 0.f;
	UPROPERTY() float Humidity = 0.f;
	UPROPERTY() float Fertility = 0.f;
	UPROPERTY() int32 Water = 0;
	UPROPERTY() int32 Grazers = 0;
	UPROPERTY() int32 Hunters = 0;
	/** Planet: means per cell of land, animals in all. */
	UPROPERTY() float WorldGrass = 0.f;
	UPROPERTY() float WorldTrees = 0.f;
	UPROPERTY() float WorldTemperature = 0.f;
	UPROPERTY() float WorldHumidity = 0.f;
	UPROPERTY() int32 WorldGrazers = 0;
	UPROPERTY() int32 WorldHunters = 0;
};

/** Something observed after a gesture. */
USTRUCT()
struct EVOLUTION_API FEvoFollowUp
{
	GENERATED_BODY()

	UPROPERTY() EEvoLinkCertainty Certainty = EEvoLinkCertainty::Hypothesis;
	UPROPERTY() EEvoTracked Quantity = EEvoTracked::None;
	/** Simulated time of the observation. */
	UPROPERTY() float Time = 0.f;
	UPROPERTY() float Before = 0.f;
	UPROPERTY() float After = 0.f;
	/** The same change over the rest of the planet. */
	UPROPERTY() float WorldBefore = 0.f;
	UPROPERTY() float WorldAfter = 0.f;
	/** Event observed (Quantity = Event). */
	UPROPERTY() int32 EventId = INDEX_NONE;
};

/** A gesture of the player on the world and what was observed afterwards. */
USTRUCT()
struct EVOLUTION_API FEvoIntervention
{
	GENERATED_BODY()

	UPROPERTY() int32 EventId = INDEX_NONE;
	UPROPERTY() FText Label;
	UPROPERTY() int32 Cell = INDEX_NONE;
	UPROPERTY() TArray<int32> Cells;
	UPROPERTY() float Time = 0.f;
	/** Strokes of the same tool at the same place count as one gesture. */
	UPROPERTY() int32 Strokes = 1;
	UPROPERTY() FEvoZoneSample Before;
	UPROPERTY() FEvoZoneSample After;
	UPROPERTY() int32 LandsBefore = 0;
	UPROPERTY() int32 LandsAfter = 0;
	UPROPERTY() int32 Victims = 0;
	/** Looks already taken at the zone (the last one closes the window). */
	UPROPERTY() int32 Looks = 0;
	UPROPERTY() int32 FirstEventAfter = 0;
	UPROPERTY() TArray<FEvoFollowUp> FollowUps;
};

USTRUCT()
struct EVOLUTION_API FEvoFirstRecord
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() float Time = 0.f;
	UPROPERTY() int32 EventId = INDEX_NONE;
};

USTRUCT()
struct EVOLUTION_API FEvoEraRecord
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() float StartTime = 0.f;
	UPROPERTY() int32 EventId = INDEX_NONE;
	/** Measure that opened it. */
	UPROPERTY() float Value = 0.f;
};

USTRUCT()
struct EVOLUTION_API FEvoChronicleState
{
	GENERATED_BODY()

	UPROPERTY() TArray<FEvoIntervention> Interventions;
	UPROPERTY() TArray<FEvoFirstRecord> Firsts;
	UPROPERTY() TArray<FEvoEraRecord> Eras;
	UPROPERTY() int32 LastEventId = INDEX_NONE;
	/** Population every 30 s over the last five minutes (falls are measured against its highest point). */
	UPROPERTY() TArray<int32> RecentPopulations;
	UPROPERTY() float NextSample = 0.f;
};
