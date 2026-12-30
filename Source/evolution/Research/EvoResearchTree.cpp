// Evolution — what the research tree needs for each of its nodes to be reached.

#include "Research/EvoResearchTree.h"
#include "Core/EvoDataCheck.h"

#if WITH_EDITOR
namespace EvoResearchTreePrivate
{
	/** Would it have to be acquired before itself? */
	bool IsInCircle(const UEvoResearchTree& Tree, const FEvoResearchNode& Node)
	{
		TArray<FName> Pending = Node.Requires;
		TSet<FName> Seen;
		while (!Pending.IsEmpty())
		{
			const FName Next = Pending.Pop();
			if (Next == Node.Id)
			{
				return true;
			}
			bool bKnown = false;
			Seen.Add(Next, &bKnown);
			if (const FEvoResearchNode* Before = bKnown ? nullptr : Tree.FindNode(Next))
			{
				Pending.Append(Before->Requires);
			}
		}
		return false;
	}
}

EDataValidationResult UEvoResearchTree::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Ids(Milestones, TEXT("Milestones"));
	Check.Ids(Nodes, TEXT("Nodes"));
	for (int32 Index = 0; Index < Milestones.Num(); ++Index)
	{
		const FEvoResearchMilestone& One = Milestones[Index];
		Check.Filled(One.DisplayName, FEvoDataCheck::At(TEXT("Milestones"), Index, TEXT("DisplayName")));
		Check.Must(One.Species > 0 || One.Individuals > 0 || One.EvolvedSpecies > 0, FEvoDataCheck::At(TEXT("Milestones"), Index, TEXT("Species")), TEXT("nothing asked"), TEXT("a number of species or of individuals to reach"));
	}
	for (int32 Index = 0; Index < Nodes.Num(); ++Index)
	{
		const FEvoResearchNode& Node = Nodes[Index];
		auto At = [Index](const TCHAR* Field) { return FEvoDataCheck::At(TEXT("Nodes"), Index, Field); };
		Check.Filled(Node.DisplayName, At(TEXT("DisplayName")));
		Check.Filled(Node.Description, At(TEXT("Description")));
		for (const FName Before : Node.Requires)
		{
			Check.Must(FindNode(Before) != nullptr, At(TEXT("Requires")), Before.ToString(), TEXT("a node of this tree"));
		}
		Check.Must(!EvoResearchTreePrivate::IsInCircle(*this, Node), At(TEXT("Requires")), Node.Id.ToString(), TEXT("a way that does not come back to it: it could never be chosen"));
		if (Node.Branch != EEvoResearchBranch::Biological)
		{
			Check.Must(Node.Discovery.bEvent || Node.Discovery.Objectives > 0, At(TEXT("Discovery")), TEXT("nothing"), TEXT("an event or a number of objectives that opens it"));
			Check.Filled(Node.Discovery.Sentence, At(TEXT("Discovery.Sentence")));
		}
		for (const FEvoResearchReason& Reason : Node.Reasons)
		{
			const bool bAboutSomething = Reason.Measure == EEvoReasonMeasure::FoodPlaces || Reason.Measure == EEvoReasonMeasure::PlantPlaces;
			Check.Filled(Reason.Sentence, At(TEXT("Reasons.Sentence")));
			Check.Must(!bAboutSomething || !Reason.Subject.IsNone(), At(TEXT("Reasons.Subject")), TEXT("None"), TEXT("the food or the planting that is counted"));
		}
	}
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
