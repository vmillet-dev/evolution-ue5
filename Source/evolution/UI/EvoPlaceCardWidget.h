// Evolution — reading of the place under the mouse: a sentence, three gauges, what is eaten there, who could live there.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoPlaceCardWidget.generated.h"

class UEvoFactRow;
class UEvoGaugeRow;
class UEvoPortraitDisc;
class UEvoTrack;
class UImage;
class UPanelWidget;
class UTextBlock;

/** Tied by a thread to the cell it tells, and following the mouse: it never stops a click. The HUD places it. */
UCLASS(Abstract)
class EVOLUTION_API UEvoPlaceCardWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** INDEX_NONE: fades out and keeps telling the last place. */
	void Tell(int32 InCell);
	int32 GetCell() const { return Cell; }
	/** Species told able to live there. */
	const TArray<int32>& GetSpecies() const { return Species; }

	virtual bool CoversPoint(const FVector2D& ScreenPoint) const override { return false; }

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	static constexpr int32 MaxGauges = 3;
	static constexpr int32 MaxFoods = 4;
	static constexpr int32 MaxSpecies = 5;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WhereText;
	/** What the map shown says there. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LensText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoFoodText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NobodyText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LivingText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EffectsText;

private:
	int32 Cell = INDEX_NONE;
	TArray<int32> Species;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> GaugePart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoGaugeRow>> GaugeRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> FoodPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> FoodRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> PortraitPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPortraitDisc>> Portraits;
};
