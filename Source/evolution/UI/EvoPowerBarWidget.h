// Evolution — bottom power bar.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoPowerBarWidget.generated.h"

class UHorizontalBox;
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

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> PowerBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> InfoTitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> InfoText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power bar")
	TSubclassOf<UEvoPowerButtonWidget> PowerButtonClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power bar")
	FMargin ButtonPadding = FMargin(4.f, 0.f);

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoPowerButtonWidget>> Buttons;

	UPROPERTY(Transient)
	TObjectPtr<UEvoPowerDefinition> HoveredPower;

	int32 BuiltPowerCount = INDEX_NONE;
};
