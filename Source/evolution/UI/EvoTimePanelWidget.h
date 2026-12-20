// Evolution — top-right panel: divine energy and time controls.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Core/EvoTypes.h"
#include "EvoTimePanelWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UButton;
class UWidget;

UCLASS(Abstract)
class EVOLUTION_API UEvoTimePanelWidget : public UEvoUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandlePause();
	UFUNCTION() void HandleNormal();
	UFUNCTION() void HandleFast();
	UFUNCTION() void HandleVeryFast();

	void SetSpeed(EEvoTimeSpeed Speed);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> EnergyBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> EnergyText;

	/** Hidden when the level does not use divine energy. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EnergyRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> PauseButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> NormalButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> FastButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> VeryFastButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ClockText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor ActiveButtonColor = FLinearColor(0.35f, 0.85f, 0.75f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor InactiveButtonColor = FLinearColor(0.032f, 0.10f, 0.105f, 1.f);
};
