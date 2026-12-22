// Evolution — systems of the step spread over the processor cores, with the same result to the last bit as one after the other.

#pragma once

#include "Async/ParallelFor.h"

namespace EvoParallel
{
	/**
	 * Runs Body(First, Last) over ranges of cells (or animals). Allowed only when each writes nothing but its own values, draws
	 * nothing and reads nothing another writes in the same pass: the ranges end in any order, and the game must replay identically.
	 */
	template <typename FBody>
	void Cells(int32 Num, const FBody& Body)
	{
		constexpr int32 Ranges = 8;
		ParallelFor(Ranges, [&Body, Num](int32 Range) { Body(Num * Range / Ranges, Num * (Range + 1) / Ranges); });
	}
}
