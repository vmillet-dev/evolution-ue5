// Evolution — a body without its animal: what the records keep, and what can be shown of it.

#pragma once

#include "CoreMinimal.h"
#include "Genetics/EvoGenome.h"

/** A body kept by the records: the first of a species, an ancestral form, a remarkable animal. It can be photographed like the living. */
struct EVOLUTION_API FEvoForm
{
	int32 Archetype = 0;
	FEvoGenome Genome;

	FEvoForm() = default;
	FEvoForm(int32 InArchetype, const FEvoGenome& InGenome) : Archetype(InArchetype), Genome(InGenome) {}
	/** The same number for the same body. */
	uint32 GetKey() const;
};
