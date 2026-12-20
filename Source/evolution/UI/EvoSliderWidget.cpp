// Evolution — labelled slider.

#include "UI/EvoSliderWidget.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"

void UEvoSliderWidget::NativeConstruct()
{
	Slider->OnValueChanged.AddUniqueDynamic(this, &ThisClass::HandleChanged);
	Super::NativeConstruct();
}

void UEvoSliderWidget::Setup(int32 InIndex, const FText& InLabel, float Value, float Min, float Max, float Step)
{
	Index = InIndex;
	StepSize = Step;
	SetText(Label, InLabel);
	if (Slider->GetMinValue() != Min) { Slider->SetMinValue(Min); }
	if (Slider->GetMaxValue() != Max) { Slider->SetMaxValue(Max); }
	if (Current != Value || Slider->GetValue() != Value)
	{
		// Setting the value from the game must not come back as a gesture of the player.
		TGuardValue<bool> Guard(bUpdating, true);
		Current = Value;
		Slider->SetValue(Value);
	}
}

void UEvoSliderWidget::HandleChanged(float Value)
{
	if (bUpdating) { return; }
	const float Min = Slider->GetMinValue(), Max = Slider->GetMaxValue();
	const float Snapped = StepSize > 0.f ? FMath::Clamp(Min + FMath::RoundToFloat((Value - Min) / StepSize) * StepSize, Min, Max) : Value;
	if (Snapped != Current)
	{
		Current = Snapped;
		OnMoved.Broadcast(Index, Snapped);
	}
}
