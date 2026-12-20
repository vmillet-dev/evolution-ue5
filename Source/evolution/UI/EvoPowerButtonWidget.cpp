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
	// Keep words intact even with enlarged text.
	SetText(NameText, FText::FromString(Power->DisplayName.ToString().Replace(TEXT(" "), TEXT("\n"))));
	Refresh();
}

void UEvoPowerButtonWidget::Refresh()
{
	if (!Power)
	{
		return;
	}
	// Use a paint transform only after layout. A newly inserted tile can have zero width.
	const FVector2D Space = NameText->GetCachedGeometry().GetLocalSize();
	const FVector2D Desired = NameText->GetDesiredSize();
	if (Space.X > 0 && Space.Y > 0 && Desired.X > 0 && Desired.Y > 0)
	{
		const double Fit = FMath::Min3(1., Space.X / Desired.X, Space.Y / Desired.Y);
		NameText->SetRenderScale(FVector2D(Fit, Fit));
	}
	const AEvoPlayerController* Controller = GetEvoController();
	const bool bSelected = Controller && Controller->GetSelectedPowerIndex() == Index;
	const UEvoPowerSubsystem* Powers = GetPowers();
	const bool bLocked = Powers && Powers->IsToolLocked(Power);
	const bool bAffordable = !bLocked && (!Powers || Powers->CanAfford(Power));

	const FText Key = Index < 10 ? FText::AsNumber((Index + 1) % 10) : FText::GetEmpty();
	SetText(HotkeyText, bSelected ? FText::Format(NSLOCTEXT("EvoUI", "ActiveKey", "› {0}"), Key) : Key);
	const float Price = Powers ? Powers->GetCost(Power) : Power->Cost;
	const FText Cost = FText::AsNumber(Price);
	SetText(CostText, bAffordable ? Cost : FText::Format(NSLOCTEXT("EvoUI", "MissingEnergy", "! {0}"), Cost));
	FLinearColor Frame = Power->Color;
	Frame.A = bSelected ? 1.f : 0.f;
	SelectionFrame->SetBrushColor(Frame);
	Button->SetBackgroundColor(bSelected ? FLinearColor::LerpUsingHSV(IdleColor, Power->Color, 0.16f) : IdleColor);
	Icon->SetColorAndOpacity(bAffordable ? FMath::Lerp(FLinearColor::White, Power->Color, 0.4f) : UnaffordableIconTint);
	CostText->SetColorAndOpacity(bAffordable ? FSlateColor(FLinearColor(1.f, 0.85f, 0.45f)) : FSlateColor(FLinearColor(1.f, 0.55f, 0.42f)));
	// A tool waiting for research says so instead of its price.
	if (bLocked) { SetText(CostText, NSLOCTEXT("EvoUI", "ToolLockedMark", "locked")); }
	CostText->SetVisibility(bLocked ? ESlateVisibility::HitTestInvisible : Powers && Powers->UsesDivineEnergy() && Price > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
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
