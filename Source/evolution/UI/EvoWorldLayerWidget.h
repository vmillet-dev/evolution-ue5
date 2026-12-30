// Evolution — what the interface draws over the world and ties to it: the zone of a tool, the animal met, the marks of the herds, the news where they happened.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "UI/Kit/EvoLayout.h"
#include "EvoWorldLayerWidget.generated.h"

class UEvoAimWidget;
class UEvoAnimalCardWidget;
class UEvoEdgeCardWidget;
class UEvoHandle;
class UEvoLabCardWidget;
class UEvoMarksWidget;
class UEvoPlaceCardWidget;
class UEvoStakesCardWidget;
class UEvoYearCardWidget;
struct FEvoAimLine;
struct FEvoCreature;
struct FEvoProjector;

/** What the layer has to know of the rest of the interface, told by the HUD at each frame. The rectangles are in the pixels of the HUD. */
struct FEvoLayerState
{
	/** A page has the screen. */
	bool bPage = false;
	/** Watching without the interface: nothing of the game stays on the screen. */
	bool bObserving = false;
	/** The place under the mouse is told. */
	bool bGround = false;
	/** Species whose herds are marked, and the herd the tray stands on. */
	int32 Species = INDEX_NONE;
	int32 Herd = INDEX_NONE;
	/** News on the screen, planted where they happened. */
	bool bNews = false;
	TArray<int32> News;
	/** Pieces that stay in place: nothing could be read under them. */
	TArray<FBox2D> Edges;
	/** Those a card must not cover. */
	TArray<FBox2D> Kept;
	/** Highest pixel of the bottom line, and of the trays that open above it: the cards leave them their place, open or not. */
	double LineTop = 0.;
	double TrayTop = 0.;
	/** Advice or answer above the bottom line, and the thread of the news. */
	FBox2D Words = FBox2D(ForceInit);
	FBox2D Thread = FBox2D(ForceInit);
	/** Pixels of the screen. Unset: no mouse. */
	TOptional<FVector2D> Mouse;
};

DECLARE_DELEGATE_OneParam(FEvoAnimalMet, const FEvoCreature*);

/** The cards that follow something of the world stand here too. The HUD tells the layer what surrounds it (FEvoLayerState); the layer never asks. */
UCLASS(Abstract)
class EVOLUTION_API UEvoWorldLayerWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Once per frame, after the camera. */
	void Update(FEvoLayerState&& InState, float InDeltaTime);

	/** Under a point of the screen (INDEX_NONE: nothing there). */
	int32 GetHerdAt(const FVector2D& Mouse) const;
	int32 GetNewsAt(const FVector2D& Mouse) const;
	/** The animal under the mouse as it is drawn, among those close to a cell (INDEX_NONE: none). */
	int32 FindAnimal(int32 Cell) const;
	/** Middle of the body of an animal on the screen and half its length there. False: behind the planet. */
	bool LocateAnimal(const FEvoProjector& View, int32 CreatureId, FVector2D& OutBody, float& OutReach) const;
	/** The herd, the news or the animal under the mouse: a word on it, and the hand of the cursor. bOnWorld: no piece of the interface is there. */
	bool ReadWorld(const FVector2D& Mouse, bool bOnWorld, FEvoTip& OutTip, FGeometry& OutAnchor);
	/** What ReadWorld found last: the same thing keeps its number while it moves. */
	FIntVector GetHot() const { return FIntVector(HotAnimal, HotHerd, HotNews); }
	/** Left edge of the year ahead, in the pixels of the HUD. Unset: not shown. */
	TOptional<double> GetYearLeft() const;

	const UEvoMarksWidget* GetMarks() const { return Marks; }
	const UEvoMarksWidget* GetSigns() const { return Signs; }
	const UEvoPlaceCardWidget* GetPlaceCard() const { return PlaceCard; }

	/** Another animal is met, or the card of the last one has gone (null). */
	FEvoAnimalMet OnMet;
	/** The card at the edge clicked: to the largest herd out of sight. */
	TDelegate<void(int32)> OnHerd;
	/** The axis of the planet has just been turned. */
	FSimpleDelegate OnAxisMoved;

	virtual bool CoversPoint(const FVector2D& ScreenPoint) const override { return CoversAny(ScreenPoint); }
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override { return ReadAnyTip(ScreenPoint, OutTip, OutAnchor); }

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

	/** Ring, thread and card of the tool in hand, or the axis of the planet. */
	void UpdateAim(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines);
	/** Ring at the feet of the animal met, thread and card; closes them when it dies or is out of sight. */
	void UpdateAnimal(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines);
	void UpdateMarks(const FEvoProjector& View, float InDeltaTime);
	/** The way to the largest herd out of sight, on the side it stands. */
	void PlaceEdgeCard();
	/** The news planted where they happened, and the way of those who moved on. */
	void UpdateSigns(const FEvoProjector& View, TArray<FEvoAimLine>& Lines);
	/** Circle under the mouse, thread and card of the place it is on. */
	void UpdatePlace(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines);
	/** A place of the ground on the screen, high enough above the horizon and clear of the edges. False: out of sight. */
	bool LocateGround(const FEvoProjector& View, const FVector3f& Direction, int32 Cell, TConstArrayView<FBox2D> Edges, FVector2D& Out) const;
	/** A circle of a few pixels around a point of the screen. */
	static FEvoAimLine MakeCircle(const FVector2D& Centre, double Radius, const FLinearColor& Colour, float Thickness);
	void DrawRing(const FEvoProjector& View, TArray<FEvoAimLine>& Lines, int32 Cell, float Radius, const FLinearColor& Colour, bool bDotted, FBox2D& OutZone);
	void DrawAxis(const FEvoProjector& View, TArray<FEvoAimLine>& Lines);
	/**
	 * Beside a zone of the screen, on the side it already stands, never out of the screen, nor over the two edges or the other cards. The thread
	 * leaves the edge of the zone, or a point of it (Body): at an angle then, and straight to the card.
	 */
	void PlaceBeside(UEvoUserWidget* Card, const FBox2D& Zone, const FVector2D& Screen, float InDeltaTime, TArray<FEvoAimLine>& Lines, const FVector2D* Body = nullptr);
	UFUNCTION() void HandleAxis(FVector2D ScreenPoint);
	UFUNCTION() void HandleEdge() { OnHerd.ExecuteIfBound(EdgeHerd); }

	/** Under the words of the top edge. It lies over the lines and the marks, and under the cards. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> TopVeil;
	/** Every line drawn over the world. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAimWidget> Aim;
	/** Where the herds of the species chosen are, and where the news happened. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoMarksWidget> Marks;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoMarksWidget> Signs;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoEdgeCardWidget> EdgeCard;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoAnimalCardWidget> AnimalCard;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoStakesCardWidget> StakesCard;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoLabCardWidget> LabCard;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoYearCardWidget> YearCard;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPlaceCardWidget> PlaceCard;
	/** Sky and seasons: the end of the axis, dragged with the mouse, and its angle. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoHandle> AxisHandle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> AxisPill;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AxisText;

	/** Marks with a portrait at the same time, the largest herds first; the others are dots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface", meta = (ClampMin = "1")) int32 MaxMarks = 14;
	/** Where the stakes of a tool that holds the whole planet are told: its card has no zone to stand beside. From the right and from the top of the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface") FVector2D GlobalStakesPlace = FVector2D(48., 190.);

private:
	FEvoLayerState State;
	FEvoRestingPlaces Rest;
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
	/** Real time since the mouse is on the planet under a lens: its card waits a moment. */
	double PlaceSince = 0.;
	/** Axis of the planet on the screen: middle, direction of the pole. */
	FVector2D AxisMiddle = FVector2D::ZeroVector, AxisUp = FVector2D(0., -1.);
};
