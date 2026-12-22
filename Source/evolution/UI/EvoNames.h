// Evolution — a name for every animal, worked out from its number.

#pragma once

#include "CoreMinimal.h"

/**
 * An animal keeps the same name everywhere and for ever: it is read out of its number, never drawn nor saved. Numbers only grow, so two animals
 * met one after the other never sound alike. The player renames species, not animals.
 */
namespace EvoNames
{
	/** "Nima", "Orva", "Talio": the same in every language. Empty for no animal. */
	EVOLUTION_API FText Of(int32 CreatureId);
}
