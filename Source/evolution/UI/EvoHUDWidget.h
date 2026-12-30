// Evolution — root of the interface in play: two edges (goal, season, research at the top; species, tools, lenses, small planet at the bottom),
// the world in between, and the dialogs over it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "Powers/EvoShelf.h"
#include "EvoHUDWidget.generated.h"

class UButton;
class UTextBlock;
class UEvoAimWidget;
class UEvoAnimalCardWidget;
class UEvoAnimalPageWidget;
class UEvoPageWidget;
class UEvoSpeciesPageWidget;
class UEvoBannerWidget;
class UEvoNewsThreadWidget;
class UEvoBottomLineWidget;
class UEvoEdgeCardWidget;
class UEvoFindTrayWidget;
class UEvoHandle;
class UEvoLabCardWidget;
class UEvoLensLegendWidget;
class UEvoLensTrayWidget;
class UEvoLineagePageWidget;
class UEvoMarksWidget;
class UEvoMiniPlanetWidget;
class UEvoObjectivePanelWidget;
class UEvoPlaceCardWidget;
class UEvoStakesCardWidget;
class UEvoTimePanelWidget;
class UEvoTipWidget;
class UEvoToolTrayWidget;
class UEvoYearCardWidget;
struct FEvoAimLine;
struct FEvoProjector;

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
	class UEvoObserveWidget* GetObserve() const { return Observe; }
	/** To the photographs of the player. */
	/** The album (0), or one of its photographs in large. While one watches: the observation is taken up again afterwards. */
	void ShowPhotos(int32 Number = 0);
	UFUNCTION() void HandleAlbum();
	/** The player goes somewhere else: the observation left for a page does not come back. */
	void ForgetObservation() { bObserveAgain = false; }
	UFUNCTION() void LeaveObservation() { if (bObserving) { ToggleObservation(); } }

	/** Opens a family of tools or the lenses above the bottom line; the same again closes it. Lets go of a tool of another family. */
	UFUNCTION() void OpenShelf(EEvoShelf InShelf);
	/** False: nothing was open. */
	bool CloseShelf();
	EEvoShelf GetShelf() const { return Shelf; }
	/** A number key (0 to 9 for 1 to 0): a family, then a tool of the family open. Two digits always lead to the same tool. */
	void PressDigit(int32 Digit);
	UEvoToolTrayWidget* GetTray() const { return Tray; }
	/** A portrait clicked: lights its species, then leads from herd to herd (INDEX_NONE: closes what it had opened). */
	UFUNCTION() void ChooseSpecies(int32 SpeciesId);
	int32 GetChosenSpecies() const { return Chosen; }
	/** Tab: the next herd of the species chosen, of the most numerous one when none is. */
	void NextHerd();
	/** The herd whose mark is under the mouse: flies there. False: no mark there. */
	bool PressMark();
	/** The animal under the mouse as it is drawn, among those close to a cell (INDEX_NONE: none). */
	int32 FindAnimal(int32 Cell) const;
	/** Middle of the body of an animal on the screen and half its length there. False: behind the planet. */
	bool LocateAnimal(const FEvoProjector& View, int32 CreatureId, FVector2D& OutBody, float& OutReach) const;
	UEvoFindTrayWidget* GetFindTray() const { return FindTray; }
	UEvoLensTrayWidget* GetLensTray() const { return LensTray; }
	const UEvoPlaceCardWidget* GetPlaceCard() const { return PlaceCard; }
	const UEvoMarksWidget* GetMarks() const { return Marks; }
	const UEvoMarksWidget* GetSigns() const { return Signs; }
	const UEvoNewsThreadWidget* GetNews() const { return News; }
	const UEvoBannerWidget* GetBanner() const { return Banner; }

	/** The tree of life, on a species. bBirth: it has just been born. */
	void ShowLineage(int32 SpeciesId, bool bBirth = false);
	UEvoLineagePageWidget* GetLineagePage() const { return LineagePage; }
	/** A species is born: the scene, then the meeting. Another one under way, or a page open: it waits its turn. */
	void ShowBirth(int32 SpeciesId, int32 Cell);
	/** A great moment has the screen: announcements wait, and nothing of the HUD is drawn over it. */
	bool IsSilent() const;
	/** What must be done before a dialog takes the screen: what is open gives way. */
	void MakeRoom();
	class UEvoBirthPageWidget* GetBirthPage() const { return BirthPage; }
	/** Nothing lives any more: how it happened, and what can follow. By itself once, then from the bottom line. */
	UFUNCTION() void ShowSilence();
	class UEvoSilencePageWidget* GetSilencePage() const { return SilencePage; }
	class UEvoVerdictPageWidget* GetVerdictPage() const { return VerdictPage; }
	/** Opens the book of the planet on a page (the other dialogs close). */
	void ShowBook(EEvoBookPage Page, int32 Subject = INDEX_NONE);
	/** The ideas for a choice that waits. False: none waits, or it was put off (until the next milestone, unless asked anyway). */
	bool ShowIdeas(bool bAnyway = false);
	/** "Later": the button of the research leads to the tree again. */
	void PutIdeasOff();
	/** A node has just been chosen: what it changes. */
	void ShowOpened(int32 Node);
	class UEvoIdeasPageWidget* GetIdeasPage() const { return IdeasPage; }
	class UEvoOpenedPageWidget* GetOpenedPage() const { return OpenedPage; }
	/** Back to the world with a tool of the palette in hand (index in the available powers). */
	void TakeTool(int32 PowerIndex);
	/** A challenge has just been decided: pause, record, and the report. */
	UFUNCTION() void ShowReport();
	UEvoBookWidget* GetBook() const { return Book; }
	/** Sheet of an animal, living or not (the other dialogs close). */
	void ShowAnimal(int32 CreatureId);
	UEvoAnimalPageWidget* GetAnimalPage() const { return AnimalPage; }
	/** Page of a species, living or not. */
	void ShowSpecies(int32 SpeciesId);
	UEvoSpeciesPageWidget* GetSpeciesPage() const { return SpeciesPage; }
	/** Closes the pages and forgets the way back: the world again. */
	void ClosePages();
	/** Where the way back of the page open leads: the name of the page before, or the planet. */
	FText GetBackName() const;
	/** A page takes the whole screen: the two edges leave it to it. */
	bool IsPageOpen() const;
	/** As the button of the book: what waits in the research, the page seen last, or closed. */
	void ToggleBook() { ToggleResearch(); }
	TArray<UEvoPageWidget*> GetPages() const;
	/** Its two populations face to face. */
	void ShowComparison(int32 SpeciesId);
	class UEvoComparisonPageWidget* GetComparisonPage() const { return ComparisonPage; }
	/** A page led to the one open. */
	bool HasWayBack() const { return !Trail.IsEmpty(); }
	/** Closes the dialog in front, or leaves the observation. False: there was none. Whole page: even if something in it could close first (its arrow, not Escape). */
	bool CloseDialog(bool bWholePage = false);

	UEvoBottomLineWidget* GetLine() const { return Line; }
	/** What the mouse finds in the world, for the checks. */
	FString DescribeHover() const;
	/** The player looks for something, under a lens and with an empty hand: the place under the mouse is told. */
	bool ReadsGround() const;
	/** In the middle of something: a dialog, a tool in hand, an animal met, a map. An announcement stays small then, and lets the mouse through. */
	bool IsBusy() const;
	/** Checks: the mouse is there, in the pixels of the screen (unset: the real one, or none in a game driven by a script). */
	void SetTestMouse(const TOptional<FVector2D>& Point) { TestMouse = Point; }
	/** The same in the pixels of the viewport, for the ground under it. False: no mouse of the checks. */
	bool GetTestPixel(FVector2D& Out) const;
	const UEvoTipWidget* GetTip() const { return Tip; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void ToggleResearch();
	UFUNCTION() void OpenMenu();
	UFUNCTION() void HandleSpecies(int32 SpeciesId);
	UFUNCTION() void HandleNewWorld();
	/** A news clicked: to the place, to the animals, or to the page that says more. */
	UFUNCTION() void HandleNews(int32 NewsId);
	/** Its page in the chronicle. */
	UFUNCTION() void HandleWhy(int32 NewsId);
	UFUNCTION() void HandleNewsClosed(int32 NewsId);

	void ApplyShelf();
	/** Puts a page on the screen; the one that led to it is kept on the way back. */
	void OpenPage(UEvoPageWidget& Page, int32 Subject);
	/** The pages that led to the one open, the first one first. */
	struct FPageStep { TWeakObjectPtr<UEvoPageWidget> Page; int32 Subject = INDEX_NONE; };
	TArray<FPageStep> Trail;
	/** The two edges go for a page or for the observation, and come back after. */
	UFUNCTION() void ApplyEdges();
	/** Legends of the map shown: beside the tray of the lenses, or the small one above the small planet. */
	void RefreshLegends();
	void Arrange();
	/** Everything drawn over the world or tied to it: the zone of a tool, the animal met, the marks of the herds. */
	void UpdateWorld(const FGeometry& Geometry, float InDeltaTime);
	/** Ring, thread and card of the tool in hand, or the axis of the planet. */
	void UpdateAim(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines);
	/** Ring at the feet of the animal met, thread and card; closes them when it dies or is out of sight. */
	void UpdateAnimal(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines);
	void UpdateMarks(const FEvoProjector& View, float InDeltaTime);
	/** Time passes on the news: the announcement of the moment, the thread. */
	void UpdateNews();
	/** Lowest pixel of the news: above the small planet, or above the small legend. */
	float GetNewsFloor() const;
	/** The news planted where they happened, and the way of those who moved on. */
	void UpdateSigns(const FEvoProjector& View, TArray<FEvoAimLine>& Lines);
	/** Pieces of the two edges and cards that stay in place: a mark under one of them could not be read. */
	TArray<FBox2D> GetEdges() const;
	/** A place of the ground on the screen, high enough above the horizon and clear of the edges. False: out of sight. */
	bool LocateGround(const FEvoProjector& View, const FVector3f& Direction, int32 Cell, TConstArrayView<FBox2D> Edges, FVector2D& Out) const;
	/** Circle under the mouse, thread and card of the place it is on. */
	void UpdatePlace(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines);
	/** A circle of a few pixels around a point of the screen. */
	static FEvoAimLine MakeCircle(const FVector2D& Centre, double Radius, const FLinearColor& Colour, float Thickness);
	/** Where a piece stands, in the pixels of the HUD (invalid when it is hidden). */
	FBox2D RectOf(const UWidget* Piece) const;
	void DrawRing(const FEvoProjector& View, TArray<FEvoAimLine>& Lines, int32 Cell, float Radius, const FLinearColor& Colour, bool bDotted, FBox2D& OutZone);
	void DrawAxis(const FEvoProjector& View, TArray<FEvoAimLine>& Lines);
	/**
	 * Beside a zone of the screen, on the side it already stands, never out of the screen, nor over the two edges or the other cards. The thread
	 * leaves the edge of the zone, or a point of it (Body): at an angle then, and straight to the card.
	 */
	void PlaceBeside(UEvoUserWidget* Card, const FBox2D& Zone, const FVector2D& Screen, float InDeltaTime, TArray<FEvoAimLine>& Lines, const FVector2D* Body = nullptr);
	UFUNCTION() void HandleAxis(FVector2D ScreenPoint);
	void UpdateTip(const FGeometry& Geometry);
	/** The herd or the animal under the mouse, when it is free: a word on it, and the hand of the cursor. */
	bool ReadWorld(const FGeometry& Geometry, const FVector2D& Mouse, FEvoTip& OutTip, FGeometry& OutAnchor);
	UFUNCTION() void HandleEdge();
	/** Opens the tray on a species without moving the camera nor closing the card of an animal. */
	void LightSpecies(int32 SpeciesId);
	TOptional<FVector2D> GetMouse() const;
	/** Next milestone of the research and how far it is. */
	FText DescribeNextMilestone() const;

	// ---------------------------------------------------------------- Two edges

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoObjectivePanelWidget> ObjectivePanel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTimePanelWidget> TimePanel;
	/** Research, or the book of the planet in free evolution, and the menu. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> TopRight;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> TopVeil;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResearchButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ResearchLabel;
	/** A choice waits. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ResearchDot;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> MenuButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoBottomLineWidget> Line;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoMiniPlanetWidget> MiniPlanet;

	// ---------------------------------------------------------------- What the game says, in the middle

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTipWidget> Tip;
	/** The large announcement, in front of everything. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoBannerWidget> Banner;
	/** The last news, on the right. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoNewsThreadWidget> News;
	/** The same, planted in the world. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoMarksWidget> Signs;
	/** Time is stopped, the rest still answers: a line all around the screen, and what can be done meanwhile. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> StopFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PausedPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PausedKeyText;
	/** Watching without the interface: the only piece left then. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoObserveWidget> Observe;
	/** Advice of the level for a beginner. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> HintPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HintText;
	/** Short answer to a gesture: refused, confirmed, undone. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> StatusPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;

	// ---------------------------------------------------------------- Tools

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoToolTrayWidget> Tray;
	/** Every line drawn over the world. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAimWidget> Aim;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoStakesCardWidget> StakesCard;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLabCardWidget> LabCard;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoYearCardWidget> YearCard;
	/** Sky and seasons: the end of the axis, dragged with the mouse, and its angle. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoHandle> AxisHandle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> AxisPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AxisText;

	// ---------------------------------------------------------------- Animals: where they are, and the one met

	/** Same place and same size as the tray of the tools. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoFindTrayWidget> FindTray;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoMarksWidget> Marks;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoEdgeCardWidget> EdgeCard;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAnimalCardWidget> AnimalCard;

	// ---------------------------------------------------------------- Lenses: the maps of the world, their legend, the place under the mouse

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLensTrayWidget> LensTray;
	/** Large, on the left, with what each species stands. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLensLegendWidget> Legend;
	/** Small, above the small planet, while the tray is closed. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLensLegendWidget> LensKey;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPlaceCardWidget> PlaceCard;

	// ---------------------------------------------------------------- Dialogs

	/** Pages: the whole screen (UEvoPageWidget). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAnimalPageWidget> AnimalPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoSpeciesPageWidget> SpeciesPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLineagePageWidget> LineagePage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoComparisonPageWidget> ComparisonPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoBookWidget> Book;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoIdeasPageWidget> IdeasPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoOpenedPageWidget> OpenedPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoBirthPageWidget> BirthPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoSilencePageWidget> SilencePage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoVerdictPageWidget> VerdictPage;

	/** Seconds the mouse rests on a piece before it is explained. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface", meta = (ClampMin = "0"))
	float TipDelay = 0.4f;

	/** Marks with a portrait at the same time, the largest herds first; the others are dots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface", meta = (ClampMin = "1"))
	int32 MaxMarks = 14;

private:
	/** Milestones reached when the ideas were put off. */
	int32 PutOff = INDEX_NONE;
	EEvoShelf Shelf = EEvoShelf::None;
	int32 Chosen = INDEX_NONE;
	/** Tool in hand at the last refresh: one taken with a key opens its family. */
	int32 LastTool = INDEX_NONE;
	bool bObserving = false;
	/** A great moment came while watching: one goes on watching after it. */
	bool bObserveAgain = false;
	/** Stakes told by the card (AEvoPlayerController::GetStakesSerial). */
	int32 ToldStakes = INDEX_NONE;
	/** Rings on the ground, worked out when the zone changes: only their place on the screen follows the camera. */
	struct FRing { int32 Cell = INDEX_NONE; float Radius = -1.f; int32 Surface = INDEX_NONE; TArray<FVector> Points; };
	FRing Rings[4];
	int32 RingsUsed = 0;
	/** Side of its zone the card stands on. */
	bool bCardOnLeft = false;

	/** The animal met: kept for the time its card fades out, also when it has just died. */
	struct FMet
	{
		int32 Id = INDEX_NONE;
		FVector Feet = FVector::ZeroVector;
		float HalfLength = 1.f, Middle = 1.f;
		/** Already shown on the screen, and seconds since it no longer is in the frame. */
		bool bSeen = false;
		float Unseen = 0.f;
	};
	FMet Met;
	/** Where each mark stands (from the centre of the planet): it glides to where its herd has gone. */
	TArray<FVector3f> MarkPlaces;
	int32 MarkedSpecies = INDEX_NONE;
	/** The herd the card at the edge leads to, and its side. */
	int32 EdgeHerd = INDEX_NONE;
	bool bEdgeLeft = false;
	/** Under the mouse, looked for a few times per second (real time of the next look). */
	int32 HotAnimal = INDEX_NONE, HotHerd = INDEX_NONE, HotNews = INDEX_NONE;
	double NextLook = 0.;
	/** Real time of the last look at the news. */
	double NewsClock = 0.;
	/** Where the thread begins when it is unfolded. */
	float NewsTop = 430.f;
	/** Real time since the mouse is on the planet under a lens: its card waits a moment. */
	double PlaceSince = 0.;
	/** Axis of the planet on the screen: middle, direction of the pole. */
	FVector2D AxisMiddle = FVector2D::ZeroVector, AxisUp = FVector2D(0., -1.);

	TOptional<FVector2D> TestMouse;
	FVector2D TipPlace = FVector2D::ZeroVector;
	/** Real time since the mouse rests there (0: on nothing). */
	double TipSince = 0.;
};
