// Evolution — "My planets": what is kept, one globe each, and the moments of the one chosen.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "EvoPlanetsPageWidget.generated.h"

class UEvoGlobeDisc;
class UEvoIdButton;
class UEvoPlanetSubsystem;
class UEvoPortraitDisc;
class UEvoStepRow;
class UButton;
class UEditableTextBox;
class UPanelWidget;
class UTextBlock;
struct FEvoMomentCard;
struct FEvoPlanetEntry;

/** One planet of the list: its globe, its name, its age, its animals. */
UCLASS(HideDropdown)
class EVOLUTION_API UEvoPlanetTileWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** 0: nobody, the place stays empty. */
	void Show(uint32 InPlanet, bool bInChosen, bool bInNaming);
	uint32 GetPlanet() const { return Planet; }
	/** Its globe has been painted, or there is none to paint. */
	bool IsDressed() const;

	UEvoIdButton* GetButton() const { return Button; }
	UButton* GetRenameButton() const { return RenameButton; }
	UEditableTextBox* GetNameBox() const { return NameBox; }

protected:
	virtual void InitializeNativeClassData() override;
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	/** Diameter of the planet chosen, and of the others. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet") float ChosenDiameter = 296.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet") float OtherDiameter = 226.f;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoIdButton> Button;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoGlobeDisc> Globe;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NamePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RenameButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> NameBox;

private:
	uint32 Planet = 0;
	bool bChosen = false;
	bool bNaming = false;
	bool bDressed = false, bDressedChosen = false;
	float Longitude = 0.f;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> PortraitPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPortraitDisc>> Portraits;
};

/** Where to go, asked by the page and done by the menu that holds it. */
struct FEvoWayBack
{
	uint32 Planet = 0;
	/** A moment; FirstDay: the same planet from its beginning; Now: the world being played. */
	int32 Moment = 0;
	static constexpr int32 FirstDay = 0;
	static constexpr int32 Now = -1;
};

/**
 * Planets instead of files: each with its name, its age, those who live there, and the moments it was kept at, along a line. Opened from the main menu and from the
 * pause: whoever holds it says what going back means there (OnGo). Taking a planet away asks first, and can be undone for some weeks.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoPlanetsPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxTiles = 4;
	/** The first day, every moment kept (EvoRetention::MaxMoments), now. */
	static constexpr int32 MaxMarks = 10;

	/** Its way back: "Menu", "Pause". */
	virtual void SetWayBack(const FText& Name) override { WayBack = Name; }
	TFunction<void(const FEvoWayBack&)> OnGo;
	/** The menu that holds it could not go there: said at the bottom, in ember. */
	void Say(const FText& Text, bool bFailed);

	virtual bool GoBack() override;

	uint32 GetChosen() const { return Chosen; }
	int32 GetMoment() const { return Moment; }
	void Choose(uint32 Planet);
	void ChooseMoment(int32 Number);
	bool IsAsking() const { return bAsking; }
	/** The planets of the list, in order, whatever the page shows of them. */
	TArray<uint32> GetList() const;
	/** Moments on the line, the first day and the world of now included. */
	TArray<int32> GetMarks() const { return Marks; }

	/** Every pictogram the line can ask for (the content builder puts them in the style). */
	static TArray<FName> GetSigns();
	/** "Before the great cold", "4 min ago": the word under a moment. */
	static FText Tell(const FEvoMomentCard& Card);
	/** "Selthoire", or the challenge it is. */
	static FText NameOf(const UEvoPlanetSubsystem& Planets, const FEvoPlanetEntry& Entry);
	/** "year 3, 284 inhabitants", "challenge, 12 minutes". */
	static FText AgeOf(const FEvoPlanetEntry& Entry);

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;
	virtual void OnOpened() override;
	virtual void OnClosed() override;

	UFUNCTION() void HandleTile(int32 Index);
	UFUNCTION() void HandleMark(int32 Index);
	UFUNCTION() void HandleEarlier() { Turn(-1); }
	UFUNCTION() void HandleLater() { Turn(1); }
	UFUNCTION() void HandleGo();
	UFUNCTION() void HandleCopy();
	UFUNCTION() void HandleDelete();
	UFUNCTION() void HandleKeep();
	UFUNCTION() void HandleTake();
	UFUNCTION() void HandlePutBack();
	UFUNCTION() void HandleTrash();
	UFUNCTION() void HandleRename();
	UFUNCTION() void HandleNamed(const FText& Text, ETextCommit::Type Method);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> EarlierButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LaterButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EmptyText;
	/** The planets taken away, and the way back to the others. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> TrashButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TrashText;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LinePane;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LineTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FactsText;
	/** The moments stand along it (Mark0..6: button, MarkDisc, MarkSign, MarkText). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> LineArea;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LineBar;
	/** The word of the one chosen, when they stand too close to one another to have one each. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CloseText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> KeptOrders;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GoButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GoText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CopyButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> DeleteButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> TrashOrders;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PutBackButton;

	/** What has just been done, and its way back. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> UndoPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> UndoButton;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> QuestionPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> QuestionTitle;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> QuestionText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> KeepButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> TakeButton;

private:
	void Turn(int32 Step);
	void Ask(bool bAsked);
	void EndNaming();
	void LayLine(float Width);
	/** The planet on the screen, when this page is over a game. */
	uint32 GetPlayed() const;
	int32 CountTiles() const;

	uint32 Chosen = 0;
	int32 Moment = 0;
	/** First planet shown. */
	int32 First = 0;
	TArray<int32> Marks;
	bool bAsking = false, bTrash = false, bNaming = false;
	/** Taken away a moment ago: "Put it back" gives it again. */
	uint32 Removed = 0;
	double SaidAt = 0.;
	FText WayBack;
	/** How many fit side by side. */
	int32 Tiles = 1;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoStepRow>> MarkRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPlanetTileWidget>> TileWidgets;
};
