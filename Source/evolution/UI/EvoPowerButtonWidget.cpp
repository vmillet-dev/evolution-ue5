// Evolution — power slot.

#include "UI/EvoPowerButtonWidget.h"
#include "UI/EvoPowerBarWidget.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"

void UEvoPowerButtonWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	Button->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleHovered);
	Button->OnUnhovered.AddUniqueDynamic(this, &ThisClass::HandleUnhovered);
	Super::NativeConstruct();
}

void UEvoPowerButtonWidget::Setup(UEvoPowerDefinition* InPower, int32 InIndex, UEvoPowerBarWidget* InOwnerBar)
{
	Power = InPower;
	Index = InIndex;
	OwnerBar = InOwnerBar;
	if (!Power)
	{
		return;
	}
	if (Power->Icon)
	{
		Icon->SetBrushFromTexture(Power->Icon);
	}
	// Keys 1..9 then 0; further powers are mouse only.
	SetText(HotkeyText, Index < 9 ? FText::AsNumber(Index + 1) : (Index == 9 ? FText::AsCultureInvariant(TEXT("0")) : FText::GetEmpty()));
	SetText(CostText, FText::AsNumber(FMath::RoundToInt(Power->Cost)));
	SetToolTipText(FText::Format(NSLOCTEXT("EvoUI", "PowerTooltip", "{0} ({1})\n{2}"), Power->DisplayName, FText::AsNumber(FMath::RoundToInt(Power->Cost)), Power->Description));
	Refresh();
}

void UEvoPowerButtonWidget::Refresh()
{
	if (!Power)
	{
		return;
	}
	const AEvoPlayerController* Controller = GetEvoController();
	const bool bSelected = Controller && Controller->GetSelectedPowerIndex() == Index;
	const UEvoPowerSubsystem* Powers = GetPowers();
	const bool bAffordable = !Powers || Powers->CanAfford(Power);

	FLinearColor Frame = Power->Color;
	Frame.A = bSelected ? 1.f : 0.f;
	SelectionFrame->SetBrushColor(Frame);
	Button->SetBackgroundColor(bSelected ? FLinearColor::LerpUsingHSV(IdleColor, Power->Color, 0.35f) : IdleColor);
	Icon->SetColorAndOpacity(bAffordable ? FMath::Lerp(FLinearColor::White, Power->Color, 0.4f) : UnaffordableIconTint);
	CostText->SetColorAndOpacity(bAffordable ? FSlateColor(FLinearColor(1.f, 0.85f, 0.45f)) : FSlateColor(FLinearColor(0.9f, 0.35f, 0.3f)));
	CostText->SetVisibility(Powers && Powers->UsesDivineEnergy() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UEvoPowerButtonWidget::HandleClicked()
{
	if (AEvoPlayerController* Controller = GetEvoController())
	{
		Controller->SelectPower(Index);
	}
	Refresh();
}

void UEvoPowerButtonWidget::HandleHovered()
{
	if (OwnerBar)
	{
		OwnerBar->SetHoveredPower(Power);
	}
}

void UEvoPowerButtonWidget::HandleUnhovered()
{
	if (OwnerBar)
	{
		OwnerBar->SetHoveredPower(nullptr);
	}
}
