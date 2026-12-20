// Evolution — bottom power bar.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Powers/EvoPowerDefinition.h"
#include "EvoPowerBarWidget.generated.h"

class UHorizontalBox;
class UButton;
class UEvoChoiceButtonWidget;
class UTextBlock;
class UEvoPowerButtonWidget;
class UEvoPowerDefinition;

/** "What can I do": one button per power (hotkeys 1-0), cost and one-sentence effect on hover. */
UCLASS(Abstract)
class EVOLUTION_API UEvoPowerBarWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void SetObservation(bool bEnabled);
	void SetHoveredPower(UEvoPowerDefinition* Power);

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	void RebuildButtons();
	UFUNCTION() void ToggleObservation();
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> ObserveButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ObserveText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UVerticalBox> ToolContent;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UHorizontalBox> ToolRow;
	UFUNCTION() void ChoosePage(int32 Index);
	UFUNCTION() void ToggleFavorite();
	UFUNCTION() void Undo();
	void UpdatePages();
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UHorizontalBox> Pages;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> PinButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> PinText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> UndoButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> UndoText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> GestureText;
	/** Sub-families of the page (terrain, vegetation...): chooses the tiles shown. */
	UFUNCTION() void ChooseFamily(int32 Index);
	UFUNCTION() void Redo();
	/** Settings of the active tool: brush first, then those of its actions, then its commands. */
	UFUNCTION() void Adjust(int32 Index);
	UFUNCTION() void Slide(int32 Index, float Value);
	void UpdateControls(UEvoPowerDefinition* Selected);
	struct FControl
	{
		FEvoToolSetting Setting;
		TWeakObjectPtr<UEvoPowerAction> Action;
		int32 Local = INDEX_NONE;
		/** Commands and brush values handled by the bar itself. */
		FName Command;
	};
	TArray<FControl> Controls;
	TArray<FControl> MakeControls(UEvoPowerDefinition* Selected) const;
	FText DescribeTool(const UEvoPowerDefinition& Tool) const;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UHorizontalBox> Families;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> RedoButton;
	UPROPERTY(EditAnywhere, Category="Power bar") TSubclassOf<class UEvoSliderWidget> SliderClass;
	/** Family shown on each page, remembered when coming back to it. */
	int32 PageFamily[4] = { 0, 0, 0, 0 };
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UWrapBox> SettingsBox;
	UPROPERTY(EditAnywhere, Category="Power bar") TSubclassOf<UEvoChoiceButtonWidget> SettingClass;
	int32 Page = 0;
	TArray<FString> Favorites;
	FString AssetKey(int32 Index) const;
public:
	/** Families of a page, in display order (empty: no sub-tabs). */
	static TArray<EEvoToolFamily> GetFamilies(int32 InPage);
	static int32 GetPage(const UEvoPowerDefinition& Tool);
	void ShowPage(int32 InPage, int32 InFamily);
protected:
	int32 LastSelection = INDEX_NONE;
	int32 WorldGeneration = INDEX_NONE;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<class UWrapBox> PowerBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> InfoTitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> InfoText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power bar")
	TSubclassOf<UEvoPowerButtonWidget> PowerButtonClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power bar")
	FMargin ButtonPadding = FMargin(1.f, 0.f);

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoPowerButtonWidget>> Buttons;

	UPROPERTY(Transient)
	TObjectPtr<UEvoPowerDefinition> HoveredPower;

	int32 BuiltPowerCount = INDEX_NONE;
};
