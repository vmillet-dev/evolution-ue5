// Evolution — the species alive, at the left of the bottom line: a face, a number, where it goes.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoSpeciesStripWidget.generated.h"

class UButton;
class UEvoPortraitDisc;
class UHorizontalBox;
class UImage;
class UTextBlock;
class UTexture2D;
struct FEvoSpeciesReading;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoChoiceEvent, int32, Index);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEvoAskedEvent);

/** One species: portrait, number and trend, in ember when it is in danger. The last place can say how many others live instead. */
UCLASS(Abstract)
class EVOLUTION_API UEvoSpeciesCellWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void ShowSpecies(const FEvoSpeciesReading& Reading, bool bChosen);
	void ShowOthers(int32 Others);
	/** INDEX_NONE for the place of the others. */
	int32 GetSpecies() const { return Species; }
	FString GetNumber() const;
	bool IsInDanger() const { return bDanger; }

	/** Clicked: the species, or INDEX_NONE for the others. */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoChoiceEvent OnChosen;

	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

protected:
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleClicked() { OnChosen.Broadcast(Species); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> Button;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> SpeciesPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CountText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> TrendSign;
	/** Light and line over the species chosen. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ChosenPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OthersText;

	/** Signs of a number that falls, holds and rises. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") TObjectPtr<UTexture2D> Falling;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") TObjectPtr<UTexture2D> Steady;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") TObjectPtr<UTexture2D> Rising;

private:
	int32 Species = INDEX_NONE;
	int32 ShownTrend = MIN_int32;
	int32 Count = 0;
	int32 Change = 0;
	bool bDanger = false;
};

/**
 * As many species as there is room for: the most numerous, then those in danger before the others, and "+ 4" for the rest. The places change
 * hands slowly, and never while the mouse is over them: a species is where the hand goes to find it.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoSpeciesStripWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** A species was clicked (INDEX_NONE: the others). */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoChoiceEvent OnChosen;

	/** Nothing lives any more, and the player asks what can be done. */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoAskedEvent OnAsked;

	void SetChosen(int32 SpeciesId) { Chosen = SpeciesId; }
	/** Places the line has room for, the one of the others included. */
	void SetRoom(int32 Places) { Room = Places; }
	/** Species shown when that many live: all of them if they fit, otherwise one place is kept for the count of the others. */
	int32 GetPlaces(int32 Living) const;

	/** Species on show, in their order (checks). */
	const TArray<int32>& GetShown() const { return Shown; }
	const UEvoSpeciesCellWidget* GetCell(int32 Place) const { return Cells.IsValidIndex(Place) ? Cells[Place] : nullptr; }

	/** Which species to show, and in which order, from those living (the most numerous first) and those shown until now. */
	static TArray<int32> Arrange(const TArray<FEvoSpeciesReading>& Living, const TArray<int32>& Before, int32 Places);

	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	virtual void NativeOnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event) override { Super::NativeOnMouseEnter(Geometry, Event); bUnderMouse = true; }
	virtual void NativeOnMouseLeave(const FPointerEvent& Event) override { Super::NativeOnMouseLeave(Event); bUnderMouse = false; }
	UFUNCTION() void HandleCell(int32 SpeciesId) { OnChosen.Broadcast(SpeciesId); }
	UFUNCTION() void HandleEmpty() { OnAsked.Broadcast(); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UHorizontalBox> CellBox;
	/** Shown when nothing lives. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EmptyText;
	/** Around it: what now? Only once something has lived here. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> EmptyButton;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Species")
	TSubclassOf<UEvoSpeciesCellWidget> CellClass;

	/** Species shown at most; the others are counted together. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Species", meta = (ClampMin = "1", ClampMax = "12"))
	int32 MaxSpecies = 5;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoSpeciesCellWidget>> Cells;
	TArray<int32> Shown;
	int32 ShownWorld = INDEX_NONE;
	int32 Chosen = INDEX_NONE;
	int32 Room = 6;
	bool bUnderMouse = false;
};
