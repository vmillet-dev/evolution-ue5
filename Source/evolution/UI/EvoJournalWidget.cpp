// Evolution — journal widgets.

#include "UI/EvoJournalWidget.h"
#include "Core/EvoPlayerController.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/ScrollBox.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoJournalEntryWidget::NativeConstruct()
{
	GoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGo);
	Super::NativeConstruct();
}

void UEvoJournalEntryWidget::Setup(const FEvoJournalEntry& InEntry)
{
	Entry = InEntry;
	const FText Labels[] = { LOCTEXT("FeedNews", "News"), LOCTEXT("FeedMilestone", "Milestone"),
		LOCTEXT("FeedAdaptation", "Adaptation"), LOCTEXT("FeedWarning", "Danger"),
		LOCTEXT("FeedGoal", "Goal"), LOCTEXT("FeedPower", "Power") };
	const int32 Category = static_cast<int32>(Entry.Category);
	const FText Time = UEvoJournalSubsystem::FormatSimTime(Entry.SimTime);
	SetText(TimeText, Category >= 0 && Category < UE_ARRAY_COUNT(Labels)
		? FText::Format(LOCTEXT("FeedHeading", "{0}   ·   {1}"), Time, Labels[Category]) : Time);
	SetText(MessageText, Entry.Message);
	GoButton->SetVisibility(Entry.Cell != INDEX_NONE ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	if (CategoryColors.IsValidIndex(Category))
	{
		CategoryMarker->SetBrushColor(CategoryColors[Category]);
		TimeText->SetColorAndOpacity(FSlateColor(CategoryColors[Category]));
	}
}

void UEvoJournalEntryWidget::HandleGo()
{
	if (AEvoPlayerController* Controller = GetEvoController())
	{
		Controller->FocusCell(Entry.Cell);
		if (Entry.SpeciesId != INDEX_NONE)
		{
			Controller->SetInspectedSpecies(Entry.SpeciesId);
		}
	}
}

// ------------------------------------------------------------------------------------------------

void UEvoJournalWidget::NativeConstruct()
{
	ToggleButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleToggle);
	Super::NativeConstruct();

	FilterButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Filter);
	Rebuild();
	if (auto* Journal = GetJournal())
	{
		Journal->OnEntryAdded.AddUniqueDynamic(this, &ThisClass::HandleEntryAdded);
	}
	SetText(ToggleText, LOCTEXT("JournalOpen", "JOURNAL  -"));
}

void UEvoJournalWidget::NativeDestruct()
{
	if (UEvoJournalSubsystem* Journal = GetJournal())
	{
		Journal->OnEntryAdded.RemoveDynamic(this, &ThisClass::HandleEntryAdded);
	}
	Super::NativeDestruct();
}

void UEvoJournalWidget::AddEntryWidget(const FEvoJournalEntry& Entry)
{
	if (!EntryClass)
	{
		UE_LOG(LogEvolution, Warning, TEXT("Journal widget %s has no EntryClass"), *GetName());
		return;
	}
	if (UEvoJournalEntryWidget* Widget = CreateWidget<UEvoJournalEntryWidget>(this, EntryClass))
	{
		Widget->Setup(Entry);
		EntryList->AddChild(Widget);
	}
	while (EntryList->GetChildrenCount() > MaxVisibleEntries)
	{
		EntryList->RemoveChildAt(0);
	}
	EntryList->ScrollToEnd();
}

static bool IsDiscovery(EEvoEventType Type)
{
	return Type == EEvoEventType::NewFood || Type == EEvoEventType::Innovation || Type == EEvoEventType::NewTrait || Type == EEvoEventType::BodyMilestone
		|| Type == EEvoEventType::Speciation || Type == EEvoEventType::Adaptation;
}

void UEvoJournalWidget::Filter()
{
	bDiscoveries = !bDiscoveries;
	if (!bExpanded) { HandleToggle(); }
	Rebuild();
}

void UEvoJournalWidget::Rebuild()
{
	EntryList->ClearChildren();
	SetText(FilterText, bDiscoveries ? LOCTEXT("AllEntries", "Show all") : LOCTEXT("Discoveries", "Discoveries & meals"));
	const auto* Journal = GetJournal();
	const auto* Sim = GetSimulation();
	if (!Journal || !Sim) { return; }
	if (!bDiscoveries)
	{
		const auto& Entries = Journal->GetEntries();
		for (int32 I = FMath::Max(0, Entries.Num() - MaxVisibleEntries); I < Entries.Num(); ++I) { AddEntryWidget(Entries[I]); }
		return;
	}
	// The structured history outlives the short scrolling feed.
	const auto& History = Sim->GetEvents();
	int32 Start = History.Num(), Count = 0;
	while (Start > 0 && Count < MaxVisibleEntries) { Count += IsDiscovery(History[--Start].Type) ? 1 : 0; }
	for (; Start < History.Num(); ++Start)
	{
		const FEvoEvent& Event = History[Start];
		if (!IsDiscovery(Event.Type)) { continue; }
		FEvoJournalEntry Entry;
		Entry.SimTime = Event.Time;
		Entry.Cell = Event.Context.Cell;
		Entry.SpeciesId = Event.GetSpecies(EEvoEventRole::Subject);
		Entry.Message = Journal->DescribeEvent(Event);
		Entry.Category = Journal->GetEventJournalCategory(*Sim, Event);
		AddEntryWidget(Entry);
	}
}

void UEvoJournalWidget::HandleEntryAdded(const FEvoJournalEntry& Entry)
{
	FEvoEvent Event;
	if (!bDiscoveries || (Entry.EventId != INDEX_NONE && GetSimulation() && GetSimulation()->GetEvent(Entry.EventId, Event) && IsDiscovery(Event.Type)))
	{
		AddEntryWidget(Entry);
	}
}

void UEvoJournalWidget::HandleToggle()
{
	bExpanded = !bExpanded;
	Body->SetVisibility(bExpanded ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetText(ToggleText, bExpanded ? LOCTEXT("JournalOpen", "JOURNAL  -") : LOCTEXT("JournalClosed", "JOURNAL  +"));
}

#undef LOCTEXT_NAMESPACE
