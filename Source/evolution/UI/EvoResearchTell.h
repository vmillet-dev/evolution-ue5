// Evolution — what the interface says of the research tree: where a node stands, why it would serve here today, what comes next.

#pragma once

#include "CoreMinimal.h"
#include "Research/EvoResearchTree.h"

class UEvoSimulationSubsystem;

enum class EEvoNodeState : uint8
{
	/** Chosen, or found by the living. */
	Open,
	/** What it asks for is there: it can be chosen as soon as a milestone gives a choice. */
	Possible,
	/** Something is missing first. */
	Later
};

/** Why a node would serve here, today. */
struct FEvoReasonReading
{
	FText Text;
	FName Sign;
	int32 Count = 0;
	/** How far above the number from which it is told (1: just enough). */
	float Weight = 0.f;
	/** Where to see it: the middle of the largest place, or one of the animals counted (INDEX_NONE: nowhere in particular). */
	int32 Cell = INDEX_NONE;
	int32 Creature = INDEX_NONE;
};

/** A milestone within reach, by the one condition furthest from being met. */
struct FEvoNextMilestone
{
	const FEvoResearchMilestone* Milestone = nullptr;
	/** "380 inhabitants", "6 species together". */
	FText Wanted;
	FText Now;
	/** From 0 to 1; the time to hold counts once everything else is there. */
	float Share = 0.f;
	/** Everything is there: how long it must still last. */
	FText Held;
};

/** Counts what is on the planet, each thing at most once every two seconds: a page asks at each refresh. */
class EVOLUTION_API FEvoReasonReader
{
public:
	/** Those that hold, the strongest first. */
	TArray<FEvoReasonReading> Read(const UEvoSimulationSubsystem& Simulation, const FEvoResearchNode& Node);
	int32 Count(const UEvoSimulationSubsystem& Simulation, EEvoReasonMeasure Measure, FName Subject) { return Look(Simulation, Measure, Subject).Value; }

private:
	struct FCounted { double When = -10.; int32 Value = 0; int32 Cell = INDEX_NONE; int32 Creature = INDEX_NONE; };
	const FCounted& Look(const UEvoSimulationSubsystem& Simulation, EEvoReasonMeasure Measure, FName Subject);
	TMap<TPair<uint8, FName>, FCounted> Counted;
	uint32 World = 0;
};

namespace EvoResearchTell
{
	/** Free evolution: every node is open. */
	EEvoNodeState GetState(const UEvoSimulationSubsystem& Simulation, const FEvoResearchNode& Node);
	/** What is missing: "first: Canopy", "8 of 12 animals...". Empty: nothing. */
	FText GetMissing(const UEvoSimulationSubsystem& Simulation, const FEvoResearchNode& Node);
	EEvoResearchLimb GetLimb(const FEvoResearchNode& Node);
	FText GetLimbName(EEvoResearchLimb Limb);

	const FText& GetName(const FEvoResearchNode& Node);
	const FText& GetBrief(const FEvoResearchNode& Node);
	/** What it costs a body, or the land (empty: nobody has words for it). */
	FText GetPrice(const UEvoSimulationSubsystem& Simulation, const FEvoResearchNode& Node);

	/** Genes, structures and body changes it opens, by the name the research follows them under. */
	TArray<FName> GetTraits(const FEvoResearchNode& Node);
	/** A living animal that has what the node opens, the one found before while it lives (INDEX_NONE: nobody). */
	int32 FindCarrier(const UEvoSimulationSubsystem& Simulation, const FEvoResearchNode& Node, int32 Known = INDEX_NONE);
	/** Animals whose hands hold something: no gene of the research follows them. */
	int32 CountHands(const UEvoSimulationSubsystem& Simulation);

	/** The milestone whose choice waits, the oldest one first (null: none, or a choice given otherwise). */
	const FEvoResearchMilestone* GetWaiting(const UEvoSimulationSubsystem& Simulation);

	/** The milestones closest to being reached, one of each kind. */
	TArray<FEvoNextMilestone> GetNext(const UEvoSimulationSubsystem& Simulation, int32 Most = 2);

	/**
	 * The nodes that would serve the most here, today, among those that can be chosen now: the strongest reason first, then others from other limbs.
	 * No chance in it: the same planet gives the same ideas.
	 */
	TArray<int32> GetIdeas(const UEvoSimulationSubsystem& Simulation, FEvoReasonReader& Reader, int32 Most = 3);

	/** Nodes and discoveries open, and how many there are. */
	void CountOpen(const UEvoSimulationSubsystem& Simulation, int32& OutNodes, int32& OutAllNodes, int32& OutFound, int32& OutAllFound);

	/** The tool of the palette a node gives (index in the available powers; INDEX_NONE: none here). */
	int32 FindTool(const UObject* WorldContext, const FEvoResearchNode& Node);
}
