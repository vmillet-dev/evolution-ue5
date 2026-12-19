// Evolution — shared enums and small value types used across modules.

#pragma once

#include "CoreMinimal.h"
#include "EvoTypes.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogEvolution, Log, All);

/** The six genes of the prototype. Each gene is a value in [0, 1]. */
UENUM(BlueprintType)
enum class EEvoGene : uint8
{
	Size			UMETA(DisplayName = "Size"),
	Speed			UMETA(DisplayName = "Speed"),
	Vision			UMETA(DisplayName = "Vision"),
	ColdTolerance	UMETA(DisplayName = "Cold tolerance"),
	HeatTolerance	UMETA(DisplayName = "Heat tolerance"),
	Metabolism		UMETA(DisplayName = "Metabolism"),
	Count			UMETA(Hidden)
};
ENUM_RANGE_BY_COUNT(EEvoGene, EEvoGene::Count);

static constexpr int32 EvoGeneCount = static_cast<int32>(EEvoGene::Count);

/** Biomes computed from temperature, humidity and altitude. */
UENUM(BlueprintType)
enum class EEvoBiome : uint8
{
	Ocean		UMETA(DisplayName = "Ocean"),
	Coast		UMETA(DisplayName = "Coast"),
	Plain		UMETA(DisplayName = "Plain"),
	Forest		UMETA(DisplayName = "Forest"),
	Desert		UMETA(DisplayName = "Desert"),
	Tundra		UMETA(DisplayName = "Tundra"),
	Ice			UMETA(DisplayName = "Ice"),
	Mountain	UMETA(DisplayName = "Mountain"),
	Count		UMETA(Hidden)
};
ENUM_RANGE_BY_COUNT(EEvoBiome, EEvoBiome::Count);

static constexpr int32 EvoBiomeCount = static_cast<int32>(EEvoBiome::Count);

/** What the planet surface displays. */
UENUM(BlueprintType)
enum class EEvoHeatmapMode : uint8
{
	None		UMETA(DisplayName = "Biomes"),
	Temperature	UMETA(DisplayName = "Temperature"),
	Humidity	UMETA(DisplayName = "Humidity"),
	Food		UMETA(DisplayName = "Food"),
	Density		UMETA(DisplayName = "Density"),
	Count		UMETA(Hidden)
};

/** Time control presets. */
UENUM(BlueprintType)
enum class EEvoTimeSpeed : uint8
{
	Paused		UMETA(DisplayName = "Pause"),
	Normal		UMETA(DisplayName = "x1"),
	Fast		UMETA(DisplayName = "x10"),
	VeryFast	UMETA(DisplayName = "x100")
};

/** Why a creature died (used by statistics and the journal). */
UENUM(BlueprintType)
enum class EEvoDeathCause : uint8
{
	Starvation,
	OldAge,
	Cold,
	Heat,
	Catastrophe,
	Count UMETA(Hidden)
};

/** Category of a journal entry: drives its colour and whether it pauses the game. */
UENUM(BlueprintType)
enum class EEvoJournalCategory : uint8
{
	Info,
	Milestone,
	Adaptation,
	Danger,
	Objective,
	Power
};

/** A cell with a weight (brush falloff), used by powers. */
USTRUCT(BlueprintType)
struct FEvoWeightedCell
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Cell = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Weight = 1.f;
};

/** Read-only snapshot of one cell, for the UI. */
USTRUCT(BlueprintType)
struct FEvoCellInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Cell = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoBiome Biome = EEvoBiome::Plain;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	bool bIsWater = false;

	/** Normalised altitude, sea level is 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Altitude = 0.f;

	/** Degrees Celsius. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Temperature = 0.f;

	/** Temperature the cell is slowly moving towards. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float TargetTemperature = 0.f;

	/** 0..1 */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Humidity = 0.f;

	/** 0..1, plant biomass relative to the global maximum. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Food = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 CreatureCount = 0;
};

namespace EvoGene
{
	FORCEINLINE int32 Index(EEvoGene Gene) { return static_cast<int32>(Gene); }
}
