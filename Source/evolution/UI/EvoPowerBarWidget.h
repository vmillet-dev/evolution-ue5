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

/** "What can I do": one button per power (hotkeys 1-9), cost and one-sentence effect on hover. */
UCLASS(Abstract)
class EVOLUTION_API UEvoPowerBarWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void SetHoveredPower(UEvoPowerDefinition* Power);

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	void RebuildButtons();
	UFUNCTION() void TogglePage();
	UFUNCTION() void Adjust(int32 Index);
	void UpdateControls(UEvoPowerDefinition* Selected);
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> PageButton;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> PageText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UHorizontalBox> SettingsBox;
	UPROPERTY(EditAnywhere, Category="Power bar") TSubclassOf<UEvoChoiceButtonWidget> SettingClass;
	bool bLab = false;
	int32 LastSelection = INDEX_NONE;
	int32 WorldGeneration = INDEX_NONE;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> PowerBox;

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
