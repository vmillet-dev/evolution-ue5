// Evolution — one choice among a few.

#include "UI/EvoPickWidget.h"
#include "UI/Kit/EvoStyled.h"
#include "Core/EvoOptions.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoGameInstance.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"

void UEvoPickWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	if (bSolid) { Button->Inside = FMargin(18.f, 0.f); Button->Look = EEvoButtonLook::Line; Button->ApplyStyle(); }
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

FSlateFontInfo UEvoPickWidget::GetWholeFont() const
{
	FSlateFontInfo Font = UEvoUIStyle::Get().MakeFont(TextSize);
	Font.Size += UEvoOptions::Values().bLargeText ? 2.f : 0.f;
	return Font;
}

float UEvoPickWidget::MeasureWord() const
{
	if (!FSlateApplication::IsInitialized()) { return 0.f; }
	const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FSlateFontInfo Font = GetWholeFont();
	TArray<FString> Words;
	Label->GetText().ToString().ParseIntoArrayWS(Words);
	float Longest = 0.f;
	for (const FString& Word : Words) { Longest = FMath::Max(Longest, float(Measure->Measure(Word, Font).X)); }
	return Longest;
}

void UEvoPickWidget::SetRoom(float Width)
{
	if (!Frame) { return; }
	Frame->SetWidthOverride(Width);
	const float Room = Width - 8.f, Word = MeasureWord();
	FSlateFontInfo Font = GetWholeFont();
	if (Word > Room && Room > 0.f) { Font.Size = FMath::FloorToFloat(Font.Size * 4.f * Room / Word) / 4.f; }
	if (!FMath::IsNearlyEqual(Label->GetFont().Size, Font.Size)) { Label->SetFont(Font); }
	Label->SetWrapTextAt(Room + 2.f);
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
	const EEvoTone Ink = bSolid ? (bChosen ? EEvoTone::Night : EEvoTone::Ivory) : bChosen || bBright ? EEvoTone::Ivory : EEvoTone::Quiet;
	EvoKit::SetTone(Label, Ink);
	if (Sign) { EvoKit::SetTone(Sign, Ink); }
	if (ChosenPart) { ChosenPart->SetVisibility(bChosen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
	if (bSolid) { Button->SetLook(bChosen ? EEvoButtonLook::Solid : EEvoButtonLook::Line); }
}
