// Evolution — what the buttons of the bottom line open above it.

#pragma once

#include "CoreMinimal.h"
#include "EvoShelf.generated.h"

/** What stands above the line of the bottom: one thing at a time, always at the same place. */
UENUM()
enum class EEvoShelf : uint8
{
	None,
	/** Six families of tools. */
	Land,
	Climate,
	Plants,
	Animals,
	Wonders,
	Lab,
	/** The maps laid over the planet. */
	Lenses,
	/** Card of the species chosen among the portraits. */
	Species
};

namespace EvoShelf
{
	inline bool IsFamily(EEvoShelf Shelf) { return Shelf >= EEvoShelf::Land && Shelf <= EEvoShelf::Lab; }
	/** Families, and tools of a family reached by a number key. */
	constexpr int32 Families = 6;
	constexpr int32 MaxTools = 10;
}
