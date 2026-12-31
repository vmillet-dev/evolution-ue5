// Evolution — the rows of the pages: which pieces each one has. Their layouts are the WBP_Row_* of Widgets/Rows.

#pragma once

#include "CoreMinimal.h"
#include "UI/Kit/EvoIdButton.h"
#include "UI/Kit/EvoRow.h"
#include "UI/Kit/EvoStyled.h"
#include "EvoRows.generated.h"

// Pages use the Blueprint layouts. The native classes hidden from the palette also work
// without a layout: InitializeNativeClassData supplies exactly the pieces each page writes.
/** A tab, or a filter: underlined when it is the one chosen. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoTabRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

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
	/** Between this answer and the one before. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> Divider;

	void SetChosen(bool bChosen);

protected:
	virtual void Dress() override;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEvoOptionAnswered, FName, Option, int32, Answer);

/**
 * A line of the options: its name, a word on what it does, then its answers, or a switch when it has none. What it changes is found by the name of the option
 * (EvoOptionChoices): another line is another row dropped on the page. A name or a number of answers that match no option is an error of the page that holds it.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoOptionRow : public UEvoRow
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row", meta = (GetOptions = "/Script/evolution.EvoOptionRow.GetOptionNames")) FName Option;
	/** Under its name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row", meta = (MultiLine)) FText Note;
	/** In order. Empty: a switch, off (0) or on (1). Replaced by those of the game for an option that lists its own (the languages). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row") TArray<FText> Answers;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Row") TSubclassOf<UEvoChoiceRow> AnswerClass;

	UPROPERTY(BlueprintAssignable, Category = "Row") FEvoOptionAnswered OnAnswered;

	int32 NumAnswers() const { return Answers.IsEmpty() ? 2 : Answers.Num(); }
	void SetAnswer(int32 Index);
	void SetNote(const FText& Text);
#if WITH_EDITOR
	/** Every option of EvoOptionChoices. */
	UFUNCTION() static TArray<FName> GetOptionNames();
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	virtual void Dress() override;
	UFUNCTION() void HandleAnswer(int32 Index) { OnAnswered.Broadcast(Option, Index); }
	UFUNCTION() void HandleSwitch() { OnAnswered.Broadcast(Option, Answer == 0 ? 1 : 0); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;
	/** Holds the answers. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> AnswerPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> AnswerBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> SwitchPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoIdButton> SwitchButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPane> Lane;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPane> Knob;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoChoiceRow>> AnswerRows;
	int32 Answer = 0;
};

/** An animal, a species or a planet by its picture, and what is said of it. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoPortraitRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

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
UCLASS(HideDropdown)
class EVOLUTION_API UEvoGaugeRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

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
UCLASS(HideDropdown)
class EVOLUTION_API UEvoFactorRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> WordText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> ValueText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoTrack> Track;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
};

/** What a species has become: where it stood, where it stands (page of a species). */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoChangeRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> WordText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoTrack> Track;
};

/** A few words, maybe with a pictogram and a second line. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoFactRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> Text;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> NoteText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UWidget> SignFrame;

	/** Role of the colour of its pictogram (Own: as in the layout of the row). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row") EEvoTone SignTone = EEvoTone::Own;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row", meta = (ClampMin = "0", ClampMax = "1")) float SignOpacity = 1.f;

protected:
	virtual void Dress() override;
};

/** One of the two populations compared, known by its letter. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoComparedRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	/** The letter stands on the other side of the portrait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row") bool bLetterOnTheRight = false;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LetterText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> LetterPart;

protected:
	virtual void Dress() override;
};

/** The date over a form of the tree of the species. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoDateRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	/** Others can take the place of this form: an arrow on each side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row") bool bArrows = false;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> Text;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UButton> OlderButton;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UButton> NewerButton;

	/** Without effect on a row without arrows. */
	void SetArrows(bool bShown, bool bOlder, bool bNewer);

protected:
	virtual void Dress() override;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> OlderPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NewerPart;
};

/** What changed between two forms of the tree of the species. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoFormChangeRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> Text;
};

/** A moment or a goal: its sign or its portrait, its title, a line under it. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoStepRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> LineText;
	/** Around the sign. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UWidget> Disc;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UEvoTrack> Track;
};

/** A way out of a silent planet. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoDoorRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<USizeBox> Room;

	/** The one proposed first: written on ivory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row") bool bMain = false;

protected:
	virtual void Dress() override;
};

/** A photograph and its words. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoPictureRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Picture;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<USizeBox> Plate;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional)) TObjectPtr<USizeBox> Room;
};

/** A species of the collection, or the room left for one still to come. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoCaseRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Light;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoFigure> Figure;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> HintText;
};

/** A pictogram among others: a discovery on the path of a game. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoSignRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
};

/** A first of the planet: its pictogram, ringed once it has come. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoFirstRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> Ring;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UImage> Sign;
};

/** A discovery proposed by the page of the ideas. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoIdeaRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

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

	/** The one in the middle: framed, its button filled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row") bool bFeatured = false;

protected:
	virtual void Dress() override;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Frame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OpenText;
};

/** A starting world, or a relief kept by the player. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoWorldRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	/** Shown when it is the one chosen. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UWidget> Lit;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoGlobeDisc> Globe;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
};

/** Two populations on one line, and which one does better. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoCompareRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TextA;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> TextB;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoTrack> BarA;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoTrack> BarB;
};

/** What sets a body apart: what it brings, what it costs. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoAssetRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> GainText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> PriceText;
};

/** What weighs on a species, on three steps. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoWeightRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	/** One picture per step. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UPanelWidget> Steps;

	/** Lights as many steps, in ember when all of them are. */
	void SetLevel(int32 Level);
};

/** A branch of the tree of the species: its disc, its name, how many live. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoBranchRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<USizeBox> Room;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
};

/** A block of traits: their names, and a column of values per form. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoTraitRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	/** One box per form: its date over its values. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UPanelWidget> Columns;

	void SetColumn(int32 Form, const FText& Date, const FText& Values);
	void SetColumnWidth(float Width);
};

/** What a key does, and the key: a click on it waits for another one. */
UCLASS(Abstract)
class EVOLUTION_API UEvoKeyRow : public UEvoRow
{
	GENERATED_BODY()

public:
	/** Which one: the name written on its Input Action (UEvoInputSettings). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row", meta = (GetOptions = "/Script/evolution.EvoInputSettings.GetActionNames")) FName Action;
	/** Held with it ("Ctrl"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row") FText Modifier;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> DoesText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> KeyText;

	/** Waiting for another key, it is outlined and says nothing. */
	void ShowKey(const FText& Key, bool bWaits);

#if WITH_EDITOR
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	virtual void Dress() override;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ModifierPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ModifierText;
};

/** What lives on a band of the year, and between which dates. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoBandRow : public UEvoRow
{
	GENERATED_BODY()
	virtual void InitializeNativeClassData() override;

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> LifeText;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UEvoYearBand> Band;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget)) TObjectPtr<UTextBlock> RangeText;

protected:
	virtual void Dress() override;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
};
