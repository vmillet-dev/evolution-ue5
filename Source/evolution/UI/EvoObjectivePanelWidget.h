// Evolution — top-left objective panel.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoObjectivePanelWidget.generated.h"

class UTextBlock;
class UProgressBar;

/** "Where am I": short objective text, step and progress bar. */
UCLASS(Abstract)
class EVOLUTION_API UEvoObjectivePanelWidget : public UEvoUserWidget
{
	GENERATED_BODY()

protected:
	virtual void Refresh() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StepText;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> ChallengeText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DescriptionText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> ProgressBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ProgressText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor ProgressColor = FLinearColor(0.35f, 0.85f, 0.75f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor CompleteColor = FLinearColor(1.f, 0.78f, 0.35f);
};
