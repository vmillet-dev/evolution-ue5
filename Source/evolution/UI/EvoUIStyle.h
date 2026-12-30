// Evolution — look of the interface: the "Verre" charter (Docs/INTERFACE.md) in one asset.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "EvoUIStyle.generated.h"

class UTexture2D;
class UFont;
class UMaterialInterface;
class UStaticMesh;

UENUM(BlueprintType)
enum class EEvoFontWeight : uint8
{
	Regular,
	Medium,
	SemiBold
};

/** Colours of the style, by what they are for. */
UENUM(BlueprintType)
enum class EEvoTone : uint8
{
	/** Text, choice. */
	Ivory,
	/** Second reading. */
	Quiet,
	/** What progresses, prices, the active tab. */
	Glacier,
	/** Danger, and nothing else. */
	Ember,
	/** The glass, and what is written on ivory. */
	Night,
	/** Outlines and separators. */
	Line,
	/** Under the mouse. */
	Veil,
	/** Empty part of a gauge. */
	Track,
	PortraitLight,
	PortraitDark,
	PortraitRing,
	/** A picture as it is. */
	White,
	/** The colour written on the piece itself. */
	Own
};

/** Sizes of text named by the style. */
UENUM(BlueprintType)
enum class EEvoTextSize : uint8
{
	Caption,
	Label,
	Body,
	Heading,
	Title,
	Display,
	/** The pixels written on the piece itself. */
	Own
};

/** A surface told by the roles of its colours. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoShape
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape") EEvoTone Fill = EEvoTone::Ivory;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0", ClampMax = "1")) float FillOpacity = 1.f;
	/** Colour of the fill when its role is Own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (EditCondition = "Fill == EEvoTone::Own", EditConditionHides)) FLinearColor OwnFill = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape") EEvoTone Outline = EEvoTone::Line;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0", ClampMax = "1")) float OutlineOpacity = 1.f;
	/** 0: no outline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0")) float OutlineWidth = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0")) float Radius = 0.f;

	FEvoShape() = default;
	FEvoShape(EEvoTone InFill, float InFillOpacity, float InRadius, EEvoTone InOutline = EEvoTone::Line, float InOutlineOpacity = 1.f, float InOutlineWidth = 0.f)
		: Fill(InFill), FillOpacity(InFillOpacity), Outline(InOutline), OutlineOpacity(InOutlineOpacity), OutlineWidth(InOutlineWidth), Radius(InRadius) {}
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
	Quiet,
	/** A round pictogram, lit under the mouse. */
	Disc,
	/** A picture with its words: hardly lit under the mouse. */
	Tile,
	/** The same in a frame. */
	Frame,
	/** A card laid on the page. */
	Card,
	/** Nothing at all: what it holds shows the mouse by itself. */
	Bare,
	/** The cap of a key the player can change, then the same while it waits for another key. */
	Cap,
	Waiting
};

/** How the animals are photographed for the interface (UEvoPortraitSubsystem). Read when a picture is taken. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPortraitLook
{
	GENERATED_BODY()

	/** Pixels of a side: four times the largest disc shown at 1080p. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait", meta = (ClampMin = "64", ClampMax = "1024"))
	int32 Resolution = 256;

	/** Degrees from the pure profile towards the face, height of the camera, field of view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait")
	float Turn = 34.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait")
	float Height = 9.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait", meta = (ClampMin = "5", ClampMax = "60"))
	float Fov = 18.f;

	/** Share of the disc taken by the head and what it carries (ears, horns), and where it stands (1: at the edge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait", meta = (ClampMin = "0.2", ClampMax = "1.5"))
	float HeadShare = 0.68f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait")
	FVector2D HeadPlace = FVector2D(0.1, 0.08);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	float KeyLight = 3.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	FLinearColor KeyColour = FLinearColor(1.f, 0.96f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	float FillLight = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	FLinearColor FillColour = FLinearColor(0.72f, 0.88f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	float EdgeLight = 1.8f;

	/** A species is photographed again when one of its visible averages (genes from 0 to 1) has moved by this much. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "0.01"))
	float RetakeDrift = 0.12f;

	/** Real seconds between two looks at the same species. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "0.5"))
	float CheckInterval = 5.f;

	/** Pictures kept at most (0.7 MB each); the one asked for least recently gives way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "8"))
	int32 MaxPortraits = 48;

	/** Whole body, for a large announcement: twice the pixels it takes at 1080p, and the share of the picture the body fills. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body")
	FIntPoint FigureResolution = FIntPoint(700, 420);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body", meta = (ClampMin = "0.3", ClampMax = "1"))
	float FigureShare = 0.93f;

	/** Pictures of whole bodies kept (3 MB each). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body", meta = (ClampMin = "1"))
	int32 MaxFigures = 2;

	/** The animal of a page: twice the pixels it takes at 1080p. 25 MB each, given back once the page is closed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body")
	FIntPoint LargeResolution = FIntPoint(1760, 1360);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body", meta = (ClampMin = "1"))
	int32 MaxLarge = 2;

	/** Forms of a lineage side by side, at the same scale (6 MB each). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body")
	FIntPoint FormResolution = FIntPoint(900, 660);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body", meta = (ClampMin = "3"))
	int32 MaxForms = 6;

	/** One among many, twice the pixels it takes at 1080p (1.8 MB each), and how many: at least those of one page of the collection. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body")
	FIntPoint CaseResolution = FIntPoint(480, 352);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body", meta = (ClampMin = "14"))
	int32 MaxCases = 16;

	/** Large pictures and forms: height of the floor in the picture (0: at the bottom). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body", meta = (ClampMin = "0", ClampMax = "0.4"))
	float Floor = 0.1f;

	/** Whole bodies are caught in the middle of a step: 0 stands still, 1 walks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body", meta = (ClampMin = "0", ClampMax = "1"))
	float Step = 0.45f;

	/** Seconds before a large picture nobody looks at gives its memory back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "1"))
	float KeepSeconds = 20.f;

	/** Steps of the skin along the longest side of a body (EvoStillBody): for a whole one, for a head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body", meta = (ClampMin = "32", ClampMax = "400"))
	int32 BodyDetail = 170;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portrait", meta = (ClampMin = "32", ClampMax = "400"))
	int32 HeadDetail = 100;

	/** Simple shapes of the world (eyes, lips, beaks) and what stands for them in a picture, where their facets would show. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Whole body")
	TMap<TObjectPtr<UStaticMesh>, TObjectPtr<UStaticMesh>> FineMeshes;
};

/** How long the news stay on the screen, in real seconds, and how many at once (UEvoNewsSubsystem). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoNewsTiming
{
	GENERATED_BODY()

	/** A large announcement; when others wait behind it; when time is stopped, maybe because of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News", meta = (ClampMin = "1")) float LargeSeconds = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News", meta = (ClampMin = "1")) float LargeBusySeconds = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News", meta = (ClampMin = "1")) float LargeStoppedSeconds = 20.f;

	/** Announcements that wait for their turn; beyond, the oldest becomes a card at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News", meta = (ClampMin = "0")) int32 MaxWaiting = 2;

	/** Cards of the thread (the widget has three places), how long one stays, and before it can give way to a newer one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News", meta = (ClampMin = "1", ClampMax = "3")) int32 MaxCards = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News", meta = (ClampMin = "1")) float CardSeconds = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News", meta = (ClampMin = "0")) float MinCardSeconds = 5.f;

	/** A line under the cards. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News", meta = (ClampMin = "1")) float LineSeconds = 7.f;
};

/**
 * Colours, sizes, shapes and font of the interface, in one place. The pieces of the Widget Blueprints (UI/Kit) only say their role: a change here is seen
 * everywhere, in the designer and in the game. Sizes are those of the boards: pixels at 1920 x 1080.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoUIStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	UEvoUIStyle();

	/** Style of the project (Project Settings > Evolution > Interface), or the defaults below. */
	static const UEvoUIStyle& Get();
	/** The asset itself, whatever the player asked for. */
	static const UEvoUIStyle& GetPlain();
	/** The same with a stronger contrast (UEvoOptions). */
	const UEvoUIStyle& GetStrong() const;
	bool IsStrong() const { return bStrong; }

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

	/** Scales a value is read on, evenly spaced: cold to hot, dry to wet, sea floor to peaks, dead season to full growth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scales")
	TArray<FLinearColor> HeatScale;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scales")
	TArray<FLinearColor> MoistureScale;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scales")
	TArray<FLinearColor> ReliefScale;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scales")
	TArray<FLinearColor> GrowthScale;

	/** Opacity of the glass, and of the glass under a long text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glass", meta = (ClampMin = "0", ClampMax = "1"))
	float GlassOpacity = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Glass", meta = (ClampMin = "0", ClampMax = "1"))
	float DenseGlassOpacity = 0.9f;

	/** Blur of the world behind the glass (0: none, a little cheaper). */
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

	/** Camera, light and upkeep of the pictures. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
	FEvoPortraitLook Portrait;

	// ---------------------------------------------------------------- News

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News")
	FEvoNewsTiming News;

	// ---------------------------------------------------------------- Postcards

	/** What comes over the foot of a photograph kept as a postcard, under its words (a gradient of M_UIFade), and its colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Postcard")
	TObjectPtr<UMaterialInterface> PostcardNight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Postcard")
	FLinearColor PostcardNightColour;

	/** Pictograms the code chooses in play, by name (T_Icon_<name>). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "News")
	TMap<FName, TObjectPtr<UTexture2D>> Signs;

#if WITH_EDITOR
	/** For the assets that choose one (meta GetOptions). */
	UFUNCTION() static TArray<FName> GetSignNames();
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UTexture2D* FindSign(FName Name) const { const TObjectPtr<UTexture2D>* Found = Signs.Find(Name); return Found ? Found->Get() : nullptr; }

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
	/** The same, larger when the player asks for large letters. */
	FSlateFontInfo MakeReadingFont(float Pixels, EEvoFontWeight Weight = EEvoFontWeight::Regular) const;
	float GetPixels(EEvoTextSize Size, float Own = 0.f) const;

	/** Colour of a role. Night seen through becomes full when the contrast is strong. */
	FLinearColor GetTone(EEvoTone Tone, float Opacity = 1.f, const FLinearColor& Own = FLinearColor::White) const;
	FSlateBrush MakeShape(const FEvoShape& Shape) const;

	static FSlateBrush MakeBox(const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f);

	/** Pane of glass (put it over the blur). Corner below 0: the radius of the style. */
	FSlateBrush MakeGlass(bool bDense = false, float Corner = -1.f) const;

	/** Backgrounds of a button. The colour of its label is given by GetLabelColour. */
	FButtonStyle MakeButton(EEvoButtonLook Look, const FMargin& Padding = FMargin(22.f, 0.f), float Corner = -1.f, bool bRinged = false) const;
	/** Around the piece that has the keys, for whoever walks without a mouse. */
	FSlateBrush MakeFocusRing() const { return MakeBox(FLinearColor::Transparent, GlassRadius, Glacier, 2.f); }
	FLinearColor GetLabelColour(EEvoButtonLook Look) const { return Look == EEvoButtonLook::Solid ? Night : Ivory; }

	/** Empty for a value without a scale. */
	const TArray<FLinearColor>& GetScale(EEvoReadingScale Scale) const;
	/** Colour of a scale at a place between 0 and 1. */
	static FLinearColor ReadScale(const TArray<FLinearColor>& Scale, float Place);

	static FLinearColor WithAlpha(const FLinearColor& Colour, float Alpha) { return FLinearColor(Colour.R, Colour.G, Colour.B, Colour.A * Alpha); }

private:
	UPROPERTY(Transient) mutable TObjectPtr<UEvoUIStyle> Strong;
	bool bStrong = false;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif
};
