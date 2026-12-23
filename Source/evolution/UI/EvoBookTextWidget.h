// Evolution — pages of the book not redrawn yet: a list, a text, actions.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoBookViewWidget.h"
#include "EvoBookTextWidget.generated.h"

class UEvoChoiceButtonWidget;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWrapBox;

/** The chronicle, the codex and the game report as they were before the refresh, one mode each. */
UCLASS(Abstract)
class EVOLUTION_API UEvoBookTextWidget : public UEvoBookViewWidget
{
	GENERATED_BODY()

public:
	enum class EMode : uint8 { Chronicle, Codex, Game };
	void SetMode(EMode InMode);
	virtual int32 GetEntry() const override { return Subjects[static_cast<int32>(Mode)]; }
	virtual void ShowEntry(int32 Entry) override;
	virtual void OnEntered() override;
	/** Everything written on the right (tests). */
	FString GetDetailText() const;
	UFUNCTION() void HandleAction(int32 Index);
	UFUNCTION() void HandleEntry(int32 Id);
	/** Order of a button of the page (also used by tests). */
	virtual void RunAction(FName Command, int32 Value) override;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UPROPERTY(EditAnywhere, Category = "Book") TSubclassOf<UEvoChoiceButtonWidget> EntryClass;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Heading;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Summary;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ListFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UScrollBox> EntryList;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UScrollBox> DetailScroll;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UVerticalBox> DetailBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWrapBox> ActionBox;
	/** Hidden: their fonts are those of the lines written by the code (they follow the text size of the player). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Sample;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SampleTitle;

private:
	enum class ELine : uint8 { Title, Body, Dim, Accent, Warning, Mother, Father, Mutation };
	struct FLine
	{
		FText Text;
		ELine Style = ELine::Body;
	};
	struct FEntry
	{
		int32 Id = INDEX_NONE;
		FText Label;
		/** 0 normal, 1 dim (extinct, past), 2 gold (awaits the player), 3 green (acquired). */
		int32 Tone = 0;
	};
	struct FAction
	{
		FText Label;
		FName Command;
		int32 Value = INDEX_NONE;
		bool bEnabled = true;
		bool bCurrent = false;
	};

	void ReadChronicle();
	void ReadEvent(const struct FEvoEvent& Event);
	void ReadGesture(const struct FEvoIntervention& Gesture);
	void ReadCodex();
	void ReadGame();
	void RunGameAction(FName Command);
	void ShowLines();
	void ShowEntries();
	void ShowActions();
	void Write(ELine Style, const FText& Text) { Lines.Add({ Text, Style }); }
	FLinearColor LineColor(ELine Style) const;

	EMode Mode = EMode::Chronicle;
	int32 Subjects[3] = { INDEX_NONE, INDEX_NONE, INDEX_NONE };
	/** What the last order of the game page did. */
	FText GameNote;
	/** Chronicle: everything, gestures, firsts and eras, life. */
	int32 Filter = 0;
	TArray<FLine> Lines, ShownLines;
	TArray<FEntry> Entries, ShownEntries;
	TArray<FAction> Actions, ShownActions;
	FText HeadingText, SummaryText;
	int32 ShownFont = 0;
};
