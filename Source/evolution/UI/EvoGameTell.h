// Evolution — what the interface says of a game: the name of its planet, its goals, how it was decided, the games played on the same planet.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoRecords.h"

class UEvoLevelDefinition;
class UEvoSaveSubsystem;
class UEvoSimulationSubsystem;

enum class EEvoGoalState : uint8
{
	Reached,
	/** The one under way. */
	Now,
	/** Under way when the challenge was lost. */
	Missed,
	/** Proposed by the planet itself: nothing hurries. */
	Bonus,
	/** After the one under way. */
	Later
};

struct FEvoGoalLine
{
	EEvoGoalState State = EEvoGoalState::Now;
	FText Title;
	/** "164 / 300, and 30 energy to win". */
	FText Line;
	/** Below 0: nothing to measure. */
	float Progress = -1.f;
};

/** One of the games played on a planet. */
struct FEvoGameLine
{
	FEvoGameRecord Record;
	/** The one being played. */
	bool bNow = false;
	/** Without research: no path. */
	bool bFree = false;
	FText Name;
	FText Line;
	/** How far it went against the furthest game shown: nodes of the tree, or species together in free evolution. */
	float Share = 0.f;
};

/** A few words and their pictogram. */
struct FEvoFact
{
	FName Sign;
	FText Text;
};

/** Facts of the game and of its records, put in words: the page of the planet, the list of the planets, the end of a challenge. Observation only. */
namespace EvoGameTell
{
	/** Chosen by the player, or read out of its seed. */
	FText PlanetName(const UEvoSimulationSubsystem& Simulation);
	/** What was lived there, a sentence each, the last great moments first; never empty. */
	TArray<FText> Story(const UEvoSimulationSubsystem& Simulation);
	/** What it started from: "Challenge: The long winter", "Your model “Selthoire, minute 30”", the starting world. Empty: the planet of the level itself. */
	FText Origin(const UEvoSimulationSubsystem& Simulation);
	/** Its seed and what else must be chosen to play the same planet. */
	FText Seed(const UEvoSimulationSubsystem& Simulation);
	/** Reached, under way, proposed by the planet, then those to come. */
	TArray<FEvoGoalLine> Goals(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation);
	/** False: not decided, or not a challenge. */
	bool Outcome(const FEvoGameRecord& Game, FText& OutTitle, FText& OutLine);
	/** This game, then the best of the others on the same planet: the same relief, the same first animals. */
	TArray<FEvoGameLine> Games(const UEvoSimulationSubsystem& Simulation, const UEvoSaveSubsystem& Saves, int32 Most);
	/** Four short lines. */
	TArray<FText> Numbers(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation, const FEvoGameLine& Game);
	/** What a challenge asks and what it takes away, three lines at most, from the numbers of its asset. */
	TArray<FEvoFact> Facts(const UEvoLevelDefinition& Level);
	/** All of it: goals, limits, tools and their costs. */
	FText Rules(const UEvoLevelDefinition& Level);
	/** The best that was done: "won in 24 min", "39 alive". */
	FText Record(const FEvoGameRecord& Record);
	/** The last measured minute, in detail. */
	FText LastMinute(const UObject* WorldContext);
}
