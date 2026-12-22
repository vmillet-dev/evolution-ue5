// Evolution — the goal, at the top left: one line, one number, a thin gauge.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoObjectivePanelWidget.generated.h"

class UButton;
class UEvoTrack;
class UTextBlock;

/** What to reach and how far it is. A click opens the page of the game, where every goal is told in full. */
UCLASS(Abstract)
class EVOLUTION_API UEvoObjectivePanelWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	virtual bool CoversPoint(const FVector2D& ScreenPoint) const override;
	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	UFUNCTION() void HandleClicked();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> Button;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> GoalText;
	/** The one number of the goal. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ValueText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoTrack> Gauge;
	/** Progress of a goal that one number does not tell. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ProgressText;
	/** Bonus goals, or the time left in a challenge. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SideText;
};
