// Evolution — small line chart (population curve, gene mean over time).

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvoGraphWidget.generated.h"

/**
 * Draws up to two series over its background (the WBP provides the frame). The primary series
 * is scaled to its own maximum, the secondary one to [0, 1].
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoGraphWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Evolution|Graph")
	void SetSeries(const TArray<float>& InPrimary, const TArray<float>& InSecondary, FLinearColor InSecondaryColor);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	void DrawSeries(const TArray<float>& Values, float MaxValue, const FLinearColor& Color, float Thickness,
		const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor PrimaryColor = FLinearColor(0.35f, 0.85f, 0.75f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor GridColor = FLinearColor(1.f, 1.f, 1.f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	float Thickness = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FMargin GraphPadding = FMargin(6.f);

private:
	TArray<float> Primary;
	TArray<float> Secondary;
	FLinearColor SecondaryColor = FLinearColor::White;
};
