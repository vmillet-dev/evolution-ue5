// Evolution — pages of the book not redrawn yet: their layout.

#include "UI/EvoBookTextWidget.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "UI/EvoHUDWidget.h"
#include "Core/EvoPlayerController.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"

#define LOCTEXT_NAMESPACE "EvoBook"

void UEvoBookTextWidget::NativeConstruct()
{
	FollowParent();
	Super::NativeConstruct();
}

void UEvoBookTextWidget::SetMode(EMode InMode)
{
	if (Mode == InMode) { return; }
	Mode = InMode;
	GameNote = FText::GetEmpty();
	DetailScroll->ScrollToStart();
	EntryList->ScrollToStart();
}

void UEvoBookTextWidget::OnEntered() { GameNote = FText::GetEmpty(); }

void UEvoBookTextWidget::ShowEntry(int32 Entry)
{
	if (Entry == INDEX_NONE || Entry == GetEntry()) { return; }
	Subjects[static_cast<int32>(Mode)] = Entry;
	DetailScroll->ScrollToStart();
}

void UEvoBookTextWidget::HandleEntry(int32 Id)
{
	if (Mode == EMode::Codex) { RunAction(TEXT("Codex"), Id); return; }
	Subjects[static_cast<int32>(Mode)] = Id;
	RefreshNow();
	DetailScroll->ScrollToStart();
}

void UEvoBookTextWidget::RunAction(FName Command, int32 Value)
{
	const AEvoPlayerController* Controller = GetEvoController();
	UEvoHUDWidget* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
	if (Command == TEXT("Filter")) { Filter = Value; Subjects[static_cast<int32>(EMode::Chronicle)] = INDEX_NONE; RefreshNow(); }
	else if (Command == TEXT("Restart") || Command == TEXT("Model")) { RunGameAction(Command); }
	else if (!Hud) { return; }
	else if (Command == TEXT("Event")) { Filter = 0; Hud->ShowBook(EEvoBookPage::Chronicle, Value); }
	else if (Command == TEXT("Place")) { Hud->ClosePages(); const_cast<AEvoPlayerController*>(Controller)->FocusCell(Value); }
	else if (Command == TEXT("Codex")) { Hud->ShowSpecies(Value); }
	else if (Command == TEXT("Life")) { Hud->ShowAnimal(Value); }
}

void UEvoBookTextWidget::HandleAction(int32 Index)
{
	if (!ShownActions.IsValidIndex(Index) || !ShownActions[Index].bEnabled) { return; }
	const FAction Action = ShownActions[Index];
	RunAction(Action.Command, Action.Value);
	if (IsVisible()) { RefreshNow(); }
}

void UEvoBookTextWidget::Refresh()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	if (!Sim || !Sim->HasWorld()) { return; }
	Lines.Reset();
	Entries.Reset();
	Actions.Reset();
	HeadingText = SummaryText = FText::GetEmpty();
	switch (Mode)
	{
	case EMode::Chronicle: ReadChronicle(); break;
	case EMode::Codex: ReadCodex(); break;
	case EMode::Game: ReadGame(); break;
	}
	SetText(Heading, HeadingText);
	SetText(Summary, SummaryText);
	ListFrame->SetVisibility(Entries.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	ShowEntries();
	ShowLines();
	ShowActions();
}

FLinearColor UEvoBookTextWidget::LineColor(ELine Style) const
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

void UEvoBookTextWidget::ShowLines()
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

void UEvoBookTextWidget::ShowEntries()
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
		const bool bCurrent = Entries[I].Id == GetEntry();
		Row->SetSelected(bCurrent);
		if (!bCurrent && Entries[I].Tone == 1) { Row->SetTone(FLinearColor(0.02f, 0.055f, 0.055f), FLinearColor(0.62f, 0.72f, 0.69f)); }
		else if (!bCurrent && Entries[I].Tone == 2) { Row->SetTone(FLinearColor(0.16f, 0.11f, 0.02f), FLinearColor(1.f, 0.82f, 0.45f)); }
		else if (!bCurrent && Entries[I].Tone == 3) { Row->SetTone(FLinearColor(0.022f, 0.183f, 0.147f), FLinearColor::White); }
	}
	ShownEntries = Entries;
}

void UEvoBookTextWidget::ShowActions()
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

FString UEvoBookTextWidget::GetDetailText() const
{
	FString Out;
	for (const FLine& Line : ShownLines) { Out += Line.Text.ToString() + TEXT("\n"); }
	return Out;
}

#undef LOCTEXT_NAMESPACE
