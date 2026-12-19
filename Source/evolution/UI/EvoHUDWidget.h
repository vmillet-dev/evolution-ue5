// Evolution — root HUD: objective, energy & time, powers, journal, inspector, heatmaps.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "EvoHUDWidget.generated.h"

class UTextBlock;
class UEvoObjectivePanelWidget;
class UEvoTimePanelWidget;
class UEvoPowerBarWidget;
class UEvoJournalWidget;
class UEvoSpeciesInspectorWidget;
class UEvoHeatmapPanelWidget;
class UEvoBannerWidget;

/**
 * Always shows three things: where I am (objective), what I can do (powers) and what is
 * happening (journal, inspector). Child panels are their own Widget Blueprints.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoHUDWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void ShowLineage(int32 SpeciesId, bool bDiscovery = false);
	bool CloseLineage();
	void ShowComparison(int32 SpeciesId);
	UFUNCTION() void CloseComparison();
	UFUNCTION() void FocusA();
	UFUNCTION() void FocusB();
	void RefreshComparison();
	int32 ComparedSpecies = INDEX_NONE;
	int32 SiteA = INDEX_NONE, SiteB = INDEX_NONE;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UBorder> ComparisonPanel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UButton> ComparisonClose;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> GoA;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> GoB;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ComparisonTitle;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ComparisonA;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ComparisonB;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ComparisonNotes;

protected:
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoLineageWidget> Lineage;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void Refresh() override;

	// Observation only. Replay at high speed receives every simulation statistics update.
	struct FCensus
	{
		float Time = 0.f;
		int32 Species = 0, Individuals = 0, Births = 0, Deaths = 0, Extinctions = 0;
		double Grass = 0;
	};
	TArray<FCensus> Samples;
	int32 BestSpecies = 0, BestIndividuals = 0;
	bool bShowResearch = false;
	UFUNCTION() void ResetCensus();
	UFUNCTION() void SampleCensus();
	UFUNCTION() void ToggleResearch();
	void RefreshCensus();
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> SpeciesCount;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> IndividualCount;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Records;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Balance;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> NextMilestone;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ResearchDetails;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> ResearchButton;
	/** Preview targets, species and individuals. No unlocks until the research system is available. */
	UPROPERTY(EditAnywhere, Category="Research") TArray<FIntPoint> PreviewTargets = { FIntPoint(2, 100), FIntPoint(4, 300), FIntPoint(8, 600) };

	UFUNCTION() void HandleJournalEntry(const FEvoJournalEntry& Entry);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoObjectivePanelWidget> ObjectivePanel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTimePanelWidget> TimePanel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPowerBarWidget> PowerBar;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoJournalWidget> Journal;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoSpeciesInspectorWidget> Inspector;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoHeatmapPanelWidget> HeatmapPanel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoBannerWidget> Banner;

	/** Tutorial hint (from the level definition). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HintText;

	/** Short feedback line (errors, confirmations). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;

	/** "PAUSED" indicator. */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> PausedText;
};
