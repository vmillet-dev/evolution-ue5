// Evolution — the numbers of an expressed body, found by name: what charters, form rules and path benches refer to.

#pragma once

#include "CoreMinimal.h"
#include "Genetics/EvoComplexityBudget.h"
#include "Genetics/EvoGenome.h"
#include "Charter/EvoCharterTypes.h"

class UEvoGenomeConfig;

namespace EvoBody
{
	/**
	 * Reads a number of an expressed body. Names: a field of FEvoBodyPlan (LegPairs, Stature, Undulation...), a physiology
	 * field of FEvoPhenotype (BodyMass, BaseBurn, Speed...), Elongation (length over height of the body), Trait.<Id>,
	 * Module.<Id>, Gene.<Id>. False when nothing has this name.
	 */
	EVOLUTION_API bool Read(FName Quantity, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype, float& OutValue);

	/** 1: more is better for the animal, -1: less is better, 0: neither by itself. */
	EVOLUTION_API int32 GetPreference(FName Quantity);

	/** Every physiology field Read knows, in a fixed order (witness files). */
	EVOLUTION_API TConstArrayView<FName> GetPhysiologyNames();
	/** Every field of the body plan, in declaration order. */
	EVOLUTION_API const TArray<FName>& GetBodyPlanNames();

	/** Upkeep the structure of a body would ask for under a budget. Measured only: no formula reads it yet. */
	EVOLUTION_API FEvoUpkeep ComputeUpkeep(const FEvoComplexityBudget& Budget, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype);
}
