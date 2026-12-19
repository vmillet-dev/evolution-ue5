// Evolution — journal widgets.

#include "UI/EvoJournalWidget.h"
#include "Core/EvoPlayerController.h"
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
	SetText(TimeText, UEvoJournalSubsystem::FormatSimTime(Entry.SimTime));
	SetText(MessageText, Entry.Message);
	GoButton->SetVisibility(Entry.Cell != INDEX_NONE ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	const int32 Category = static_cast<int32>(Entry.Category);
	if (CategoryColors.IsValidIndex(Category))
	{
		CategoryMarker->SetBrushColor(CategoryColors[Category]);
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

	EntryList->ClearChildren();
	if (UEvoJournalSubsystem* Journal = GetJournal())
	{
		const TArray<FEvoJournalEntry>& Entries = Journal->GetEntries();
		for (int32 Index = FMath::Max(0, Entries.Num() - MaxVisibleEntries); Index < Entries.Num(); ++Index)
		{
			AddEntryWidget(Entries[Index]);
		}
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

void UEvoJournalWidget::HandleEntryAdded(const FEvoJournalEntry& Entry)
{
	AddEntryWidget(Entry);
}

void UEvoJournalWidget::HandleToggle()
{
	bExpanded = !bExpanded;
	Body->SetVisibility(bExpanded ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetText(ToggleText, bExpanded ? LOCTEXT("JournalOpen", "JOURNAL  -") : LOCTEXT("JournalClosed", "JOURNAL  +"));
}

#undef LOCTEXT_NAMESPACE
