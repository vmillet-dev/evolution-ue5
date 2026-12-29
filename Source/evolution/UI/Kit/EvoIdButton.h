// Evolution — a button that says who it stands for.

#pragma once

#include "CoreMinimal.h"
#include "UI/Kit/EvoButton.h"
#include "EvoIdButton.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoIdPicked, int32, Id);

/** For lists of portraits, of moments, of tiles: one handler for all of them. The owner sets Id at each refresh. */
UCLASS(meta = (DisplayName = "Evo Id Button"))
class EVOLUTION_API UEvoIdButton : public UEvoButton
{
	GENERATED_BODY()

public:
	/** INDEX_NONE: a click gives nothing. */
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintAssignable, Category = "Button")
	FEvoIdPicked OnPicked;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override
	{
		OnClicked.AddUniqueDynamic(this, &UEvoIdButton::HandleClicked);
		return Super::RebuildWidget();
	}

private:
	UFUNCTION() void HandleClicked() { if (Id != INDEX_NONE) { OnPicked.Broadcast(Id); } }
};
