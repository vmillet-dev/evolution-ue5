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
}
