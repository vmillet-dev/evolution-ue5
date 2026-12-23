// Evolution — a species is born: the scene, in the world, then the meeting.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "EvoBirthPageWidget.generated.h"

class UButton;
class UEditableTextBox;
class UEvoFigure;
class UEvoPortraitDisc;
class UImage;
class UTextBlock;
class UTexture2D;
struct FEvoSpecies;

/**
 * The best moment of the game, in two steps. The scene: time slows down, the camera goes to the first of the lineage, one sentence says what has just happened. The meeting:
 * the animal large, its name to choose, its mother beside it and what sets them apart, in words; the figures wait in its sheet. Several births at once make a queue, never
 * two meetings, and one that happens while a page is read waits until it is closed. The player who does not want time to stop (options) has nothing to do: the scene passes
 * by itself, and not one after the other. Nothing here changes the simulation but the name: another one is drawn by the page itself.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoBirthPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	enum class EStep : uint8 { Scene, Meeting };
	/** Births that wait for their turn; beyond, their card in the news is enough. */
	static constexpr int32 MaxWaiting = 3;
	static constexpr int32 MaxDifferences = 3;
	static constexpr int32 MaxLetters = 22;

	/** A species has just split. Time slows down, then stops if the player wants it (options), and starts again once she is named. */
	void Present(int32 SpeciesId, int32 Cell);
	/** Whether this birth has its scene, now or right after the one on screen; otherwise the news tell it. */
	bool Shows(int32 SpeciesId) const;
	/** The world is on screen again: the next one that waits, or time and the camera go back to what they were doing. */
	void Settle();
	bool IsPending() const { return !Waiting.IsEmpty() || bHolds || bAway; }
	/** From the scene to the meeting. */
	UFUNCTION() void Meet();
	/** Another name: never one that a species of this planet already has. */
	UFUNCTION() void Suggest();
	/** This is their name: the game goes on where it was. */
	UFUNCTION() void Accept();
	/** The same, then the tree of life. */
	UFUNCTION() void ShowTree();

	EStep GetStep() const { return Step; }
	int32 GetNumWaiting() const { return Waiting.Num(); }
	/** The animal of the scene. */
	int32 GetAnimal() const { return Animal; }
	FString GetTyped() const;
	void Type(const FString& Name);
	/** Nobody waits any more, time and the camera stay as they are (scripts, another world). */
	void Forget();

	virtual int32 GetSubject() const override { return Species; }
	virtual FText GetPageName() const override;
	virtual bool HoldsNews() const override { return true; }
	virtual bool GoBack() override;

	/** How close the camera comes to the animal: the part of the screen it takes from nose to tail, and from its feet to the top of its head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Birth", meta = (ClampMin = "0.1", ClampMax = "1")) float SceneWidth = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Birth", meta = (ClampMin = "0.1", ClampMax = "1")) float SceneHeight = 0.58f;
	/** Seconds before the button. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Birth", meta = (ClampMin = "0")) float ButtonDelay = 1.2f;
	/** When time does not stop: how long the scene lasts by itself, and the rest before another one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Birth", meta = (ClampMin = "2")) float PassingSeconds = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Birth", meta = (ClampMin = "0")) float RestSeconds = 25.f;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void Refresh() override;
	virtual void OnClosed() override;

	UFUNCTION() void HandleName(const FText& Text, ETextCommit::Type Method);

	/** The scene: two bands, the night that rises for the words. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ScenePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> TopBand;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Shade;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SceneTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SceneLine;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> MeetPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> MeetButton;

	/** The meeting: the world in the dark, a light for her alone. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> MeetingPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Light;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoFigure> Figure;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WhenText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> NameBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AnotherButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> MotherDisc;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> DaughterDisc;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StoryText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AcceptButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> TreeButton;

private:
	struct FBirth { int32 Species = INDEX_NONE; int32 Cell = INDEX_NONE; };
	void Begin(const FBirth& Birth);
	/** Writes the name if it is another one. */
	void Keep();
	/** Time stops for this moment. */
	void Hold();
	/** The camera goes to her and turns around her until she is seen from her front, a little aside. bFirst: from the side where nobody hides her, and at night a little daylight for her. */
	void Look(bool bFirst = false);
	/** How many others stand between her and a camera that looks that way. */
	int32 CountBefore(const FVector& Feet, const FVector& Away, float Distance, float Half) const;
	/** The three rings on the ground around her, where she stands now. */
	void DrawRings();
	const FEvoSpecies* FindBorn() const;
	/** The first of the lineage if it still lives, otherwise the closest to her among the living. */
	int32 FindAnimal() const;

	TArray<FBirth> Waiting;
	int32 Species = INDEX_NONE, Animal = INDEX_NONE, Place = INDEX_NONE;
	EStep Step = EStep::Scene;
	/** Time is stopped for the births, or will be at the end of the slow motion: it starts again after the last one. */
	bool bHolds = false;
	/** This scene waits for the player; otherwise it passes by itself. */
	bool bWaits = true;
	/** The camera left this place for the first of them. */
	bool bAway = false;
	AEvoOrbitCameraPawn::FPlace Before;
	double Since = 0., Ended = -1.e9;
	/** On the ground, in the world. */
	TArray<FVector> Rings[3];
	FVector RingsAt = FVector::ZeroVector;
	/** She looks to the right of the screen (1) or to the left (-1), and how much towards us (0: from the side). */
	double Flank = 1., Facing = 0.5;
	int32 Draws = 0;
	FString Typed;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> ShadeTexture;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> LightTexture;
};
