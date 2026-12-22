// Evolution — root of the interface in play: two edges (goal, season, research at the top; species, tools, lenses, small planet at the bottom),
// the world in between, and the dialogs over it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoShelf.h"
#include "EvoHUDWidget.generated.h"

class UBorder;
class UButton;
class UProgressBar;
class UTextBlock;
class UEvoBannerWidget;
class UEvoBottomLineWidget;
class UEvoHeatmapPanelWidget;
class UEvoLineageWidget;
class UEvoMiniPlanetWidget;
class UEvoObjectivePanelWidget;
class UEvoPowerBarWidget;
class UEvoSpeciesCardWidget;
class UEvoTimePanelWidget;
class UEvoTipWidget;

/**
 * Holds what is open and where each piece stands; the pieces are their own Widget Blueprints. Only what answers the mouse stops it: under a
 * veil, a hint or an announcement the planet can still be clicked.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoHUDWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Is the mouse on a piece of the interface? The planet does not answer there. */
	bool BlocksPlanetInput() const;
	bool BlocksPlanetAt(const FVector2D& ScreenPoint) const;

	/** Everything goes but the season, the speeds and the animal followed (P). */
	void ToggleObservation();
	bool IsObserving() const { return bObserving; }

	/** Opens a family of tools or the lenses above the bottom line; the same again closes it. Lets go of a tool of another family. */
	UFUNCTION() void OpenShelf(EEvoShelf InShelf);
	/** False: nothing was open. */
	bool CloseShelf();
	EEvoShelf GetShelf() const { return Shelf; }
	/** Marks a species among the portraits and opens its card (INDEX_NONE, or the same again: closes it). */
	UFUNCTION() void ChooseSpecies(int32 SpeciesId);
	int32 GetChosenSpecies() const { return Chosen; }

	void ShowLineage(int32 SpeciesId, bool bDiscovery = false);
	/** Opens the book of the planet on a page (the other dialogs close). */
	void ShowBook(EEvoBookPage Page, int32 Subject = INDEX_NONE);
	/** A challenge has just been decided: pause, record, and the report. */
	UFUNCTION() void ShowReport();
	UEvoBookWidget* GetBook() const { return Book; }
	void ShowComparison(int32 SpeciesId);
	/** Closes the dialog in front, or leaves the observation. False: there was none. */
	bool CloseDialog();

	UEvoBottomLineWidget* GetLine() const { return Line; }
	/** Checks: the mouse is there, in the pixels of the screen (unset: the real one, or none in a game driven by a script). */
	void SetTestMouse(const TOptional<FVector2D>& Point) { TestMouse = Point; }
	const UEvoTipWidget* GetTip() const { return Tip; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void CloseComparison();
	UFUNCTION() void FocusA();
	UFUNCTION() void FocusB();
	UFUNCTION() void ToggleResearch();
	UFUNCTION() void OpenMenu();
	UFUNCTION() void HandleSpecies(int32 SpeciesId);
	UFUNCTION() void HandleNewWorld();
	UFUNCTION() void HandleJournalEntry(const FEvoJournalEntry& Entry);

	void ApplyShelf();
	void CloseDialogs();
	bool IsDialogOpen() const;
	void RefreshComparison();
	void RefreshCell();
	void Arrange();
	void UpdateFollowBadge(const FGeometry& Geometry);
	void UpdateTip(const FGeometry& Geometry, float InDeltaTime);
	TOptional<FVector2D> GetMouse() const;
	/** Next milestone of the research and how far it is. */
	FText DescribeNextMilestone() const;

	// ---------------------------------------------------------------- Two edges

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoObjectivePanelWidget> ObjectivePanel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTimePanelWidget> TimePanel;
	/** Research, or the book of the planet in free evolution, and the menu. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> TopRight;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResearchButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ResearchLabel;
	/** A choice waits. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ResearchDot;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> MenuButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoBottomLineWidget> Line;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoMiniPlanetWidget> MiniPlanet;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoSpeciesCardWidget> SpeciesCard;

	// ---------------------------------------------------------------- What the game says, in the middle

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTipWidget> Tip;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoBannerWidget> Banner;
	/** Time is stopped, the rest still answers. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PausedPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ObservePill;
	/** Advice of the level for a beginner. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> HintPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HintText;
	/** Short answer to a gesture: refused, confirmed, undone. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> StatusPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;

	// ---------------------------------------------------------------- Former panels, until the tray, the lenses and the card of the animal

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPowerBarWidget> PowerBar;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoHeatmapPanelWidget> HeatmapPanel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> CellPanel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CellTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CellInfoText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CellStocks;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CellEffects;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> FollowBadge;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FollowState;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> FollowEnergy;

	// ---------------------------------------------------------------- Dialogs

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLineageWidget> Lineage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoBookWidget> Book;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> ComparisonPanel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ComparisonClose;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GoA;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GoB;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ComparisonTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ComparisonA;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ComparisonB;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ComparisonNotes;

	/** Seconds the mouse rests on a piece before it is explained. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface", meta = (ClampMin = "0"))
	float TipDelay = 0.4f;

private:
	EEvoShelf Shelf = EEvoShelf::None;
	int32 Chosen = INDEX_NONE;
	/** Tool in hand at the last refresh: one taken with a key opens its family. */
	int32 LastTool = INDEX_NONE;
	bool bObserving = false;
	int32 ComparedSpecies = INDEX_NONE;
	int32 SiteA = INDEX_NONE, SiteB = INDEX_NONE;
	TOptional<FVector2D> TestMouse;
	FVector2D TipPlace = FVector2D::ZeroVector;
	float TipRest = 0.f;
};
