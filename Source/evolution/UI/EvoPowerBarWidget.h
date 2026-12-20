// Evolution — bottom power bar.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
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
	UFUNCTION() void Adjust(int32 Index);
	void UpdateControls(UEvoPowerDefinition* Selected);
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UWrapBox> SettingsBox;
	UPROPERTY(EditAnywhere, Category="Power bar") TSubclassOf<UEvoChoiceButtonWidget> SettingClass;
	int32 Page = 0;
	TArray<FString> Favorites;
	FString AssetKey(int32 Index) const;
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
