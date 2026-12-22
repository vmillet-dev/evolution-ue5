// Evolution — the book of the planet: research tree, chronicle, codex of the species, life sheet of an individual.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Genetics/EvoGenome.h"
#include "Simulation/EvoLifeTypes.h"
#include "EvoBookWidget.generated.h"

class UButton;
class UCanvasPanel;
class UEditableTextBox;
class UEvoChoiceButtonWidget;
class UEvoGeneBarWidget;
class UEvoGraphWidget;
class UHorizontalBox;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UWrapBox;

UENUM()
enum class EEvoBookPage : uint8
{
	Research,
	Chronicle,
	Codex,
	Life,
	/** The game itself: rules, goals, report and records. */
	Game
};

/**
 * One panel whose pages that share their layout: a tree or a list on the left, the details of the selected entry on
 * the right, actions below. Everything is read from the simulation; the only orders it gives are the choices of research.
 * EvoBookWidget.cpp holds the layout, EvoBookResearch.cpp and the other EvoBook*.cpp what each page reads.
 * The page of a species also has its name, to change, and its genes with their curve.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoBookWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Subject: node index, event Id, species Id or creature Id depending on the page (INDEX_NONE: keep or choose). */
	void Show(EEvoBookPage InPage, int32 Subject = INDEX_NONE);
	UFUNCTION() void Close();
	bool IsOpen() const;
	EEvoBookPage GetPage() const { return Page; }
	int32 GetSubject() const { return Subjects[static_cast<int32>(Page)]; }
	/** Everything written on the right page (tests). */
	FString GetDetailText() const;
	UFUNCTION() void HandleAction(int32 Index);
	UFUNCTION() void HandleEntry(int32 Id);
	/** Order of a button of the page (also used by tests). */
	void RunAction(FName Command, int32 Value);

	/** The research tree is larger than its frame: the wheel (with Shift: sideways) or a drag moves it. Brings a node whole into the frame. */
	void RevealNode(int32 Node);
	bool IsNodeInFrame(int32 Node) const;

	/** Page of a species: scrolls to its genes. */
	void ShowGenes();

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;
	virtual FCursorReply NativeOnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) override;

	UPROPERTY(EditAnywhere, Category = "Book") TSubclassOf<UEvoChoiceButtonWidget> EntryClass;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UHorizontalBox> Tabs;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Heading;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Summary;
	/** Window on the tree (it clips what stands out) and the whole tree, moved inside it. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> TreeFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UCanvasPanel> TreeCanvas;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ListFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UScrollBox> EntryList;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PortraitFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UScrollBox> DetailScroll;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UVerticalBox> DetailBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWrapBox> ActionBox;
	/** Needs of the animal of the life sheet, in icons with their label. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWrapBox> NeedBox;
	UPROPERTY(EditAnywhere, Category = "Book") TSubclassOf<class UEvoNeedWidget> NeedClass;
	/** Page of a species: its name, that the player can change. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NameFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> NameBox;
	/** Page of a species, under its text: curve of its number with that of a gene, then a bar for each gene. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> GenePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GeneLegend;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GeneButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoGraphWidget> Graph;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWrapBox> GeneBox;
	UPROPERTY(EditAnywhere, Category = "Book") TSubclassOf<UEvoGeneBarWidget> GeneBarClass;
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

	UFUNCTION() void HandleTab(int32 Index);
	void ReadResearch();
	void ReadNode(const struct FEvoResearchNode& Node);
	void ReadMilestones();
	void ReadChronicle();
	void ReadEvent(const struct FEvoEvent& Event);
	void ReadGesture(const struct FEvoIntervention& Gesture);
	void ReadCodex();
	void ReadSpecies(const struct FEvoSpecies& S);
	/** Needs, health, ecology of a species as its last minute showed them (EvoBookSpecies.cpp). */
	void ReadBiology(const struct FEvoSpecies& S);
	void ShowSheet();
	UFUNCTION() void HandleNextGene();
	UFUNCTION() void HandleNameCommitted(const FText& Text, ETextCommit::Type Method);
	void ReadLife();
	void ReadGenes(const struct FEvoCreature& C, int32 Depth);
	void ReadFit(const struct FEvoCreature& C, int32 Depth);
	void LifeActions();
	void ReadGame();
	void RunGameAction(FName Command);
	void ShowNeeds();
	void ShowLines();
	void ShowEntries();
	void ShowActions();
	void ShowTree();
	FVector2D GetTreeFrameSize() const;
	void ScrollTree(const FVector2D& Offset);
	/** Is this point of the screen on the tree, outside its nodes? */
	bool IsOnTree(const FVector2D& ScreenPoint, bool bBetweenNodes) const;
	void PaintTree(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32& Z) const;
	void Write(ELine Style, const FText& Text) { Lines.Add({ Text, Style }); }
	FLinearColor LineColor(ELine Style) const;

	EEvoBookPage Page = EEvoBookPage::Research;
	int32 Subjects[5] = { INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE };
	/** What the last order of the game page did. */
	FText GameNote;
	int32 ReadingLevel = 0;
	/** Chronicle: everything, gestures, firsts and eras, life. */
	int32 Filter = 0;
	/** Codex: specimen on display (INDEX_NONE: the species itself). */
	int32 SpecimenShown = INDEX_NONE;
	TArray<FEvoNeed> Needs;
	TArray<FLine> Lines, ShownLines;
	TArray<FEntry> Entries, ShownEntries;
	TArray<FAction> Actions, ShownActions;
	FText HeadingText, SummaryText;
	/** Forms painted in the portrait frame (empty: hidden). */
	TArray<FEvoGenome> Portraits;
	int32 ShownFont = 0;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoGeneBarWidget>> GeneBars;
	/** Gene drawn over the curve of the species. */
	int32 CurveGene = 3;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoChoiceButtonWidget>> NodeButtons;
	/** Whole tree, its corner shown in the frame, and the drag in progress. */
	FVector2D TreeSize = FVector2D::ZeroVector, TreeOffset = FVector2D::ZeroVector, DragPoint = FVector2D::ZeroVector, DragOffset = FVector2D::ZeroVector;
	bool bDragging = false;
};
