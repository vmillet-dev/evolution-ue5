// Evolution — a new planet: chosen, shaped and looked at before its first day.

#pragma once

#include "CoreMinimal.h"
#include "Planet/EvoPlanetSliders.h"
#include "Save/EvoRecords.h"
#include "UI/EvoPageWidget.h"
#include "EvoNewWorldPageWidget.generated.h"

class UEvoFigure;
class UEvoGlobeDisc;
class UEvoLevelDefinition;
class UEvoPlanetPreview;
class UEvoTrack;
class UEvoWorldRow;
class UBorder;
class UButton;
class UEditableTextBox;
class UImage;
class UPanelWidget;
class UTextBlock;
class UTexture2D;

/** One of the planets to start from: a world of the level, or a relief the player shaped. */
struct FEvoWorldChoice
{
	FName World;
	/** Without a slot: a world. */
	FEvoModelInfo Model;
	FText Name;
	FText Brief;
	bool IsModel() const { return !Model.Slot.IsEmpty(); }
	FString GetKey() const { return IsModel() ? Model.Slot : World.ToString(); }
};

/**
 * The planet is the form: the real one, on the whole screen, still and without anybody, changes as the sliders move and turns under the hand; the small ones below are painted.
 * Nothing is begun before "Give life". The page belongs to the main menu, whose planet it borrows (AEvoMenuGameMode).
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoNewWorldPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	/** Planets shown at once below; the others with the arrows. */
	static constexpr int32 MaxTiles = 7;

	/** The planet in the middle. True: the real one, begun again at each change (chosen by the owner). False: painted from other threads, plainer, for a machine that cannot follow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "New planet")
	bool bRealPlanet = true;

	/** The world described, before its first day: the one that is painted, or the one on the screen (null: none yet). */
	const UEvoSimulation* GetShown() const;
	/** World Id or slot of a model. */
	bool Choose(const FString& Key);
	const TArray<FEvoWorldChoice>& GetChoices() const { return Choices; }
	const FEvoWorldChoice* GetChosen() const { return Choices.IsValidIndex(Chosen) ? &Choices[Chosen] : nullptr; }
	UEvoLevelDefinition* GetLevel() const { return Level; }
	/** Positions from 0 to 1; below 0: as they are. */
	void Move(float Water, float Warmth, float Relief);
	const FEvoPlanetSliders& GetSliders() const { return Sliders; }
	void SetSeed(int32 InSeed);
	int32 GetSeed() const { return Seed; }
	void SetLife(bool bInLife);
	void SetFree(bool bInFree);
	/** What the game will start from. */
	FEvoGameSetup GetSetup() const;
	/** "Plain-8919-w57r40": everything another player needs to have the same planet. Read back, typed by hand too; a number alone is a seed. */
	FString GetCode() const;
	bool ReadCode(const FString& Code);
	/** The planet on the screen is the one described, and every small one is painted. */
	bool IsSettled() const;
	/** Milliseconds the last change took, and how many there were. */
	float GetShapeMs() const { return ShapeMs; }
	int32 GetNumShaped() const { return Shaped; }
	/** From one planet in the middle to the other (checks). */
	void SetReal(bool bReal);

	virtual bool GoBack() override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void Refresh() override;
	virtual void OnOpened() override;
	virtual void OnClosed() override;

	UFUNCTION() void HandleTile(int32 Index);
	UFUNCTION() void HandleTilesBack() { ScrollTiles(-1); }
	UFUNCTION() void HandleTilesNext() { ScrollTiles(1); }
	UFUNCTION() void HandleWater(float Value) { Move(Value, -1.f, -1.f); }
	UFUNCTION() void HandleWarmth(float Value) { Move(-1.f, Value, -1.f); }
	UFUNCTION() void HandleRelief(float Value) { Move(-1.f, -1.f, Value); }
	UFUNCTION() void HandleRandom();
	UFUNCTION() void HandleShare();
	UFUNCTION() void HandleCopy();
	UFUNCTION() void HandleCode(const FText& Text, ETextCommit::Type Method);
	UFUNCTION() void HandleLife();
	UFUNCTION() void HandleFree();
	UFUNCTION() void HandleDelete();
	UFUNCTION() void HandleStart();
	/** The journey did not begin: the page comes back and says why. */
	void StayHere(const FText& Why);

	/** Night, a light, and the painted planet; with the real one, none of it. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> SkyPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Glow;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoGlobeDisc> Globe;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Shade;
	/** A world: three sliders, another seed, its number. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ShapePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> WaterTrack;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WaterWord;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> WarmthTrack;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WarmthWord;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> ReliefTrack;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ReliefWord;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RandomButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ShareButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ShareSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> SharePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> CodeBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CopyButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CodeSaid;
	/** A model: what it keeps, and its end. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ModelPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ModelText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> DeleteButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> DeleteText;
	/** The first inhabitants. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoFigure> LifeFigure;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LifeName;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LifeCount;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LifeBack;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LifeNext;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LifeFacts;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LikesText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FearsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LifePlace;
	/** In the place of the facts, when nobody lives there. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LifeNote;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FreeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> FreeBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> FreeSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> TilesBack;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> TilesNext;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> StartButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StartText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RecordText;

private:
	void Gather();
	void Pick(int32 Index);
	void Touch();
	void ScrollTiles(int32 By);
	int32 GetNumShown() const;
	/** The planet in the middle becomes the one described. */
	void ShowPlanet();
	void CountLand();
	void PaintTiles();
	void ReadLife();
	/** Asked for again until it is there: the first picture of a menu takes a moment. */
	void ShowFigure();
	bool HasLife() const;
	const FEvoPlanetGenParams& GetParams() const;
	bool HasLand() const;

	UPROPERTY(Transient) TObjectPtr<UEvoLevelDefinition> Level;
	TArray<FEvoWorldChoice> Choices;
	int32 Chosen = 0, FirstTile = 0;
	int32 Seed = 0;
	FEvoPlanetSliders Sliders;
	FEvoPlanetModel Model;
	/** What was done to each of them since the page is open: going from one to the other loses nothing. */
	struct FState { int32 Seed = 0; FEvoPlanetSliders Sliders; };
	TMap<FString, FState> States;
	/** Small planets painted as they were changed: painted again when the page opens another time. */
	TSet<FString> Changed;
	bool bLife = true, bFree = false, bShare = false, bAskDelete = false;
	FText Said;
	/** Why the last start did not happen (empty: it was not asked for, or it did). */
	FText Refusal;

	/** Changed since it was shown; when, and when it was last shown. */
	bool bDirty = false, bLeaving = false;
	/** Begun before the planet was shaped: is there land, can anybody live there? It begins once that is known. */
	bool bBegin = false;
	bool IsShaped() const;
	double ChangedAt = 0., ShownAt = 0., AskedAt = 0.;
	float ShapeMs = 0.f;
	int32 Shaped = 0;

	UPROPERTY(Transient) TObjectPtr<UEvoPlanetPreview> Preview;
	/** Side of the painted planet that is seen, in degrees, and when the hand left it. */
	float Longitude = 0.f, Latitude = 14.f;
	double TurnedAt = 0.;

	/** Small planets: one painter for all, one after the other. */
	UPROPERTY(Transient) TObjectPtr<UEvoPlanetPreview> Painter;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UTexture2D>> Maps;
	TArray<FString> ToPaint;
	FString Painting;

	/** Cells of land of the planet shown, and the share of it where the first animals would find what they need (below 0: not read yet). */
	int32 LandCells = -1;
	float GoodShare = -1.f;
	bool bLifeRead = false;
	FText Likes, Fears;

	bool bTurning = false;
	FVector2D TurnFrom = FVector2D::ZeroVector;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> TilePart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoWorldRow>> TileRows;
};
