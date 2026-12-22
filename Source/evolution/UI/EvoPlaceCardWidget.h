// Evolution — reading of the place under the mouse: a sentence, three gauges, what is eaten there, who could live there.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoPlaceCardWidget.generated.h"

class UEvoPortraitDisc;
class UEvoTrack;
class UImage;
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
	/** "GaugeSign0", "GaugeValue0", "Gauge0", "GaugeWord0"..., "Food0" (sign and name), "FoodSign0", "FoodName0"..., "Portrait0"... */
	UPROPERTY(Transient) TObjectPtr<UImage> GaugeSigns[MaxGauges];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> GaugeValues[MaxGauges];
	UPROPERTY(Transient) TObjectPtr<UEvoTrack> Gauges[MaxGauges];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> GaugeWords[MaxGauges];
	UPROPERTY(Transient) TObjectPtr<UWidget> FoodParts[MaxFoods];
	UPROPERTY(Transient) TObjectPtr<UImage> FoodSigns[MaxFoods];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FoodNames[MaxFoods];
	UPROPERTY(Transient) TObjectPtr<UEvoPortraitDisc> Portraits[MaxSpecies];
};
