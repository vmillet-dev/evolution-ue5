// Evolution — choice button.

#include "UI/EvoChoiceButtonWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UEvoChoiceButtonWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	Super::NativeConstruct();
}

void UEvoChoiceButtonWidget::Setup(int32 InIndex, const FText& InLabel, const FText& Tooltip)
{
	Index = InIndex;
	SetText(Label, InLabel);
	SetToolTipText(Tooltip);
}

void UEvoChoiceButtonWidget::SetSelected(bool bSelected)
{
	Button->SetBackgroundColor(bSelected ? SelectedColor : NormalColor);
}

void UEvoChoiceButtonWidget::HandleClicked()
{
	OnChosen.Broadcast(Index);
}
