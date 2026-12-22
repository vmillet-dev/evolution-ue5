// Evolution — one choice among a few: a kind of ground, a scent, a question of the laboratory.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoPickWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UTexture2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoPickEvent, int32, Index);

/** A pictogram over its word, underlined when chosen; or a word alone, filled when chosen (bSolid). */
UCLASS(Abstract)
class EVOLUTION_API UEvoPickWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Setup(int32 InIndex, const FText& Word, UTexture2D* Picture = nullptr);
	void SetChosen(bool bInChosen);
	bool IsChosen() const { return bChosen; }
	int32 GetIndex() const { return Index; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoPickEvent OnPicked;

	/** Ivory when chosen, instead of a veil and an underline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	bool bSolid = false;

protected:
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleClicked() { OnPicked.Broadcast(Index); }
	void Paint();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> Button;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Label;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> Sign;
	/** Veil and underline of the one chosen. */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ChosenPart;

private:
	int32 Index = INDEX_NONE;
	bool bChosen = false;
};
