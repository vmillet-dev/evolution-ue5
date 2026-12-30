// Evolution — two saves of a game compared value by value.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

class FEvoTestGame;
class UEvoSaveGame;

namespace EvoTest
{
	/** A game is compared in three parts: a different tale does not mean a different life. */
	enum class EPart : uint8
	{
		/** Animals, species, cells, fields of the world and the random stream. */
		Life,
		/** Energy, objectives, research, gestures, zones and effects on their way. */
		Rules,
		/** Events, chronicle, journal, reports and the dates they were told at. */
		Story
	};

	/**
	 * The first value of that part that differs, with where it is: "Simulation.Creatures[12, Id 41].ThinkTimer : attendu 0.300000, obtenu 0.400000".
	 * Empty: the two are identical. Reads the saved properties themselves: a new one is compared without a line here.
	 */
	FString FindDifference(const UEvoSaveGame& Expected, const UEvoSaveGame& Actual, EPart Part);

	/** The world of now, written then read again as a file would be. Never null: a world that cannot be written or read is an error of the test under way, and an empty one stands for it. */
	UEvoSaveGame* WriteAndRead(const FEvoTestGame& Game);
}

#endif
