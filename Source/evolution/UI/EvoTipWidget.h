// Evolution — card of explanation shown by a piece of the interface while the mouse rests on it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoTipWidget.generated.h"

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
	virtual void NativeConstruct() override;

	/** Title of a card with a text under it, and the smaller one of a card that says nothing more. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ShortText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BodyText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> KeyCap0;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> KeyCap1;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KeyText0;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KeyText1;
};
