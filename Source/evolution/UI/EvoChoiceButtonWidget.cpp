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
	Caption = InLabel;
	SetText(Label, InLabel);
	SetToolTipText(Tooltip);
}

void UEvoChoiceButtonWidget::WrapLabel(float Width)
{
	Label->SetWrapTextAt(Width);
	Label->SetWrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
}

void UEvoChoiceButtonWidget::SetSelected(bool bSelected)
{
	SetText(Label, bSelected ? FText::Format(NSLOCTEXT("EvoUI", "CurrentChoice", "› {0}"), Caption) : Caption);
	Label->SetColorAndOpacity(bSelected ? FSlateColor(FLinearColor(0.01f,0.04f,0.06f)) : FSlateColor(FLinearColor::White));
	Button->SetBackgroundColor(bSelected ? SelectedColor : NormalColor);
}

void UEvoChoiceButtonWidget::SetTone(const FLinearColor& Background, const FLinearColor& TextColor)
{
	Label->SetColorAndOpacity(FSlateColor(TextColor));
	Button->SetBackgroundColor(Background);
}

void UEvoChoiceButtonWidget::HandleClicked()
{
	OnChosen.Broadcast(Index);
}
