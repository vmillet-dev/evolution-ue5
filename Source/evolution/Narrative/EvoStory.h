// Evolution — the story of a planet in a few sentences: what its card keeps, and says once its world is closed.

#pragma once

#include "CoreMinimal.h"

class UEvoSimulationSubsystem;

namespace EvoStory
{
	/** What was lived there, a sentence each, the last great moments first; never empty. */
	TArray<FText> Tell(const UEvoSimulationSubsystem& Simulation);
}
