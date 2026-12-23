// Evolution — the large announcement.

#include "UI/EvoBannerWidget.h"
#include "Core/EvoOptions.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoGameInstance.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Materials/MaterialInstanceDynamic.h"

void UEvoBannerWidget::NativeConstruct()
{
	GoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGo);
	WhyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleWhy);
	CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClose);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

bool UEvoBannerWidget::CoversPoint(const FVector2D& ScreenPoint) const { return !bCompact && IsUnder(Whole, ScreenPoint); }

void UEvoBannerWidget::Tell(const FEvoNews* News, bool bInCompact)
{
	const UEvoNewsSubsystem* All = UEvoNewsSubsystem::Get(this);
	if (bCompact != bInCompact || !IsVisible())
	{
		bCompact = bInCompact;
		Whole->SetVisibility(bCompact ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
		Strip->SetVisibility(bCompact ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	// The one before leaves the screen first; the same one told better changes its words where it stands.
	const bool bOther = News && News->Id != NewsId;
	if (!News || (bOther && NewsId != INDEX_NONE && IsVisible())) { Appear(false); if (!IsVisible()) { NewsId = INDEX_NONE; } return; }
	Appear(true);
	if (!bOther && Serial == All->GetSerial()) { return; }
	Serial = All->GetSerial();

	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	// Before the size of the title is chosen: the other words follow the setting of the player by themselves.
	RefreshTextSize();
	const UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	auto TitleFont = [&Style, Game](float Pixels) { FSlateFontInfo Font = Style.MakeFont(Pixels, EEvoFontWeight::Medium); Font.Size += UEvoOptions::Values().bLargeText ? 2.f : 0.f; return Font; };
	SpeciesId = News->SpeciesId;
	CreatureId = News->CreatureId;
	const bool bBody = SpeciesId != INDEX_NONE, bFigure = bBody && (!News->bShape || CreatureId != INDEX_NONE);
	const FLinearColor Tone = News->bDanger ? Style.Ember : Style.Glacier;
	Figure->SetVisibility(bFigure ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SignPart->SetVisibility(bFigure ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	StripPortrait->SetVisibility(bBody ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	StripSign->SetVisibility(bBody ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (UTexture2D* Pictogram = Style.FindSign(News->Sign))
	{
		for (UImage* Place : { Sign.Get(), StripSign.Get() })
		{
			if (Place->GetBrush().GetResourceObject() != Pictogram) { Place->SetBrushResourceObject(Pictogram); }
			Place->SetColorAndOpacity(Tone);
		}
	}
	for (UTextBlock* Place : { KickerText.Get(), StripKicker.Get() }) { SetText(Place, News->Kicker); Place->SetColorAndOpacity(FSlateColor(Tone)); }
	SetText(TitleText, News->Title);
	SetText(StripTitle, News->Title);
	// On one line when it fits, smaller on two otherwise.
	FSlateFontInfo Font = TitleFont(TitleSize);
	if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(News->Title, Font).X > WordsWidth) { Font = TitleFont(LongTitleSize); }
	TitleText->SetFont(Font);
	SetText(SubtitleText, News->Line);
	SubtitleText->SetVisibility(News->Line.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	const bool bGo = News->bResearch || News->Cell != INDEX_NONE || (bBody && !News->bDanger), bWhy = News->EventId != INDEX_NONE;
	GoPart->SetVisibility(bGo ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	WhyPart->SetVisibility(bWhy ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	Answers->SetVisibility(bGo || bWhy ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bOther)
	{
		NewsId = News->Id;
		OnBannerShown(News->Title, News->Line);
	}
	Refresh();
}

void UEvoBannerWidget::Refresh()
{
	if (NewsId == INDEX_NONE || SpeciesId == INDEX_NONE) { return; }
	StripPortrait->ShowSpecies(SpeciesId);
	UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	UTexture* Wanted = !Portraits || bCompact ? nullptr : CreatureId != INDEX_NONE ? Portraits->GetCreatureFigure(CreatureId) : Portraits->GetSpeciesFigure(SpeciesId);
	if (!Body && FigureMaterial)
	{
		Body = UMaterialInstanceDynamic::Create(FigureMaterial, this);
		FSlateBrush Brush = Figure->GetBrush();
		Brush.SetResourceObject(Body);
		Figure->SetBrush(Brush);
	}
	if (!Body || Wanted == Picture) { return; }
	Picture = Wanted;
	if (Picture) { Body->SetTextureParameterValue(TEXT("Picture"), Picture); }
	Body->SetScalarParameterValue(TEXT("Shown"), Picture ? 1.f : 0.f);
}
