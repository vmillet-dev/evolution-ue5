// Evolution — one need of an animal: icon, label and gauge (life sheet).

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoNeedWidget.generated.h"

class UImage;
class UProgressBar;
class UTextBlock;
class UTexture2D;

UCLASS(Abstract)
class EVOLUTION_API UEvoNeedWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Urgency: 0 satisfied, 1 urgent. The label says it in words too, so that the colour is never alone. */
	void Setup(FName Need, const FText& InLabel, float Urgency);

protected:
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Icon;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Label;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> Gauge;

	/** One icon per need (Hunger, Cold, Heat, Thirst, Air, Stress, Fear, Fever, Wound). */
	UPROPERTY(EditAnywhere, Category = "Needs") TMap<FName, TObjectPtr<UTexture2D>> Icons;
	UPROPERTY(EditAnywhere, Category = "Needs") FLinearColor Calm = FLinearColor(0.30f, 0.62f, 0.52f);
	UPROPERTY(EditAnywhere, Category = "Needs") FLinearColor Urgent = FLinearColor(1.f, 0.42f, 0.22f);
};
