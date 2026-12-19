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
#include "Components/Button.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoBiomeSet.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoHUDWidget::NativeConstruct()
{
	CloseComparison();
	ComparisonClose->OnClicked.AddUniqueDynamic(this, &ThisClass::CloseComparison);
	GoA->OnClicked.AddUniqueDynamic(this, &ThisClass::FocusA);
	GoB->OnClicked.AddUniqueDynamic(this, &ThisClass::FocusB);
	Super::NativeConstruct();
	Lineage->CloseGallery();
	if (auto* Simulation = GetSimulation())
	{
		Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::CloseComparison);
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
		Simulation->OnSimulationStarted.RemoveDynamic(this, &ThisClass::CloseComparison);
		Simulation->OnSimulationStarted.RemoveDynamic(Lineage.Get(), &UEvoLineageWidget::CloseGallery);
	}
	Super::NativeDestruct();
}

void UEvoHUDWidget::ShowLineage(int32 SpeciesId, bool bDiscovery)
{
	CloseComparison();
	Lineage->Show(SpeciesId, bDiscovery);
}

bool UEvoHUDWidget::CloseLineage()
{
	if (ComparedSpecies != INDEX_NONE) { CloseComparison(); return true; }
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
	if (ComparedSpecies != INDEX_NONE) { RefreshComparison(); }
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

void UEvoHUDWidget::ShowComparison(int32 SpeciesId)
{
	if (SpeciesId == INDEX_NONE) { return; }
	Lineage->CloseGallery();
	ComparedSpecies = SpeciesId;
	ComparisonPanel->SetVisibility(ESlateVisibility::Visible);
	RefreshComparison();
}

void UEvoHUDWidget::CloseComparison()
{
	ComparedSpecies = INDEX_NONE;
	ComparisonPanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UEvoHUDWidget::FocusA() { if (GetEvoController()) { GetEvoController()->FocusCell(SiteA); } CloseComparison(); }
void UEvoHUDWidget::FocusB() { if (GetEvoController()) { GetEvoController()->FocusCell(SiteB); } CloseComparison(); }

void UEvoHUDWidget::RefreshComparison()
{
	const auto* Sim = GetSimulation();
	const auto* Species = Sim ? Sim->FindSpecies(ComparedSpecies) : nullptr;
	if (!Species) { CloseComparison(); return; }
	FEvoPopulationComparison Pair;
	const bool bReady = Sim->ComparePopulations(ComparedSpecies, Pair);
	GoA->SetVisibility(bReady ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	GoB->SetVisibility(GoA->GetVisibility());
	SetText(ComparisonTitle, FText::Format(LOCTEXT("CompareSpecies", "Populations of {0}"), Species->Name));
	if (!bReady)
	{
		SetText(ComparisonA, FText::GetEmpty());
		SetText(ComparisonB, FText::GetEmpty());
		SetText(ComparisonNotes, LOCTEXT("CompareHelp", "Select Twin colonies in the Lab and click two shores. Or find three members of this species on each of two lands, or inside and outside an experimental zone."));
		return;
	}
	SiteA = Pair.A.HomeCell;
	SiteB = Pair.B.HomeCell;
	const float Minutes = (Sim->GetSimTime() - Pair.A.History.Start) / 60.f;
	auto Describe = [&](const FEvoPopulationGroup& G)
	{
		const auto& H = G.History;
		TArray<FText> Lines;
		Lines.Add(FText::Format(LOCTEXT("Colony", "{0}  ·  {1} alive"), G.Place, FText::AsNumber(G.Count)));
		if (G.Count)
		{
			Lines.Add(FText::Format(LOCTEXT("LocalClimate", "{0} · {1} °C · moisture {2}"), Sim->GetBiomeSet()->GetBiomeName(G.Biome),
				FText::AsNumber(FMath::RoundToInt(G.Temperature)), FText::AsPercent(G.Humidity)));
			Lines.Add(FText::Format(LOCTEXT("Condition", "Mean age {0} s · energy {1} · sick {2}"), FText::AsNumber(FMath::RoundToInt(G.MeanAge)), FText::AsPercent(G.EnergyRatio), FText::AsPercent(G.SickShare)));
			Lines.Add(FText::Format(LOCTEXT("Demographics", "Generation {0} · {1} young per adult"), FText::AsNumber(FMath::RoundToInt(G.MeanGeneration)), FText::AsNumber(FMath::RoundToFloat(10.f * G.YoungPerAdult) / 10.f)));
		}
		if (H.Founders > 0)
		{
			if (H.Lived > 0.0)
			{
				Lines.Add(FText::Format(LOCTEXT("Experienced", "Mean exposure {0} °C · moisture {1}"),
					FText::AsNumber(FMath::RoundToInt(H.TemperatureSeconds / H.Lived)), FText::AsPercent(H.HumiditySeconds / H.Lived)));
			}
			Lines.Add(FText::Format(LOCTEXT("Survival", "Founders alive {0}/{1} · deaths {2}"), FText::AsNumber(G.SurvivingFounders), FText::AsNumber(H.Founders), FText::AsNumber(H.Deaths)));
			int32 Cause = INDEX_NONE, Peak = 0;
			for (const auto& Item : H.DeathsByCause)
			{
				if (Item.Value > Peak) { Peak = Item.Value; Cause = Item.Key; }
			}
			if (Peak > 0)
			{
				Lines.Add(FText::Format(LOCTEXT("LocalMortality", "Main cause · {0} ({1})"), Sim->GetDeathCauseName(Cause), FText::AsNumber(Peak)));
			}
			Lines.Add(FText::Format(LOCTEXT("LocalBirths", "Births {0} · {1} per minute"), FText::AsNumber(H.Births), FText::AsNumber(FMath::RoundToFloat(10.f * H.Births / FMath::Max(Minutes, 0.001f)) / 10.f)));
			float Sum = 0.f;
			for (const auto& Meal : H.Meals) { Sum += Meal.Value; }
			TArray<FText> Foods;
			for (const auto& Meal : H.Meals)
			{
				if (Sum <= 0.f || Meal.Value < 0.05f * Sum) { continue; }
				const auto* Food = Sim->GetFood(Sim->FindFood(Meal.Key));
				Foods.Add(FText::Format(LOCTEXT("FoodShare", "{0} {1}"), Food ? Food->DisplayName : LOCTEXT("FoodHunting", "Hunting"), FText::AsPercent(Meal.Value / Sum)));
			}
			Lines.Add(Foods.IsEmpty() ? LOCTEXT("NoMeals", "No meals recorded yet") : FText::Join(FText::FromString(TEXT(" · ")), Foods));
		}
		const auto* Genome = Sim->GetGenomeConfig();
		for (FName Id : Pair.TopGenes)
		{
			const int32 Gene = Genome->FindGene(Id);
			Lines.Add(FText::Format(LOCTEXT("CompareGene", "{0}  {1}"), Genome->Genes[Gene].DisplayName, FText::AsPercent(G.Genes.Values[Gene])));
		}
		return FText::Join(FText::FromString(TEXT("\n")), Lines);
	};
	SetText(ComparisonA, Describe(Pair.A));
	SetText(ComparisonB, Describe(Pair.B));
	const FText Distance = Pair.A.Count && Pair.B.Count ? FText::Format(LOCTEXT("GeneDistance", "Genetic distance {0} · largest differences shown."), FText::AsNumber(Pair.Divergence))
		: LOCTEXT("LostColony", "One or both colonies have died out.");
	const FText Source = Pair.A.History.Founders > 0 ? FText::Format(LOCTEXT("PairNotes", "Since release ({0}) · Energy shares ≥ 5%. Offspring follow the parent giving birth, even after dispersal."), UEvoJournalSubsystem::FormatSimTime(Minutes * 60.f))
		: LOCTEXT("LocalNotes", "Current residents. Use Twin colonies to track survival, births and diet over time.");
	SetText(ComparisonNotes, FText::Join(FText::FromString(TEXT("\n")), TArray<FText>{ Distance, Source }));
}

#undef LOCTEXT_NAMESPACE
