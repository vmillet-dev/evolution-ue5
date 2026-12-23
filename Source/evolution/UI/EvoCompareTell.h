// Evolution — two populations of a species side by side: who does better, and the lines that set them apart sorted by their gap.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoSimulationTypes.h"

class UEvoSimulationSubsystem;

/** One line of the comparison: two values, and the side its bar leans to. */
struct FEvoGapLine
{
	FName Id;
	FText Name;
	float Values[2] = { 0.f, 0.f };
	FText Texts[2];
	/** From 0 (the same) to 1. */
	float Gap = 0.f;
	/** 0: A, 1: B, INDEX_NONE: neither. */
	int32 Side = INDEX_NONE;
	/** That side does better (fewer deaths, more young); otherwise it only has more of it. */
	bool bBetter = false;
	/** What is counted, and what the two values hide. */
	FText Tip;
};

struct FEvoGapReading
{
	FEvoPopulationComparison Pair;
	/** "The plain", "On the plain", "-4°, 2 alive". */
	FText Names[2];
	FText Inside[2];
	FText Under[2];
	/** "The coast wins: four times as many animals", then two facts, never a "because". */
	FText Headline;
	FText Story;
	/** The colony that wins. INDEX_NONE: too early, as good as each other, or two populations nobody settled. */
	int32 Winner = INDEX_NONE;
	/** Since the colonies were settled (0: two populations that were already there). */
	float Seconds = 0.f;
	/** Widest gap first. */
	TArray<FEvoGapLine> Lines;
	/** Those that say something, at the head of the list. */
	int32 NumClear = 0;
};

namespace EvoCompareTell
{
	/** Under this gap two values are almost the same. */
	constexpr float Same = 0.1f;

	/** False when the species has a single population to show. */
	bool Read(const UEvoSimulationSubsystem& Simulation, int32 SpeciesId, FEvoGapReading& Out);

	/** Twin colonies: which one wins, from its living and from what happened since (INDEX_NONE: nobody). OutTimes: how many times as many, rounded down (0: the other is gone). */
	int32 Judge(int32 AliveA, int32 AliveB, int32 Events, float Seconds, float& OutTimes);
}
