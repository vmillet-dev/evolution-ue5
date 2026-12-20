// Evolution — small labelled button reporting its index (heatmap list, menus built from data).

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoChoiceButtonWidget.generated.h"

class UButton;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoChoiceEvent, int32, Index);

/** A button generated at runtime from a data list; lay it out freely in its Widget Blueprint. */
UCLASS(Abstract)
class EVOLUTION_API UEvoChoiceButtonWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Setup(int32 InIndex, const FText& Label, const FText& Tooltip);
	void SetSelected(bool bSelected);
	/** Colours of a state that is neither selected nor normal (acquired, ready, locked...). */
	void SetTone(const FLinearColor& Background, const FLinearColor& TextColor);
	void SetCaption(const FText& InLabel) { Caption = InLabel; SetText(Label, InLabel); }
	void WrapLabel(float Width);
	int32 GetIndex() const { return Index; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoChoiceEvent OnChosen;

protected:
	virtual void NativeConstruct() override;

	UFUNCTION() void HandleClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Button;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor SelectedColor = FLinearColor(0.35f, 0.85f, 0.75f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor NormalColor = FLinearColor(0.04f, 0.116f, 0.116f, 1.f);

private:
	FText Caption;
	int32 Index = INDEX_NONE;
};
