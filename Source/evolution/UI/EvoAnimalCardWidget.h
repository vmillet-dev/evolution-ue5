// Evolution — card of an animal, tied to it in the world: what it wants, what it lacks, who is close to it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoAnimalCardWidget.generated.h"

class UEvoGaugeRow;
class UEvoPortraitDisc;
class UEvoPortraitRow;
class UButton;
class UPanelWidget;
class UTextBlock;

/** The HUD places it beside the animal, draws the thread and the ring at its feet, and closes it when the animal dies. */
UCLASS(Abstract)
class EVOLUTION_API UEvoAnimalCardWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** INDEX_NONE: fades out and keeps saying what it said. */
	void Show(int32 CreatureId);
	int32 GetCreature() const { return Creature; }
	/** Its name. */
	FText GetWho() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	UFUNCTION() void HandleMore();
	UFUNCTION() void HandleFollow();
	/** A relative takes its place on the card. */
	UFUNCTION() void HandleKin(int32 Index);

	static constexpr int32 MaxNeeds = 3;
	static constexpr int32 MaxKin = 3;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	/** "Brioumi, young adult". */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WhoText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlaceText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WantText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KinText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> MoreButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FollowButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FollowText;

private:
	int32 Creature = INDEX_NONE;
	TArray<int32> Kin;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> NeedPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoGaugeRow>> NeedRows;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> KinPart;
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoPortraitRow>> KinRows;
};
