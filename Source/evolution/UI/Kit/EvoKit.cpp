// Evolution — the pieces of the interface, dressed by the style asset.

#include "UI/Kit/EvoButton.h"
#include "UI/Kit/EvoField.h"
#include "UI/Kit/EvoPane.h"
#include "UI/Kit/EvoPicture.h"
#include "UI/Kit/EvoText.h"
#include "Core/EvoOptions.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"

#define LOCTEXT_NAMESPACE "EvoKit"

// ------------------------------------------------------------------------------------------------ Text

void UEvoText::ApplyStyle()
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	SetFont(Style.MakeReadingFont(Style.GetPixels(Size, Pixels), Weight));
	if (Tone != EEvoTone::Own) { SetColorAndOpacity(FSlateColor(Style.GetTone(Tone, ToneOpacity))); }
}

void UEvoText::SynchronizeProperties()
{
	ApplyStyle();
	Super::SynchronizeProperties();
}

void UEvoText::SetTone(EEvoTone InTone, float InOpacity)
{
	Tone = InTone;
	ToneOpacity = InOpacity;
	SetColorAndOpacity(FSlateColor(UEvoUIStyle::Get().GetTone(Tone, ToneOpacity)));
}

void UEvoText::SetWeight(EEvoFontWeight InWeight)
{
	if (Weight == InWeight) { return; }
	Weight = InWeight;
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	SetFont(Style.MakeReadingFont(Style.GetPixels(Size, Pixels), Weight));
}

// ------------------------------------------------------------------------------------------------ Picture

void UEvoPicture::ApplyStyle()
{
	if (Tone != EEvoTone::Own) { SetColorAndOpacity(UEvoUIStyle::Get().GetTone(Tone, ToneOpacity)); }
}

void UEvoPicture::SynchronizeProperties()
{
	ApplyStyle();
	Super::SynchronizeProperties();
}

void UEvoPicture::SetTone(EEvoTone InTone, float InOpacity)
{
	Tone = InTone;
	ToneOpacity = InOpacity;
	ApplyStyle();
}

void EvoKit::SetTone(UWidget* Piece, EEvoTone Tone, float Opacity)
{
	if (UEvoText* Text = Cast<UEvoText>(Piece)) { Text->SetTone(Tone, Opacity); }
	else if (UEvoPicture* Picture = Cast<UEvoPicture>(Piece)) { Picture->SetTone(Tone, Opacity); }
}

bool EvoKit::IsWalking()
{
	const TSharedPtr<FSlateUser> Player = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetUser(FSlateApplication::Get().GetUserIndexForKeyboard()) : nullptr;
	return Player && Player->ShouldShowFocus(Player->GetFocusedWidget());
}

// ------------------------------------------------------------------------------------------------ Surfaces

void UEvoPane::ApplyStyle()
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	FSlateBrush Brush = Kind == EEvoPane::Shape ? Style.MakeShape(Shape) : Style.MakeGlass(Kind == EEvoPane::DenseGlass, GlassRadius);
	// Corners: top left, top right, bottom right, bottom left.
	if (bStands) { Brush.OutlineSettings.CornerRadii.Z = Brush.OutlineSettings.CornerRadii.W = 0.; }
	SetBrush(Brush);
}

void UEvoPane::SynchronizeProperties()
{
	ApplyStyle();
	Super::SynchronizeProperties();
}

void UEvoPane::SetShape(const FEvoShape& InShape)
{
	Kind = EEvoPane::Shape;
	Shape = InShape;
	ApplyStyle();
}

void UEvoBlur::ApplyStyle()
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	if (bAsGlass) { SetBlurStrength(UEvoUIStyle::GetPlain().GlassBlur); }
	SetRenderOpacity(Style.IsStrong() ? 0.f : 1.f);
}

void UEvoBlur::SynchronizeProperties()
{
	ApplyStyle();
	Super::SynchronizeProperties();
}

// ------------------------------------------------------------------------------------------------ Button

void UEvoButton::ApplyStyle()
{
	SetStyle(UEvoUIStyle::Get().MakeButton(Look, Inside, Radius, bRinged));
}

TSharedRef<SWidget> UEvoButton::RebuildWidget()
{
	OnReceivedFocus.BindUObject(this, &ThisClass::ShowKeys, true);
	OnLostFocus.BindUObject(this, &ThisClass::ShowKeys, false);
	return Super::RebuildWidget();
}

void UEvoButton::ShowKeys(bool bHasKeys)
{
	const bool bNow = bHasKeys && EvoKit::IsWalking();
	if (bRinged == bNow) { return; }
	bRinged = bNow;
	ApplyStyle();
}

void UEvoButton::SynchronizeProperties()
{
	ApplyStyle();
	Super::SynchronizeProperties();
}

void UEvoButton::SetLook(EEvoButtonLook InLook)
{
	if (Look == InLook) { return; }
	Look = InLook;
	ApplyStyle();
}

// ------------------------------------------------------------------------------------------------ Field, scroll

void UEvoField::ApplyStyle()
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	FEditableTextBoxStyle Look = GetWidgetStyle();
	auto Box = [&Style](float Dark, const FLinearColor& Outline) { return UEvoUIStyle::MakeBox(Style.GetTone(EEvoTone::Night, Dark), Style.ButtonRadius, Outline, 1.f); };
	Look.BackgroundImageNormal = Look.BackgroundImageReadOnly = Box(0.6f, Style.Line);
	Look.BackgroundImageHovered = Box(0.7f, UEvoUIStyle::WithAlpha(Style.Ivory, 0.4f));
	Look.BackgroundImageFocused = Box(0.8f, Style.Glacier);
	Look.TextStyle.SetFont(Style.MakeReadingFont(Style.GetPixels(Size, Pixels)));
	Look.TextStyle.SetColorAndOpacity(FSlateColor(Style.Ivory));
	Look.TextStyle.SetSelectedBackgroundColor(FSlateColor(UEvoUIStyle::WithAlpha(Style.Glacier, 0.28f)));
	Look.ForegroundColor = Look.FocusedForegroundColor = FSlateColor(Style.Ivory);
	Look.Padding = FMargin(14.f, 2.f);
	SetWidgetStyle(Look);
}

void UEvoField::SynchronizeProperties()
{
	ApplyStyle();
	Super::SynchronizeProperties();
}

UEvoScroll::UEvoScroll()
{
	SetScrollbarThickness(FVector2D(4.f, 4.f));
	SetScrollbarPadding(FMargin(10.f, 2.f, 0.f, 2.f));
	// Whoever walks without a mouse sees where they are.
	SetScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll);
}

void UEvoScroll::ApplyStyle()
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	FScrollBarStyle Bar = GetWidgetBarStyle();
	Bar.VerticalBackgroundImage = Bar.VerticalTopSlotImage = Bar.VerticalBottomSlotImage = UEvoUIStyle::MakeBox(FLinearColor::Transparent, 2.f);
	Bar.NormalThumbImage = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(Style.Ivory, 0.28f), 2.f);
	Bar.HoveredThumbImage = Bar.DraggedThumbImage = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(Style.Ivory, 0.6f), 2.f);
	Bar.Thickness = 4.f;
	SetWidgetBarStyle(Bar);
}

void UEvoScroll::SynchronizeProperties()
{
	ApplyStyle();
	Super::SynchronizeProperties();
}

// ------------------------------------------------------------------------------------------------ Designer

#if WITH_EDITOR
const FText UEvoText::GetPaletteCategory() { return LOCTEXT("Palette", "Evolution"); }
const FText UEvoPicture::GetPaletteCategory() { return LOCTEXT("Palette", "Evolution"); }
const FText UEvoPane::GetPaletteCategory() { return LOCTEXT("Palette", "Evolution"); }
const FText UEvoBlur::GetPaletteCategory() { return LOCTEXT("Palette", "Evolution"); }
const FText UEvoButton::GetPaletteCategory() { return LOCTEXT("Palette", "Evolution"); }
const FText UEvoField::GetPaletteCategory() { return LOCTEXT("Palette", "Evolution"); }
const FText UEvoScroll::GetPaletteCategory() { return LOCTEXT("Palette", "Evolution"); }

bool UEvoText::CanEditChange(const FProperty* InProperty) const
{
	const FName Name = InProperty ? InProperty->GetFName() : NAME_None;
	return Name != TEXT("Font") && (Name != TEXT("ColorAndOpacity") || Tone == EEvoTone::Own) && Super::CanEditChange(InProperty);
}

bool UEvoPane::CanEditChange(const FProperty* InProperty) const { return (!InProperty || InProperty->GetFName() != TEXT("Background")) && Super::CanEditChange(InProperty); }
bool UEvoButton::CanEditChange(const FProperty* InProperty) const { return (!InProperty || InProperty->GetFName() != TEXT("WidgetStyle")) && Super::CanEditChange(InProperty); }
#endif

#undef LOCTEXT_NAMESPACE
