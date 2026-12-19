// Evolution — power bar.

#include "UI/EvoPowerBarWidget.h"
#include "UI/EvoPowerButtonWidget.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoPowerBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RebuildButtons();
}

void UEvoPowerBarWidget::RebuildButtons()
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	if (!Powers || !PowerButtonClass)
	{
		return;
	}
	PowerBox->ClearChildren();
	Buttons.Reset();

	const TArray<UEvoPowerDefinition*>& Available = Powers->GetAvailablePowers();
	for (int32 Index = 0; Index < Available.Num(); ++Index)
	{
		UEvoPowerButtonWidget* Button = CreateWidget<UEvoPowerButtonWidget>(this, PowerButtonClass);
		if (!Button)
		{
			continue;
		}
		Button->Setup(Available[Index], Index, this);
		if (UHorizontalBoxSlot* BoxSlot = PowerBox->AddChildToHorizontalBox(Button))
		{
			BoxSlot->SetPadding(ButtonPadding);
		}
		Buttons.Add(Button);
	}
	BuiltPowerCount = Available.Num();
}

void UEvoPowerBarWidget::SetHoveredPower(UEvoPowerDefinition* Power)
{
	HoveredPower = Power;
	Refresh();
}

void UEvoPowerBarWidget::Refresh()
{
	if (const UEvoPowerSubsystem* Powers = GetPowers(); Powers && Powers->GetAvailablePowers().Num() != BuiltPowerCount)
	{
		RebuildButtons();
	}

	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerDefinition* Shown = HoveredPower ? HoveredPower.Get() : (Controller ? Controller->GetSelectedPower() : nullptr);
	if (Shown)
	{
		const UEvoPowerSubsystem* Powers = GetPowers();
		const FText Title = (Powers && Powers->UsesDivineEnergy())
			? FText::Format(LOCTEXT("PowerTitleCost", "{0}  \u00B7  {1} energy"), Shown->DisplayName, FText::AsNumber(FMath::RoundToInt(Shown->Cost)))
			: Shown->DisplayName;
		SetText(InfoTitleText, Title);
		SetText(InfoText, Shown->Description);
	}
	else
	{
		SetText(InfoTitleText, LOCTEXT("ObserveTitle", "Observe"));
		SetText(InfoText, LOCTEXT("ObserveHint", "Pick a power (keys 1 to 0). Right-drag to turn, wheel to zoom, double-click a creature to follow it."));
	}
}

#undef LOCTEXT_NAMESPACE
