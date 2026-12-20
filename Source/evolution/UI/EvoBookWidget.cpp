// Evolution — the book of the planet: shared layout of its pages.

#include "UI/EvoBookWidget.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "UI/EvoPortrait.h"
#include "Core/EvoPlayerController.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Research/EvoResearchTree.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"

#define LOCTEXT_NAMESPACE "EvoBook"

void UEvoBookWidget::NativeConstruct()
{
	CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Close);
	Tabs->ClearChildren();
	const FText Labels[] = { LOCTEXT("TabResearch", "Research"), LOCTEXT("TabChronicle", "Chronicle"), LOCTEXT("TabCodex", "Codex"), LOCTEXT("TabLife", "Life sheet"), LOCTEXT("TabGame", "Game") };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Labels) && EntryClass; ++I)
	{
		auto* Tab = CreateWidget<UEvoChoiceButtonWidget>(this, EntryClass);
		Tab->Setup(I, Labels[I], FText::GetEmpty());
		Tab->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleTab);
		Tabs->AddChildToHorizontalBox(Tab)->SetPadding(FMargin(3, 0));
	}
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

bool UEvoBookWidget::IsOpen() const { return GetVisibility() != ESlateVisibility::Collapsed; }

void UEvoBookWidget::Show(EEvoBookPage InPage, int32 Subject)
{
	const bool bTurned = Page != InPage || !IsOpen() || (Subject != INDEX_NONE && Subject != Subjects[static_cast<int32>(InPage)]);
	Page = InPage;
	GameNote = FText::GetEmpty();
	if (Subject != INDEX_NONE) { Subjects[static_cast<int32>(Page)] = Subject; SpecimenShown = INDEX_NONE; }
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Refresh();
	if (bTurned) { DetailScroll->ScrollToStart(); EntryList->ScrollToStart(); }
}

void UEvoBookWidget::Close() { SetVisibility(ESlateVisibility::Collapsed); }

void UEvoBookWidget::HandleTab(int32 Index) { Show(static_cast<EEvoBookPage>(Index)); }

void UEvoBookWidget::HandleEntry(int32 Id)
{
	// In the tree, a second click on the selected node goes back to the milestones.
	int32& Current = Subjects[static_cast<int32>(Page)];
	Current = Current == Id && Page == EEvoBookPage::Research ? INDEX_NONE : Id;
	SpecimenShown = INDEX_NONE;
	Refresh();
	DetailScroll->ScrollToStart();
}

void UEvoBookWidget::HandleAction(int32 Index)
{
	if (!ShownActions.IsValidIndex(Index) || !ShownActions[Index].bEnabled) { return; }
	const FAction Action = ShownActions[Index];
	RunAction(Action.Command, Action.Value);
	if (IsOpen()) { Refresh(); }
}

void UEvoBookWidget::Refresh()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	if (!IsOpen() || !Sim || !Sim->HasWorld()) { return; }
	for (int32 I = 0; I < Tabs->GetChildrenCount(); ++I) { CastChecked<UEvoChoiceButtonWidget>(Tabs->GetChildAt(I))->SetSelected(I == static_cast<int32>(Page)); }
	Lines.Reset();
	Entries.Reset();
	Actions.Reset();
	Portraits.Reset();
	Needs.Reset();
	HeadingText = SummaryText = FText::GetEmpty();
	switch (Page)
	{
	case EEvoBookPage::Research: ReadResearch(); break;
	case EEvoBookPage::Chronicle: ReadChronicle(); break;
	case EEvoBookPage::Codex: ReadCodex(); break;
	case EEvoBookPage::Life: ReadLife(); LifeActions(); break;
	case EEvoBookPage::Game: ReadGame(); break;
	}
	SetText(Heading, HeadingText);
	SetText(Summary, SummaryText);
	const bool bTree = Page == EEvoBookPage::Research && Sim->IsResearchActive();
	TreeFrame->SetVisibility(bTree ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	ListFrame->SetVisibility(bTree || Entries.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	PortraitFrame->SetVisibility(Portraits.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (bTree) { ShowTree(); }
	ShowEntries();
	ShowNeeds();
	ShowLines();
	ShowActions();
}

FLinearColor UEvoBookWidget::LineColor(ELine Style) const
{
	switch (Style)
	{
	case ELine::Title: return FLinearColor(0.37f, 0.95f, 0.70f);
	case ELine::Dim: return FLinearColor(0.70f, 0.83f, 0.79f);
	case ELine::Accent: return FLinearColor(1.f, 0.78f, 0.35f);
	case ELine::Warning: return FLinearColor(1.f, 0.55f, 0.35f);
	case ELine::Mother: return FLinearColor(0.95f, 0.62f, 0.80f);
	case ELine::Father: return FLinearColor(0.55f, 0.78f, 1.f);
	case ELine::Mutation: return FLinearColor(0.98f, 0.86f, 0.35f);
	default: return FLinearColor(1.f, 0.976f, 0.89f);
	}
}

void UEvoBookWidget::ShowLines()
{
	const int32 Font = Sample->GetFont().Size;
	bool bSame = Lines.Num() == ShownLines.Num() && DetailBox->GetChildrenCount() == Lines.Num() && Font == ShownFont;
	for (int32 I = 0; bSame && I < Lines.Num(); ++I) { bSame = Lines[I].Style == ShownLines[I].Style; }
	if (!bSame)
	{
		ShownFont = Font;
		DetailBox->ClearChildren();
		for (const FLine& Line : Lines)
		{
			const bool bTitle = Line.Style == ELine::Title;
			const UTextBlock* Model = bTitle ? SampleTitle.Get() : Sample.Get();
			UTextBlock* Block = NewObject<UTextBlock>(this);
			Block->SetFont(Model->GetFont());
			Block->SetColorAndOpacity(FSlateColor(LineColor(Line.Style)));
			Block->SetAutoWrapText(true);
			Block->SetVisibility(ESlateVisibility::HitTestInvisible);
			Block->SetText(Line.Text);
			DetailBox->AddChildToVerticalBox(Block)->SetPadding(FMargin(0.f, bTitle && DetailBox->GetChildrenCount() > 1 ? 10.f : 0.f, 0.f, 3.f));
		}
	}
	else
	{
		for (int32 I = 0; I < Lines.Num(); ++I) { SetText(Cast<UTextBlock>(DetailBox->GetChildAt(I)), Lines[I].Text); }
	}
	ShownLines = Lines;
}

void UEvoBookWidget::ShowEntries()
{
	if (!EntryClass) { return; }
	// Rows are kept when their number does not change: only the labels and the entries behind them do.
	bool bSame = Entries.Num() == ShownEntries.Num() && EntryList->GetChildrenCount() == Entries.Num();
	for (int32 I = 0; bSame && I < Entries.Num(); ++I) { bSame = Entries[I].Id == ShownEntries[I].Id; }
	if (!bSame)
	{
		EntryList->ClearChildren();
		for (const FEntry& Entry : Entries)
		{
			auto* Row = CreateWidget<UEvoChoiceButtonWidget>(this, EntryClass);
			Row->Setup(Entry.Id, Entry.Label, FText::GetEmpty());
			Row->WrapLabel(250.f);
			Row->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleEntry);
			EntryList->AddChild(Row);
		}
	}
	for (int32 I = 0; I < Entries.Num(); ++I)
	{
		auto* Row = CastChecked<UEvoChoiceButtonWidget>(EntryList->GetChildAt(I));
		Row->SetCaption(Entries[I].Label);
		const bool bCurrent = Entries[I].Id == GetSubject();
		Row->SetSelected(bCurrent);
		if (!bCurrent && Entries[I].Tone == 1) { Row->SetTone(FLinearColor(0.02f, 0.055f, 0.055f), FLinearColor(0.62f, 0.72f, 0.69f)); }
		else if (!bCurrent && Entries[I].Tone == 2) { Row->SetTone(FLinearColor(0.16f, 0.11f, 0.02f), FLinearColor(1.f, 0.82f, 0.45f)); }
		else if (!bCurrent && Entries[I].Tone == 3) { Row->SetTone(FLinearColor(0.022f, 0.183f, 0.147f), FLinearColor::White); }
	}
	ShownEntries = Entries;
}

void UEvoBookWidget::ShowActions()
{
	if (!EntryClass) { return; }
	if (ActionBox->GetChildrenCount() != Actions.Num())
	{
		ActionBox->ClearChildren();
		for (int32 I = 0; I < Actions.Num(); ++I)
		{
			auto* Choice = CreateWidget<UEvoChoiceButtonWidget>(this, EntryClass);
			Choice->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleAction);
			ActionBox->AddChildToWrapBox(Choice)->SetPadding(FMargin(0, 3, 6, 3));
		}
	}
	for (int32 I = 0; I < Actions.Num(); ++I)
	{
		auto* Choice = CastChecked<UEvoChoiceButtonWidget>(ActionBox->GetChildAt(I));
		Choice->Setup(I, Actions[I].Label, FText::GetEmpty());
		Choice->SetIsEnabled(Actions[I].bEnabled);
		if (Actions[I].Command == TEXT("Choose") && Actions[I].bEnabled) { Choice->SetTone(FLinearColor(0.95f, 0.70f, 0.22f), FLinearColor(0.02f, 0.03f, 0.03f)); }
		else { Choice->SetSelected(Actions[I].bCurrent); }
	}
	ActionBox->SetVisibility(Actions.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	ShownActions = Actions;
}

FString UEvoBookWidget::GetDetailText() const
{
	FString Out;
	for (const FLine& Line : ShownLines) { Out += Line.Text.ToString() + TEXT("\n"); }
	return Out;
}

int32 UEvoBookWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	int32 Z = Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bEnabled);
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	if (!IsOpen() || !Sim || !Sim->GetGenomeConfig()) { return Z; }
	const FPaintGeometry Paint = Geometry.ToPaintGeometry();
	auto Local = [this](const FGeometry& Frame, const FVector2D& Point) { return GetCachedGeometry().AbsoluteToLocal(Frame.LocalToAbsolute(Point)); };
	if (Page == EEvoBookPage::Research && Sim->IsResearchActive() && NodeButtons.Num() == Sim->GetResearchTree()->Nodes.Num())
	{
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
	}
	if (!Portraits.IsEmpty() && PortraitFrame->IsVisible())
	{
		const FGeometry& Frame = PortraitFrame->GetCachedGeometry();
		const FVector2D Size = Frame.GetLocalSize();
		if (Size.Y > 0.)
		{
			const UEvoGenomeConfig& Config = *Sim->GetGenomeConfig();
			const double Width = Size.X / Portraits.Num();
			float U = 60.f;
			for (const FEvoGenome& Form : Portraits) { U = FMath::Min(U, EvoPortrait::FitGirth(Config, Form, Width - 20., Size.Y - 26.)); }
			for (int32 I = 0; I < Portraits.Num(); ++I) { EvoPortrait::Draw(Elements, Paint, Z, Config, Portraits[I], Local(Frame, FVector2D((I + 0.5) * Width, Size.Y - 12.)), U); }
		}
	}
	return Z;
}

#undef LOCTEXT_NAMESPACE
