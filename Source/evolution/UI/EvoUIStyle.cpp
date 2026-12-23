// Evolution — look of the interface.

#include "UI/EvoUIStyle.h"
#include "Core/EvoSettings.h"
#include "Core/EvoOptions.h"
#include "Engine/Font.h"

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

FSlateBrush UEvoUIStyle::MakeGlass(bool bDense) const
{
	return MakeBox(WithAlpha(Night, bDense ? DenseGlassOpacity : GlassOpacity), GlassRadius, Line, LineWidth);
}

FButtonStyle UEvoUIStyle::MakeButton(EEvoButtonLook Look, const FMargin& Padding) const
{
	const FLinearColor None = FLinearColor::Transparent;
	FButtonStyle Style;
	switch (Look)
	{
	case EEvoButtonLook::Solid:
		Style.Normal = MakeBox(Ivory, ButtonRadius);
		Style.Hovered = MakeBox(FLinearColor::White, ButtonRadius);
		Style.Pressed = MakeBox(Quiet, ButtonRadius);
		Style.Disabled = MakeBox(WithAlpha(Ivory, 0.35f), ButtonRadius);
		break;
	case EEvoButtonLook::Line:
		Style.Normal = MakeBox(None, ButtonRadius, Line, LineWidth);
		Style.Hovered = MakeBox(Veil, ButtonRadius, WithAlpha(Ivory, 0.45f), LineWidth);
		Style.Pressed = MakeBox(WithAlpha(Veil, 1.6f), ButtonRadius, WithAlpha(Ivory, 0.45f), LineWidth);
		Style.Disabled = MakeBox(None, ButtonRadius, WithAlpha(Line, 0.5f), LineWidth);
		break;
	default:
		Style.Normal = MakeBox(None, ButtonRadius);
		Style.Hovered = MakeBox(Veil, ButtonRadius);
		Style.Pressed = MakeBox(WithAlpha(Veil, 1.6f), ButtonRadius);
		Style.Disabled = MakeBox(None, ButtonRadius);
		break;
	}
	// Nothing moves under the mouse: the same padding in every state.
	Style.NormalPadding = Style.PressedPadding = Padding;
	const FSlateColor Text(GetLabelColour(Look));
	Style.NormalForeground = Style.HoveredForeground = Style.PressedForeground = Text;
	Style.DisabledForeground = FSlateColor(WithAlpha(GetLabelColour(Look), 0.5f));
	return Style;
}
