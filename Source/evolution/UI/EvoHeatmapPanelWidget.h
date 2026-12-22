// Evolution — heatmap selector and hovered cell readout (bottom-right).

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Core/EvoTypes.h"
#include "EvoHeatmapPanelWidget.generated.h"

class UPanelWidget;
class UTextBlock;
class UEvoChoiceButtonWidget;

struct FEvoCellReadout
{
	FText Title;
	FText Conditions;
	FText Stocks;
	FText Effects;
};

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
	FEvoCellReadout DescribeHover() const;
#if !UE_BUILD_SHIPPING
	int32 PreviewCell = INDEX_NONE;
	bool HasPreview() const { return PreviewCell != INDEX_NONE; }
#else
	bool HasPreview() const { return false; }
#endif
	static FText DescribeCell(const class UEvoSimulationSubsystem& Simulation, int32 Cell);

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleChosen(int32 Index);

	static FEvoCellReadout ReadCell(const UEvoSimulationSubsystem& Simulation, int32 Cell);
	/** Lasting settings, passing effects and Lab experiments of a cell, kept apart. */
	static FText DescribeEffects(const UEvoSimulationSubsystem& Simulation, int32 Cell);
	void BuildButtons();
	UFUNCTION() void BrowseGroup(int32 Index);
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UPanelWidget> MapGroups;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ActiveMap;
	int32 Group = 0;
	int32 LastMap = INDEX_NONE;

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
