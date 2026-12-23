// Evolution — pieces of the refreshed interface ("Verre", board "Composants"). Every value comes from the style asset (UEvoUIStyle).

#pragma once

#include "EvoBuilderUtils.h"
#include "EvoWidgetFactory.h"
#include "UI/EvoFigure.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"

#include "Components/BackgroundBlur.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"

class FEvoGlass : public FEvoWidgetFactory
{
public:
	FEvoGlass(const FString& InPath, UClass* ParentClass)
		: FEvoWidgetFactory(InPath, ParentClass)
		, S(UEvoUIStyle::Get())
	{
	}

	const UEvoUIStyle& S;

	/** Text in the font of the interface. Pixels: as on the boards. */
	UTextBlock* Say(const TCHAR* Name, const FText& Value, float Pixels, const FLinearColor& Colour, EEvoFontWeight Weight = EEvoFontWeight::Regular,
		ETextJustify::Type Justify = ETextJustify::Left, float WrapAt = 0.f)
	{
		UTextBlock* Block = Make<UTextBlock>(Name);
		Block->SetText(Value);
		Block->SetFont(S.MakeFont(Pixels, Weight));
		Block->SetColorAndOpacity(FSlateColor(Colour));
		Block->SetJustification(Justify);
		// Wrapped at a width of its own: a text that wraps at its last width stays narrow after a short one.
		if (WrapAt > 0.f) { Block->SetWrapTextAt(WrapAt); }
		Block->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Block;
	}

	/** Pictogram of Tools/Art/Icons, drawn as a square of that many pixels. */
	UImage* Sign(const TCHAR* Name, const TCHAR* Icon, float Pixels, const FLinearColor& Colour)
	{
		return Picture(Name, Icon ? FEvoContentBuilder::LoadAsset<UTexture2D>(FString(TEXT("/Game/UI/Icons/T_Icon_")) + Icon) : nullptr, Pixels, Pixels, Colour);
	}

	/** Plain rectangle: separators, marks. */
	UImage* Bar(const TCHAR* Name, float Width, float Height, const FLinearColor& Colour)
	{
		return Picture(Name, nullptr, Width, Height, Colour);
	}

	/** The size of an image lives in its brush: a size override is not saved with the widget. */
	UImage* Picture(const TCHAR* Name, UTexture2D* Texture, float Width, float Height, const FLinearColor& Colour)
	{
		UImage* Image = Make<UImage>(Name);
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(Width, Height);
		Image->SetBrush(Brush);
		Image->SetColorAndOpacity(Colour);
		Image->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Image;
	}

	/** Pane of glass: soft shadow, blurred world, night, thin outline. Returns the whole; the content sits in it. */
	UOverlay* Pane(const TCHAR* Name, UWidget* Content, const FMargin& Padding, bool bDense = false, bool bShadow = true, float Radius = -1.f)
	{
		UOverlay* Whole = Make<UOverlay>(Name);
		if (bShadow && S.ShadowOpacity > 0.f)
		{
			UImage* Shadow = Picture(nullptr, FEvoContentBuilder::LoadAsset<UTexture2D>(TEXT("/Game/UI/Icons/T_Shadow")), 192.f, 192.f, FLinearColor::FromSRGBColor(FColor(0, 8, 10)).CopyWithNewOpacity(S.ShadowOpacity));
			FSlateBrush Brush = Shadow->GetBrush();
			Brush.DrawAs = ESlateBrushDrawType::Box;
			Brush.Margin = FMargin(94.f / 192.f, 76.f / 192.f, 94.f / 192.f, 112.f / 192.f);
			Shadow->SetBrush(Brush);
			// It follows the pane, never the other way round: no size of its own.
			USizeBox* Frame = Make<USizeBox>();
			Frame->SetWidthOverride(0.f);
			Frame->SetHeightOverride(0.f);
			Frame->AddChild(Shadow);
			Stretch(Whole->AddChildToOverlay(Frame))->SetPadding(FMargin(-50.f, -32.f, -50.f, -68.f));
		}
		const float Corner = Radius >= 0.f ? Radius : S.GlassRadius;
		if (S.GlassBlur > 0.f)
		{
			UBackgroundBlur* Blur = Make<UBackgroundBlur>();
			Blur->SetBlurStrength(S.GlassBlur);
			Blur->SetCornerRadius(FVector4(Corner, Corner, Corner, Corner));
			Blur->SetVisibility(ESlateVisibility::HitTestInvisible);
			Stretch(Whole->AddChildToOverlay(Blur));
		}
		UBorder* Glass = Make<UBorder>();
		FSlateBrush Brush = S.MakeGlass(bDense);
		Brush.OutlineSettings.CornerRadii = FVector4(Corner, Corner, Corner, Corner);
		Glass->SetBrush(Brush);
		Glass->SetPadding(Padding);
		if (Content) { Glass->SetContent(Content); }
		Stretch(Whole->AddChildToOverlay(Glass));
		return Whole;
	}

	/** Button of a given look around any content. */
	UButton* Press(const TCHAR* Name, UWidget* Content, EEvoButtonLook Look, const FMargin& Padding = FMargin(0.f))
	{
		UButton* Out = Make<UButton>(Name);
		Out->SetStyle(S.MakeButton(Look, Padding));
		// Escape, Space and the arrows belong to the game, never to the last button clicked.
		EvoBuilder::SetValue(Out, TEXT("IsFocusable"), false);
		if (UButtonSlot* Inside = Content ? Cast<UButtonSlot>(Out->AddChild(Content)) : nullptr)
		{
			Inside->SetPadding(FMargin(0.f));
			Inside->SetHorizontalAlignment(HAlign_Center);
			Inside->SetVerticalAlignment(VAlign_Center);
		}
		return Out;
	}

	/** Button with a label, 48 pixels high unless said otherwise. */
	USizeBox* PressText(const TCHAR* Name, const FText& Label, EEvoButtonLook Look, float Width = 0.f, float Height = 48.f, float Pixels = 0.f, const TCHAR* TextName = nullptr, const FLinearColor* Colour = nullptr)
	{
		return Size(Press(Name, Say(TextName, Label, Pixels > 0.f ? Pixels : S.Body, Colour ? *Colour : S.GetLabelColour(Look), EEvoFontWeight::Medium, ETextJustify::Center), Look, FMargin(Width > 0.f ? 0.f : 22.f, 0.f)), Width, Height);
	}

	/** Square button with a pictogram alone (its word is in the tooltip and next to it on the boards that allow it). */
	USizeBox* PressSign(const TCHAR* Name, const TCHAR* Icon, float Pixels, EEvoButtonLook Look = EEvoButtonLook::Line, float Side = 48.f)
	{
		return Size(Press(Name, Sign(nullptr, Icon, Pixels, S.GetLabelColour(Look)), Look), Side, Side);
	}

	/** Quiet button whose choice is underlined: speeds, pages. The code shows or hides the mark. */
	UOverlay* Tab(const TCHAR* Name, UWidget* Content, const TCHAR* MarkName, float Width, float Height, bool bChosen = false)
	{
		UOverlay* Whole = Make<UOverlay>();
		Put(Whole, Size(Press(Name, Content, EEvoButtonLook::Quiet), Width, Height), HAlign_Fill, VAlign_Fill);
		UImage* Mark = Bar(MarkName, Width, 2.f, S.Glacier);
		if (!bChosen) { Mark->SetVisibility(ESlateVisibility::Hidden); }
		Put(Whole, Mark, HAlign_Fill, VAlign_Bottom);
		return Whole;
	}

	/** Gauge, or slider. */
	UEvoTrack* Line(const TCHAR* Name, float Value, bool bSlider = false)
	{
		UEvoTrack* Track = Make<UEvoTrack>(Name);
		Track->Value = Value;
		Track->bSlider = bSlider;
		Track->Fill = Track->Handle = S.Ivory;
		Track->Empty = S.Track;
		Track->Thickness = S.GaugeThickness;
		return Track;
	}

	/** Round portrait of a species or of an animal, ring included in the diameter. */
	UEvoPortraitDisc* Portrait(const TCHAR* Name, float Diameter, bool bRing = true)
	{
		UEvoPortraitDisc* Disc = Make<UEvoPortraitDisc>(Name);
		Disc->DiscMaterial = FEvoContentBuilder::LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIPortrait"));
		Disc->Diameter = Diameter;
		if (!bRing) { Disc->RingWidth = Disc->Gap = 0.f; }
		FSlateBrush Brush;
		Brush.SetResourceObject(Disc->DiscMaterial);
		Brush.ImageSize = FVector2D(Diameter, Diameter);
		Disc->SetBrush(Brush);
		Disc->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Disc;
	}

	/** A planet painted on a globe (its map comes from the code). */
	UEvoGlobeDisc* Globe(const TCHAR* Name, float Diameter, float RingWidth = 0.f)
	{
		UEvoGlobeDisc* Disc = Make<UEvoGlobeDisc>(Name);
		Disc->GlobeMaterial = FEvoContentBuilder::LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIGlobe"));
		Disc->Diameter = Diameter;
		Disc->RingWidth = RingWidth;
		Disc->RingColour = S.Line;
		Disc->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Disc;
	}

	/** Whole animal in 3D, that many pixels wide (its height follows from the shape of the picture). */
	UEvoFigure* Figure(const TCHAR* Name, float Width, EEvoPicture Kind = EEvoPicture::Large)
	{
		UEvoFigure* Animal = Make<UEvoFigure>(Name);
		Animal->FigureMaterial = FEvoContentBuilder::LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIAnimal"));
		Animal->Picture = Kind;
		const FIntPoint Shape = Kind == EEvoPicture::Large ? S.Portrait.LargeResolution : Kind == EEvoPicture::Form ? S.Portrait.FormResolution : Kind == EEvoPicture::Case ? S.Portrait.CaseResolution : S.Portrait.FigureResolution;
		FSlateBrush Brush;
		Brush.SetResourceObject(Animal->FigureMaterial);
		Brush.ImageSize = FVector2D(Width, Width * Shape.Y / FMath::Max(Shape.X, 1));
		Animal->SetBrush(Brush);
		Animal->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Animal;
	}

	/** Cap of a key, before the word that says what it does. */
	UWidget* KeyCap(const FText& Key, const TCHAR* Name = nullptr, const TCHAR* TextName = nullptr)
	{
		UBorder* Cap = Make<UBorder>();
		Cap->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, S.ButtonRadius, UEvoUIStyle::WithAlpha(S.Ivory, 0.45f), S.LineWidth));
		Cap->SetPadding(FMargin(8.f, 0.f));
		Cap->SetHorizontalAlignment(HAlign_Center);
		Cap->SetVerticalAlignment(VAlign_Center);
		Cap->SetContent(Say(TextName, Key, 16.f, S.Ivory, EEvoFontWeight::Medium, ETextJustify::Center));
		USizeBox* Box = Make<USizeBox>(Name);
		Box->SetHeightOverride(28.f);
		Box->SetMinDesiredWidth(28.f);
		Box->AddChild(Cap);
		return Box;
	}

	static UOverlaySlot* Stretch(UOverlaySlot* Slot)
	{
		Slot->SetHorizontalAlignment(HAlign_Fill);
		Slot->SetVerticalAlignment(VAlign_Fill);
		return Slot;
	}

	static UOverlaySlot* Put(UOverlay* Whole, UWidget* Widget, EHorizontalAlignment H, EVerticalAlignment V, const FMargin& Padding = FMargin(0.f))
	{
		UOverlaySlot* Slot = Whole->AddChildToOverlay(Widget);
		Slot->SetHorizontalAlignment(H);
		Slot->SetVerticalAlignment(V);
		Slot->SetPadding(Padding);
		return Slot;
	}

	/** At a place of the board, in pixels from its top left corner (Width or Height 0: size of the content). */
	static UCanvasPanelSlot* At(UCanvasPanel* Canvas, UWidget* Widget, float X, float Y, float Width = 0.f, float Height = 0.f)
	{
		return AddCanvas(Canvas, Widget, FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FMargin(X, Y, Width, Height), Width <= 0.f && Height <= 0.f);
	}
};
