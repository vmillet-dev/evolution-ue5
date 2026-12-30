// Evolution — what weighs on a species: the pressures of its selection report and the totals they come from.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenome.h"
#include "EvoSelectionTypes.generated.h"

/** What a selection report entry is about. */
UENUM(BlueprintType, meta = (ScriptName = "EvoSelectionPressureKind"))
enum class EEvoSelectionPressure : uint8
{
	/** One environment factor (FactorIndex): energy burnt outside comfort, deaths from stress. */
	Environment		UMETA(DisplayName = "Environment factor"),
	/** Deaths from starvation. */
	Food			UMETA(DisplayName = "Food"),
	/** Deaths from predators; escapes from attacks. */
	Predation		UMETA(DisplayName = "Predation"),
	/** Food lost or won against other grazers, births prevented by crowding. */
	Competition		UMETA(DisplayName = "Competition"),
	/** Offspring per lifetime. */
	Reproduction	UMETA(DisplayName = "Reproduction"),
	Disease			UMETA(DisplayName = "Disease"),
	/** Catastrophes and divine powers. */
	Catastrophe		UMETA(DisplayName = "Catastrophe"),
	/** Conceptions whose body did not develop: paid by the parent, nobody born. */
	Development		UMETA(DisplayName = "Development")
};

/** Effect of a pressure on survival, as the vision's selection report shows it. */
UENUM(BlueprintType)
enum class EEvoPressureImpact : uint8
{
	Favorable		UMETA(DisplayName = "Favorable"),
	Neutral			UMETA(DisplayName = "Neutral"),
	Unfavorable		UMETA(DisplayName = "Unfavorable"),
	VeryUnfavorable	UMETA(DisplayName = "Very unfavorable")
};

/** One pressure of a selection report. Only the fields that make sense for its kind are filled. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSelectionPressure
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoSelectionPressure Kind = EEvoSelectionPressure::Environment;

	/** Environment pressures: index of the factor in the simulation config. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 FactorIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	EEvoPressureImpact Impact = EEvoPressureImpact::Neutral;

	/** Weight against survival on a scale shared by every pressure (compared with the report thresholds). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float Severity = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Deaths = 0;

	/** Deaths expected from this pressure over a natural lifespan (death rate per individual x mean lifespan). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float LifetimeRisk = 0.f;

	/** Environment: extra energy burnt / basal burn. Competition: food lost (+) or won (-) / food eaten. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EnergyCost = 0.f;

	/** Predation: share of attacks the individuals escaped (-1 without attacks). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EscapeRate = -1.f;

	/** Reproduction: offspring an individual has over a natural lifespan. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float LifetimeOffspring = 0.f;

	/** Competition: share of reproductions prevented by crowded cells. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BlockedBirthShare = 0.f;
	/** Development: share of the conceptions whose body did not develop. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FailedConceptionShare = 0.f;
};

/**
 * Selection report of a species (vision 16.5): why its individuals survive or die, measured over the
 * last window from what the simulation actually applied to them (no guess from correlations).
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSelectionReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float StartTime = 0.f;

	/** Seconds of simulation covered (0 = no report yet). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float WindowSeconds = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanPopulation = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Births = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Deaths = 0;

	/** Births and deaths: below a few dozen the report is anecdotal. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 SampleEvents = 0;

	/** Net population change per minute, relative to the mean population. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float GrowthPerMinute = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeanLifespan = 0.f;

	/** Share of a lifetime's deaths that are old age (what is left when pressures are weak). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float OldAgeRisk = 0.f;

	/** Energy per individual per second: income, then where it goes. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FoodEnergy = 0.f;

	/** Part of FoodEnergy eaten as fruit in the canopy. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float FruitEnergy = 0.f;

	/** Hunted prey (scavenged carcasses are a food resource). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MeatEnergy = 0.f;

	/** Part of FoodEnergy drawn from each food resource (simulation config order): the diet the species actually has. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<float> FoodSources;

	/** Hunting attempts and catches of the window (hunters), attacks suffered and escapes (prey). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Hunts = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 AttacksSuffered = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 Escapes = 0;

	/** Per-biome energy observed during this window, for the coexistence bench (last slot = hunting). */
	float LocalDiet[EvoBiomeCount][EvoMaxFoods + 1] = {};

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float BasalBurn = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float MoveBurn = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float EnvironmentBurn = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	float ReproductionCost = 0.f;

	/** Environment factors first (config order), then food, predation, competition, reproduction, disease, catastrophes. */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	TArray<FEvoSelectionPressure> Pressures;

	/** Index in Pressures of the most severe unfavourable pressure (INDEX_NONE if none). */
	UPROPERTY(BlueprintReadOnly, Category = "Evolution")
	int32 MainPressure = INDEX_NONE;
};

/** Sources of a meal: every food resource, then the prey. */
static constexpr int32 EvoMealSources = EvoMaxFoods + 1;

static constexpr int32 EvoLocalDietSize = EvoBiomeCount * EvoMealSources;

/** Running totals of a species for its next selection report. Saved since version 20: a world put back tells the same story as if it had never been left. */
USTRUCT()
struct FEvoSelectionTally
{
	GENERATED_BODY()

	UPROPERTY() double StartTime = 0.0;
	/** Sum of the time lived by every individual, and of their lifespans weighted the same way. */
	UPROPERTY() double CreatureSeconds = 0.0;
	UPROPERTY() double LifespanSeconds = 0.0;
	UPROPERTY() double FoodEnergy = 0.0;
	/** Part of FoodEnergy eaten as fruit in the canopy. */
	UPROPERTY() double FruitEnergy = 0.0;
	UPROPERTY() double MeatEnergy = 0.0;
	/** Part of FoodEnergy drawn from each food resource. */
	UPROPERTY() double FoodSources[EvoMaxFoods] = {};
	UPROPERTY() int32 LastMealCell[EvoMealSources] = {};
	/** Energy drawn from each source in each biome (Diet). */
	UPROPERTY() float LocalDiet[EvoLocalDietSize] = {};
	/** Food won (+) or lost (-) at shared cells because of body size, compared with an even share. */
	UPROPERTY() double CompetitionEnergy = 0.0;
	UPROPERTY() double BasalBurn = 0.0;
	UPROPERTY() double MoveBurn = 0.0;
	/** Upkeep of the regulation of the body's heat, also counted in the burn of the Temperature factor (one post). */
	UPROPERTY() double ThermalBurn = 0.0;
	UPROPERTY() double ReproductionCost = 0.0;
	UPROPERTY() double FactorBurn[EvoMaxFactors] = {};
	UPROPERTY() double FactorDamage[EvoMaxFactors] = {};
	UPROPERTY() int32 Births = 0;
	/** Young conceived and paid for (viable or not): Deaths[EvoDeath::Development()] of them did not develop. */
	UPROPERTY() int32 Conceptions = 0;
	UPROPERTY() int32 Reproductions = 0;
	UPROPERTY() int32 BlockedReproductions = 0;
	UPROPERTY() int32 AttacksSuffered = 0;
	UPROPERTY() int32 Escapes = 0;
	UPROPERTY() int32 Hunts = 0;
	UPROPERTY() int32 Kills = 0;
	/** Deaths per cause (EvoDeath indices). */
	UPROPERTY() TArray<int32> Deaths;
	/** Individuals killed by each predator species (indexed by species Id, grown on demand). */
	UPROPERTY() TArray<int32> KilledBy;

	float& Diet(int32 InBiome, int32 Source) { return LocalDiet[InBiome * EvoMealSources + Source]; }
};
