// Evolution — legend of the map shown: its real colours between their bounds, and each species at the place it stands.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoLensLegendWidget.generated.h"

class UButton;
class UEvoPortraitDisc;
class UEvoTrack;
class UTextBlock;
class UWrapBox;

/** Range of a factor the animals of a species stand on average. */
struct FEvoStandingRange
{
	int32 SpeciesId = INDEX_NONE;
	float Low = 0.f;
	float High = 1.f;
};

/**
 * One class for two cards: the large one beside the tray of the lenses, with the species, and the small one that stays above the small planet
 * while a map is shown and the tray is closed (a tool in hand). What a card does not have in its Widget Blueprint is not told.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoLensLegendWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Show(bool bShown);
	/** Species of the bottom line, in its order: those placed on the scale. */
	void SetSpecies(const TArray<int32>& InSpecies) { Species = InSpecies; }

	/** Mean range of the living animals of each species for a factor. */
	static TArray<FEvoStandingRange> MeasureRanges(const class UEvoSimulationSubsystem& Simulation, int32 Factor, const TArray<int32>& Species);
	int32 GetRows() const { return Rows; }

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	UFUNCTION() void HandleClose();

	static constexpr int32 MaxRows = 5;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> Scale;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LowText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HighText;
	/** Scale and its bounds, hidden for a map painted by kinds. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ScalePart;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> NoteText;
	/** Room under the portraits, when there are some: the scale stands under their lines. */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ScaleIndent;
	/** A bound in the middle of the scale (0 degrees). */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> MiddleText;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> CloseButton;

private:
	/** "Row0", "RowPortrait0", "RowRange0"...; kinds: "Kind0", "KindSwatch0", "KindText0"... */
	UPROPERTY(Transient) TObjectPtr<UWidget> RowParts[MaxRows];
	UPROPERTY(Transient) TObjectPtr<UEvoPortraitDisc> RowPortraits[MaxRows];
	UPROPERTY(Transient) TObjectPtr<UEvoTrack> RowRanges[MaxRows];
	static constexpr int32 MaxKinds = 8;
	UPROPERTY(Transient) TObjectPtr<UWidget> KindParts[MaxKinds];
	UPROPERTY(Transient) TObjectPtr<class UImage> KindSwatches[MaxKinds];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> KindTexts[MaxKinds];
	TArray<int32> Species;
	int32 Rows = 0;
};
