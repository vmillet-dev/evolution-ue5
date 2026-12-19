// Evolution — one gene of the inspector: name, mean bar, spread, followed individual marker.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "Core/EvoTypes.h"
#include "EvoGeneBarWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UImage;

UCLASS(Abstract)
class EVOLUTION_API UEvoGeneBarWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Setup(EEvoGene InGene, const FText& InName, const FText& InDescription, const FLinearColor& InColor);

	/** Mean and standard deviation in [0, 1]; Individual < 0 hides the marker. */
	void SetValues(float Mean, float StdDev, float Individual);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ValueText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> Bar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor MarkerColor = FLinearColor(1.f, 1.f, 1.f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor SpreadColor = FLinearColor(1.f, 1.f, 1.f, 0.35f);

private:
	EEvoGene Gene = EEvoGene::Size;
	float CurrentMean = 0.f;
	float CurrentStdDev = 0.f;
	float CurrentIndividual = -1.f;
};
