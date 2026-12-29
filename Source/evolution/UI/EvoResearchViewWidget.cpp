// Evolution — the research of life.

#include "UI/EvoResearchViewWidget.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoGrove.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoResearchNodeWidget.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoResearchWords"

namespace EvoResearchLayout
{
	constexpr float First = 166.f, Step = 160.f, RowStep = 117.f, TopRow = 206.f, LimbGap = 55.f, Horizon = 960.f;

	static void Curve(TArray<FVector2f>& Out, const FVector2f& A, const FVector2f& B, const FVector2f& C, int32 Pieces)
	{
		const FVector2f From = Out.Last();
		for (int32 I = 1; I <= Pieces; ++I)
		{
			const float T = float(I) / Pieces, U = 1.f - T;
			Out.Add(U * U * U * From + 3.f * U * U * T * A + 3.f * U * T * T * B + T * T * T * C);
		}
	}
}

void UEvoResearchViewWidget::NativeConstruct()
{
	FollowParent();
	ChooseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleChoose);
	CloseCard->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCloseCard);
	if (auto* Light = Cast<UImage>(GetWidgetFromName(TEXT("CardLight"))))
	{
		// The same light as behind a portrait: from above.
		const FVector2f Stops[] = { { 0.f, 0.9f }, { 0.75f, 0.25f }, { 1.f, 0.f } };
		FSlateBrush Brush;
		Brush.SetResourceObject(UEvoPageWidget::MakeFade(UEvoUIStyle::Get().PortraitLight, Stops));
		Light->SetBrush(Brush);
	}
	Super::NativeConstruct();
}

const FEvoResearchNode* UEvoResearchViewWidget::Find(int32 Index) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoResearchTree* Tree = Simulation && Simulation->HasWorld() ? Simulation->GetResearchTree() : nullptr;
	return Tree && Tree->Nodes.IsValidIndex(Index) ? &Tree->Nodes[Index] : nullptr;
}

void UEvoResearchViewWidget::ShowEntry(int32 Entry)
{
	if (Entry != INDEX_NONE && !Find(Entry)) { return; }
	Chosen = Entry;
	bCard = Entry != INDEX_NONE;
	Clock = 0.;
	Woven = 0;
}

void UEvoResearchViewWidget::OnEntered()
{
	Clock = 0.;
	Woven = 0;
	bCard = false;
	// The page opens on what was looked at before; when a choice waits, on the idea that would serve the most here.
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (Simulation && Simulation->GetSetup().GameId != Game) { Game = Simulation->GetSetup().GameId; Chosen = INDEX_NONE; Carriers.Reset(); }
	const FEvoResearchNode* Before = Find(Chosen);
	if (!Before || (Simulation->GetResearch().Choices > 0 && Simulation->GetResearch().Nodes.Contains(Before->Id))) { if (const int32 Best = FindBest(); Best != INDEX_NONE) { Chosen = Best; } }
}

int32 UEvoResearchViewWidget::FindBest() const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoResearchTree* Tree = Simulation && Simulation->HasWorld() ? Simulation->GetResearchTree() : nullptr;
	if (!Tree) { return INDEX_NONE; }
	FEvoReasonReader& Counts = const_cast<FEvoReasonReader&>(Reader);
	const TArray<int32> Ideas = EvoResearchTell::GetIdeas(*Simulation, Counts, 1);
	if (!Ideas.IsEmpty()) { return Ideas[0]; }
	int32 Best = INDEX_NONE;
	float Most = -1.f;
	for (int32 I = 0; I < Tree->Nodes.Num(); ++I)
	{
		const EEvoNodeState State = EvoResearchTell::GetState(*Simulation, Tree->Nodes[I]);
		if (Tree->Nodes[I].Branch != EEvoResearchBranch::Biological || State == EEvoNodeState::Later) { continue; }
		const TArray<FEvoReasonReading> Reasons = Counts.Read(*Simulation, Tree->Nodes[I]);
		const float Weight = (State == EEvoNodeState::Possible ? 10.f : 0.f) + (Reasons.IsEmpty() ? 0.f : Reasons[0].Weight);
		if (Weight > Most) { Most = Weight; Best = I; }
	}
	return Best;
}

bool UEvoResearchViewWidget::GoBack()
{
	if (!bCard || !IsNarrow()) { return false; }
	HandleCloseCard();
	return true;
}

void UEvoResearchViewWidget::HandleCloseCard()
{
	bCard = false;
	Woven = 0;
	RefreshNow();
}

void UEvoResearchViewWidget::HandleNode(int32 Node)
{
	const bool bSame = Node == Chosen && (bCard || !IsNarrow());
	if (bSame && IsNarrow()) { HandleCloseCard(); return; }
	ShowEntry(Node);
	RefreshNow();
}

void UEvoResearchViewWidget::HandleChoose()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoResearchNode* Node = Find(Chosen);
	if (!Node || !Simulation) { return; }
	if (EvoResearchTell::GetState(*Simulation, *Node) == EEvoNodeState::Open) { RunAction(TEXT("Take"), Chosen); }
	else { RunAction(TEXT("Choose"), Chosen); }
}

void UEvoResearchViewWidget::RunAction(FName Command, int32 Value)
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const FEvoResearchNode* Node = Find(Value);
	if (!Simulation || !Node) { return; }
	if (Command == TEXT("Choose") && Simulation->ChooseNode(Node->Id))
	{
		// Its fibre rises from the ground.
		ShowEntry(Value);
		Growing = Value;
		Grown = 0.f;
		RefreshNow();
	}
	else if (Command == TEXT("Take"))
	{
		AEvoPlayerController* Controller = GetEvoController();
		const int32 Tool = EvoResearchTell::FindTool(this, *Node);
		if (Controller && Controller->GetHUDWidget() && Tool != INDEX_NONE) { Controller->GetHUDWidget()->TakeTool(Tool); }
	}
}

FText UEvoResearchViewWidget::GetSummary() const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld() || !Simulation->GetResearchTree()) { return FText::GetEmpty(); }
	const FEvoResearchState& State = Simulation->GetResearch();
	if (!State.bActive) { return LOCTEXT("SummaryFree", "Free evolution: everything is possible"); }
	if (State.MaxChoices > 0) { return FText::Format(LOCTEXT("SummaryChallenge", "{0} of {1} choices made"), State.ChoicesMade, State.MaxChoices); }
	int32 Open, All, Found, AllFound;
	EvoResearchTell::CountOpen(*Simulation, Open, All, Found, AllFound);
	return IsNarrow() ? FText::Format(LOCTEXT("SummaryShort", "{0} of {1}"), Open, All) : FText::Format(LOCTEXT("Summary", "{0} nodes of {1}, {2} discoveries of {3}"), Open, All, Found, AllFound);
}

// ------------------------------------------------------------------------------------------------ Reading

void UEvoResearchViewWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld() || !Simulation->GetResearchTree()) { return; }
	if (Nodes.Num() != Simulation->GetResearchTree()->Nodes.Num()) { MakeNodes(); }
	ReadNodes();
	ReadNext();
	ReadCard();
}

void UEvoResearchViewWidget::MakeNodes()
{
	const UEvoResearchTree* Tree = GetSimulation()->GetResearchTree();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	NodeCanvas->ClearChildren();
	Nodes.Reset();
	Spots.Reset();
	LastWidth = 0.f;
	if (!NodeClass) { return; }
	Spots.SetNum(Tree->Nodes.Num());
	// Those that say their place, then the others: on the first free one of their limb, after what they need.
	TMap<EEvoResearchLimb, TSet<FIntPoint>> Taken;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (int32 I = 0; I < Tree->Nodes.Num(); ++I)
		{
			const FEvoResearchNode& Node = Tree->Nodes[I];
			const EEvoResearchLimb Limb = EvoResearchTell::GetLimb(Node);
			TSet<FIntPoint>& Used = Taken.FindOrAdd(Limb);
			const bool bSays = Node.Place.X >= 0 && Node.Place.Y >= 0;
			if (Pass == 0 && (!bSays || Used.Contains(Node.Place))) { continue; }
			if (Pass == 1 && Spots[I].Limb != EEvoResearchLimb::Auto) { continue; }
			FIntPoint At = Node.Place;
			if (Pass == 1)
			{
				int32 From = 0;
				for (const FName Needed : Node.Requires) { const int32 Up = Tree->Nodes.IndexOfByPredicate([Needed](const FEvoResearchNode& N) { return N.Id == Needed; }); if (Spots.IsValidIndex(Up) && Spots[Up].Limb == Limb) { From = FMath::Max(From, Spots[Up].Place.X + 1); } }
				const bool bLine = Limb == EEvoResearchLimb::Horizon;
				At = FIntPoint(From, 0);
				while (Used.Contains(At)) { if (bLine) { ++At.X; } else if (++At.Y >= 4) { At.Y = 0; ++At.X; } }
			}
			Used.Add(At);
			Spots[I].Limb = Limb;
			Spots[I].Place = At;
		}
	}
	for (int32 I = 0; I < Tree->Nodes.Num(); ++I)
	{
		auto* One = CreateWidget<UEvoResearchNodeWidget>(this, NodeClass);
		One->Setup(I, EvoResearchTell::GetName(Tree->Nodes[I]), Style.FindSign(Tree->Nodes[I].Sign), Spots[I].Limb == EEvoResearchLimb::Horizon);
		One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleNode);
		UCanvasPanelSlot* Slot_ = NodeCanvas->AddChildToCanvas(One);
		Slot_->SetAutoSize(true);
		Slot_->SetAlignment(FVector2D(0.5, 0.));
		Nodes.Add(One);
	}
}

void UEvoResearchViewWidget::ReadNodes()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoResearchTree* Tree = Simulation->GetResearchTree();
	const double Now = FPlatformTime::Seconds();
	const bool bCount = Now - Clock > 1.;
	if (bCount) { Clock = Now; }
	const bool bActive = Simulation->IsResearchActive();
	uint32 Print = GetTypeHash(Chosen) ^ GetTypeHash(Growing);
	TArray<FEvoAimLine> Dotted;
	for (int32 I = 0; I < Nodes.Num(); ++I)
	{
		const FEvoResearchNode& Node = Tree->Nodes[I];
		// Whether a node can be chosen reads every animal: once a second.
		const EEvoNodeState State = bCount ? EvoResearchTell::GetState(*Simulation, Node) : Nodes[I]->GetState();
		if (bCount && bActive && State == EEvoNodeState::Open)
		{
			int32& Carrier = Carriers.FindOrAdd(I, INDEX_NONE);
			Carrier = EvoResearchTell::FindCarrier(*Simulation, Node, Carrier);
		}
		const int32* Carrier = Carriers.Find(I);
		Nodes[I]->SetLook(State, I == Chosen && (bCard || !IsNarrow()), Carrier ? *Carrier : INDEX_NONE);
		Print = HashCombine(Print, uint32(State) + I * 8u);
		if (State == EEvoNodeState::Possible && !Nodes[I]->IsHorizon() && Nodes[I]->GetVisibility() != ESlateVisibility::Hidden && !(I == Chosen && (bCard || !IsNarrow())))
		{
			FEvoAimLine& Rim = Dotted.AddDefaulted_GetRef();
			for (int32 K = 0; K <= 40; ++K) { Rim.Points.Add(Spots[I].Centre + 35.f * FVector2f(FMath::Cos(UE_TWO_PI * K / 40.f), FMath::Sin(UE_TWO_PI * K / 40.f))); }
			Rim.Colour = UEvoUIStyle::Get().Quiet;
			Rim.Thickness = 1.5f;
			Rim.Dash = Rim.Gap = 4.f;
		}
	}
	Rims->SetLines(MoveTemp(Dotted));
	if (Print != Woven || Grown < 1.f) { Woven = Print; WeaveFibres(); }

	// ---- The horizon: what it offers, and how the next thing is found
	const FEvoResearchNode* Told = nullptr;
	if (const FEvoResearchNode* Node = Find(Chosen); Node && Node->Branch != EEvoResearchBranch::Biological) { Told = Node; }
	for (int32 I = 0; I < Nodes.Num() && !Told; ++I) { if (Nodes[I]->IsHorizon() && Nodes[I]->GetState() != EEvoNodeState::Open) { Told = &Tree->Nodes[I]; } }
	const FText Head = LOCTEXT("Horizon", "What the planet offers.");
	const bool bHow = Told && bActive && !Simulation->GetResearch().Nodes.Contains(Told->Id);
	SetText(HorizonText, bHow ? FText::Format(LOCTEXT("HorizonNext", "{0} {1}: {2}"), Head, EvoResearchTell::GetName(*Told), EvoTell::Small(Told->Discovery.Sentence)) : Head);
}

void UEvoResearchViewWidget::ReadCard()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoResearchNode* Node = Find(Chosen);
	const bool bShown = Node && (!IsNarrow() || bCard);
	CardBox->SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	Why.Reset();
	if (!bShown) { return; }
	auto Show = [](UWidget* Widget, bool bVisible) { if (Widget) { Widget->SetVisibility(!bVisible ? ESlateVisibility::Collapsed : Widget->IsA<UButton>() ? ESlateVisibility::Visible : ESlateVisibility::SelfHitTestInvisible); } };
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FEvoResearchState& Research = Simulation->GetResearch();
	const EEvoNodeState State = Nodes.IsValidIndex(Chosen) ? Nodes[Chosen]->GetState() : EEvoNodeState::Later;
	const bool bDiscovery = Node->Branch != EEvoResearchBranch::Biological, bFree = !Research.bActive;
	const int32* Carrier = Carriers.Find(Chosen);
	const bool bAnimal = Carrier && *Carrier != INDEX_NONE;
	Show(CloseCard, IsNarrow());
	if (bAnimal) { CardFigure->ShowCreature(*Carrier); } else { CardFigure->ShowNothing(); }
	CardSign->SetBrushFromTexture(Style.FindSign(Node->Sign));
	CardSign->SetDesiredSizeOverride(FVector2D(96.));
	Show(CardSign, !bAnimal);
	SetText(CardName, Node->DisplayName);
	SetText(CardBrief, EvoResearchTell::GetBrief(*Node));

	struct FRow { FText Text; FName Sign; };
	TArray<FRow> Rows;
	FText Title, Note, Button;
	bool bChoose = false;
	Why = Reader.Read(*Simulation, *Node);
	auto Useful = [&]
	{
		if (!Why.IsEmpty())
		{
			Title = LOCTEXT("UsefulHere", "Useful here, today");
			for (int32 I = 0; I < FMath::Min(Why.Num(), 2); ++I) { Rows.Add({ Why[I].Text, Why[I].Sign }); }
		}
		else if (!Node->Pressure.IsEmpty()) { Title = LOCTEXT("UsefulAgainst", "Useful against"); Rows.Add({ Node->Pressure, NAME_None }); }
	};
	const FText Room = Node->Capacity > 0 && !bFree ? FText::Format(LOCTEXT("Room", "The planet will carry {0} more animals."), Node->Capacity) : FText::GetEmpty();
	const FText Chance = EvoResearchTell::GetTraits(*Node).IsEmpty() && Node->BodyOperations.IsEmpty() ? FText::GetEmpty() : LOCTEXT("Chance", "Newborns may have it, by chance.");
	const int32 Tool = EvoResearchTell::FindTool(this, *Node);
	auto Join = [](const FText& A, const FText& B) { return A.IsEmpty() ? B : B.IsEmpty() ? A : FText::Format(LOCTEXT("TwoSentences", "{0} {1}"), A, B); };
	if (State == EEvoNodeState::Open)
	{
		if (bFree) { Useful(); Note = LOCTEXT("FreeNote", "Everything is possible here from the first day. The records of this game are compared apart."); }
		else
		{
			const int32 Order = Research.Nodes.IndexOfByKey(Node->Id);
			const int32 Minute = Research.NodeTimes.IsValidIndex(Order) ? FMath::FloorToInt(Research.NodeTimes[Order] / 60.f) : 0;
			Title = FText::Format(bDiscovery ? LOCTEXT("FoundAt", "Found at minute {0}") : LOCTEXT("OpenAt", "Open since minute {0}"), Minute);
			for (const FName Trait : EvoResearchTell::GetTraits(*Node))
			{
				const FEvoTraitSpread* Spread = Research.Traits.FindByPredicate([Trait](const FEvoTraitSpread& T) { return T.Trait == Trait; });
				if (!Spread || Rows.Num() >= 2) { continue; }
				const FText Name = Simulation->GetGenomeConfig()->GetTraitLabel(Trait);
				Rows.Add({ Spread->AppearedTime < 0.f ? FText::Format(LOCTEXT("NotYet", "{0}: nobody has it yet"), Name)
					: FText::Format(LOCTEXT("Spread", "{0}: {1} alive, {2} at most. {3} births since minute {4}, {5} from a parent that had it."), Name, FText::AsNumber(Spread->Living), FText::AsNumber(Spread->Peak), FText::AsNumber(Spread->Births), FMath::FloorToInt(Spread->AppearedTime / 60.f), FText::AsNumber(Spread->Inherited)), NAME_None });
			}
			if (Rows.IsEmpty() && Node->BodyOperations.Contains(EEvoBodyOperation::Terminal))
			{
				const int32 Number = EvoResearchTell::CountHands(*Simulation);
				Rows.Add({ Number > 0 ? FText::Format(LOCTEXT("HaveIt", "{0} {0}|plural(one=animal has it,other=animals have it)"), Number) : LOCTEXT("NobodyYet", "Nobody has it yet"), NAME_None });
			}
			Note = Node->Capacity > 0 ? FText::Format(LOCTEXT("RoomSince", "The planet has carried {0} more animals since then."), Node->Capacity) : FText::GetEmpty();
		}
		if (Tool != INDEX_NONE) { Button = FText::Format(LOCTEXT("TakeTool", "Take the tool: {0}"), GetPowers()->GetAvailablePowers()[Tool]->DisplayName); bChoose = true; }
	}
	else if (bDiscovery)
	{
		Title = LOCTEXT("ToFind", "To find it");
		Rows.Add({ Node->Discovery.Sentence, NAME_None });
		if (Node->Discovery.Objectives > 0) { Rows.Add({ FText::Format(LOCTEXT("GoalsDone", "{0} {0}|plural(one=goal,other=goals) reached of {1}"), Research.ObjectivesDone, Node->Discovery.Objectives), TEXT("Check") }); }
		Note = Room;
	}
	else
	{
		Useful();
		Note = Join(Chance, Room);
		FText Reason;
		bChoose = Simulation->CanChooseNode(Node->Id, &Reason);
		if (bChoose) { Button = LOCTEXT("OpenNode", "Open this node"); }
		else if (State == EEvoNodeState::Later) { Note = Join(FText::Format(LOCTEXT("MissingFirst", "Not yet. {0}."), EvoResearchTell::GetMissing(*Simulation, *Node)), Room); }
		else if (Research.MaxChoices > 0 && Research.ChoicesMade >= Research.MaxChoices) { Note = LOCTEXT("NoMoreChoices", "This challenge allows no more choices."); }
		else
		{
			const TArray<FEvoNextMilestone> Next = EvoResearchTell::GetNext(*Simulation, 1);
			if (!Next.IsEmpty()) { Note = Join(FText::Format(LOCTEXT("AtNext", "At the next milestone: {0}."), Next[0].Wanted), Room); }
		}
	}
	SetText(WhyTitle, Title);
	Show(WhyTitle, !Title.IsEmpty());
	for (int32 I = 0; I < 2; ++I)
	{
		const bool bRow = Rows.IsValidIndex(I);
		Show(GetWidgetFromName(*FString::Printf(TEXT("WhyRow%d"), I)), bRow);
		if (!bRow) { continue; }
		SetText(Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("WhyText%d"), I))), Rows[I].Text);
		auto* Image = Cast<UImage>(GetWidgetFromName(*FString::Printf(TEXT("WhySign%d"), I)));
		UTexture2D* Sign = Style.FindSign(Rows[I].Sign);
		Show(GetWidgetFromName(*FString::Printf(TEXT("WhyFrame%d"), I)), Sign != nullptr);
		if (Image && Sign) { Image->SetBrushFromTexture(Sign); Image->SetDesiredSizeOverride(FVector2D(32.)); }
	}
	const FText Price = State == EEvoNodeState::Open && !bFree ? FText::GetEmpty() : EvoResearchTell::GetPrice(*Simulation, *Node);
	SetText(PriceText, Price);
	Show(PriceRow, !Price.IsEmpty() && !bDiscovery);
	SetText(ChooseText, Button);
	Show(ChooseButton->GetParent(), !Button.IsEmpty());
	ChooseButton->SetIsEnabled(bChoose);
	SetText(CardNote, Note);
	Show(CardNote, !Note.IsEmpty());
}

void UEvoResearchViewWidget::ReadNext()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoResearchState& State = Simulation->GetResearch();
	const bool bCovered = IsNarrow() && bCard && Spots.IsValidIndex(Chosen) && Spots[Chosen].Centre.X <= 0.5f * LastWidth;
	NextBox->SetVisibility(State.bActive && !bCovered ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!State.bActive) { return; }
	const TArray<FEvoNextMilestone> Next = EvoResearchTell::GetNext(*Simulation, 2);
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	SetText(NextTitle, State.Choices > 0 ? FText::Format(LOCTEXT("ChoicesWait", "{0} {0}|plural(one=choice waits,other=choices wait)"), State.Choices) : LOCTEXT("NextNode", "Next node"));
	NextTitle->SetColorAndOpacity(FSlateColor(State.Choices > 0 ? Style.Glacier : Style.Ivory));
	for (int32 I = 0; I < 2; ++I)
	{
		UWidget* Row = GetWidgetFromName(*FString::Printf(TEXT("NextRow%d"), I));
		const bool bRow = Next.IsValidIndex(I);
		Row->SetVisibility(bRow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (!bRow) { continue; }
		SetText(Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("NextText%d"), I))), Next[I].Wanted);
		SetText(Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("NextNumber%d"), I))), Next[I].Held.IsEmpty() ? Next[I].Now : Next[I].Held);
		if (auto* Bar = Cast<UEvoTrack>(GetWidgetFromName(*FString::Printf(TEXT("NextBar%d"), I)))) { Bar->SetValue(FMath::Min(Next[I].Share, 1.f)); }
	}
	SetText(NextNote, Next.IsEmpty() ? LOCTEXT("AllReached", "Every milestone has been reached. The records go on.") : FText::GetEmpty());
	NextNote->SetVisibility(Next.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

// ------------------------------------------------------------------------------------------------ Drawing

void UEvoResearchViewWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	const float Width = float(Geometry.GetLocalSize().X);
	if (Width <= 1.f || Nodes.IsEmpty()) { return; }
	const float Tall = float(NextBox->GetDesiredSize().Y), Card = CardBox->IsVisible() ? float(GetWidgetFromName(TEXT("CardWords"))->GetDesiredSize().Y) : CardHeight;
	if (Width != LastWidth || FMath::Abs(Tall - NextHeight) > 0.5f || FMath::Abs(Card - CardHeight) > 0.5f) { NextHeight = Tall; CardHeight = Card; Place(Width); }
	if (Grown < 1.f) { Grown = FMath::Min(1.f, Grown + InDeltaTime / 0.6f); WeaveFibres(); if (Grown >= 1.f) { Growing = INDEX_NONE; } }
}

void UEvoResearchViewWidget::Place(float Width)
{
	using namespace EvoResearchLayout;
	const bool bTurned = Width != LastWidth;
	LastWidth = Width;
	// The card stands on the right of a wide screen; the tree keeps the middle of what is left.
	const float Axis = Width >= 1900.f ? 722.f + FMath::Max(0.f, 0.5f * (Width - 1910.f)) : 722.f + 0.5f * (Width - 1440.f);
	Grove->SetAxis(Axis);
	auto Rows = [this](EEvoResearchLimb Limb) { int32 Number = 0; for (const FSpot& S : Spots) { if (S.Limb == Limb) { Number = FMath::Max(Number, S.Place.Y + 1); } } return Number; };
	int32 OnHorizon = 0;
	for (const FSpot& S : Spots) { OnHorizon += S.Limb == EEvoResearchLimb::Horizon; }
	const int32 OnLeft = OnHorizon / 2;
	// A limb with more rows brings them closer together: the whole tree always stands above the horizon.
	auto Side = [&](EEvoResearchLimb Upper, EEvoResearchLimb Lower, float& OutStep, float& OutLower)
	{
		const int32 Above = FMath::Max(3, Rows(Upper)), Below = FMath::Max(2, Rows(Lower));
		OutStep = FMath::Min(RowStep, (4.f * RowStep) / (Above + Below - 1));
		OutLower = TopRow + Above * OutStep + LimbGap;
	};
	float LeftStep, LeftLower, RightStep, RightLower;
	Side(EEvoResearchLimb::Feed, EEvoResearchLimb::Protect, LeftStep, LeftLower);
	Side(EEvoResearchLimb::Explore, EEvoResearchLimb::Shape, RightStep, RightLower);
	for (int32 I = 0; I < Spots.Num(); ++I)
	{
		FSpot& S = Spots[I];
		auto* Slot_ = Cast<UCanvasPanelSlot>(Nodes[I]->Slot);
		if (S.Limb == EEvoResearchLimb::Horizon)
		{
			const int32 K = S.Place.X;
			const float X = K < OnLeft ? Axis - 650.f + 472.f * K / FMath::Max(1, OnLeft - 1) : Axis + 162.f + 495.f * (K - OnLeft) / FMath::Max(1, OnHorizon - OnLeft - 1);
			S.Centre = FVector2f(X, FMath::Min(Grove->GetGround(X) + 1.f, 1004.f) + 16.f);
			Slot_->SetPosition(FVector2D(X, S.Centre.Y - 16.f));
			continue;
		}
		const bool bLeft = S.Limb == EEvoResearchLimb::Feed || S.Limb == EEvoResearchLimb::Protect, bUpper = S.Limb == EEvoResearchLimb::Feed || S.Limb == EEvoResearchLimb::Explore;
		const float Row = bUpper ? TopRow : bLeft ? LeftLower : RightLower;
		S.Centre = FVector2f(Axis + (bLeft ? -1.f : 1.f) * (First + Step * S.Place.X), Row + (bLeft ? LeftStep : RightStep) * S.Place.Y);
		Slot_->SetPosition(FVector2D(S.Centre.X, S.Centre.Y - 43.f));
	}
	for (int32 I = 0; I < 4; ++I)
	{
		auto* Title = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("LimbTitle%d"), I)));
		auto* Slot_ = Title ? Cast<UCanvasPanelSlot>(Title->Slot) : nullptr;
		if (!Slot_) { continue; }
		const bool bLeft = I < 2;
		Slot_->SetPosition(FVector2D(Axis + (bLeft ? -128.f : 128.f), (I % 2 == 0 ? TopRow : bLeft ? LeftLower : RightLower) - 88.f));
	}
	if (auto* Slot_ = Cast<UCanvasPanelSlot>(HorizonText->Slot)) { Slot_->SetPosition(FVector2D(Axis, 1040.f)); }

	// ---- The cards
	auto* Card = CastChecked<UCanvasPanelSlot>(CardBox->Slot);
	auto* Next = CastChecked<UCanvasPanelSlot>(NextBox->Slot);
	auto* NextSize = Cast<USizeBox>(NextBox);
	// The picture takes 240 pixels, less when the words need the room.
	const float Natural = CardHeight + 24.f + 240.f;
	if (!IsNarrow())
	{
		const float Under = NextBox->IsVisible() ? NextHeight + 8.f : 0.f;
		if (NextSize) { NextSize->SetWidthOverride(430.f); }
		Next->SetPosition(FVector2D(Width - 470.f, 1056.f - NextHeight));
		Card->SetPosition(FVector2D(Width - 470.f, 124.f));
		Card->SetSize(FVector2D(430.f, FMath::Min(Natural, 932.f - Under)));
	}
	else
	{
		if (NextSize) { NextSize->SetWidthOverride(296.f); }
		Next->SetPosition(FVector2D(Width - 320.f, 112.f));
		const bool bAway = Spots.IsValidIndex(Chosen) && Spots[Chosen].Centre.X > 0.5f * Width;
		Card->SetPosition(FVector2D(bAway ? 40.f : Width - 470.f, 124.f));
		Card->SetSize(FVector2D(430.f, FMath::Min(Natural, 932.f)));
	}
	if (bTurned) { Woven = 0; }
}

void UEvoResearchViewWidget::WeaveFibres()
{
	using namespace EvoResearchLayout;
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoResearchTree* Tree = Simulation ? Simulation->GetResearchTree() : nullptr;
	if (!Tree || LastWidth <= 0.f || Spots.Num() != Tree->Nodes.Num()) { return; }
	// Narrow: what stands under the card is not read any more.
	const bool bCover = IsNarrow() && bCard && Spots.IsValidIndex(Chosen);
	const float CardLeft = bCover && Spots[Chosen].Centre.X > 0.5f * LastWidth ? 40.f : LastWidth - 470.f;
	auto Covered = [&](float From, float To) { return bCover && To > CardLeft - 6.f && From < CardLeft + 436.f; };
	for (int32 I = 0; I < Nodes.Num(); ++I)
	{
		const float Half = 0.5f * FMath::Max(150.f, float(Nodes[I]->GetDesiredSize().X));
		Nodes[I]->SetVisibility(Covered(Spots[I].Centre.X - Half, Spots[I].Centre.X + Half) ? ESlateVisibility::Hidden : ESlateVisibility::SelfHitTestInvisible);
	}
	for (int32 I = 0; I < 4; ++I)
	{
		if (UWidget* Title = GetWidgetFromName(*FString::Printf(TEXT("LimbTitle%d"), I)))
		{
			const float X = Cast<UCanvasPanelSlot>(Title->Slot)->GetPosition().X, Wide = float(Title->GetDesiredSize().X);
			Title->SetVisibility(Covered(I < 2 ? X - Wide : X, I < 2 ? X : X + Wide) ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
		}
	}
	{
		const float X = Cast<UCanvasPanelSlot>(HorizonText->Slot)->GetPosition().X, Half = 0.5f * float(HorizonText->GetDesiredSize().X);
		HorizonText->SetVisibility(Covered(X - Half, X + Half) ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	}

	// ---- One lane per node. On the left from the lowest row to the highest, on the right from the highest to the lowest, the furthest first: no fibre crosses another.
	auto Parent = [&](int32 I) { for (const FName Needed : Tree->Nodes[I].Requires) { const int32 Up = Tree->Nodes.IndexOfByPredicate([Needed](const FEvoResearchNode& N) { return N.Id == Needed; }); if (Up != INDEX_NONE && Spots[Up].Limb == Spots[I].Limb && Spots[Up].Place.X < Spots[I].Place.X) { return Up; } } return int32(INDEX_NONE); };
	auto Root = [&](int32 I) { for (int32 Up = Parent(I); Up != INDEX_NONE; Up = Parent(I)) { I = Up; } return I; };
	TArray<int32> Lanes[2];
	for (int32 I = 0; I < Spots.Num(); ++I) { if (Spots[I].Limb != EEvoResearchLimb::Horizon) { Lanes[Spots[I].Limb == EEvoResearchLimb::Explore || Spots[I].Limb == EEvoResearchLimb::Shape].Add(I); } }
	const float Axis = LastWidth >= 1900.f ? 722.f + FMath::Max(0.f, 0.5f * (LastWidth - 1910.f)) : 722.f + 0.5f * (LastWidth - 1440.f);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Way = Side == 0 ? -1.f : 1.f;
		Lanes[Side].StableSort([&](int32 A, int32 B)
		{
			const float RootA = Spots[Root(A)].Centre.Y, RootB = Spots[Root(B)].Centre.Y;
			if (RootA != RootB) { return Way * RootA < Way * RootB; }
			if (Spots[A].Centre.Y != Spots[B].Centre.Y) { return Way * Spots[A].Centre.Y < Way * Spots[B].Centre.Y; }
			return FMath::Abs(Spots[A].Centre.X - Axis) > FMath::Abs(Spots[B].Centre.X - Axis);
		});
	}
	TArray<int32> Order = Lanes[0];
	Order.Append(Lanes[1]);
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	TArray<FEvoFibre> Layers[3];
	const int32 Last = FMath::Max(1, Order.Num() - 1);
	for (int32 K = 0; K < Order.Num(); ++K)
	{
		const int32 I = Order[K];
		const EEvoNodeState State = Nodes[I]->GetState();
		const bool bLit = I == Chosen && (bCard || !IsNarrow());
		TArray<int32> Chain = { I };
		for (int32 Up = Parent(I); Up != INDEX_NONE; Up = Parent(Up)) { Chain.Insert(Up, 0); }
		const FVector2f R = Spots[Chain[0]].Centre;
		const float Way = R.X < Axis ? -1.f : 1.f, Foot = Axis - 111.f + 222.f * K / Last, Lane = Axis - 48.3f + 96.6f * K / Last, Bend = FMath::Min(840.f, R.Y + 150.f);
		FEvoFibre Fibre;
		Fibre.Points = { FVector2f(Foot, Horizon) };
		Curve(Fibre.Points, FVector2f(Foot + 0.52f * (Lane - Foot), 900.f), FVector2f(Lane, 860.f), FVector2f(Lane, Bend), 10);
		Fibre.Points.Add(FVector2f(Lane, R.Y + 72.f));
		Curve(Fibre.Points, FVector2f(Lane, R.Y + 12.f), FVector2f(Lane + 30.f * Way, R.Y), FVector2f(Lane + 84.f * Way, R.Y), 12);
		Fibre.Points.Add(R);
		for (int32 C = 1; C < Chain.Num(); ++C)
		{
			const FVector2f A = Spots[Chain[C - 1]].Centre, B = Spots[Chain[C]].Centre;
			if (FMath::IsNearlyEqual(A.Y, B.Y)) { Fibre.Points.Add(B); }
			else { Curve(Fibre.Points, FVector2f(A.X + 74.f * Way, A.Y), FVector2f(B.X - 86.f * Way, B.Y), B, 14); }
		}
		Fibre.Thickness = bLit ? 3.f : State == EEvoNodeState::Open ? 2.f : 1.3f;
		Fibre.Colour = bLit ? Style.Glacier : State == EEvoNodeState::Open ? Style.Ivory : UEvoUIStyle::WithAlpha(Style.Ivory, 0.24f);
		Fibre.Grown = I == Growing ? Grown : 1.f;
		// Under a card: nothing shows through it, it is opaque.
		Layers[bLit ? 2 : State == EEvoNodeState::Open ? 1 : 0].Add(MoveTemp(Fibre));
	}
	TArray<FEvoFibre> All = MoveTemp(Layers[0]);
	All.Append(MoveTemp(Layers[1]));
	All.Append(MoveTemp(Layers[2]));
	Grove->SetFibres(MoveTemp(All));
}

bool UEvoResearchViewWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld()) { return false; }
	if (IsUnder(NextBox, ScreenPoint) && Simulation->GetResearchTree())
	{
		const UEvoResearchTree& Tree = *Simulation->GetResearchTree();
		OutAnchor = NextBox->GetCachedGeometry();
		OutTip.Title = NextTitle->GetText();
		OutTip.Body = FText::Format(LOCTEXT("NextTip", "Each milestone gives a choice, once. What it asks for must hold together for a while, with {0} of the animals born here and species of {1} members at least: releasing animals does not reach it."), FText::AsPercent(Tree.MinNativeShare), Tree.MinMembers);
		return true;
	}
	if (CardBox->IsVisible() && IsUnder(CardBox, ScreenPoint)) { return false; }
	for (const UEvoResearchNodeWidget* One : Nodes)
	{
		const FEvoResearchNode* Node = One->GetVisibility() != ESlateVisibility::Hidden && IsUnder(One, ScreenPoint) ? Find(One->GetNode()) : nullptr;
		if (!Node || (One->GetNode() == Chosen && !IsNarrow())) { continue; }
		OutAnchor = One->GetCachedGeometry();
		OutTip.Title = Node->DisplayName;
		OutTip.Body = EvoResearchTell::GetBrief(*Node);
		const FText Missing = EvoResearchTell::GetMissing(*Simulation, *Node);
		OutTip.Note = One->GetState() == EEvoNodeState::Open ? LOCTEXT("TipOpen", "Already open") : One->GetState() == EEvoNodeState::Possible ? LOCTEXT("TipPossible", "Can be chosen at a milestone") : Missing;
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
