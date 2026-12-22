// Evolution — words of the interface for a place and for how a species is doing. Facts measured by the simulation, never a prediction.

#pragma once

#include "CoreMinimal.h"

class UEvoSimulationSubsystem;
struct FEvoCreature;
struct FEvoSpeciesReading;

namespace EvoTell
{
	/** "Forest in the north": biome and side of the planet, never a number of cell. */
	FText Place(const UEvoSimulationSubsystem& Simulation, int32 Cell);

	/** "growing fast", "short of food": what weighed on the species over its last measured minute, otherwise where its number goes. */
	FText State(const UEvoSimulationSubsystem& Simulation, const FEvoSpeciesReading& Reading);

	/** "young adult": where an animal stands in its life. */
	FText Stage(const FEvoCreature& Creature);
	/** "Brioumi, young adult": how an animal is called, since it has no name. */
	FText Who(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Creature);
	/** What it wants, then what is wrong here if something is: "Looks for food here. Grass: hardly any left." */
	FText Want(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Creature);
	/** "Close by: its mother, 2 young", and who they are (the living ones within three cells). */
	FText Kin(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Creature, TArray<int32>& OutIds);
	/** "none", "slight", "strong", "urgent". */
	FText Urgency(float Value);

	/** "just now", "2 min ago", "3 h ago", or a date: when something was kept on the disk. */
	FText Ago(const FDateTime& Then);

	/** First letter small or capital, to use the same words inside a sentence and at its head. */
	FText Small(const FText& Text);
	FText Capital(const FText& Text);
}
