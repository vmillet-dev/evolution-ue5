// Evolution — heatmap selector and hovered cell readout (bottom-right).

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Core/EvoTypes.h"
#include "EvoHeatmapPanelWidget.generated.h"

class UPanelWidget;
class UTextBlock;
class UEvoChoiceButtonWidget;

/**
 * "Understand": one button per heatmap (biomes, every environment factor, plants, density,
 * predators, mutations) built from the simulation's list, plus what is under the cursor.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoHeatmapPanelWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** What the hover panel says about a cell: climate, grass and trees, creatures, and every food with its layer and access. */
	FText DescribeHover() const;
#if !UE_BUILD_SHIPPING
	int32 PreviewCell = INDEX_NONE;
#endif
	static FText DescribeCell(const class UEvoSimulationSubsystem& Simulation, int32 Cell);

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleChosen(int32 Index);

	void BuildButtons();

	/** Receives one ModeButtonClass widget per heatmap (a wrap box is a good fit). */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> ModeList;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LegendText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heatmaps")
	TSubclassOf<UEvoChoiceButtonWidget> ModeButtonClass;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoChoiceButtonWidget>> Buttons;

	TArray<FEvoHeatmapLayer> Layers;
};
