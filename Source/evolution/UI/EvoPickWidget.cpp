// Evolution — one choice among a few.

#include "UI/EvoPickWidget.h"
#include "UI/EvoUIStyle.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

void UEvoPickWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	Paint();
	Super::NativeConstruct();
}

void UEvoPickWidget::Setup(int32 InIndex, const FText& Word, UTexture2D* Picture)
{
	Index = InIndex;
	SetText(Label, Word);
	if (Sign)
	{
		Sign->SetVisibility(Picture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Picture && Sign->GetBrush().GetResourceObject() != Picture) { Sign->SetBrushResourceObject(Picture); }
	}
}

void UEvoPickWidget::SetChosen(bool bInChosen)
{
	if (bChosen == bInChosen) { return; }
	bChosen = bInChosen;
	Paint();
}

void UEvoPickWidget::Paint()
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FLinearColor Ink = bSolid ? (bChosen ? Style.Night : Style.Ivory) : bChosen ? Style.Ivory : Style.Quiet;
	Label->SetColorAndOpacity(FSlateColor(Ink));
	if (Sign) { Sign->SetColorAndOpacity(Ink); }
	if (ChosenPart) { ChosenPart->SetVisibility(bChosen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
	if (bSolid) { Button->SetStyle(Style.MakeButton(bChosen ? EEvoButtonLook::Solid : EEvoButtonLook::Line, FMargin(18.f, 0.f))); }
}
