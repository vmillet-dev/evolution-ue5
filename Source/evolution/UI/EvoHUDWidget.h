// Evolution — root HUD: objective, energy & time, powers, journal, inspector, heatmaps.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "UI/EvoBookWidget.h"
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
	bool BlocksPlanetInput() const;
	void ToggleObservation();
	void ShowLineage(int32 SpeciesId, bool bDiscovery = false);
	/** Opens the book of the planet on a page (the other dialogs close). */
	void ShowBook(EEvoBookPage Page, int32 Subject = INDEX_NONE);
	/** A challenge has just been decided: pause, record, and the report. */
	UFUNCTION() void ShowReport();
	UEvoBookWidget* GetBook() const { return Book; }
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
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;

	UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Census;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> CellPanel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> CellInfoText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> CellTitle;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> CellStocks;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> CellEffects;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> SpeciesTrend;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> IndividualTrend;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> LayoutButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> ResetButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> LayoutText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> LayoutHelp;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> LayoutPanel;
	UFUNCTION() void ToggleLayout();
	UFUNCTION() void ResetLayout();
	void ArrangePanels();
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> FollowBadge;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> FollowState;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UProgressBar> FollowEnergy;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UVerticalBox> ResearchColumn;
	bool bObserving = false;
	bool bEditing = false, bSizing = false;
	TArray<UWidget*> Movable;
	TSet<UWidget*> Pinned;
	UWidget* Dragged = nullptr;
	FVector2D StartPoint, StartOffset;
	float StartScale = 1.f;

	// Observation only. Replay at high speed receives every simulation statistics update.
	struct FCensus
	{
		float Time = 0.f;
		int32 Species = 0, Individuals = 0, Births = 0, Deaths = 0, Extinctions = 0;
		double Grass = 0;
	};
	TArray<FCensus> Samples;
	int32 BestSpecies = 0, BestIndividuals = 0;
	UFUNCTION() void ResetCensus();
	UFUNCTION() void SampleCensus();
	UFUNCTION() void ToggleResearch();
	void RefreshCensus();
	void RefreshResearch();
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> SpeciesCount;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> IndividualCount;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Records;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> PopulationRecord;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Balance;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> NextMilestone;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> ResearchButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ResearchLabel;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UEvoBookWidget> Book;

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
