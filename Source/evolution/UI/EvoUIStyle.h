// Evolution — look of the interface: the "Verre" charter (Docs/INTERFACE.md, section 8) in one asset.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "EvoUIStyle.generated.h"

class UFont;

UENUM(BlueprintType)
enum class EEvoFontWeight : uint8
{
	Regular,
	Medium,
	SemiBold
};

/** What a button is for. One Solid button per screen at most: the main choice. */
UENUM(BlueprintType)
enum class EEvoButtonLook : uint8
{
	/** Ivory, filled. */
	Solid,
	/** A thin outline. */
	Line,
	/** Nothing at rest, a light veil under the mouse: icons, tiles, tabs, rows. */
	Quiet
};

/**
 * Colours, sizes, shapes and font shared by every widget of the refreshed interface. Read by the widget builder when it makes the
 * Widget Blueprints and by the C++ widgets for what changes in play. Sizes are those of the boards: pixels at 1920 x 1080.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoUIStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	UEvoUIStyle();

	/** Style of the project (Project Settings > Evolution > Interface), or the defaults below. */
	static const UEvoUIStyle& Get();

	// ---------------------------------------------------------------- Colours

	/** Night: the glass of the panels, and the text written on ivory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colours")
	FLinearColor Night;

	/** Ivory: text, choice, filled button. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colours")
	FLinearColor Ivory;

	/** Second reading: explanations, units, what is closed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colours")
	FLinearColor Quiet;

	/** Glacier: what progresses, prices, the active tab. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colours")
	FLinearColor Glacier;

	/** Ember: danger, and nothing else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colours")
	FLinearColor Ember;

	/** Outlines and separators. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colours")
	FLinearColor Line;

	/** Veil under the mouse or on the tool in hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colours")
	FLinearColor Veil;

	/** Empty part of a gauge or of a slider. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colours")
	FLinearColor Track;

	/** Opacity of the glass, and of the glass under a long text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glass", meta = (ClampMin = "0", ClampMax = "1"))
	float GlassOpacity = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glass", meta = (ClampMin = "0", ClampMax = "1"))
	float DenseGlassOpacity = 0.9f;

	/** Blur of the world behind the glass (0: none, a little cheaper). Read when the widgets are generated. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glass", meta = (ClampMin = "0", ClampMax = "60"))
	float GlassBlur = 18.f;

	/** Soft shadow around the panels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glass", meta = (ClampMin = "0", ClampMax = "1"))
	float ShadowOpacity = 0.35f;

	// ---------------------------------------------------------------- Portraits

	/** Light and dark of the disc behind an animal, and the ring around it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
	FLinearColor PortraitLight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
	FLinearColor PortraitDark;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
	FLinearColor PortraitRing;

	// ---------------------------------------------------------------- Shapes

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes")
	float ButtonRadius = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes")
	float GlassRadius = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes")
	float LineWidth = 1.f;

	/** Thickness of a gauge or of a slider, and of the mark under the active tab. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shapes")
	float GaugeThickness = 3.f;

	// ---------------------------------------------------------------- Text (pixels)

	/** Composite font with three typefaces: Regular, Medium, SemiBold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text")
	TObjectPtr<UFont> Font;

	/** Smallest text of the game. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ClampMin = "16"))
	float Caption = 17.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ClampMin = "16"))
	float Label = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ClampMin = "16"))
	float Body = 19.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ClampMin = "16"))
	float Heading = 22.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ClampMin = "16"))
	float Title = 28.f;

	/** The one number of a screen read from afar (energy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ClampMin = "16"))
	float Display = 44.f;

	// ---------------------------------------------------------------- Motion

	/** Seconds of a fade in or out. No bounce, no slide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion", meta = (ClampMin = "0"))
	float Fade = 0.18f;

	// ---------------------------------------------------------------- Pieces made from the values above

	/** Pixels: height of the letters as on the boards (Slate counts in points, 0.75 of a pixel). */
	FSlateFontInfo MakeFont(float Pixels, EEvoFontWeight Weight = EEvoFontWeight::Regular) const;

	static FSlateBrush MakeBox(const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f);

	/** Pane of glass (put it over the blur). */
	FSlateBrush MakeGlass(bool bDense = false) const;

	/** Backgrounds of a button. The colour of its label is given by GetLabelColour. */
	FButtonStyle MakeButton(EEvoButtonLook Look, const FMargin& Padding = FMargin(22.f, 0.f)) const;
	FLinearColor GetLabelColour(EEvoButtonLook Look) const { return Look == EEvoButtonLook::Solid ? Night : Ivory; }

	static FLinearColor WithAlpha(const FLinearColor& Colour, float Alpha) { return FLinearColor(Colour.R, Colour.G, Colour.B, Colour.A * Alpha); }
};
