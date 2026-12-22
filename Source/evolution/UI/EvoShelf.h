// Evolution — what the buttons of the bottom line open above it.

#pragma once

#include "CoreMinimal.h"
#include "EvoShelf.generated.h"

class UEvoPowerDefinition;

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
	/** Family a tool is shown in. Display only: what a tool costs or changes comes from its EEvoToolFamily. */
	EEvoShelf Of(const UEvoPowerDefinition& Tool);
}
