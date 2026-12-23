// Evolution — a node has just been chosen: what it changes.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoPageWidget.h"
#include "EvoOpenedPageWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;

/** Over the world as it is: nothing has changed yet, and nobody is given anything. The first time will come by chance, and the player can ask to be told. */
UCLASS(Abstract)
class EVOLUTION_API UEvoOpenedPageWidget : public UEvoPageWidget
{
	GENERATED_BODY()

public:
	virtual int32 GetSubject() const override { return Node; }
	virtual void ShowSubject(int32 Subject) override;
	virtual bool HoldsNews() const override { return true; }

	/** What the news follow for it (None: only a tool). */
	FName GetWatched() const;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	UFUNCTION() void HandleWatch();
	UFUNCTION() void HandleAgain();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Shade;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> NodeSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoPortraitDisc> Portrait;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StoryText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> WatchButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WatchText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AgainButton;

private:
	int32 Node = INDEX_NONE;
	int32 Carrier = INDEX_NONE;
};
