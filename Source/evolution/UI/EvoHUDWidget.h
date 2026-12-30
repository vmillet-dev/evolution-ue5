// Evolution — root of the interface in play: two edges (goal, season, research at the top; species, tools, lenses, small planet at the bottom),
// the world in between, and the dialogs over it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "UI/Kit/EvoLayout.h"
#include "Powers/EvoShelf.h"
#include "EvoHUDWidget.generated.h"

class UEvoBannerWidget;
class UEvoBottomLineWidget;
class UEvoFindTrayWidget;
class UEvoLensLegendWidget;
class UEvoLensTrayWidget;
class UEvoMiniPlanetWidget;
class UEvoNewsThreadWidget;
class UEvoObjectivePanelWidget;
class UEvoObserveWidget;
class UEvoPagesWidget;
class UEvoTimePanelWidget;
class UEvoTipWidget;
class UEvoToolTrayWidget;
class UEvoWorldLayerWidget;
class UButton;
class UTextBlock;
struct FEvoCreature;
struct FEvoLayerState;

/**
 * Holds what is open and where each piece stands; the pieces are their own Widget Blueprints. What is drawn over the world is the business of the layer
 * (UEvoWorldLayerWidget), the screens that of the pages (UEvoPagesWidget). Only what answers the mouse stops it: under a veil, a hint or an announcement the planet
 * can still be clicked.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoHUDWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	// ---------------------------------------------------------------- Mouse

	/** Is the mouse on a piece of the interface? The planet does not answer there. */
	bool BlocksPlanetInput() const;
	bool BlocksPlanetAt(const FVector2D& ScreenPoint) const;
	/** The herd or the news whose mark is under the mouse: flies there. False: no mark there. */
	bool PressMark();

	// ---------------------------------------------------------------- Watching without the interface

	/** Everything goes but the season, the speeds and the animal followed (P). */
	void ToggleObservation();
	UFUNCTION() void LeaveObservation() { if (bObserving) { ToggleObservation(); } }
	bool IsObserving() const { return bObserving; }
	/** The album (0), or one of its photographs in large. While one watches: the observation is taken up again afterwards. */
	void ShowPhotos(int32 Number = 0);
	/** The player goes somewhere else: the observation left for a page does not come back. */
	void ForgetObservation() { bObserveAgain = false; }

	// ---------------------------------------------------------------- What stands above the bottom line

	/** Opens a family of tools or the lenses above the bottom line; the same again closes it. Lets go of a tool of another family. */
	UFUNCTION() void OpenShelf(EEvoShelf InShelf);
	/** False: nothing was open. */
	bool CloseShelf();
	EEvoShelf GetShelf() const { return Shelf; }
	/** A number key (0 to 9 for 1 to 0): a family, then a tool of the family open. Two digits always lead to the same tool. */
	void PressDigit(int32 Digit);
	/** Back to the world with a tool of the palette in hand (index in the available powers). */
	void TakeTool(int32 PowerIndex);
	/** A portrait clicked: lights its species, then leads from herd to herd (INDEX_NONE: closes what it had opened). */
	UFUNCTION() void ChooseSpecies(int32 SpeciesId);
	int32 GetChosenSpecies() const { return Chosen; }
	/** Tab: the next herd of the species chosen, of the most numerous one when none is. */
	void NextHerd();

	// ---------------------------------------------------------------- Pages

	/** Sheet of an animal, living or not. */
	void ShowAnimal(int32 CreatureId);
	/** Page of a species, living or not. */
	void ShowSpecies(int32 SpeciesId);
	/** The tree of life, on a species. bBirth: it has just been born. */
	void ShowLineage(int32 SpeciesId, bool bBirth = false);
	/** Its two populations face to face. */
	void ShowComparison(int32 SpeciesId);
	/** The book of the planet on one of its pages. */
	void ShowBook(EEvoBookPage Page, int32 Subject = INDEX_NONE);
	/** As the button of the book: what waits in the research, the page seen last, or closed. */
	void ToggleBook() { ToggleResearch(); }
	/** The ideas for a choice that waits. False: none waits, or it was put off (until the next milestone, unless asked anyway). */
	bool ShowIdeas(bool bAnyway = false);
	/** "Later": the button of the research leads to the tree again. */
	void PutIdeasOff();
	/** A node has just been chosen: what it changes. */
	void ShowOpened(int32 Node);
	/** A species is born: the scene, then the meeting. Another one under way, or a page open: it waits its turn. */
	void ShowBirth(int32 SpeciesId, int32 Cell);
	/** Nothing lives any more: how it happened, and what can follow. By itself once, then from the bottom line. */
	UFUNCTION() void ShowSilence();
	/** A challenge has just been decided: pause, record, and the report. */
	UFUNCTION() void ShowReport();
	/** Closes the pages and forgets the way back: the world again. */
	void ClosePages();
	/** Closes the dialog in front, or leaves the observation. False: there was none. Whole page: even if something in it could close first (its arrow, not Escape). */
	bool CloseDialog(bool bWholePage = false);
	/** A page takes the whole screen: the two edges leave it to it. */
	bool IsPageOpen() const;
	/** What must be done before a page takes the screen: what is open gives way. */
	void MakeRoom();

	/** A great moment has the screen: announcements wait, and nothing of the HUD is drawn over it. */
	bool IsSilent() const;
	/** In the middle of something: a dialog, a tool in hand, an animal met, a map. An announcement stays small then, and lets the mouse through. */
	bool IsBusy() const;
	/** The player looks for something, under a lens and with an empty hand: the place under the mouse is told. */
	bool ReadsGround() const;

	// ---------------------------------------------------------------- Pieces

	UEvoPagesWidget* GetPages() const { return Pages; }
	UEvoWorldLayerWidget* GetLayer() const { return Layer; }
	UEvoObserveWidget* GetObserve() const { return Observe; }
	UEvoBottomLineWidget* GetLine() const { return Line; }
	UEvoToolTrayWidget* GetTray() const { return Tray; }
	UEvoFindTrayWidget* GetFindTray() const { return FindTray; }
	UEvoLensTrayWidget* GetLensTray() const { return LensTray; }
	const UEvoNewsThreadWidget* GetNews() const { return News; }
	const UEvoBannerWidget* GetBanner() const { return Banner; }

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void ToggleResearch();
	UFUNCTION() void OpenMenu();
	UFUNCTION() void HandleSpecies(int32 SpeciesId);
	UFUNCTION() void HandleNewWorld();
	UFUNCTION() void HandleAlbum();
	/** A news clicked: to the place, to the animals, or to the page that says more. */
	UFUNCTION() void HandleNews(int32 NewsId);
	/** Its page in the chronicle. */
	UFUNCTION() void HandleWhy(int32 NewsId);
	UFUNCTION() void HandleNewsClosed(int32 NewsId);
	/** Another animal is met, or none any more (null). */
	void HandleMet(const FEvoCreature* Animal);

	void ApplyShelf();
	/** Opens the tray on a species without moving the camera nor closing the card of an animal. */
	void LightSpecies(int32 SpeciesId);
	/** The two edges go for a page or for the observation, and come back after. */
	void ApplyEdges();
	/** Legends of the map shown: beside the tray of the lenses, or the small one above the small planet. */
	void RefreshLegends();

	/** Each piece stands where the designer put it, and moves from there only when another one needs the place. */
	void Arrange();
	void PlaceBanner(const FVector2D& Screen);
	void PlaceTrays(const FVector2D& Screen);
	/** Advice and answers. */
	void PlaceWords(const FVector2D& Screen);
	void PlaceNews(const FVector2D& Screen);
	/** The tray open above the bottom line (null: none). */
	const UWidget* GetOpenTray() const;
	/** Time passes on the news: the announcement of the moment, the thread. */
	void UpdateNews();
	/** Lowest pixel of the news: above the small planet, or above the small legend. */
	double GetNewsFloor() const;
	/** The planet stands whole behind some pages and some tools. */
	void UpdateView();
	/** What the layer of the world has to know of the rest. */
	FEvoLayerState ReadState() const;
	void UpdateTip();
	bool ReadCornerTip(const FVector2D& Mouse, FEvoTip& OutTip, FGeometry& OutAnchor) const;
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

	// ---------------------------------------------------------------- Between them

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoWorldLayerWidget> Layer;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPagesWidget> Pages;
	/** Watching without the interface: the only piece left then. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoObserveWidget> Observe;

	// ---------------------------------------------------------------- What the game says, in the middle

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTipWidget> Tip;
	/** The large announcement, in front of everything. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoBannerWidget> Banner;
	/** The last news, on the right. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoNewsThreadWidget> News;
	/** Time is stopped, the rest still answers: a line all around the screen, and what can be done meanwhile. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> StopFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PausedPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PausedKeyText;
	/** Advice of the level for a beginner. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> HintPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HintText;
	/** Short answer to a gesture: refused, confirmed, undone. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> StatusPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;

	// ---------------------------------------------------------------- Trays above the bottom line, and the legends of the maps

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoToolTrayWidget> Tray;
	/** Same place and same size as the tray of the tools. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoFindTrayWidget> FindTray;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLensTrayWidget> LensTray;
	/** Large, on the left, with what each species stands. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLensLegendWidget> Legend;
	/** Small, above the small planet, while the tray is closed. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLensLegendWidget> LensKey;

	// ---------------------------------------------------------------- When the screen brings two pieces together

	/** Left between two pieces, one above the other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Layout", meta = (ClampMin = "0")) float GapAbove = 12.f;
	/** Left between two pieces side by side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Layout", meta = (ClampMin = "0")) float GapBeside = 16.f;
	/** How much higher an announcement stands while the player is in the middle of something: it is smaller then. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Layout") float BusyRise = 42.f;

private:
	FEvoRestingPlaces Rest;
	/** Milestones reached when the ideas were put off. */
	int32 PutOff = INDEX_NONE;
	EEvoShelf Shelf = EEvoShelf::None;
	int32 Chosen = INDEX_NONE;
	/** Tool in hand at the last refresh: one taken with a key opens its family. */
	int32 LastTool = INDEX_NONE;
	bool bObserving = false;
	/** A great moment came while watching: one goes on watching after it. */
	bool bObserveAgain = false;
	/** Real time of the last look at the news. */
	double NewsClock = 0.;
	/** Where the thread begins when it is unfolded. */
	double NewsTop = 0.;
};
