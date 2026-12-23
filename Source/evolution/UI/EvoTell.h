// Evolution — words of the interface for a place and for how a species is doing. Facts measured by the simulation, never a prediction.

#pragma once

#include "CoreMinimal.h"

class UEvoFoodResource;
class UEvoSimulationSubsystem;
class UTexture2D;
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
	/** "Nima, young adult" next to its name, "Brioumi, young adult": what an animal is. */
	FText Who(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Creature);
	/** What it wants, then what is wrong here if something is: "Looks for food here. Grass: hardly any left." */
	FText Want(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Creature);
	/** The same in two parts: "Looks for food here", "Grass: hardly any left here." (empty when nothing is wrong). */
	FText WantAndWhy(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Creature, FText& OutWhy);
	/** What it is doing: "Eats some grass", "Looks for some fruit in the trees". */
	FText Doing(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Creature);
	/** "some grass", "insects": a food inside a sentence. A food without words of its own gives its name. */
	FText Some(const UEvoFoodResource& Food);
	/** "died of old age", "caught by a hunter": the end of an animal (empty: nobody knows). */
	FText Death(const UEvoSimulationSubsystem& Simulation, int32 Cause);
	/** "midsummer, year 2": when something happened, in the seasons of a place (INDEX_NONE: the year alone). */
	FText When(const UEvoSimulationSubsystem& Simulation, float Time, int32 Cell);
	/** "Close by: its mother, 2 young", and who they are (the living ones within three cells). */
	FText Kin(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Creature, TArray<int32>& OutIds);
	/** "none", "slight", "strong", "urgent". */
	FText Urgency(float Value);
	/** Pictogram of a food, of a factor, of a map (UEvoLensSet). */
	UTexture2D* FindSign(FName Id);

	/** "just now", "2 min ago", "3 h ago", or a date: when something was kept on the disk. */
	FText Ago(const FDateTime& Then);
	/** The same for a universal time (the moments of the planets). */
	inline FText AgoFrom(const FDateTime& Universal) { return Ago(Universal + (FDateTime::Now() - FDateTime::UtcNow())); }

	/** First letter small or capital, to use the same words inside a sentence and at its head. */
	FText Small(const FText& Text);
	FText Capital(const FText& Text);
}
