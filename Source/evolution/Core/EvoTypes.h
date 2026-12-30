// Evolution — shared enums and small value types used across modules.

#pragma once

#include "CoreMinimal.h"
#include "Misc/EnumRange.h"
#include "EvoTypes.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogEvolution, Log, All);

/** Capacity of a genome: genes themselves are data (UEvoGenomeConfig::Genes). Raising it only costs memory. */
static constexpr int32 EvoMaxGenes = 64;

/** Capacity of a phenotype in named traits (UEvoGenomeConfig::Traits). */
static constexpr int32 EvoMaxTraits = 48;

/** Capacity of a genome in morphological modules (UEvoGenomeConfig::Modules). */
static constexpr int32 EvoMaxModules = 16;

/** Module level of a genome that never set it (data made before the module existed): the config fills in its default. */
static constexpr uint8 EvoModuleUnset = 255;

/** Capacity of the environment model: factors are data (UEvoSimulationConfig::EnvironmentFactors). */
static constexpr int32 EvoMaxFactors = 8;

/** Capacity of the food web: food resources are data (UEvoSimulationConfig::FoodResources). */
static constexpr int32 EvoMaxFoods = 16;

/** Compiled capacities of the body graph (FEvoBodyGenome): the data may ask for less, never for more (decision 1). */
static constexpr int32 EvoCapAxialSegments = 16;
static constexpr int32 EvoCapAppendagePairs = 8;
static constexpr int32 EvoCapLimbBones = 2;
static constexpr int32 EvoCapDigits = 5;
static constexpr int32 EvoCapSenseSlots = 8;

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

/** What a creature eats. */
UENUM(BlueprintType)
enum class EEvoDiet : uint8
{
	Herbivore	UMETA(DisplayName = "Herbivore"),
	Carnivore	UMETA(DisplayName = "Carnivore"),
	Omnivore	UMETA(DisplayName = "Omnivore")
};

/** Where a heatmap takes its values from. */
UENUM(BlueprintType)
enum class EEvoHeatmapSource : uint8
{
	Biomes		UMETA(DisplayName = "Biomes (no heatmap)"),
	Factor		UMETA(DisplayName = "Environment factor"),
	Food		UMETA(DisplayName = "Plants"),
	Density		UMETA(DisplayName = "Creature density"),
	Predators	UMETA(DisplayName = "Predators"),
	Mutation	UMETA(DisplayName = "Mutation rate"),
	/** Tree cover (the canopy exists where it is dense enough). */
	Trees		UMETA(DisplayName = "Tree cover"),
	/** Stock of one food resource (carcasses...): its index is FEvoHeatmapLayer::FactorIndex. */
	FoodResource	UMETA(DisplayName = "Food resource"),
	Migration,
	Health,
	/** Food energy of each layer per occupant, discounted by its living costs: under-exploited habitats (vision 13.2). */
	Potential,
	/** Where prey can escape hunters (canopy, burrows, water, sanctuaries). */
	Refuges,
	/** For hunters: little prey within reach (preview before releasing predators). */
	Famine,
	/** A field of the world: FEvoHeatmapLayer::FactorIndex is EEvoFieldMap * 16 + channel. */
	WorldField
};

/** Habitat layers (vision 8.2): where in a cell a creature lives. */
UENUM(BlueprintType)
enum class EEvoHabitatLayer : uint8
{
	/** Walking, grazing. */
	Ground		UMETA(DisplayName = "Ground"),
	/** Tree tops of dense forests: fruit, safe from predators that cannot climb. */
	Canopy		UMETA(DisplayName = "Canopy"),
	Burrow,
	Understory,
	Air,
	Water,
	Seabed,
	Count UMETA(Hidden)
};
static constexpr int32 EvoLayerCount = static_cast<int32>(EEvoHabitatLayer::Count);
static constexpr uint8 EvoGroundLayer = static_cast<uint8>(EEvoHabitatLayer::Ground);
static constexpr uint8 EvoCanopyLayer = static_cast<uint8>(EEvoHabitatLayer::Canopy);

UENUM(BlueprintType)
enum class EEvoAdaptation : uint8
{
	None, Digging, Swimming, Flight, NightVision, Shell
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

/**
 * Fixed causes of death. Environmental causes come after them, two per environment factor
 * (below / above the comfort range): see UEvoSimulation::GetDeathCauseName.
 */
UENUM(BlueprintType)
enum class EEvoDeathCause : uint8
{
	Starvation,
	OldAge,
	Predation,
	Catastrophe,
	Disease,
	Count UMETA(Hidden)
};

static constexpr int32 EvoFixedDeathCauses = static_cast<int32>(EEvoDeathCause::Count);

namespace EvoDeath
{
	FORCEINLINE int32 Fixed(EEvoDeathCause Cause) { return static_cast<int32>(Cause); }
	FORCEINLINE int32 Environment(int32 FactorIndex, bool bAboveRange) { return EvoFixedDeathCauses + FactorIndex * 2 + (bAboveRange ? 1 : 0); }
	/**
	 * Conceptions whose body did not develop: a stable code after the 16 environmental causes, so the causes of
	 * older saves keep their meaning. Not a death of someone born: it never enters the population balance.
	 */
	FORCEINLINE int32 Development() { return EvoFixedDeathCauses + EvoMaxFactors * 2; }
	FORCEINLINE bool IsEnvironment(int32 Cause) { return Cause >= EvoFixedDeathCauses && Cause < EvoFixedDeathCauses + EvoMaxFactors * 2; }
	FORCEINLINE int32 NumCauses() { return Development() + 1; }
}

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

/** Colour ramp used by heatmaps. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoColorRamp
{
	GENERATED_BODY()

	/** Evenly spaced colour stops from Min to Max. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ramp")
	TArray<FLinearColor> Stops;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ramp")
	float Min = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ramp")
	float Max = 1.f;

	FLinearColor Evaluate(float Value) const;

	/** The same over a ground that stays in place of the first stop: nothing leaves the ground as it is. */
	FLinearColor EvaluateOver(const FLinearColor& Ground, float Value) const;
};

/** One entry of the heatmap list (biomes view, one per environment factor, plants, density...). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoHeatmapLayer
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText Name;

	/** One line explaining the colours. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText Legend;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoHeatmapSource Source = EEvoHeatmapSource::Biomes;

	/** Index in the simulation's environment factors when Source is Factor, in its food resources when Source is FoodResource. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 FactorIndex = INDEX_NONE;

	/** Name that does not depend on the language nor on the order of the list ("Temperature", "Wind", "Scent.Prey"). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FName Id;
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

/** Read-only snapshot of one cell, for the UI and Blueprint factors. */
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

	/** Latitude in degrees (-90 south pole, 90 north pole). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Latitude = 0.f;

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

	/** 0..1, soil fertility. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Fertility = 0.f;

	/** Extra mutation rate from cosmic rays (0 = normal). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MutationBoost = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 CreatureCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 PredatorCount = 0;

	/** Value of every environment factor (same order as the simulation config). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> FactorValues;
};

/** Comfort range of a creature for one environment factor (in the factor's unit). */
struct FEvoToleranceWindow
{
	float Low = -UE_BIG_NUMBER;
	float High = UE_BIG_NUMBER;
};
