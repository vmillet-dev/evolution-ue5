// Evolution — pieces shared by the full pages of the interface: backdrop, tabs, way back, texts that shrink (Docs/INTERFACE.md, section 12).

#pragma once

#include "EvoContentBuilder.h"
#include "EvoGlass.h"

#include "Components/EditableTextBox.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/ScrollBox.h"
#include "UI/EvoIdButton.h"

namespace EvoPagePieces
{
	inline FString PagePath(const TCHAR* Name) { return FString(TEXT("/Game/UI/Widgets/")) + Name; }
	inline FString Numbered(const TCHAR* Name, int32 Index) { return FString::Printf(TEXT("%s%d"), Name, Index); }

	inline const FAnchors Everywhere(0.f, 0.f, 1.f, 1.f), LeftTop(0.f, 0.f), RightTop(1.f, 0.f), CentreTop(0.5f, 0.f);

	/** The world out of focus and in the dark: a page stands on it, and nothing under it answers the mouse. */
	inline void Backdrop(FEvoGlass& W, UCanvasPanel* Page, float Dark = 0.62f, float Blurred = 9.f)
	{
		UBackgroundBlur* Blur = W.Make<UBackgroundBlur>();
		Blur->SetBlurStrength(Blurred);
		FEvoGlass::AddCanvas(Page, Blur, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
		UBorder* Shade = W.Make<UBorder>();
		Shade->SetBrush(UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Night, Dark), 0.f));
		Shade->SetVisibility(ESlateVisibility::Visible);
		FEvoGlass::AddCanvas(Page, Shade, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
	}

	/** Button that knows who it stands for, around any content. */
	inline UEvoIdButton* PressId(FEvoGlass& W, const TCHAR* Name, UWidget* Content, EEvoButtonLook Look = EEvoButtonLook::Quiet, const FMargin& Padding = FMargin(0.f))
	{
		UEvoIdButton* Out = W.Make<UEvoIdButton>(Name);
		Out->SetStyle(W.S.MakeButton(Look, Padding));
		EvoBuilder::SetValue(Out, TEXT("IsFocusable"), false);
		if (UButtonSlot* Inside = Content ? Cast<UButtonSlot>(Out->AddChild(Content)) : nullptr)
		{
			Inside->SetPadding(FMargin(0.f));
			Inside->SetHorizontalAlignment(HAlign_Center);
			Inside->SetVerticalAlignment(VAlign_Center);
		}
		return Out;
	}

	/** Words of a tab, underlined when it is the one open (TabButton<n>, TabText<n>, TabMark<n>). */
	inline UOverlay* PageTab(FEvoGlass& W, int32 Index, const FText& Label, float Height, float Pixels = 22.f, const TCHAR* Prefix = TEXT("Tab"))
	{
		UOverlay* Whole = W.Make<UOverlay>();
		UTextBlock* Text = W.Say(*Numbered(*(FString(Prefix) + TEXT("Text")), Index), Label, Pixels, W.S.Quiet);
		FEvoGlass::Put(Whole, W.Size(W.Press(*Numbered(*(FString(Prefix) + TEXT("Button")), Index), Text, EEvoButtonLook::Quiet, FMargin(18.f, 0.f)), 0.f, Height), HAlign_Fill, VAlign_Fill);
		UImage* Mark = W.Bar(*Numbered(*(FString(Prefix) + TEXT("Mark")), Index), 24.f, 3.f, W.S.Glacier);
		FEvoGlass::Put(Whole, Mark, HAlign_Fill, VAlign_Bottom, FMargin(18.f, 0.f));
		return Whole;
	}

	/** "Show the numbers": a box to tick. */
	inline UButton* NumbersBox(FEvoGlass& W, const FText& Label)
	{
		UOverlay* Box = W.Make<UOverlay>();
		UBorder* Frame = W.Make<UBorder>();
		Frame->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 3.f, UEvoUIStyle::WithAlpha(W.S.Ivory, 0.5f), 1.f));
		FEvoGlass::Stretch(Box->AddChildToOverlay(Frame));
		FEvoGlass::Put(Box, W.Sign(TEXT("NumbersMark"), TEXT("Check"), 18.f, W.S.Glacier), HAlign_Center, VAlign_Center);
		auto* Row = W.Make<UHorizontalBox>();
		FEvoGlass::AddH(Row, W.Size(Box, 21.f, 21.f), FMargin(0, 0, 12, 0));
		FEvoGlass::AddH(Row, W.Say(nullptr, Label, W.S.Body, W.S.Quiet));
		return W.Press(TEXT("NumbersButton"), Row, EEvoButtonLook::Quiet, FMargin(12.f, 6.f));
	}

	/** One line that shrinks when its room is too narrow, never cut. */
	inline USizeBox* Shrinks(FEvoGlass& W, const TCHAR* Name, UWidget* Content, float Most = 0.f)
	{
		UScaleBox* Scale = W.Make<UScaleBox>();
		Scale->SetStretch(EStretch::ScaleToFit);
		Scale->SetStretchDirection(EStretchDirection::DownOnly);
		if (UScaleBoxSlot* Inside = Cast<UScaleBoxSlot>(Scale->AddChild(Content))) { Inside->SetHorizontalAlignment(HAlign_Left); Inside->SetVerticalAlignment(VAlign_Center); }
		USizeBox* Box = W.Make<USizeBox>(Name);
		if (Most > 0.f) { Box->SetMaxDesiredWidth(Most); }
		Box->AddChild(Scale);
		return Box;
	}

	/** A part longer than its room: a thin bar on its right, quiet until the mouse is on it. */
	inline UScrollBox* Scrolls(FEvoGlass& W, const TCHAR* Name)
	{
		UScrollBox* Out = W.Make<UScrollBox>(Name);
		FScrollBarStyle Bar = Out->GetWidgetBarStyle();
		const FSlateBrush Nothing = UEvoUIStyle::MakeBox(FLinearColor::Transparent, 2.f), Lit = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Ivory, 0.6f), 2.f);
		Bar.VerticalBackgroundImage = Bar.VerticalTopSlotImage = Bar.VerticalBottomSlotImage = Nothing;
		Bar.NormalThumbImage = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Ivory, 0.28f), 2.f);
		Bar.HoveredThumbImage = Bar.DraggedThumbImage = Lit;
		Bar.Thickness = 4.f;
		Out->SetWidgetBarStyle(Bar);
		Out->SetScrollbarThickness(FVector2D(4.f, 4.f));
		Out->SetScrollbarPadding(FMargin(10.f, 2.f, 0.f, 2.f));
		return Out;
	}

	/** Where the player types: dark, with a line under it while it listens. */
	inline UEditableTextBox* Field(FEvoGlass& W, const TCHAR* Name, float Pixels)
	{
		UEditableTextBox* Out = W.Make<UEditableTextBox>(Name);
		FEditableTextBoxStyle Style = Out->GetWidgetStyle();
		Style.BackgroundImageNormal = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Night, 0.6f), W.S.ButtonRadius, W.S.Line, 1.f);
		Style.BackgroundImageHovered = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Night, 0.7f), W.S.ButtonRadius, UEvoUIStyle::WithAlpha(W.S.Ivory, 0.4f), 1.f);
		Style.BackgroundImageFocused = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Night, 0.8f), W.S.ButtonRadius, W.S.Glacier, 1.f);
		Style.BackgroundImageReadOnly = Style.BackgroundImageNormal;
		Style.TextStyle.SetFont(W.S.MakeFont(Pixels));
		Style.TextStyle.SetColorAndOpacity(FSlateColor(W.S.Ivory));
		Style.TextStyle.SetSelectedBackgroundColor(FSlateColor(UEvoUIStyle::WithAlpha(W.S.Glacier, 0.28f)));
		Style.ForegroundColor = Style.FocusedForegroundColor = FSlateColor(W.S.Ivory);
		Style.Padding = FMargin(14.f, 2.f);
		Out->SetWidgetStyle(Style);
		EvoBuilder::SetValue(Out, TEXT("SelectAllTextWhenFocused"), true);
		EvoBuilder::SetValue(Out, TEXT("ClearKeyboardFocusOnCommit"), true);
		return Out;
	}

	/** One step back, at the top left of a page: an arrow and where it leads (BackButton, BackText). */
	inline void BackWay(FEvoGlass& W, UCanvasPanel* Page)
	{
		auto* Row = W.Make<UHorizontalBox>();
		FEvoGlass::AddH(Row, W.Sign(nullptr, TEXT("Back"), 24.f, W.S.Ivory), FMargin(0, 0, 12, 0));
		FEvoGlass::AddH(Row, W.Say(TEXT("BackText"), NSLOCTEXT("EvoPages", "ThePlanet", "The planet"), 20.f, W.S.Ivory));
		FEvoGlass::AddCanvas(Page, W.Size(W.Press(TEXT("BackButton"), Row, EEvoButtonLook::Quiet, FMargin(12.f, 0.f)), 0.f, 48.f), LeftTop, FVector2D(0.f, 0.f), FMargin(44.f, 44.f, 0.f, 0.f), true);
	}

	inline UCanvasPanelSlot* Centred(UCanvasPanel* Canvas, UWidget* Widget, float X, float Y)
	{
		return FEvoGlass::AddCanvas(Canvas, Widget, LeftTop, FVector2D(0.5f, 0.f), FMargin(X, Y, 0.f, 0.f), true);
	}
}
