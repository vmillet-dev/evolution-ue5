// Evolution — what the simulation measures of itself. Observation only: never read by the model, reset with each world.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"

/** Why the speciation checks of a game did not split a species (dev diagnostics: transient, observation only). */
struct FEvoSpeciationDiagnostics
{
	/** Species large enough to be examined. */
	int32 Checks = 0;
	/** The two genetic clusters were too close or one was too small. */
	int32 Close = 0;
	/** Far enough apart, but no morphological, climatic or canopy difference. */
	int32 NoCriterion = 0;
	/** A living individual has one parent in each group, and those of them where a parent was already dead. */
	int32 ParentBridge = 0, LostParentBridge = 0;
	/** A compatible pair of the two groups shares a layer in the same or neighbouring cells (ground, canopy). */
	int32 GroundBridge = 0;
	int32 CanopyBridge = 0;
	/** Realized hybrids above MaxHybridShare, or too few families to judge (when MaxHybridShare is used). */
	int32 HybridVeto = 0;
	/** Isolated, but neither climate, canopy nor temperament separates the groups. */
	int32 NoKind = 0;
	int32 Splits = 0;
	/** Clusters far enough apart: canopy gap (share in the canopy now) and climber gap (share able to climb). */
	double CanopyGapSum = 0.0, ClimberGapSum = 0.0;
	float MaxCanopyGap = 0.f, MaxClimberGap = 0.f;
	/** Clusters far enough apart whose canopy gap reaches the config's CanopyGap, and what stopped them. */
	int32 Niche = 0, NicheClimatic = 0, NicheBridged = 0;
	/** Niches found by a layer other than the canopy, and by the local diet. */
	int32 LayerNiche = 0, DietNiche = 0;
	/** Clusters far enough apart whose climber gap reaches CanopyGap: the trees would separate them if climbers stayed up. */
	int32 ClimberNiche = 0;
	/** On connected terrain: realized gene flow between the clusters (hybrid share among members with both parents alive). */
	double HybridShareSum = 0.0, RandomHybridShareSum = 0.0, ClimberHybridShareSum = 0.0;
	int32 HybridSamples = 0, ClimberHybridSamples = 0;
	int32 Clustered() const { return Checks - Close; }
};

/**
 * What becomes of the young conceived before they live: a body may not develop, find no place, or meet the ceiling of the planet (dev diagnostics: transient,
 * observation only, no draw of its own).
 */
struct FEvoConceptionDiagnostics
{
	int32 Conceived = 0;
	int32 NotViable = 0, NoRoom = 0, OverCeiling = 0;
	int32 Born = 0;
};

/**
 * What each habitat layer and each biome gives and costs, for the bench (vision: measure access, consumption and
 * offspring before changing global yields). Observation only: reset with each world, never read by the model.
 */
struct FEvoHabitatMeasures
{
	/** Creature-seconds lived, energy burnt (basal, environment, movement), time spent eating and energy eaten per layer. */
	double LayerSeconds[EvoLayerCount] = {};
	double LayerBurn[EvoLayerCount] = {};
	double LayerMealSeconds[EvoLayerCount] = {};
	double LayerMealEnergy[EvoLayerCount] = {};
	/** Creature-seconds, energy eaten and births per biome. */
	double BiomeSeconds[EvoBiomeCount] = {};
	double BiomeEnergy[EvoBiomeCount] = {};
	int32 BiomeBirths[EvoBiomeCount] = {};

	void Add(const FEvoHabitatMeasures& Other)
	{
		for (int32 L = 0; L < EvoLayerCount; ++L)
		{
			LayerSeconds[L] += Other.LayerSeconds[L]; LayerBurn[L] += Other.LayerBurn[L];
			LayerMealSeconds[L] += Other.LayerMealSeconds[L]; LayerMealEnergy[L] += Other.LayerMealEnergy[L];
		}
		for (int32 B = 0; B < EvoBiomeCount; ++B)
		{
			BiomeSeconds[B] += Other.BiomeSeconds[B]; BiomeEnergy[B] += Other.BiomeEnergy[B]; BiomeBirths[B] += Other.BiomeBirths[B];
		}
	}
};

/** Systems timed by a step profile (UEvoSimulation::SetStepProfile). */
enum class EEvoStepSystem : uint8 { Climate, Plants, Foods, Trees, Creatures, Experiments, Statistics, Speciation, Reports, Fields, Total, Count };

/** Parts of the creature system told apart by a profile (the rest is the loop itself: metabolism, moves, meals, tallies). */
enum class EEvoCreaturePart : uint8 { Lists, Ecology, Moves, Meals, Hunting, Breeding, Thinking, Tallies, Removal, Count };

/** Milliseconds of every step and system while a profile runs: one array per system, one entry per step that ran it. */
struct FEvoStepProfile
{
	TArray<float> Samples[static_cast<int32>(EEvoStepSystem::Count)];
	/** Times the parts of the creature system too: the clock is read several times per animal, which costs as much as some parts. */
	bool bParts = false;
	/** Processor cycles and runs of the parts of the creature system, over the whole profile. */
	uint64 PartCycles[static_cast<int32>(EEvoCreaturePart::Count)] = {};
	int64 PartRuns[static_cast<int32>(EEvoCreaturePart::Count)] = {};
	/** Living creatures at each step. */
	TArray<int32> Population;
};
