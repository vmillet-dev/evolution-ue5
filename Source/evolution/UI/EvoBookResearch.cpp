// Evolution — the book of the planet: the research tree, its milestones and the diffusion of the traits it opens.

#include "UI/EvoBookWidget.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "UI/EvoHUDWidget.h"
#include "Core/EvoPlayerController.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Powers/EvoPowerDefinition.h"
#include "Research/EvoResearchTree.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"

#define LOCTEXT_NAMESPACE "EvoBook"

namespace
{
	constexpr float NodeWidth = 182.f, NodeHeight = 35.f, ColumnStep = 214.f, RowStep = 42.f;

	FText Clock(float Seconds) { return UEvoJournalSubsystem::FormatSimTime(Seconds); }
}

void UEvoBookWidget::RunAction(FName Command, int32 Value)
{
	UEvoSimulationSubsystem* Sim = GetSimulation();
	if (!Sim) { return; }
	if (Command == TEXT("Choose"))
	{
		const UEvoResearchTree* Tree = Sim->GetResearchTree();
		if (Tree && Tree->Nodes.IsValidIndex(Value)) { Sim->ChooseNode(Tree->Nodes[Value].Id); }
	}
	else if (Command == TEXT("Milestones")) { Subjects[0] = INDEX_NONE; }
	else if (Command == TEXT("Filter")) { Filter = Value; Subjects[static_cast<int32>(EEvoBookPage::Chronicle)] = INDEX_NONE; }
	else if (Command == TEXT("Event")) { Filter = 0; Show(EEvoBookPage::Chronicle, Value); }
	else if (Command == TEXT("Codex")) { Show(EEvoBookPage::Codex, Value); }
	else if (Command == TEXT("Life")) { Show(EEvoBookPage::Life, Value); }
	else if (Command == TEXT("Level")) { ReadingLevel = Value; }
	else if (Command == TEXT("Restart") || Command == TEXT("Model")) { RunGameAction(Command); }
	else if (Command == TEXT("Specimen")) { SpecimenShown = SpecimenShown == Value ? INDEX_NONE : Value; }
	else if (AEvoPlayerController* Controller = GetEvoController())
	{
		if (Command == TEXT("Place")) { Close(); Controller->FocusCell(Value); }
		else if (Command == TEXT("Follow")) { Close(); Controller->FollowCreature(Value); }
		else if (Command == TEXT("Ancestors") && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowLineage(Value); }
	}
}

void UEvoBookWidget::ReadResearch()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoResearchTree* Tree = Sim->GetResearchTree();
	const FEvoResearchState& State = Sim->GetResearch();
	const FEvoLifeCensus Census = Sim->CountLife();
	if (!Tree || !State.bActive)
	{
		HeadingText = LOCTEXT("FreeTitle", "Free evolution");
		SummaryText = FText::Format(LOCTEXT("FreeSummary", "Every gene is possible and every tool is open. Living now: {0} {0}|plural(one=species,other=species), {1} {1}|plural(one=individual,other=individuals)."), Census.Species, Census.Individuals);
		Write(ELine::Body, LOCTEXT("FreeHelp", "This planet is played without the research tree. Its records are not compared with those of games played with it. Start a new game to grow a tree."));
		return;
	}
	HeadingText = State.Choices > 0 ? FText::Format(LOCTEXT("ResearchChoices", "Research of life · {0} {0}|plural(one=choice,other=choices) to make"), State.Choices) : LOCTEXT("ResearchTitle", "Research of life");
	SummaryText = FText::Format(LOCTEXT("ResearchSummary", "{0} {0}|plural(one=species,other=species) alive, {1} born here · {2} individuals for a capacity of {3} · {4} of {5} nodes"),
		Census.Species, Census.EvolvedSpecies, FText::AsNumber(Census.Individuals), FText::AsNumber(Sim->GetCapacity()), State.Nodes.Num(), Tree->Nodes.Num());
	if (Tree->Nodes.IsValidIndex(Subjects[0])) { ReadNode(Tree->Nodes[Subjects[0]]); }
	else { ReadMilestones(); }
}

void UEvoBookWidget::ReadMilestones()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoResearchTree* Tree = Sim->GetResearchTree();
	const FEvoResearchState& State = Sim->GetResearch();
	const FEvoLifeCensus Census = Sim->CountLife();
	Write(ELine::Title, LOCTEXT("MilestonesTitle", "Next milestones"));
	Write(ELine::Dim, FText::Format(LOCTEXT("MilestonesHelp", "Each one gives a choice in the tree, once. Its conditions must hold together for a while, with {0} of the animals born here and species of at least {1} members. A release alone is not enough."),
		FText::AsPercent(Tree->MinNativeShare), Tree->MinMembers));
	// The nearest of each kind first: individuals, species, both.
	int32 Shown[3] = {};
	for (const FEvoResearchMilestone& M : Tree->Milestones)
	{
		const int32 Kind = M.Species > 0 && M.Individuals > 0 ? 2 : M.Species > 0 ? 1 : 0;
		if (State.Milestones.Contains(M.Id) || Shown[Kind] >= 2) { continue; }
		++Shown[Kind];
		Write(ELine::Accent, M.DisplayName);
		TArray<FText> Parts;
		if (M.Individuals > 0) { Parts.Add(FText::Format(LOCTEXT("NeedIndividuals", "individuals {0}/{1}"), FText::AsNumber(Census.Individuals), FText::AsNumber(M.Individuals))); }
		if (M.Species > 0) { Parts.Add(FText::Format(LOCTEXT("NeedSpecies", "species {0}/{1}"), Census.CountedSpecies, M.Species)); }
		if (M.EvolvedSpecies > 0) { Parts.Add(FText::Format(LOCTEXT("NeedEvolved", "born here {0}/{1}"), Census.CountedEvolved, M.EvolvedSpecies)); }
		const float* Held = State.Held.Find(M.Id);
		Parts.Add(FText::Format(LOCTEXT("NeedHold", "held {0}/{1} s"), FMath::FloorToInt(Held ? *Held : 0.f), FMath::RoundToInt(M.HoldSeconds)));
		Write(ELine::Body, FText::Join(FText::FromString(TEXT(" · ")), Parts));
	}
	if (Shown[0] + Shown[1] + Shown[2] == 0) { Write(ELine::Body, LOCTEXT("AllMilestones", "Every milestone has been reached. The records go on.")); }
	Write(ELine::Title, LOCTEXT("RecordsTitle", "Records of this planet"));
	Write(ELine::Body, FText::Format(LOCTEXT("RecordsLine", "{0} {0}|plural(one=species,other=species) together · {1} individuals · {2} {2}|plural(one=milestone,other=milestones) reached"), State.BestSpecies, FText::AsNumber(State.BestIndividuals), State.Milestones.Num()));
	if (State.MaxChoices > 0) { Write(ELine::Warning, FText::Format(LOCTEXT("ChoiceLimit", "Challenge: {0} of {1} choices made."), State.ChoicesMade, State.MaxChoices)); }
	if (!State.Nodes.IsEmpty())
	{
		Write(ELine::Title, LOCTEXT("PathTitle", "Path followed"));
		for (int32 I = 0; I < State.Nodes.Num(); ++I)
		{
			if (const FEvoResearchNode* Node = Tree->FindNode(State.Nodes[I]))
			{
				Write(ELine::Body, FText::Format(LOCTEXT("PathLine", "{0}. {1} · {2}"), I + 1, Node->DisplayName, Clock(State.NodeTimes.IsValidIndex(I) ? State.NodeTimes[I] : 0.f)));
			}
		}
	}
}

void UEvoBookWidget::ReadNode(const FEvoResearchNode& Node)
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoGenomeConfig* Genome = Sim->GetGenomeConfig();
	const FEvoResearchState& State = Sim->GetResearch();
	const bool bAcquired = State.Nodes.Contains(Node.Id);
	FText Reason;
	const bool bReady = Sim->CanChooseNode(Node.Id, &Reason);
	const FText Natures[] = { LOCTEXT("NatureGene", "Gene"), LOCTEXT("NatureFood", "Food"), LOCTEXT("NatureHabitat", "Habitat"), LOCTEXT("NatureProtection", "Protection"), LOCTEXT("NatureBody", "Body"), LOCTEXT("NaturePower", "Intervention") };
	const FText Branches[] = { LOCTEXT("BranchLife", "tree of life"), LOCTEXT("BranchPlanet", "tree of places"), LOCTEXT("BranchDivine", "tree of powers") };
	Write(ELine::Title, Node.DisplayName);
	Write(ELine::Dim, FText::Format(LOCTEXT("NodeKind", "{0} · {1}"), Natures[static_cast<int32>(Node.Nature)], Branches[static_cast<int32>(Node.Branch)]));
	Write(ELine::Body, Node.Description);
	if (bAcquired)
	{
		const int32 Order = State.Nodes.IndexOfByKey(Node.Id);
		Write(ELine::Accent, FText::Format(LOCTEXT("NodeAcquired", "Acquired at {0}, node number {1}."), Clock(State.NodeTimes[Order]), Order + 1));
	}
	else { Write(bReady ? ELine::Accent : ELine::Warning, bReady ? LOCTEXT("NodeReady", "Ready: you can choose it now.") : FText::Format(LOCTEXT("NodeLocked", "Not yet · {0}"), Reason)); }

	TArray<FName> Opened = Node.Genes;
	Opened.Append(Node.Modules);
	if (Node.BodyOperations.Contains(EEvoBodyOperation::Bud) || Node.BodyOperations.Contains(EEvoBodyOperation::Wake)) { Opened.Add(EvoBodyTraits::Buds); }
	if (!Opened.IsEmpty())
	{
		Write(ELine::Title, LOCTEXT("NodeGenes", "Made possible in the next births"));
		for (const FName Trait : Opened)
		{
			const FEvoTraitSpread* Spread = State.Traits.FindByPredicate([Trait](const FEvoTraitSpread& T) { return T.Trait == Trait; });
			const FText Name = Genome->GetTraitLabel(Trait);
			if (!Spread) { Write(ELine::Body, FText::Format(LOCTEXT("TraitLocked", "{0} · locked: no birth carries it"), Name)); continue; }
			if (Spread->AppearedTime < 0.f) { Write(ELine::Body, FText::Format(LOCTEXT("TraitUnlocked", "{0} · unlocked at {1}, not appeared yet"), Name, Clock(Spread->UnlockedTime))); continue; }
			Write(ELine::Body, FText::Format(LOCTEXT("TraitState", "{0} · appeared at {1} · {2} alive (at most {3}) · {4} births, {5} of them from a parent that carried it"),
				Name, Clock(Spread->AppearedTime), Spread->Living, Spread->Peak, Spread->Births, Spread->Inherited));
		}
		Write(ELine::Dim, LOCTEXT("NodeChance", "No living animal receives it. It can only appear by a chance mutation, then spread or vanish with those that carry it."));
	}
	if (!Node.Pressure.IsEmpty())
	{
		Write(ELine::Title, LOCTEXT("NodePressure", "Useful under"));
		Write(ELine::Body, Node.Pressure);
	}
	if (!Node.Tools.IsEmpty())
	{
		Write(ELine::Title, LOCTEXT("NodeTools", "To place in the editor"));
		for (const UEvoPowerDefinition* Tool : Node.Tools)
		{
			if (Tool) { Write(ELine::Body, FText::Format(LOCTEXT("NodeTool", "{0} · {1}"), Tool->DisplayName, Tool->Description)); }
		}
	}
	Write(ELine::Title, LOCTEXT("NodeCapacity", "Capacity of the planet"));
	Write(ELine::Body, FText::Format(bAcquired ? LOCTEXT("CapacityGiven", "{0} more individuals carried since then.") : LOCTEXT("CapacityGives", "{0} more individuals can be carried."), Node.Capacity));
	if (!bAcquired && Node.Branch == EEvoResearchBranch::Biological)
	{
		Actions.Add({ LOCTEXT("ChooseNode", "Choose this node"), TEXT("Choose"), GetSubject(), bReady });
	}
	Actions.Add({ LOCTEXT("SeeMilestones", "See the milestones"), TEXT("Milestones") });
}

void UEvoBookWidget::ShowTree()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoResearchTree* Tree = Sim->GetResearchTree();
	if (NodeButtons.Num() != Tree->Nodes.Num() || TreeCanvas->GetChildrenCount() != Tree->Nodes.Num())
	{
		TreeCanvas->ClearChildren();
		NodeButtons.Reset();
		for (int32 I = 0; I < Tree->Nodes.Num(); ++I)
		{
			auto* Tile = CreateWidget<UEvoChoiceButtonWidget>(this, EntryClass);
			Tile->Setup(I, Tree->Nodes[I].DisplayName, Tree->Nodes[I].Description);
			Tile->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleEntry);
			UCanvasPanelSlot* Place = TreeCanvas->AddChildToCanvas(Tile);
			Place->SetPosition(FVector2D(Tree->Nodes[I].Position.X * ColumnStep, Tree->Nodes[I].Position.Y * RowStep));
			Place->SetSize(FVector2D(NodeWidth, NodeHeight));
			NodeButtons.Add(Tile);
		}
	}
	const FEvoResearchState& State = Sim->GetResearch();
	for (int32 I = 0; I < Tree->Nodes.Num(); ++I)
	{
		const FEvoResearchNode& Node = Tree->Nodes[I];
		const bool bAcquired = State.Nodes.Contains(Node.Id);
		bool bReachable = Node.Branch == EEvoResearchBranch::Biological;
		for (const FName Needed : Node.Requires) { bReachable &= State.Nodes.Contains(Needed); }
		for (const FEvoTraitRequirement& Need : Node.Traits) { bReachable = bReachable && Sim->CountTraitCarriers(Need.Trait, Need.Minimum) >= Need.Individuals; }
		const bool bReady = !bAcquired && Sim->CanChooseNode(Node.Id);
		UEvoChoiceButtonWidget* Tile = NodeButtons[I];
		// Read without colours too: a mark tells acquired, ready to choose, next and locked nodes apart.
		Tile->SetCaption(bAcquired ? FText::Format(LOCTEXT("MarkAcquired", "• {0}"), Node.DisplayName) : bReady ? FText::Format(LOCTEXT("MarkReady", "+ {0}"), Node.DisplayName)
			: bReachable ? Node.DisplayName : FText::Format(LOCTEXT("MarkLocked", "({0})"), Node.DisplayName));
		if (I == GetSubject()) { Tile->SetTone(FLinearColor(0.35f, 0.85f, 0.75f), FLinearColor(0.01f, 0.04f, 0.06f)); }
		else if (bAcquired) { Tile->SetTone(FLinearColor(0.022f, 0.22f, 0.17f), FLinearColor::White); }
		else if (bReady) { Tile->SetTone(FLinearColor(0.75f, 0.50f, 0.10f), FLinearColor(0.02f, 0.02f, 0.01f)); }
		else if (bReachable) { Tile->SetTone(FLinearColor(0.07f, 0.14f, 0.15f), FLinearColor(1.f, 0.9f, 0.65f)); }
		else { Tile->SetTone(FLinearColor(0.018f, 0.045f, 0.047f), FLinearColor(0.50f, 0.58f, 0.56f)); }
	}
}

#undef LOCTEXT_NAMESPACE
