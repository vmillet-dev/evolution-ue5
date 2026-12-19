// Evolution — one slot of the power bar.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoPowerButtonWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UBorder;
class UEvoPowerDefinition;
class UEvoPowerBarWidget;

UCLASS(Abstract)
class EVOLUTION_API UEvoPowerButtonWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UEvoPowerDefinition* InPower, int32 InIndex, UEvoPowerBarWidget* InOwnerBar);

	UEvoPowerDefinition* GetPower() const { return Power; }

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleClicked();
	UFUNCTION() void HandleHovered();
	UFUNCTION() void HandleUnhovered();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Button;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Icon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HotkeyText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CostText;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;

	/** Outline showing the selected power. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> SelectionFrame;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor IdleColor = FLinearColor(0.10f, 0.14f, 0.20f, 0.85f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FLinearColor UnaffordableIconTint = FLinearColor(0.4f, 0.4f, 0.4f, 0.6f);

private:
	UPROPERTY(Transient)
	TObjectPtr<UEvoPowerDefinition> Power;

	UPROPERTY(Transient)
	TObjectPtr<UEvoPowerBarWidget> OwnerBar;

	int32 Index = INDEX_NONE;
};
