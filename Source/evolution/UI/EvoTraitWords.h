// Evolution — what a body owes to its genes, in words: an asset and its price.

#pragma once

#include "CoreMinimal.h"

class UEvoSimulationSubsystem;
struct FEvoGenome;

/** "Grasping feet": what they give, what they cost. */
struct FEvoAsset
{
	FName Id;
	FText Name;
	FText Gain;
	FText Price;
	/** How far it stands from the first of the lineage (1: a lot). */
	float Weight = 0.f;
	/** Where it was and where it is, from 0 to 1, and the same as the genome writes it ("34 %", "level 1"). */
	float Before = 0.f;
	float Now = 0.f;
	FText BeforeText;
	FText NowText;
};

/**
 * Nothing is free: every gene and structure with a benefit has a cost (evo.TestTradeoffs measures them), and the interface always tells both. The words
 * of a gene can be given in the genome asset (FEvoGeneDefinition::Description stands for the gain of a gene nobody has words for).
 */
namespace EvoTraitWords
{
	/** A gene that decides what a body eats. */
	bool IsDiet(FName Id);

	/** False when this gene, at this end of its range, has no name of its own. */
	bool Find(const UEvoSimulationSubsystem& Simulation, FName Id, bool bHigh, FEvoAsset& Out);

	/** What sets a body apart from another one (the first of its lineage, its mother species), the clearest first. */
	TArray<FEvoAsset> Compare(const UEvoSimulationSubsystem& Simulation, const FEvoGenome& Body, const FEvoGenome& From, int32 Most);
}
