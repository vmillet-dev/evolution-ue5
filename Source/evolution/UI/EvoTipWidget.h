// Evolution — card of explanation shown by a piece of the interface while the mouse rests on it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoTipWidget.generated.h"

class UEvoFactRow;
class UPanelWidget;
class UTextBlock;

/** Never answers the mouse. The HUD places it beside the piece it explains (UEvoUserWidget::ReadTip). */
UCLASS(Abstract)
class EVOLUTION_API UEvoTipWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Explain(const FEvoTip& Tip);
	FString GetTitle() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

	/** Title of a card with a text under it, and the smaller one of a card that says nothing more. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ShortText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BodyText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> KeyPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> KeyRows;
};
