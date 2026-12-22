// Evolution — words of the interface for a place and for how a species is doing. Facts measured by the simulation, never a prediction.

#pragma once

#include "CoreMinimal.h"

class UEvoSimulationSubsystem;
struct FEvoSpeciesReading;

namespace EvoTell
{
	/** "Forest in the north": biome and side of the planet, never a number of cell. */
	FText Place(const UEvoSimulationSubsystem& Simulation, int32 Cell);

	/** "growing fast", "short of food": what weighed on the species over its last measured minute, otherwise where its number goes. */
	FText State(const UEvoSimulationSubsystem& Simulation, const FEvoSpeciesReading& Reading);

	/** First letter small or capital, to use the same words inside a sentence and at its head. */
	FText Small(const FText& Text);
	FText Capital(const FText& Text);
}
