// Evolution — the tray above the bottom line: the tools of a family, then the settings of the one in hand, at the same place and the same size.

#pragma once

#include "CoreMinimal.h"
#include "Powers/EvoPowerAction.h"
#include "UI/EvoShelf.h"
#include "UI/EvoUserWidget.h"
#include "EvoToolTrayWidget.generated.h"

class UButton;
class UEvoPowerDefinition;
class UEvoPowerSubsystem;
class UEvoSettingWidget;
class UHorizontalBox;
class UImage;
class USizeBox;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoToolEvent, int32, Tool);

/** A tool of the family shown: pictogram, word, price, lock. The same frame in every state. */
UCLASS(Abstract)
class EVOLUTION_API UEvoToolTileWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Tool: place in UEvoPowerSubsystem::GetAvailablePowers. */
	void Setup(int32 InTool, float Width);
	int32 GetTool() const { return Tool; }
	bool IsLocked() const { return bLocked; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoToolEvent OnTaken;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	UFUNCTION() void HandleClicked() { OnTaken.Broadcast(Tool); }
	UFUNCTION() void HandleHovered() { bHovered = true; Refresh(); }
	UFUNCTION() void HandleUnhovered() { bHovered = false; Refresh(); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> Frame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> Button;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Sign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Label;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PricePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PriceText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LockSign;
	/** Underline of the tile under the mouse. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Mark;

private:
	int32 Tool = INDEX_NONE;
	bool bLocked = false;
	bool bHovered = false;
};

UCLASS(Abstract)
class EVOLUTION_API UEvoToolTrayWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Tools of a family in their order, ten at most: those of the level, locked ones included (they keep their place). */
	static TArray<int32> GetTools(const UEvoPowerSubsystem& Powers, EEvoShelf Family);
	/** Keys that lead to a tool: its family, then its place (empty when it has none). */
	static TArray<FText> GetKeys(const UEvoPowerSubsystem& Powers, int32 Tool);

	void ShowFamily(EEvoShelf InFamily);
	EEvoShelf GetFamily() const { return Family; }
	/** Settings shown for the tool in hand, wherever they come from. */
	const TArray<UEvoSettingWidget*>& GetSettings() const { return Shown; }
	const TArray<UEvoToolTileWidget*>& GetTiles() const { return Tiles; }

	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") TSubclassOf<UEvoToolTileWidget> TileClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") TSubclassOf<UEvoSettingWidget> SettingClass;
	/** Width of a tile, and of the tiles of a full family. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") float TileWidth = 122.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") float NarrowTile = 111.f;
	/** Room of the settings, buttons on the right included. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") float SettingsRoom = 833.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tray") float SettingGap = 34.f;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleTaken(int32 Tool);
	UFUNCTION() void HandleBack();
	UFUNCTION() void HandleChanged(int32 Index, float Value);
	UFUNCTION() void HandleToggled(int32 Index);
	UFUNCTION() void HandleUndo();
	UFUNCTION() void HandleGiveUp();
	UFUNCTION() void HandleApply();
	UFUNCTION() void HandleKeep();
	UFUNCTION() void HandleRelease();

	/** Where a setting shown comes from: an action of the tool, or something the tray holds itself. */
	struct FControl
	{
		FEvoToolSetting Setting;
		TWeakObjectPtr<UEvoPowerAction> Action;
		int32 Local = INDEX_NONE;
		FName Command;
	};
	TArray<FControl> MakeControls(UEvoPowerDefinition& Tool) const;
	void RebuildTiles();
	void RefreshSettings(UEvoPowerDefinition& Tool);
	/** What the tool does and how it is used, for one without settings or in the card of explanation. */
	static FText DescribeUse(const UEvoPowerSubsystem& Powers, const UEvoPowerDefinition& Tool);
	FText DescribePrice(const UEvoPowerDefinition& Tool) const;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ListPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UHorizontalBox> TileBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EmptyText;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> SettingsPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Head;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> ToolSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ToolName;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UHorizontalBox> SettingBox;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> WordsPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WordsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> UseText;
	/** Altitude kept by the plateau tool: picked with Alt + click, released here. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PlateauPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlateauText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlateauHelp;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ReleaseButton;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> UndoPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> UndoButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> UndoText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> UndoSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PricePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PriceText;
	/** Tools on the whole planet: prepared, then applied from here. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> GlobalPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GiveUpButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ApplyButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ApplyText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> KeepButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> KeepMark;

private:
	EEvoShelf Family = EEvoShelf::None;
	int32 BuiltWorld = INDEX_NONE;
	EEvoShelf BuiltFamily = EEvoShelf::None;
	int32 ToolShown = INDEX_NONE;
	bool bKeepWorld = false;
	TArray<FControl> Controls;
	TArray<UEvoToolTileWidget*> Tiles;
	TArray<UEvoSettingWidget*> Shown;
};
