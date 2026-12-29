// Evolution — one choice among a few: a kind of ground, a scent, a question of the laboratory.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "UI/Kit/EvoButton.h"
#include "EvoPickWidget.generated.h"

class UButton;
class UImage;
class USizeBox;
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

	/** Pixels its longest word asks for; then the width given to the tile, where the words go to a second line, and get smaller rather than leaving it. */
	float MeasureWord() const;
	void SetRoom(float Width);

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoPickEvent OnPicked;

	/** Ivory when chosen, instead of a veil and an underline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	bool bSolid = false;

	/** Ivory at rest too: a tile among the tools, not a value of a setting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	bool bBright = false;

	/** Pixels of its word, for a tile whose width changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	float TextSize = 18.f;

protected:
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleClicked() { OnPicked.Broadcast(Index); }
	void Paint();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoButton> Button;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Label;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> Sign;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<USizeBox> Frame;
	/** Veil and underline of the one chosen. */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ChosenPart;

private:
	FSlateFontInfo GetWholeFont() const;
	int32 Index = INDEX_NONE;
	bool bChosen = false;
};
