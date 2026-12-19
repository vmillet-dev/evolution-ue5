// Evolution — heatmap selector and hovered cell readout (bottom-right).

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Core/EvoTypes.h"
#include "EvoHeatmapPanelWidget.generated.h"

class UButton;
class UTextBlock;

/** "Understand": temperature, humidity, food and density maps, plus what is under the cursor. */
UCLASS(Abstract)
class EVOLUTION_API UEvoHeatmapPanelWidget : public UEvoUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleBiomes();
	UFUNCTION() void HandleTemperature();
	UFUNCTION() void HandleHumidity();
	UFUNCTION() void HandleFood();
	UFUNCTION() void HandleDensity();

	void SetMode(EEvoHeatmapMode Mode);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BiomesButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> TemperatureButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> HumidityButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FoodButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> DensityButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LegendText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CellInfoText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor ActiveButtonColor = FLinearColor(0.35f, 0.85f, 0.75f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor InactiveButtonColor = FLinearColor(0.12f, 0.16f, 0.22f, 0.9f);
};
