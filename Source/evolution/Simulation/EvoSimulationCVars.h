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

	/** evo.LockGenes: genes and modules (comma separated Ids) that never mutate in new games without the tree: control runs of a gene. */
	extern TAutoConsoleVariable<FString> LockGenes;
}

/** What the console may change while a game runs. The model reads it once at the start of each step: no rule asks the console by itself. */
struct FEvoLiveScales
{
	float Mutation = 1.f;
	float PlantGrowth = 1.f;
	float Metabolism = 1.f;

	/** Game thread only. */
	static FEvoLiveScales Read()
	{
		return { EvoCVars::MutationScale.GetValueOnGameThread(), EvoCVars::PlantGrowthScale.GetValueOnGameThread(), EvoCVars::MetabolismScale.GetValueOnGameThread() };
	}
};
