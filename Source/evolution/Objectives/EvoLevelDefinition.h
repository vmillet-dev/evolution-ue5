// Evolution — a level: starting planet, initial life, objectives, powers and hints.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoGenome.h"
#include "EvoLevelDefinition.generated.h"

class UEvoSpeciesArchetype;

class UEvoObjective;
class UEvoPowerDefinition;
class UEvoSimulationConfig;

/** Procedural planet parameters. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPlanetGenParams
{
	GENERATED_BODY()

	/** Icosahedron subdivisions: 16 = 2 562 cells (prototype), 32 = 10 242 cells. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grid", meta = (ClampMin = "4", ClampMax = "64"))
	int32 GridSubdivisions = 16;

	/** Fraction of cells below sea level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0", ClampMax = "1"))
	float OceanCoverage = 0.35f;

	/** Multiplies the altitude of the land (below 1: plains; the sea floor does not change). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0.02", ClampMax = "1"))
	float LandHeight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0.1"))
	float NoiseFrequency = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "1", ClampMax = "8"))
	int32 NoiseOctaves = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0", ClampMax = "1"))
	float NoisePersistence = 0.5f;

	/** Amount of ridged noise (mountain chains). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0", ClampMax = "1"))
	float RidgeStrength = 0.35f;

	/** Land altitude curve exponent (> 1 = flatter lowlands, sharper peaks). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0.3", ClampMax = "4"))
	float LandExponent = 1.6f;

	/** Starting vegetation as a fraction of each cell's capacity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0", ClampMax = "1"))
	float InitialPlantFraction = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0", ClampMax = "1"))
	float BaseFertility = 0.5f;

	/** Added to every cell's temperature (deg C). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate")
	float GlobalTemperatureOffset = 0.f;

	/** Slow global climate change (deg C per simulated minute), e.g. "the great cold". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate")
	float TemperatureDriftPerMinute = 0.f;

	/** Global drift stops at this total offset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate")
	float MaxTemperatureDrift = 15.f;

	/** Multiplier on the global humidity (arid planets < 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0", ClampMax = "2"))
	float HumidityScale = 1.f;
};

/** A kind of planet proposed when a game is created (data: add an entry to propose another one). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoStartWorld
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World") FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (MultiLine = true)) FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World") FEvoPlanetGenParams Planet;
	/** False: nothing emerges, so no animal can be placed at the start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World") bool bHasLand = true;
};

/** Rules of a challenge. They belong to its level: a sandbox started afterwards cannot inherit them. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoChallengeRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge") bool bEnabled = false;
	/** Simulated minutes to reach every goal (0 = no limit). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (ClampMin = "0")) float MinutesLimit = 0.f;
	/** Most choices in the research tree (0 = the whole tree). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (ClampMin = "0")) int32 MaxResearchChoices = 0;
	/** Lost when no descendant of the first species is left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge") bool bLineageMustSurvive = false;
	/** What makes it hard, said before the start (the limits above are announced by themselves). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (MultiLine = true)) TArray<FText> Notes;
};

/** A group of creatures placed at the start of the level. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoSpeciesSpawn
{
	GENERATED_BODY()

	/** Leave empty to generate a name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Species")
	FText Name;

	/** Kind of animal (None = first archetype of the simulation config). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Species")
	TObjectPtr<UEvoSpeciesArchetype> Archetype;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Species")
	FEvoGenome Genome;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Species", meta = (ClampMin = "1"))
	int32 Count = 20;

	/** Spawn radius in cells. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Species", meta = (ClampMin = "0"))
	float SpreadRadius = 2.5f;
};

/** Contextual hint shown in the HUD (the first two minutes matter). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoTutorialHint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint", meta = (MultiLine = true))
	FText Text;

	/** Real seconds after the level starts (or after the required objective starts). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint", meta = (ClampMin = "0"))
	float Delay = 3.f;

	/** Index of the objective that must be active (-1 = any). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint")
	int32 ObjectiveIndex = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint", meta = (ClampMin = "1"))
	float Duration = 12.f;
};

/**
 * Everything a level needs. Objectives are instanced objects so designers can add new
 * objective types in Blueprint (subclass UEvoObjective).
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoLevelDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level", meta = (MultiLine = true))
	FText Description;

	/** Random seed: the same seed replays the same game. 0 = random each time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	int32 Seed = 1337;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet")
	FEvoPlanetGenParams Planet;

	/** Other planets this level can start from (the first one is usually its own planet, named). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet")
	TArray<FEvoStartWorld> Starts;

	const FEvoStartWorld* FindStart(FName Id) const { return Id.IsNone() ? nullptr : Starts.FindByPredicate([Id](const FEvoStartWorld& W) { return W.Id == Id; }); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge")
	FEvoChallengeRules Challenge;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life")
	TArray<FEvoSpeciesSpawn> InitialSpecies;

	/** Completed in order. */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Objectives")
	TArray<TObjectPtr<UEvoObjective>> Objectives;

	/** Optional challenges, proposed by the evolution director once the ecosystem makes each one relevant (vision 11.2). */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Objectives")
	TArray<TObjectPtr<UEvoObjective>> SecondaryObjectives;

	/** Powers available, in hotkey order (1 to 9, then 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Powers")
	TArray<TObjectPtr<UEvoPowerDefinition>> Powers;

	/** More tools of the editor (terrain, vegetation, climate, wildlife...), without a number key. Add an asset here to extend it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Powers")
	TArray<TObjectPtr<UEvoPowerDefinition>> Palette;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Divine energy")
	bool bUseDivineEnergy = true;

	/** Editing tools (terrain, vegetation, climate, wildlife) cost no divine energy, and terrain strokes can be undone and redone without delay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Edition")
	bool bFreeEditing = true;

	/** Terrain strokes kept for undo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Edition", meta = (ClampMin = "1", ClampMax = "200"))
	int32 MaxUndoStrokes = 50;

	/** A pass drowning at least this many cells, or this many land animals, asks for a confirmation first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Edition", meta = (ClampMin = "1"))
	int32 LargeSubmersionCells = 30;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Edition", meta = (ClampMin = "1"))
	int32 LargeSubmersionAnimals = 25;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Divine energy", meta = (EditCondition = "bUseDivineEnergy"))
	float StartingEnergy = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Divine energy", meta = (EditCondition = "bUseDivineEnergy"))
	float MaxEnergy = 100.f;

	/** Slow constant regeneration (per real second, not while paused). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Divine energy", meta = (EditCondition = "bUseDivineEnergy"))
	float EnergyRegenPerSecond = 0.7f;

	/** The energy comes back with the time of the planet, not with that of the clock: going slowly earns nothing (challenges). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Divine energy", meta = (EditCondition = "bUseDivineEnergy"))
	bool bEnergyFollowsPlanetTime = false;

	/** Bonus per living species, per minute (biodiversity reward). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Divine energy", meta = (EditCondition = "bUseDivineEnergy"))
	float EnergyPerSpeciesPerMinute = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial")
	TArray<FEvoTutorialHint> Hints;

	/** Research tree of the level (none: every gene is possible from the start). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Research")
	TObjectPtr<class UEvoResearchTree> ResearchTree;

	/** Firsts, eras and titles the chronicle looks for (none: no chronicle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Research")
	TObjectPtr<class UEvoChronicleDefinition> Chronicle;

	/** Optional: replaces the project-wide simulation config for this level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Advanced")
	TObjectPtr<UEvoSimulationConfig> SimulationConfigOverride;

	/** Run the simulation without HUD objectives (main menu background). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Advanced")
	bool bIsBackgroundLevel = false;
};
