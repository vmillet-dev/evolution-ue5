// Evolution — look of the interface.

#include "UI/EvoUIStyle.h"
#include "Core/EvoDataCheck.h"
#include "Core/EvoSettings.h"
#include "Core/EvoOptions.h"
#include "Engine/Font.h"
#include "UObject/Package.h"

namespace
{
	/** Colour as written on the boards. */
	FLinearColor Hex(const TCHAR* Code, float Alpha = 1.f)
	{
		FLinearColor Out = FLinearColor::FromSRGBColor(FColor::FromHex(Code));
		Out.A = Alpha;
		return Out;
	}
}

UEvoUIStyle::UEvoUIStyle()
{
	Night = Hex(TEXT("0C181C"));
	Ivory = Hex(TEXT("EEF3F2"));
	Quiet = Hex(TEXT("B9C8C8"));
	Glacier = Hex(TEXT("A9D6DF"));
	Ember = Hex(TEXT("F59A84"));
	Line = Hex(TEXT("E2F0F0"), 0.2f);
	Veil = Hex(TEXT("EEF3F2"), 0.12f);
	Track = Hex(TEXT("E2F0F0"), 0.22f);
	PortraitLight = Hex(TEXT("4C6367"));
	PortraitDark = Hex(TEXT("1B2C31"));
	PortraitRing = Hex(TEXT("EEF3F2"), 0.35f);
	HeatScale = { Hex(TEXT("3E6E9E")), Hex(TEXT("A9D6DF")), Hex(TEXT("EEF3F2")), Hex(TEXT("E0B878")), Hex(TEXT("C0523C")) };
	MoistureScale = { Hex(TEXT("C08A4C")), Hex(TEXT("E0C79A")), Hex(TEXT("EEF3F2")), Hex(TEXT("8FBFD6")), Hex(TEXT("3E6E9E")) };
	// The shore is in the middle.
	ReliefScale = { Hex(TEXT("1F4A68")), Hex(TEXT("4F93AE")), Hex(TEXT("D9CFA6")), Hex(TEXT("8FA06E")), Hex(TEXT("A89684")), Hex(TEXT("EEF3F2")) };
	PostcardNightColour = FLinearColor::FromSRGBColor(FColor(6, 16, 19));
	GrowthScale = { Hex(TEXT("3C6796")), Hex(TEXT("7FA3BE")), Hex(TEXT("DCE3D4")), Hex(TEXT("A5C267")), Hex(TEXT("5F9A3A")) };
}

const TArray<FLinearColor>& UEvoUIStyle::GetScale(EEvoReadingScale Scale) const
{
	static const TArray<FLinearColor> None;
	switch (Scale)
	{
	case EEvoReadingScale::Heat: return HeatScale;
	case EEvoReadingScale::Moisture: return MoistureScale;
	case EEvoReadingScale::Relief: return ReliefScale;
	case EEvoReadingScale::Growth: return GrowthScale;
	default: return None;
	}
}

FLinearColor UEvoUIStyle::ReadScale(const TArray<FLinearColor>& Scale, float Place)
{
	if (Scale.IsEmpty()) { return FLinearColor::White; }
	const float At = FMath::Clamp(Place, 0.f, 1.f) * (Scale.Num() - 1);
	const int32 First = FMath::Min(FMath::FloorToInt32(At), Scale.Num() - 1);
	return FMath::Lerp(Scale[First], Scale[FMath::Min(First + 1, Scale.Num() - 1)], At - First);
}

const UEvoUIStyle& UEvoUIStyle::Get()
{
	const UEvoUIStyle& Plain = GetPlain();
	return UEvoOptions::Values().bContrast ? Plain.GetStrong() : Plain;
}

const UEvoUIStyle& UEvoUIStyle::GetStrong() const
{
	if (!Strong)
	{
		Strong = DuplicateObject<UEvoUIStyle>(this, GetTransientPackage());
		Strong->Quiet = FMath::Lerp(Quiet, Ivory, 0.75f);
		Strong->Line = WithAlpha(Ivory, 0.62f);
		Strong->Track = WithAlpha(Ivory, 0.4f);
		Strong->Veil = WithAlpha(Ivory, 0.2f);
		Strong->GlassOpacity = Strong->DenseGlassOpacity = 0.98f;
		Strong->GlassBlur = 0.f;
		Strong->LineWidth = 2.f * LineWidth;
		Strong->bStrong = true;
	}
	return *Strong;
}

const UEvoUIStyle& UEvoUIStyle::GetPlain()
{
	const UEvoUIStyle* Style = UEvoProjectSettings::Get().UIStyle.LoadSynchronous();
	return Style ? *Style : *GetDefault<UEvoUIStyle>();
}

FSlateFontInfo UEvoUIStyle::MakeFont(float Pixels, EEvoFontWeight Weight) const
{
	static const FName Faces[] = { TEXT("Regular"), TEXT("Medium"), TEXT("SemiBold") };
	FSlateFontInfo Out(Font, Pixels * 0.75f, Faces[static_cast<int32>(Weight)]);
	// Large letters stand a little closer.
	Out.LetterSpacing = Pixels >= 40.f ? -15 : 0;
	return Out;
}

FSlateFontInfo UEvoUIStyle::MakeReadingFont(float Pixels, EEvoFontWeight Weight) const
{
	FSlateFontInfo Out = MakeFont(Pixels, Weight);
	Out.Size += UEvoOptions::Values().bLargeText ? 2.f : 0.f;
	return Out;
}

float UEvoUIStyle::GetPixels(EEvoTextSize Size, float Own) const
{
	switch (Size)
	{
	case EEvoTextSize::Caption: return Caption;
	case EEvoTextSize::Label: return Label;
	case EEvoTextSize::Body: return Body;
	case EEvoTextSize::Heading: return Heading;
	case EEvoTextSize::Title: return Title;
	case EEvoTextSize::Display: return Display;
	default: return Own;
	}
}

FLinearColor UEvoUIStyle::GetTone(EEvoTone Tone, float Opacity, const FLinearColor& Own) const
{
	auto Of = [&]() -> const FLinearColor&
	{
		switch (Tone)
		{
		case EEvoTone::Ivory: return Ivory;
		case EEvoTone::Quiet: return Quiet;
		case EEvoTone::Glacier: return Glacier;
		case EEvoTone::Ember: return Ember;
		case EEvoTone::Night: return Night;
		case EEvoTone::Line: return Line;
		case EEvoTone::Veil: return Veil;
		case EEvoTone::Track: return Track;
		case EEvoTone::PortraitLight: return PortraitLight;
		case EEvoTone::PortraitDark: return PortraitDark;
		case EEvoTone::PortraitRing: return PortraitRing;
		case EEvoTone::White: return FLinearColor::White;
		default: return Own;
		}
	};
	return WithAlpha(Of(), bStrong && Tone == EEvoTone::Night && Opacity >= 0.5f && Opacity < 1.f ? 0.98f : Opacity);
}

FSlateBrush UEvoUIStyle::MakeShape(const FEvoShape& Shape) const
{
	return MakeBox(GetTone(Shape.Fill, Shape.FillOpacity, Shape.OwnFill), Shape.Radius, Shape.OutlineWidth > 0.f ? GetTone(Shape.Outline, Shape.OutlineOpacity) : FLinearColor::Transparent,
		Shape.OutlineWidth * (bStrong && Shape.Outline == EEvoTone::Line ? 2.f : 1.f));
}

#if WITH_EDITOR
void UEvoUIStyle::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	// Made again from the new values.
	Strong = nullptr;
}
#endif

FSlateBrush UEvoUIStyle::MakeBox(const FLinearColor& Fill, float Corner, const FLinearColor& Outline, float OutlineWidth)
{
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(Fill);
	Brush.OutlineSettings.CornerRadii = FVector4(Corner, Corner, Corner, Corner);
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	Brush.OutlineSettings.Color = FSlateColor(Outline);
	Brush.OutlineSettings.Width = OutlineWidth;
	return Brush;
}

FSlateBrush UEvoUIStyle::MakeGlass(bool bDense, float Corner) const
{
	return MakeBox(WithAlpha(Night, bDense ? DenseGlassOpacity : GlassOpacity), Corner >= 0.f ? Corner : GlassRadius, Line, LineWidth);
}

FButtonStyle UEvoUIStyle::MakeButton(EEvoButtonLook Look, const FMargin& Padding, float Corner, bool bRinged) const
{
	const FLinearColor None = FLinearColor::Transparent;
	FButtonStyle Style;
	auto Set = [&Style](const FSlateBrush& Normal, const FSlateBrush& Hovered, const FSlateBrush& Pressed, const FSlateBrush& Disabled)
	{
		Style.Normal = Normal;
		Style.Hovered = Hovered;
		Style.Pressed = Pressed;
		Style.Disabled = Disabled;
	};
	auto Round = [Corner](float Usual) { return Corner >= 0.f ? Corner : Usual; };
	const FLinearColor Faint = WithAlpha(Line, 0.5f);
	switch (Look)
	{
	case EEvoButtonLook::Solid:
	{
		const float R = Round(ButtonRadius);
		// Under the ring, a line of night: on ivory alone it would not show.
		const float Gap = bRinged ? 4.f : 0.f;
		Set(MakeBox(Ivory, R, Night, Gap), MakeBox(FLinearColor::White, R, Night, Gap), MakeBox(Quiet, R, Night, Gap), MakeBox(WithAlpha(Ivory, 0.35f), R));
		break;
	}
	case EEvoButtonLook::Line:
	{
		const float R = Round(ButtonRadius);
		const FLinearColor Lit = WithAlpha(Ivory, 0.45f);
		Set(MakeBox(None, R, Line, LineWidth), MakeBox(Veil, R, Lit, LineWidth), MakeBox(WithAlpha(Veil, 1.6f), R, Lit, LineWidth), MakeBox(None, R, Faint, LineWidth));
		break;
	}
	case EEvoButtonLook::Cap:
	case EEvoButtonLook::Waiting:
	{
		const float R = Round(ButtonRadius);
		const FLinearColor Edge = WithAlpha(Ivory, 0.45f);
		Set(Look == EEvoButtonLook::Cap ? MakeBox(None, R, Edge, LineWidth) : MakeBox(None, R, Glacier, 2.f), MakeBox(Veil, R, Edge, LineWidth), MakeBox(WithAlpha(Veil, 1.6f), R, Edge, LineWidth), MakeBox(None, R, Faint, LineWidth));
		break;
	}
	case EEvoButtonLook::Disc:
	{
		const float R = Round(22.f);
		Set(MakeBox(None, R), MakeBox(Veil, R), MakeBox(Veil, R), MakeBox(None, R));
		break;
	}
	case EEvoButtonLook::Tile:
	{
		const float R = Round(GlassRadius);
		const FSlateBrush Lit = MakeBox(WithAlpha(Ivory, 0.07f), R);
		Set(MakeBox(None, R), Lit, Lit, MakeBox(None, R));
		break;
	}
	case EEvoButtonLook::Frame:
	{
		const float R = Round(GlassRadius);
		const FSlateBrush Lit = MakeBox(WithAlpha(Ivory, 0.05f), R, WithAlpha(Ivory, 0.5f), LineWidth);
		Set(MakeBox(None, R, Line, LineWidth), Lit, Lit, MakeBox(None, R, Faint, LineWidth));
		break;
	}
	case EEvoButtonLook::Card:
	{
		const float R = Round(GlassRadius);
		const FSlateBrush Lit = MakeBox(WithAlpha(Ivory, 0.1f), R, WithAlpha(Ivory, 0.45f), LineWidth);
		Set(MakeBox(WithAlpha(Ivory, 0.05f), R, WithAlpha(Ivory, 0.2f), LineWidth), Lit, Lit, MakeBox(None, R, Faint, LineWidth));
		break;
	}
	case EEvoButtonLook::Bare:
	{
		const FSlateBrush Nothing = MakeBox(None, Round(0.f));
		Set(Nothing, Nothing, Nothing, Nothing);
		break;
	}
	default:
	{
		const float R = Round(ButtonRadius);
		Set(MakeBox(None, R), MakeBox(Veil, R), MakeBox(WithAlpha(Veil, 1.6f), R), MakeBox(None, R));
		break;
	}
	}
	// Nothing moves under the mouse: the same padding in every state.
	Style.NormalPadding = Style.PressedPadding = Padding;
	const FSlateColor Text(GetLabelColour(Look));
	Style.NormalForeground = Style.HoveredForeground = Style.PressedForeground = Text;
	Style.DisabledForeground = FSlateColor(WithAlpha(GetLabelColour(Look), 0.5f));
	return Style;
}

#if WITH_EDITOR
TArray<FName> UEvoUIStyle::GetSignNames()
{
	TArray<FName> Out;
	GetPlain().Signs.GetKeys(Out);
	return Out;
}

EDataValidationResult UEvoUIStyle::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	for (const TPair<FName, TObjectPtr<UTexture2D>>& Sign : Signs)
	{
		Check.Must(Sign.Value != nullptr, FString::Printf(TEXT("Signs[%s]"), *Sign.Key.ToString()), TEXT("None"), TEXT("a pictogram"));
	}
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
