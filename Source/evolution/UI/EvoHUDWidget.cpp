// Evolution — root HUD.

#include "UI/EvoHUDWidget.h"
#include "UI/EvoSpeciesInspectorWidget.h"
#include "UI/EvoHeatmapPanelWidget.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "UI/EvoLineageWidget.h"
#include "UI/EvoBannerWidget.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Lineage->CloseGallery();
	if (auto* Simulation = GetSimulation())
	{
		Simulation->OnSimulationStarted.AddUniqueDynamic(Lineage.Get(), &UEvoLineageWidget::CloseGallery);
	}
	if (UEvoJournalSubsystem* JournalSubsystem = GetJournal())
	{
		JournalSubsystem->OnEntryAdded.AddUniqueDynamic(this, &ThisClass::HandleJournalEntry);
	}
}

void UEvoHUDWidget::NativeDestruct()
{
	if (UEvoJournalSubsystem* JournalSubsystem = GetJournal())
	{
		JournalSubsystem->OnEntryAdded.RemoveDynamic(this, &ThisClass::HandleJournalEntry);
	}
	if (auto* Simulation = GetSimulation())
	{
		Simulation->OnSimulationStarted.RemoveDynamic(Lineage.Get(), &UEvoLineageWidget::CloseGallery);
	}
	Super::NativeDestruct();
}

void UEvoHUDWidget::ShowLineage(int32 SpeciesId, bool bDiscovery)
{
	Lineage->Show(SpeciesId, bDiscovery);
}

bool UEvoHUDWidget::CloseLineage()
{
	if (Lineage->GetVisibility() == ESlateVisibility::Collapsed) { return false; }
	Lineage->CloseGallery();
	return true;
}

void UEvoHUDWidget::HandleJournalEntry(const FEvoJournalEntry& Entry)
{
	if (!Entry.bMajor || !Banner)
	{
		return;
	}
	FText Title;
	switch (Entry.Category)
	{
	case EEvoJournalCategory::Objective:	Title = LOCTEXT("BannerObjective", "Objective reached!"); break;
	case EEvoJournalCategory::Danger:		Title = LOCTEXT("BannerDanger", "A lineage is in danger"); break;
	case EEvoJournalCategory::Milestone:	Title = LOCTEXT("BannerMilestone", "A first!"); break;
	default:								Title = LOCTEXT("BannerEvent", "Event"); break;
	}
	Banner->ShowBanner(Title, Entry.Message);
}

namespace EvoHUDPrivate
{
	/** Shows or hides a text and, when it sits in a decorative pill, the pill itself. */
	static void SetShown(UWidget* Widget, bool bShown)
	{
		if (!Widget)
		{
			return;
		}
		UWidget* Target = Widget->GetParent() && Widget->GetParent()->IsA<UBorder>() ? Cast<UWidget>(Widget->GetParent()) : Widget;
		Target->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UEvoHUDWidget::Refresh()
{
	// Keep the scrollable inspector clear of the dynamic, localized map list.
	auto* InspectorSlot = Cast<UCanvasPanelSlot>(Inspector->Slot);
	auto* MapsSlot = Cast<UCanvasPanelSlot>(HeatmapPanel->Slot);
	auto* Frame = Cast<USizeBox>(Inspector->GetRootWidget());
	if (Frame && InspectorSlot && MapsSlot && GetCachedGeometry().GetLocalSize().Y > 0.f)
	{
		const float Available = GetCachedGeometry().GetLocalSize().Y - InspectorSlot->GetPosition().Y
			+ MapsSlot->GetPosition().Y - HeatmapPanel->GetDesiredSize().Y - 12.f;
		Frame->SetMaxDesiredHeight(FMath::Max(120.f, Available));
	}
	if (const UEvoObjectiveSubsystem* Objectives = GetObjectives())
	{
		const FText Hint = Objectives->GetActiveHint();
		SetText(HintText, Hint);
		EvoHUDPrivate::SetShown(HintText, !Hint.IsEmpty());
	}
	if (const AEvoPlayerController* Controller = GetEvoController())
	{
		const FText Status = Controller->GetStatusMessage();
		SetText(StatusText, Status);
		EvoHUDPrivate::SetShown(StatusText, !Status.IsEmpty());
	}
	if (PausedText)
	{
		const UEvoSimulationSubsystem* Simulation = GetSimulation();
		EvoHUDPrivate::SetShown(PausedText, Simulation && Simulation->IsPaused());
	}
}

#undef LOCTEXT_NAMESPACE
