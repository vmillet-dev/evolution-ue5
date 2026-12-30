// Evolution — two groups within a species: how they are found, what each is like, and what tells them apart. Whether they become two species is decided by the model.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"

class UEvoGenomeConfig;
class UEvoSimulationConfig;

/** Members of a species shared between two groups, each with the mean of its genes. */
struct FEvoPartition
{
	/** Per member, in their order: 1 in the second group. */
	TArray<uint8> InSecond;
	float Centre[2][EvoMaxGenes] = {};
	int32 Count[2] = {};
};

/** What the members of a group are like, on average: where they live, what they eat, what their bodies do. */
struct FEvoGroupProfile
{
	float Modules[EvoMaxModules] = {};
	/** Share of them that live under the trees or climb, degrees and temper. */
	float Canopy = 0.f;
	float Climbers = 0.f;
	float Climate = 0.f;
	float Comfort = 0.f;
	float Temperament = 0.f;
	/** Developed body: bearing pairs, traction, uprightness, expressed pairs. */
	float Bearing = 0.f;
	float Traction = 0.f;
	float Upright = 0.f;
	float Expressed = 0.f;
	/** Share of the members with access to each layer where they stand, and their diet on the foods within reach. */
	float Access[EvoLayerCount] = {};
	float Diet[EvoMaxFoods] = {};
	TSet<int32> Lands;
};

/** What tells two groups apart, against the thresholds of the rules. */
struct FEvoGroupGap
{
	/** Largest gap of the visible body: size, coat, segments, structures. */
	float Shape = 0.f;
	/** Of the developed bodies: measured, and does not decide anything yet (ROADMAP.md, Espèces). */
	float Body = 0.f;
	float Canopy = 0.f;
	float Climbers = 0.f;
	/** They live in climates apart, and each stands its own better. */
	bool bClimate = false;
	/** They live in other layers, or on other foods: the trees, then any layer, then the diet. */
	bool bCanopyNiche = false;
	bool bLayerNiche = false;
	bool bDietNiche = false;

	bool HasNiche() const { return bCanopyNiche || bLayerNiche || bDietNiche; }
};

namespace EvoSplit
{
	/**
	 * The two groups the genes draw by themselves (two means): from the member farthest from the mean, and the one farthest from that one. Genes: one array per member.
	 * Distance: over the genes that can vary on the planet.
	 */
	EVOLUTION_API FEvoPartition Cluster(TConstArrayView<const float*> Genes, const float* Mean, int32 NumGenes, TFunctionRef<float(const float*, const float*)> Distance);
	/** The two groups as something else has already shared them: which land they stand on. */
	EVOLUTION_API FEvoPartition Share(TConstArrayView<const float*> Genes, TArray<uint8>&& InSecond, int32 NumGenes);

	EVOLUTION_API FEvoGroupGap Compare(const FEvoGroupProfile (&Profiles)[2], const FEvoPartition& Groups, int32 NumFoods, const UEvoSimulationConfig& Rules, const UEvoGenomeConfig& Genome);
}
