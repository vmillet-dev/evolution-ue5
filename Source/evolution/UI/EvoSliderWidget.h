// Evolution — one labelled slider, used for the settings of the tools.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoSliderWidget.generated.h"

class USlider;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEvoSliderEvent, int32, Index, float, Value);

/** The label carries the value and its unit; the slider moves by whole steps. */
UCLASS(Abstract)
class EVOLUTION_API UEvoSliderWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Setup(int32 InIndex, const FText& InLabel, float Value, float Min, float Max, float Step);
	int32 GetIndex() const { return Index; }
	USlider* GetSlider() const { return Slider; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoSliderEvent OnMoved;

protected:
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleChanged(float Value);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Label;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> Slider;

private:
	int32 Index = INDEX_NONE;
	float Current = 0.f;
	float StepSize = 0.f;
	bool bUpdating = false;
};
