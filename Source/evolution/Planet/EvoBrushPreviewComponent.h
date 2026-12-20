// Evolution — highlights the cells a power will affect.

#pragma once

#include "CoreMinimal.h"
#include "Planet/EvoGeneratedMeshComponent.h"
#include "EvoBrushPreviewComponent.generated.h"

/**
 * Translucent hexagon caps drawn just above the terrain for every cell under the brush
 * (vertex alpha = brush weight). The zone is always shown before acting.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoBrushPreviewComponent : public UEvoGeneratedMeshComponent
{
	GENERATED_BODY()

public:
	UEvoBrushPreviewComponent(const FObjectInitializer& ObjectInitializer);

	void ShowCells(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, const FLinearColor& Color, const TMap<int32, FLinearColor>* Marks = nullptr);
	void Hide();

	/** Height above the terrain (world units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brush")
	float SurfaceOffset = 14.f;

	/** Cap size relative to the cell (gaps between caps draw the grid). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brush")
	float CapScale = 0.9f;

private:
	TArray<int32> ShownCells;
	TArray<float> ShownWeights;
	uint32 ShownMarks = 0;
	FLinearColor ShownColor = FLinearColor::Transparent;
	int32 ShownTerrainVersion = INDEX_NONE;
};
