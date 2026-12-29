// Evolution — what the interface says of a species: where it comes from, what weighs on it, what it eats, its strong moments.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoSimulationTypes.h"
#include "UI/EvoTimeline.h"

class UEvoSimulationSubsystem;
struct FEvoForm;
struct FEvoSpeciesReading;

/** Something that weighs on a species: "Hunger", "Grass: hardly any left where they live", two bars out of three. */
struct FEvoWeight
{
	EEvoSelectionPressure Kind = EEvoSelectionPressure::Environment;
	FText Name;
	FText Line;
	/** "12 deaths · risk 0.31 per life". */
	FText Numbers;
	/** 1: it is felt. 2: it costs lives. 3: it decides (ember). */
	int32 Level = 1;
	float Severity = 0.f;
};

/** Share of its energy a species takes from a food, or from the hunt (Id "Hunting"). */
struct FEvoMealShare
{
	FName Id;
	FText Name;
	float Share = 0.f;
};

/**
 * Facts measured by the simulation, put in words. Nothing here is a prediction, and nothing changes the simulation. Used by the page of a species, the
 * tree of life, the end of a planet and the report of a challenge.
 */
namespace EvoSpeciesTell
{
	/** "growing fast", "short of food": what weighed on the species over its last measured minute, otherwise where its number goes. */
	FText State(const UEvoSimulationSubsystem& Simulation, const FEvoSpeciesReading& Reading);
	/** Root of its lineage: the species placed on the planet it descends from (itself for a founder). */
	const FEvoSpecies* First(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species);
	/** "They were there on the first day.", "Born of the Solaebu, midsummer, year 2." */
	FText Origin(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species);
	/** What weighed on it over its last measured minute, the heaviest first. */
	TArray<FEvoWeight> Weights(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species);
	/** What it ate over the same minute, the largest share first. */
	TArray<FEvoMealShare> Meals(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species);
	/** Its body now, as the mean of its living: genes, and structures at the nearest level. */
	FEvoGenome MeanBody(const FEvoSpecies& Species);

	/** The body it left: that of the last one the records kept, otherwise of the first. */
	FEvoForm LastBody(const FEvoSpecies& Species);

	/** Its number along time (seconds, animals); Gene: the mean of a gene instead. */
	TArray<FVector2f> Curve(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species, int32 Gene = INDEX_NONE);
	/** Strong moments of its history, for a line of time: a click gives the event back. */
	TArray<FEvoMoment> Moments(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species, float From, float To);
	/** The first day of each year under a line of time: every year, or every second, fifth, tenth... SeasonCell: with few years, the seasons of that place too. */
	TArray<FEvoTimeTick> Years(const UEvoSimulationSubsystem& Simulation, float From, float To, int32 Most = 8, int32 SeasonCell = INDEX_NONE);

	/** What set it apart from its mother, in two short lines: "The cold", "sorted the coats". A gene that differs is a fact told, never called the cause. Empty: nobody knows. */
	void Split(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species, FText& OutTitle, FText& OutLine);
	/** How a species that is gone ended: "starved", "caught to the last". */
	FText End(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species);
	/** The one thing its lineage is remembered for: "How the Quenobu learned to glide". bChanged: its body has moved at all. */
	FText Story(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species, bool bChanged);
	/** "A year ago", "2 seasons ago", "Not long ago". */
	FText LongAgo(const UEvoSimulationSubsystem& Simulation, float Time);
	/** What sets a body apart from an older one, in two short lines at most: "a fold of skin", "a third lighter". */
	TArray<FText> Steps(const UEvoSimulationSubsystem& Simulation, int32 Archetype, const FEvoGenome& Before, const FEvoGenome& After);

	/** "Longest life", "92 s": why an animal is remembered. */
	FText HeroTitle(EEvoSpecimenKind Kind);
	FText HeroRecord(const FEvoSpecimenRecord& Hero);
}
