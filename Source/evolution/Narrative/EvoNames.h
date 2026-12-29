// Evolution — a name for every animal, worked out from its number, and for every planet, from its seed.

#pragma once

#include "CoreMinimal.h"

class UEvoSpeciesArchetype;

/**
 * An animal keeps the same name everywhere and for ever: it is read out of its number, never drawn nor saved. Numbers only grow, so two animals
 * met one after the other never sound alike. The player renames species, not animals.
 */
namespace EvoNames
{
	/** "Nima", "Orva", "Talio": the same in every language. Empty for no animal. */
	EVOLUTION_API FText Of(int32 CreatureId);
	/** Another name for a species, from any number: the syllables of its kind, never the random stream of the simulation. */
	EVOLUTION_API FText OfSpecies(const UEvoSpeciesArchetype* Archetype, uint32 Seed);
	/** "Selthoire", "Valgande": the same planet has the same name for everyone. World: starting world of the level; Print: a relief shaped by the player, sliders (FEvoGameSetup::GetPrint; 0: neither). */
	EVOLUTION_API FText OfPlanet(int32 Seed, FName World = NAME_None, uint32 Print = 0);
}
