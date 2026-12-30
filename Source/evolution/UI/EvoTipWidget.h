// Evolution — card of explanation shown by a piece of the interface while the mouse rests on it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoTipWidget.generated.h"

class UEvoFactRow;
class UPanelWidget;
class UTextBlock;

/** Never answers the mouse. The HUD finds what is under it (UEvoUserWidget::ReadTip), the card waits, speaks and places itself. */
UCLASS(Abstract)
class EVOLUTION_API UEvoTipWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * The mouse is on something: after a moment, the card explains it and stands beside it. Thing: the same number as long as it is the same thing, wherever it goes.
	 * Screen: where the card may stand.
	 */
	void Follow(const FEvoTip& Tip, const FGeometry& Anchor, const FVector2D& Thing, const FGeometry& Screen);
	/** The mouse is on nothing. */
	void Leave();
	FString GetTitle() const;

	/** Seconds the mouse rests on a piece before it is explained. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface", meta = (ClampMin = "0")) float Delay = 0.4f;

protected:
	virtual void DeclareLayout(FEvoLayoutReader& Layout) override;
	virtual void NativeConstruct() override;
	void Explain(const FEvoTip& Tip);

	/** Title of a card with a text under it, and the smaller one of a card that says nothing more. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ShortText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BodyText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;

private:
	FVector2D LastThing = FVector2D::ZeroVector;
	/** Real time since the mouse rests there (0: on nothing). */
	double Since = 0.;

	// ---- The rows it writes in (UI/Kit/EvoRows.h)
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> KeyPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoFactRow>> KeyRows;
};
