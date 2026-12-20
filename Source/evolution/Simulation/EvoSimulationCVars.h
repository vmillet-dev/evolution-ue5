// Evolution — console variables for live tuning (type them in the ~ console while playing).

#pragma once

#include "HAL/IConsoleManager.h"

namespace EvoCVars
{
	/** evo.MutationScale: global multiplier on mutation strength. */
	extern TAutoConsoleVariable<float> MutationScale;

	/** evo.PlantGrowthScale: global multiplier on plant growth. */
	extern TAutoConsoleVariable<float> PlantGrowthScale;

	/** evo.MetabolismScale: global multiplier on creature energy burn. */
	extern TAutoConsoleVariable<float> MetabolismScale;

	/** evo.FreeEvolution: -1 = the choice of the game, 1 = new games without the research tree (benches, scripts), 0 = with it. */
	extern TAutoConsoleVariable<int32> FreeEvolution;

	/** evo.LockGenes: genes and modules (comma separated Ids) that never mutate in new games without the tree: control runs of a gene. */
	extern TAutoConsoleVariable<FString> LockGenes;
}
