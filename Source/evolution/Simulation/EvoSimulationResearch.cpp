// Evolution — research of the planet (phase 6C): milestones, choices, genes made possible, capacity, diffusion of traits.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Powers/EvoPowerDefinition.h"
#include "Research/EvoResearchTree.h"
#include "Misc/CommandLine.h"

bool UEvoSimulationSubsystem::IsAbout(const FEvoEvent& Event, FName Subject)
{
	// Abilities are stored with the name of their enumeration ("EEvoAdaptation::Swimming").
	const FString Suffix = TEXT("::") + Subject.ToString();
	return Event.Consequence.Trait == Subject || Event.Cause.Source == Subject || Event.Consequence.Trait.ToString().EndsWith(Suffix);
}

const UEvoResearchTree* UEvoSimulationSubsystem::GetResearchTree() const
{
	return Level ? Level->ResearchTree.Get() : nullptr;
}

void UEvoSimulationSubsystem::StartResearch(bool bFreeEvolution, int32 MaxChoices)
{
	// Scripts and benches measure the whole genome: no research unless they ask for it (evo.FreeEvolution 0).
	static const bool bScripted = FString(FCommandLine::Get()).Contains(TEXT("EvoScript="));
	const int32 Chosen = EvoCVars::FreeEvolution.GetValueOnGameThread();
	const int32 Forced = Chosen < 0 && bScripted ? 1 : Chosen;
	Research = FEvoResearchState();
	Research.bActive = GetResearchTree() && (Forced < 0 ? !bFreeEvolution : Forced == 0);
	Research.MaxChoices = MaxChoices;
	RefreshResearch();
}

void UEvoSimulationSubsystem::RefreshResearch()
{
	GeneLocks = 0;
	ModuleLocks = 0;
	BodyLocks = 0;
	PlanetCapacity = Config ? Config->MaxCreatures : 2000;
	CapacityFactor = 1.f;
	ResearchCensus = CountLife();
	const UEvoResearchTree* Tree = GetResearchTree();
	if (!Research.bActive && GenomeConfig)
	{
		TArray<FString> Ids;
		EvoCVars::LockGenes.GetValueOnGameThread().ParseIntoArray(Ids, TEXT(","));
		for (const FString& Id : Ids)
		{
			const int32 Gene = GenomeConfig->FindGene(*Id), Module = GenomeConfig->FindModule(*Id);
			if (Gene != INDEX_NONE) { GeneLocks |= 1ull << Gene; }
			if (Module != INDEX_NONE) { ModuleLocks |= 1u << Module; }
		}
	}
	if (!Research.bActive || !Tree || !GenomeConfig) { return; }
	// Whatever a node opens is locked until that node is acquired; what no node mentions is free from the start.
	PlanetCapacity = Tree->BaseCapacity;
	for (const FEvoResearchNode& Node : Tree->Nodes)
	{
		const bool bAcquired = Research.Nodes.Contains(Node.Id);
		if (bAcquired) { PlanetCapacity += Node.Capacity; continue; }
		for (const FName Gene : Node.Genes)
		{
			if (const int32 Index = GenomeConfig->FindGene(Gene); Index != INDEX_NONE) { GeneLocks |= 1ull << Index; }
		}
		for (const FName Module : Node.Modules)
		{
			if (const int32 Index = GenomeConfig->FindModule(Module); Index != INDEX_NONE) { ModuleLocks |= 1u << Index; }
		}
		// Same convention for the body graph: an operation a node opens stays shut until it is acquired. Bodies already
		// born keep what they have; only the variations of the next births wait.
		for (const EEvoBodyOperation Operation : Node.BodyOperations) { BodyLocks |= 1u << static_cast<int32>(Operation); }
	}
	PlanetCapacity = FMath::Min(PlanetCapacity, Config->MaxCreatures);
	UpdateCapacityFactor();
}

void UEvoSimulationSubsystem::UpdateCapacityFactor()
{
	const UEvoResearchTree* Tree = Research.bActive ? GetResearchTree() : nullptr;
	if (!Tree) { CapacityFactor = 1.f; return; }
	// The fuller the planet, the more energy a birth asks of everyone: no wall, and no privilege for any species.
	const float Fullness = float(Creatures.Num()) / FMath::Max(1, PlanetCapacity);
	CapacityFactor = FMath::Lerp(1.f, Tree->CrowdingFactor, FMath::Clamp((Fullness - Tree->CrowdingFrom) / FMath::Max(0.01f, 1.f - Tree->CrowdingFrom), 0.f, 1.5f));
}

float UEvoSimulationSubsystem::GenomeDistance(const float* A, const float* B) const
{
	if (!bGeneScales) { return GenomeConfig->GeneticDistance(A, B, GeneLocks); }
	// The same sum in the same order (UEvoGenomeConfig::GeneticDistance), from the scales gathered for the step.
	double Sum = 0.0;
	for (const FGeneScale& Scale : GeneScales)
	{
		const float D = (A[Scale.Gene] - B[Scale.Gene]) / Scale.Range;
		Sum += Scale.Weight * D * D;
	}
	return GeneWeights > 0.0 ? static_cast<float>(FMath::Sqrt(Sum / GeneWeights)) : 0.f;
}

void UEvoSimulationSubsystem::GatherGeneScales()
{
	GeneScales.Reset();
	GeneWeights = 0.0;
	for (int32 Index = 0; Index < GenomeConfig->NumGenes(); ++Index)
	{
		if ((GeneLocks >> Index) & 1) { continue; }
		const FEvoGeneDefinition& Gene = GenomeConfig->Genes[Index];
		GeneScales.Add({ Index, Gene.SpeciationWeight, FMath::Max(Gene.MaxValue - Gene.MinValue, 0.05f) });
		GeneWeights += Gene.SpeciationWeight;
	}
	bGeneScales = true;
}

FEvoLifeCensus UEvoSimulationSubsystem::CountLife() const
{
	FEvoLifeCensus Out;
	const UEvoResearchTree* Tree = GetResearchTree();
	const int32 MinMembers = Tree ? Tree->MinMembers : 1;
	TArray<int32> Members;
	Members.Init(0, Species.Num());
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive) { continue; }
		++Out.Individuals;
		Out.Natives += C.ParentId != INDEX_NONE ? 1 : 0;
		if (Members.IsValidIndex(C.SpeciesId)) { ++Members[C.SpeciesId]; }
	}
	for (const FEvoSpecies& S : Species)
	{
		const int32 Count = Members[S.Id];
		const bool bEvolved = S.ParentSpeciesId != INDEX_NONE;
		Out.Species += Count > 0;
		Out.EvolvedSpecies += Count > 0 && bEvolved;
		Out.CountedSpecies += Count >= MinMembers;
		Out.CountedEvolved += Count >= MinMembers && bEvolved;
	}
	return Out;
}

bool UEvoSimulationSubsystem::MeetsMilestone(const FEvoResearchMilestone& Milestone, const FEvoLifeCensus& Census) const
{
	const UEvoResearchTree* Tree = GetResearchTree();
	const bool bNative = Census.Individuals > 0 && Census.Natives >= Tree->MinNativeShare * Census.Individuals;
	return Census.Individuals >= Milestone.Individuals && Census.CountedSpecies >= Milestone.Species && Census.CountedEvolved >= Milestone.EvolvedSpecies && bNative;
}

bool UEvoSimulationSubsystem::CanChooseNode(FName NodeId, FText* OutReason) const
{
	const UEvoResearchTree* Tree = GetResearchTree();
	const FEvoResearchNode* Node = Tree ? Tree->FindNode(NodeId) : nullptr;
	auto Refuse = [OutReason](const FText& Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	if (!Research.bActive || !Node) { return Refuse(NSLOCTEXT("EvoResearch", "NoTree", "Every gene is already possible on this planet.")); }
	if (Research.Nodes.Contains(NodeId)) { return Refuse(NSLOCTEXT("EvoResearch", "Acquired", "Already acquired.")); }
	if (Node->Branch != EEvoResearchBranch::Biological) { return Refuse(Node->Discovery.Sentence); }
	TArray<FText> Missing;
	for (const FName Needed : Node->Requires)
	{
		const FEvoResearchNode* Other = Tree->FindNode(Needed);
		if (Other && !Research.Nodes.Contains(Needed)) { Missing.Add(FText::Format(NSLOCTEXT("EvoResearch", "NeedsNode", "first: {0}"), Other->DisplayName)); }
	}
	for (const FEvoTraitRequirement& Need : Node->Traits)
	{
		const int32 Count = CountTraitCarriers(Need.Trait, Need.Minimum);
		if (Count < Need.Individuals)
		{
			Missing.Add(FText::Format(NSLOCTEXT("EvoResearch", "NeedsTrait", "{0} living on the planet ({1} of {2} animals)"), GenomeConfig->GetTraitLabel(Need.Trait), Count, Need.Individuals));
		}
	}
	if (!Missing.IsEmpty()) { return Refuse(FText::Join(FText::FromString(TEXT(" · ")), Missing)); }
	if (Research.MaxChoices > 0 && Research.ChoicesMade >= Research.MaxChoices) { return Refuse(NSLOCTEXT("EvoResearch", "ChallengeLimit", "This challenge allows no more choices.")); }
	if (Research.Choices <= 0) { return Refuse(NSLOCTEXT("EvoResearch", "NoChoice", "Ready: reach the next milestone to choose it.")); }
	return true;
}

int32 UEvoSimulationSubsystem::CountTraitCarriers(FName Trait, float Minimum) const
{
	const int32 Gene = GenomeConfig->FindGene(Trait), Module = GenomeConfig->FindModule(Trait);
	int32 Count = 0;
	if (Gene == INDEX_NONE && Module == INDEX_NONE && Trait == EvoBodyTraits::Buds)
	{
		for (const FEvoCreature& C : Creatures) { Count += C.bAlive && EvoBodyTraits::HasBud(C.Genome); }
		return Count;
	}
	for (const FEvoCreature& C : Creatures)
	{
		Count += C.bAlive && (Gene != INDEX_NONE ? C.Genome.Genes[Gene] >= Minimum : Module != INDEX_NONE && C.Genome.GetModule(Module) >= Minimum) ? 1 : 0;
	}
	return Count;
}

bool UEvoSimulationSubsystem::ChooseNode(FName NodeId)
{
	if (!CanChooseNode(NodeId)) { return false; }
	--Research.Choices;
	++Research.ChoicesMade;
	AcquireNode(*GetResearchTree()->FindNode(NodeId));
	return true;
}

void UEvoSimulationSubsystem::AcquireNode(const FEvoResearchNode& Node)
{
	Research.Nodes.Add(Node.Id);
	Research.NodeTimes.Add(GetSimTime());
	TArray<FName> Opened = Node.Genes;
	Opened.Append(Node.Modules);
	// Buds and re-expressed limbs are followed like a gene: first appearance, carriers, transmission.
	if (Node.BodyOperations.Contains(EEvoBodyOperation::Bud) || Node.BodyOperations.Contains(EEvoBodyOperation::Wake)) { Opened.Add(EvoBodyTraits::Buds); }
	for (const FName Trait : Opened)
	{
		FEvoTraitSpread& Spread = Research.Traits.AddDefaulted_GetRef();
		Spread.Trait = Trait;
		Spread.UnlockedTime = GetSimTime();
	}
	RefreshResearch();
	FEvoEvent Event;
	Event.Type = EEvoEventType::ResearchNode;
	Event.Category = EEvoEventCategory::Biological;
	Event.Importance = EEvoEventImportance::Notable;
	Event.Context = MakeEventContext(INDEX_NONE, INDEX_NONE);
	Event.Cause.Kind = EEvoEventCauseKind::Research;
	Event.Cause.Source = Node.Id;
	Event.Cause.SourceName = Node.DisplayName;
	Event.Consequence.Trait = Opened.IsEmpty() ? NAME_None : Opened[0];
	Event.Consequence.After = PlanetCapacity;
	AddEvent(Event);
}

void UEvoSimulationSubsystem::CompleteResearchObjective()
{
	++Research.ObjectivesDone;
}

bool UEvoSimulationSubsystem::CarriesTrait(const FEvoGenome& Genome, FName Trait) const
{
	const UEvoResearchTree* Tree = GetResearchTree();
	if (const int32 Gene = GenomeConfig->FindGene(Trait); Gene != INDEX_NONE)
	{
		const float Usual = GenomeConfig->Genes[Gene].DefaultValue, Margin = Tree ? Tree->ExpressionMargin : 0.1f;
		return FMath::Abs(Genome.Genes[Gene] - Usual) >= Margin;
	}
	const int32 Module = GenomeConfig->FindModule(Trait);
	if (Module == INDEX_NONE && Trait == EvoBodyTraits::Buds) { return EvoBodyTraits::HasBud(Genome); }
	return Module != INDEX_NONE && Genome.GetModule(Module) != GenomeConfig->Modules[Module].DefaultLevel;
}

void UEvoSimulationSubsystem::TrackBirth(const FEvoCreature& Child, const TBitArray<>& ParentCarries)
{
	for (int32 Index = 0; Index < Research.Traits.Num(); ++Index)
	{
		FEvoTraitSpread& Spread = Research.Traits[Index];
		if (!CarriesTrait(Child.Genome, Spread.Trait)) { continue; }
		++Spread.Births;
		Spread.Inherited += ParentCarries.IsValidIndex(Index) && ParentCarries[Index] ? 1 : 0;
		if (Spread.AppearedTime >= 0.f) { continue; }
		Spread.AppearedTime = GetSimTime();
		Spread.FirstCreature = Child.Id;
		Spread.FirstSpecies = Child.SpeciesId;
		RecordTraitEvent(Spread, Child.Cell, 1);
	}
}

void UEvoSimulationSubsystem::RecordTraitEvent(const FEvoTraitSpread& Spread, int32 Cell, int32 Count)
{
	FEvoEvent Event;
	Event.Type = EEvoEventType::TraitSpread;
	Event.Category = EEvoEventCategory::Biological;
	Event.Importance = EEvoEventImportance::Notable;
	Event.Species.Add({ Spread.FirstSpecies, EEvoEventRole::Subject, Count });
	Event.Context = MakeEventContext(Spread.FirstSpecies, Cell);
	Event.Cause.Kind = EEvoEventCauseKind::Mutation;
	Event.Cause.Source = Spread.Trait;
	Event.Consequence.Trait = Spread.Trait;
	Event.Consequence.Count = Count;
	Event.Consequence.After = Creatures.IsEmpty() ? 0.f : float(Count) / Creatures.Num();
	AddEvent(Event);
}

void UEvoSimulationSubsystem::UpdateResearch(float Seconds)
{
	const UEvoResearchTree* Tree = GetResearchTree();
	// The records of the planet count in free evolution too.
	Research.BestSpecies = FMath::Max(Research.BestSpecies, GetLivingSpeciesCount(1));
	Research.BestIndividuals = FMath::Max(Research.BestIndividuals, Creatures.Num());
	if (!Research.bActive || !Tree) { return; }
	ResearchCensus = CountLife();

	for (const FEvoResearchMilestone& Milestone : Tree->Milestones)
	{
		if (Research.Milestones.Contains(Milestone.Id)) { continue; }
		if (!MeetsMilestone(Milestone, ResearchCensus)) { Research.Held.Remove(Milestone.Id); continue; }
		float& Held = Research.Held.FindOrAdd(Milestone.Id);
		Held += Seconds;
		if (Held < Milestone.HoldSeconds) { continue; }
		Research.Held.Remove(Milestone.Id);
		Research.Milestones.Add(Milestone.Id);
		Research.MilestoneTimes.Add(GetSimTime());
		// A challenge with few choices gives none beyond them.
		const int32 Earned = Research.MaxChoices > 0 ? FMath::Clamp(Research.MaxChoices - Research.ChoicesMade - Research.Choices, 0, Milestone.Choices) : Milestone.Choices;
		Research.Choices += Earned;
		FEvoEvent Event;
		Event.Type = EEvoEventType::ResearchMilestone;
		Event.Category = EEvoEventCategory::Historic;
		Event.Importance = EEvoEventImportance::Notable;
		Event.Context = MakeEventContext(INDEX_NONE, INDEX_NONE);
		Event.Cause.Kind = EEvoEventCauseKind::Research;
		Event.Cause.Source = Milestone.Id;
		Event.Cause.SourceName = Milestone.DisplayName;
		Event.Consequence.Count = Earned;
		AddEvent(Event);
	}

	// Planetary and divine nodes: opened by what happened on the planet since the last look.
	for (const FEvoResearchNode& Node : Tree->Nodes)
	{
		if (Node.Branch == EEvoResearchBranch::Biological || Research.Nodes.Contains(Node.Id)) { continue; }
		bool bOpen = Node.Discovery.Objectives > 0 && Research.ObjectivesDone >= Node.Discovery.Objectives;
		if (Node.Discovery.bEvent)
		{
			bOpen |= Events.ContainsByPredicate([&](const FEvoEvent& E)
			{
				const FEvoDiscoveryRule& Rule = Node.Discovery;
				return E.Id > Research.LastEventId && E.Type == Rule.Event && (Rule.Biome < 0 || E.Context.Biome == Rule.Biome)
					&& (Rule.Subject.IsNone() || IsAbout(E, Rule.Subject));
			});
		}
		if (bOpen) { AcquireNode(Node); }
	}
	Research.LastEventId = Events.IsEmpty() ? Research.LastEventId : Events.Last().Id;

	for (FEvoTraitSpread& Spread : Research.Traits)
	{
		int32 Living = 0, Cell = INDEX_NONE;
		TMap<int32, int32> PerSpecies;
		for (const FEvoCreature& C : Creatures)
		{
			if (C.bAlive && CarriesTrait(C.Genome, Spread.Trait)) { ++Living; Cell = C.Cell; ++PerSpecies.FindOrAdd(C.SpeciesId); }
		}
		Spread.Living = Living;
		Spread.Peak = FMath::Max(Spread.Peak, Living);
		// Two steps of the diffusion are worth a line: one animal in ten, then one in two.
		const float Share = Creatures.IsEmpty() ? 0.f : float(Living) / Creatures.Num();
		const int32 Step = Share >= 0.5f ? 2 : Share >= 0.1f ? 1 : 0;
		if (Step > Spread.Announced && Living >= 10)
		{
			Spread.Announced = Step;
			PerSpecies.ValueSort([](int32 A, int32 B) { return A > B; });
			FEvoTraitSpread Told = Spread;
			Told.FirstSpecies = PerSpecies.CreateConstIterator().Key();
			RecordTraitEvent(Told, Cell, Living);
		}
	}
}

bool UEvoSimulationSubsystem::IsToolLocked(const FString& ToolPath, FText* OutNode) const
{
	const UEvoResearchTree* Tree = Research.bActive ? GetResearchTree() : nullptr;
	if (!Tree) { return false; }
	for (const FEvoResearchNode& Node : Tree->Nodes)
	{
		if (Research.Nodes.Contains(Node.Id)) { continue; }
		for (const UEvoPowerDefinition* Tool : Node.Tools)
		{
			if (Tool && Tool->GetPathName() == ToolPath)
			{
				if (OutNode) { *OutNode = Node.DisplayName; }
				return true;
			}
		}
	}
	return false;
}
