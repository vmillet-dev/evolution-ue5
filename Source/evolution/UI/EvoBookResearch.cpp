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
#include "Components/SizeBox.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "EvoBook"

namespace
{
	constexpr float NodeWidth = 182.f, NodeHeight = 35.f, ColumnStep = 214.f, RowStep = 42.f;
	/** Free edge around the tree, and distance covered by a notch of the wheel. */
	constexpr float TreeMargin = 6.f, WheelStep = 84.f;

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
	else if (Command == TEXT("Genes")) { ShowGenes(); }
	else if (AEvoPlayerController* Controller = GetEvoController())
	{
		if (Command == TEXT("Place")) { Close(); Controller->FocusCell(Value); }
		else if (Command == TEXT("Follow")) { Close(); Controller->FollowCreature(Value); }
		else if (Command == TEXT("Ancestors") && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowLineage(Value); }
		else if (Command == TEXT("Compare") && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowComparison(Value); }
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
	Write(ELine::Dim, LOCTEXT("TreeHelp", "The tree is larger than its frame: drag it, or turn the wheel (with Shift: sideways)."));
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
		TreeSize = FVector2D::ZeroVector;
		for (int32 I = 0; I < Tree->Nodes.Num(); ++I)
		{
			auto* Tile = CreateWidget<UEvoChoiceButtonWidget>(this, EntryClass);
			Tile->Setup(I, Tree->Nodes[I].DisplayName, Tree->Nodes[I].Description);
			Tile->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleEntry);
			UCanvasPanelSlot* Place = TreeCanvas->AddChildToCanvas(Tile);
			const FVector2D Corner(TreeMargin + Tree->Nodes[I].Position.X * ColumnStep, TreeMargin + Tree->Nodes[I].Position.Y * RowStep);
			Place->SetPosition(Corner);
			Place->SetSize(FVector2D(NodeWidth, NodeHeight));
			TreeSize = FVector2D::Max(TreeSize, Corner + FVector2D(NodeWidth + TreeMargin, NodeHeight + TreeMargin));
			NodeButtons.Add(Tile);
		}
		if (auto* Whole = Cast<UCanvasPanelSlot>(TreeCanvas->Slot)) { Whole->SetSize(TreeSize); }
		ScrollTree(TreeOffset);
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

// ------------------------------------------------------------------------------------------------
// Moving in the tree

FVector2D UEvoBookWidget::GetTreeFrameSize() const { return FVector2D(TreeFrame->GetWidthOverride(), TreeFrame->GetHeightOverride()); }

void UEvoBookWidget::ScrollTree(const FVector2D& Offset)
{
	const FVector2D Room = TreeSize - GetTreeFrameSize();
	TreeOffset = FVector2D(FMath::Clamp(Offset.X, 0., FMath::Max(Room.X, 0.)), FMath::Clamp(Offset.Y, 0., FMath::Max(Room.Y, 0.)));
	if (auto* Whole = Cast<UCanvasPanelSlot>(TreeCanvas->Slot)) { Whole->SetPosition(-TreeOffset); }
}

void UEvoBookWidget::RevealNode(int32 Node)
{
	const auto* Place = NodeButtons.IsValidIndex(Node) ? Cast<UCanvasPanelSlot>(NodeButtons[Node]->Slot) : nullptr;
	if (!Place) { return; }
	// The shortest move that shows it whole.
	const FVector2D Start = Place->GetPosition() - FVector2D(TreeMargin), End = Place->GetPosition() + Place->GetSize() + FVector2D(TreeMargin) - GetTreeFrameSize();
	ScrollTree(FVector2D(FMath::Clamp(TreeOffset.X, End.X, Start.X), FMath::Clamp(TreeOffset.Y, End.Y, Start.Y)));
}

bool UEvoBookWidget::IsNodeInFrame(int32 Node) const
{
	const auto* Place = NodeButtons.IsValidIndex(Node) ? Cast<UCanvasPanelSlot>(NodeButtons[Node]->Slot) : nullptr;
	const auto* Whole = Cast<UCanvasPanelSlot>(TreeCanvas->Slot);
	if (!Place || !Whole) { return false; }
	const FVector2D Start = Whole->GetPosition() + Place->GetPosition(), End = Start + Place->GetSize(), Frame = GetTreeFrameSize();
	return Start.X >= 0. && Start.Y >= 0. && End.X <= Frame.X && End.Y <= Frame.Y;
}

bool UEvoBookWidget::IsOnTree(const FVector2D& ScreenPoint, bool bBetweenNodes) const
{
	if (!IsOpen() || !TreeFrame->IsVisible() || !TreeFrame->GetCachedGeometry().IsUnderLocation(ScreenPoint)) { return false; }
	return !bBetweenNodes || !NodeButtons.ContainsByPredicate([&ScreenPoint](const UEvoChoiceButtonWidget* Node) { return Node->GetCachedGeometry().IsUnderLocation(ScreenPoint); });
}

FReply UEvoBookWidget::NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!IsOnTree(Event.GetScreenSpacePosition(), false)) { return Super::NativeOnMouseWheel(Geometry, Event); }
	const double Step = -Event.GetWheelDelta() * WheelStep;
	ScrollTree(TreeOffset + (Event.IsShiftDown() ? FVector2D(Step, 0.) : FVector2D(0., Step)));
	return FReply::Handled();
}

FReply UEvoBookWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// The left button chooses a node; between the nodes, or with another button, it takes hold of the tree.
	if (!IsOnTree(Event.GetScreenSpacePosition(), Event.GetEffectingButton() == EKeys::LeftMouseButton)) { return Super::NativeOnMouseButtonDown(Geometry, Event); }
	bDragging = true;
	DragPoint = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	DragOffset = TreeOffset;
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UEvoBookWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bDragging) { return Super::NativeOnMouseMove(Geometry, Event); }
	ScrollTree(DragOffset + DragPoint - FVector2D(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())));
	return FReply::Handled();
}

FReply UEvoBookWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bDragging) { return Super::NativeOnMouseButtonUp(Geometry, Event); }
	bDragging = false;
	return FReply::Handled().ReleaseMouseCapture();
}

void UEvoBookWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	bDragging = false;
	Super::NativeOnMouseCaptureLost(Event);
}

FCursorReply UEvoBookWidget::NativeOnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (bDragging) { return FCursorReply::Cursor(EMouseCursor::GrabHandClosed); }
	return IsOnTree(Event.GetScreenSpacePosition(), true) ? FCursorReply::Cursor(EMouseCursor::GrabHand) : Super::NativeOnCursorQuery(Geometry, Event);
}

void UEvoBookWidget::PaintTree(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32& Z) const
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const FPaintGeometry Paint = Geometry.ToPaintGeometry();
	auto Local = [this](const FGeometry& Box, const FVector2D& Point) { return GetCachedGeometry().AbsoluteToLocal(Box.LocalToAbsolute(Point)); };
	Elements.PushClip(FSlateClippingZone(TreeFrame->GetPaintSpaceGeometry()));
	// Links from each node to those that need it.
	const TArray<FEvoResearchNode>& Nodes = Sim->GetResearchTree()->Nodes;
	for (int32 I = 0; I < Nodes.Num(); ++I)
	{
		for (const FName Needed : Nodes[I].Requires)
		{
			const int32 From = Nodes.IndexOfByPredicate([Needed](const FEvoResearchNode& N) { return N.Id == Needed; });
			if (From == INDEX_NONE) { continue; }
			const FGeometry& A = NodeButtons[From]->GetCachedGeometry();
			const FGeometry& B = NodeButtons[I]->GetCachedGeometry();
			const FVector2D Start = Local(A, FVector2D(A.GetLocalSize().X, A.GetLocalSize().Y * 0.5)), End = Local(B, FVector2D(0., B.GetLocalSize().Y * 0.5));
			const bool bOpen = Sim->GetResearch().Nodes.Contains(Needed);
			// A link over several columns runs between two rows, never across the nodes in its way.
			const double Out = Start.X + 10., In = End.X - 10., Lane = Nodes[I].Position.X - Nodes[From].Position.X > 1 ? Start.Y + A.GetLocalSize().Y * 0.5 * (Local(A, FVector2D(0., 1.)).Y - Local(A, FVector2D::ZeroVector).Y) + 3. : End.Y;
			const TArray<FVector2D> Points = { Start, FVector2D(Out, Start.Y), FVector2D(Out, Lane), FVector2D(In, Lane), FVector2D(In, End.Y), End };
			FSlateDrawElement::MakeLines(Elements, ++Z, Paint, Points, ESlateDrawEffect::None, bOpen ? FLinearColor(0.37f, 0.95f, 0.70f) : FLinearColor(0.35f, 0.45f, 0.43f), true, bOpen ? 2.5f : 1.5f);
		}
	}
	// Where the frame stands in the tree: a thin mark along the right and bottom edges.
	const FGeometry& Frame = TreeFrame->GetCachedGeometry();
	const FVector2D Size = Frame.GetLocalSize();
	auto Mark = [&](const FVector2D& From, const FVector2D& To)
	{
		const FVector2D Corner = Local(Frame, From);
		FSlateDrawElement::MakeBox(Elements, ++Z, Geometry.ToPaintGeometry(FVector2f(Local(Frame, To) - Corner), FSlateLayoutTransform(FVector2f(Corner))), FCoreStyle::Get().GetBrush("GenericWhiteBox"), ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.4f));
	};
	if (TreeSize.X > Size.X && Size.X > 0.) { Mark(FVector2D(Size.X * TreeOffset.X / TreeSize.X, Size.Y - 3.), FVector2D(Size.X * (TreeOffset.X + Size.X) / TreeSize.X, Size.Y)); }
	if (TreeSize.Y > Size.Y && Size.Y > 0.) { Mark(FVector2D(Size.X - 3., Size.Y * TreeOffset.Y / TreeSize.Y), FVector2D(Size.X, Size.Y * (TreeOffset.Y + Size.Y) / TreeSize.Y)); }
	Elements.PopClip();
}

#undef LOCTEXT_NAMESPACE
