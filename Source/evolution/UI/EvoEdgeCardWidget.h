// Evolution — at the edge of the screen: how many animals of the species are out of sight, and the way to them.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoEdgeCardWidget.generated.h"

class UButton;
class UEvoPortraitDisc;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEvoEdgePressed);

UCLASS(Abstract)
class EVOLUTION_API UEvoEdgeCardWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** bBehind: on the other side of the planet, not only out of the frame. bLeft: the way to them. Count 0: nothing to show. */
	void Tell(int32 SpeciesId, int32 Count, bool bBehind, bool bLeft);

	UPROPERTY(BlueprintAssignable, Category = "Evolution|UI")
	FEvoEdgePressed OnPressed;

protected:
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleClicked() { OnPressed.Broadcast(); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> Button;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CountText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WhereText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> LeftSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> RightSign;
};
