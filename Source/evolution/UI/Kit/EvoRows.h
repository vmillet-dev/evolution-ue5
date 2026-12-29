// Evolution — the rows of the pages: which pieces each one has. Their layouts are the WBP_Row_* of Widgets/Rows.

#pragma once

#include "CoreMinimal.h"
#include "UI/Kit/EvoRow.h"
#include "EvoRows.generated.h"

/** A tab, or a filter: underlined when it is the one chosen. */
UCLASS(Abstract)
class EVOLUTION_API UEvoTabRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> Text;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> Mark;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UImage> Sign;

	/** Its words are lit and its mark shown. */
	void SetChosen(bool bChosen);

protected:
	virtual void Dress() override;
};

/** One of several answers: a word, on ivory when chosen. */
UCLASS(Abstract)
class EVOLUTION_API UEvoChoiceRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> Text;

	void SetChosen(bool bChosen);

protected:
	virtual void Dress() override;
};

/** An animal, a species or a planet by its picture, and what is said of it. */
UCLASS(Abstract)
class EVOLUTION_API UEvoPortraitRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> RecordText;
	/** Shown instead of the portrait when the row stands for a planet. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoGlobeDisc> Globe;
	/** Around the picture. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<USizeBox> Room;

	/** Of this one (0: as in the layout of the row). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row", meta = (ClampMin = "0")) float Diameter = 0.f;
	/** Height of the letters of its name (0: as in the layout of the row). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row", meta = (ClampMin = "0")) float NamePixels = 0.f;

protected:
	virtual void Dress() override;
};

/** Something measured: its name, a gauge, its value in words or in numbers. */
UCLASS(Abstract)
class EVOLUTION_API UEvoGaugeRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoTrack> Track;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> WordText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> ValueText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoIdButton> Button;
};

/** A factor of the place on its scale, with the animal where it stands (sheet of an animal). */
UCLASS(Abstract)
class EVOLUTION_API UEvoFactorRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> WordText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> ValueText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoTrack> Track;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
};

/** What a species has become: where it stood, where it stands (page of a species). */
UCLASS(Abstract)
class EVOLUTION_API UEvoChangeRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> WordText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoTrack> Track;
};

/** A few words, maybe with a pictogram and a second line. */
UCLASS(Abstract)
class EVOLUTION_API UEvoFactRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> Text;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> NoteText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UWidget> SignFrame;

protected:
	virtual void Dress() override;
};

/** The date over an ancestral form, and what changed between two of them (tree of the species). */
UCLASS(Abstract)
class EVOLUTION_API UEvoDateRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> Text;
};

UCLASS(Abstract)
class EVOLUTION_API UEvoFormChangeRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> Text;
};

/** A moment or a goal: its sign or its portrait, its title, a line under it. */
UCLASS(Abstract)
class EVOLUTION_API UEvoStepRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UWidget> Disc;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoTrack> Track;
};

/** A way out of a silent planet. */
UCLASS(Abstract)
class EVOLUTION_API UEvoDoorRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<USizeBox> Room;
};

/** A photograph and its words. */
UCLASS(Abstract)
class EVOLUTION_API UEvoPictureRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Picture;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<USizeBox> Plate;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<USizeBox> Room;
};

/** A species of the collection, or the room left for one still to come. */
UCLASS(Abstract)
class EVOLUTION_API UEvoCaseRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Light;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoFigure> Figure;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> HintText;
};

/** A first of the planet: its pictogram, ringed once it has come. */
UCLASS(Abstract)
class EVOLUTION_API UEvoFirstRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> Ring;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
};

/** A discovery proposed by the page of the ideas. */
UCLASS(Abstract)
class EVOLUTION_API UEvoIdeaRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<USizeBox> PictureFrame;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Light;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Picture;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> Words;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> BriefText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> WhyFrame;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> WhySign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> WhyText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> PriceRow;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> PriceText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> OpenButton;
};

/** A starting world, or a relief kept by the player. */
UCLASS(Abstract)
class EVOLUTION_API UEvoWorldRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	/** Shown when it is the one chosen. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> Lit;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoGlobeDisc> Globe;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
};

/** Two populations on one line, and which one does better. */
UCLASS(Abstract)
class EVOLUTION_API UEvoCompareRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TextA;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TextB;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoTrack> BarA;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoTrack> BarB;
};

/** What sets a body apart: what it brings, what it costs. */
UCLASS(Abstract)
class EVOLUTION_API UEvoAssetRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> GainText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> PriceText;
};

/** What weighs on a species, on three steps. */
UCLASS(Abstract)
class EVOLUTION_API UEvoWeightRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	/** One picture per step. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UPanelWidget> Steps;
};

/** A branch of the tree of the species: its disc, its name, how many live. */
UCLASS(Abstract)
class EVOLUTION_API UEvoBranchRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<USizeBox> Room;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
};

/** A block of traits: their names, and a column of values per form. */
UCLASS(Abstract)
class EVOLUTION_API UEvoTraitRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UPanelWidget> Columns;
};

/** What a key does, and the key: a click on it waits for another one. */
UCLASS(Abstract)
class EVOLUTION_API UEvoKeyRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> DoesText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> KeyText;
};

/** What lives on a band of the year, and between which dates. */
UCLASS(Abstract)
class EVOLUTION_API UEvoBandRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LifeText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoYearBand> Band;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> RangeText;
};
