// Evolution — the chronicle: the hills of the living along time, their moments, and what followed from the one chosen.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoBookViewWidget.h"
#include "UI/EvoChronicleTell.h"
#include "EvoChronicleViewWidget.generated.h"

class UEvoAimWidget;
class UEvoFigure;
class UEvoIdButton;
class UEvoPortraitDisc;
class UEvoStepRow;
class UEvoTimeline;
class UButton;
class UImage;
class UPanelWidget;
class UTextBlock;

/**
 * Above, every species as a layer of the same hill, the eras, the moments planted at their time (UEvoTimeline). Below, the moment chosen: what it was, then
 * what followed, card after card, each link drawn as sure as it is: a line, dashes, dots. A card leads to its own moment. A click in an era zooms on it.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoChronicleViewWidget : public UEvoBookViewWidget
{
	GENERATED_BODY()

public:
	virtual int32 GetEntry() const override { return Asked; }
	virtual void ShowEntry(int32 Entry) override;
	virtual void OnEntered() override;
	virtual bool GoBack() override;
	virtual void RunAction(FName Command, int32 Value) override;
	/** Under what is told. */
	virtual FVector2D GetBannerPlace() const override { return FVector2D(48., 990.); }
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	const TArray<FEvoStoryMoment>& GetMoments() const { return Moments; }
	const FEvoStory& GetStory() const { return Story; }
	const TArray<FEvoHill>& GetHills() const { return Hills; }
	const UEvoTimeline* GetLine() const { return Line; }
	int32 GetNumCards() const { return Seats.Num(); }
	bool IsZoomed() const { return Zoomed != INDEX_NONE; }

	static constexpr int32 HillSteps = 240;
	static constexpr int32 MaxCards = 9;
	/** As many discs as the widest line can hold side by side. */
	static constexpr int32 MaxFaces = 48;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandleMoment(int32 Id);
	UFUNCTION() void HandleBand(int32 Band);
	UFUNCTION() void HandleCard(int32 Card);
	UFUNCTION() void HandlePlace();
	UFUNCTION() void HandleCause();
	UFUNCTION() void HandleBefore() { Move(-1); }
	UFUNCTION() void HandleAfter() { Move(1); }
	UFUNCTION() void HandleFilter();
	UFUNCTION() void HandleFilterPicked(int32 Which);
	UFUNCTION() void HandleMore();
	UFUNCTION() void HandleSpecies();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Sky;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTimeline> Line;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> StoryPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EmptyText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KickerText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FactsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CauseButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CauseText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PlaceButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SpeciesButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BeforeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AfterButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Legend;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;
	/** Lines from what is told to what followed. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAimWidget> Links;
	/** Without anything that followed: the animal it is about. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoFigure> Figure;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> MoreButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MoreText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FilterButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FilterText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> FilterList;

private:
	void ReadHistory();
	void ReadStory();
	void SeatCards();
	void DrawLinks();
	void PlaceFaces();
	void Move(int32 Step);
	/** The moment the page opens on when nothing is asked. */
	int32 FindFirst() const;
	void Span(float& OutFrom, float& OutTo) const;

	TArray<FEvoStoryMoment> Moments;
	TArray<FEvoHill> Hills;
	FEvoStory Story;
	/** Cards on the screen: index in the story, column, row. */
	struct FSeat { int32 Card = INDEX_NONE; int32 Column = 0; int32 Row = 0; };
	TArray<FSeat> Seats;
	int32 NumHidden = 0;
	/** Pages of cards already turned. */
	int32 Turned = 0;
	/** What was asked for (an event), and the moment that stands for it. */
	int32 Asked = INDEX_NONE;
	int32 Chosen = INDEX_NONE;
	EEvoStoryFilter Filter = EEvoStoryFilter::All;
	int32 Zoomed = INDEX_NONE;
	int64 Game = 0;
	double HistoryClock = 0., StoryClock = 0.;
	float LastWidth = 0.f;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoStepRow>> CardRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> FacePart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPortraitDisc>> Faces;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoIdButton>> FilterPicks;
};
