// Evolution — simulation data: creatures (compact structs), species, save snapshot.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
#include "EvoSimulationTypes.generated.h"

UENUM(BlueprintType)
enum class EEvoCreatureState : uint8
{
	Idle,
	Walking,
	Eating
};

/**
 * One individual. Plain data stored in a contiguous array (no actor per creature).
 * Position is a cell (plus a move towards a neighbour): the simulation never sees 3D coordinates.
 */
struct FEvoCreature
{
	int32 Id = INDEX_NONE;
	int32 SpeciesId = 0;
	int32 Generation = 1;
	/** Index in UEvoSimulationConfig::Archetypes (cached from the species). */
	uint8 Archetype = 0;
	EEvoDiet Diet = EEvoDiet::Herbivore;
	FEvoGenome Genome;
	FEvoCreatureStats Stats;

	int32 Cell = INDEX_NONE;
	int32 TargetCell = INDEX_NONE;
	/** Last cell walked towards (rendering keeps facing it while idle). */
	int32 FacingCell = INDEX_NONE;
	float MoveProgress = 0.f;

	float Energy = 0.f;
	float Health = 1.f;
	float Age = 0.f;
	float ReproCooldown = 0.f;
	float ThinkTimer = 0.f;
	/** Predators: time until the next hunting attempt / end of the meal. */
	float HuntTimer = 0.f;
	float FeedTimer = 0.f;
	/** Individual random lifespan multiplier (applied to Stats.Lifespan). */
	float LifespanScale = 1.f;

	EEvoCreatureState State = EEvoCreatureState::Idle;
	bool bAlive = true;
	/** Death cause index (EEvoDeathCause, then environment causes: see EvoDeath). */
	uint8 DeathCause = 0;
};

/** Emitted when a creature dies, so the renderer can play a discreet fade. */
struct FEvoDeathRecord
{
	int32 CreatureId = INDEX_NONE;
	int32 SpeciesId = 0;
	uint8 Archetype = 0;
	int32 Cell = INDEX_NONE;
	int32 TargetCell = INDEX_NONE;
	int32 FacingCell = INDEX_NONE;
	float MoveProgress = 0.f;
	float GrowthRatio = 1.f;
	FEvoGenome Genome;
	uint8 Cause = 0;
};

/** Blueprint-facing view of one creature (inspector, followed creature). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoCreatureView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 SpeciesId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Generation = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoDiet Diet = EEvoDiet::Herbivore;

	/** Index in the simulation config archetypes. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Archetype = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGenome Genome;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EnergyRatio = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Health = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Age = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Lifespan = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float ColdLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float HeatLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 LitterSize = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Cell = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoCreatureState State = EEvoCreatureState::Idle;
};

/** A species (lineage). Statistics are refreshed periodically by the simulation. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSpecies
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText Name;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGenome FounderGenome;

	/** Index in the simulation config archetypes (diet, body, look). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Archetype = 0;

	/** Archetype Id, used to find it again when loading a save. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FName ArchetypeId;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoDiet Diet = EEvoDiet::Herbivore;

	/** Species it split from (INDEX_NONE for founders introduced by the player or the level). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 ParentSpeciesId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	bool bExtinct = false;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FoundedTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float ExtinctTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Population = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 PeakPopulation = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 MaxGeneration = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 TotalBirths = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneMean;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneMin;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneMax;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FEvoGeneVector GeneStdDev;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanLegPairs = 2.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanHue = 0.f;

	/** Mean comfort range (deg C). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanColdLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanHeatLimit = 0.f;

	/** Best individuals (deg C). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BestColdLimit = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BestHeatLimit = 0.f;

	/** Mean comfort range per environment factor (same order as the simulation config). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> MeanToleranceLow;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> MeanToleranceHigh;

	/** Mean litter size. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanLitterSize = 1.f;

	/** Population curve, one sample every HistoryInterval seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> PopulationHistory;

	/** Mean genes over time (same sampling as PopulationHistory). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<FEvoGeneVector> GeneHistory;

	/** Deaths by cause since the species appeared. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<int32> DeathsByCause;

	/** Seconds of simulation between two history samples (may double when history is compacted). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float HistorySampleInterval = 2.f;
};

/** Saved form of a creature (derived stats are recomputed on load). */
USTRUCT()
struct EVOLUTION_API FEvoCreatureSave
{
	GENERATED_BODY()

	UPROPERTY() int32 Id = 0;
	UPROPERTY() int32 SpeciesId = 0;
	UPROPERTY() int32 Generation = 1;
	UPROPERTY() FEvoGenome Genome;
	UPROPERTY() int32 Cell = 0;
	UPROPERTY() float Energy = 0.f;
	UPROPERTY() float Health = 1.f;
	UPROPERTY() float Age = 0.f;
	UPROPERTY() float ReproCooldown = 0.f;
	UPROPERTY() float LifespanScale = 1.f;
};

/** Saved offset layer of an environment factor. */
USTRUCT()
struct EVOLUTION_API FEvoFactorLayerSave
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() TArray<float> Offsets;
};

/** Complete simulation state, versioned so old saves stay readable. */
USTRUCT()
struct EVOLUTION_API FEvoSimulationSnapshot
{
	GENERATED_BODY()

	/** 2: data-driven genes, archetypes, factor offsets, mutation layer. */
	static constexpr int32 CurrentVersion = 2;

	UPROPERTY() int32 Version = CurrentVersion;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() int32 RandomState = 0;
	UPROPERTY() int32 GridSubdivisions = 16;
	UPROPERTY() double SimTime = 0.0;
	UPROPERTY() int64 StepCount = 0;
	UPROPERTY() int32 NextCreatureId = 0;
	UPROPERTY() float GlobalTemperatureDrift = 0.f;

	UPROPERTY() TArray<float> Altitude;
	UPROPERTY() TArray<float> Temperature;
	UPROPERTY() TArray<float> TemperatureOffset;
	UPROPERTY() TArray<float> TransientTemperature;
	UPROPERTY() TArray<float> Humidity;
	UPROPERTY() TArray<float> HumidityOffset;
	UPROPERTY() TArray<float> Fertility;
	UPROPERTY() TArray<float> Biomass;
	UPROPERTY() TArray<float> MutationBoost;
	UPROPERTY() TArray<FEvoFactorLayerSave> FactorOffsets;

	UPROPERTY() TArray<FEvoCreatureSave> Creatures;
	UPROPERTY() TArray<FEvoSpecies> Species;
};
