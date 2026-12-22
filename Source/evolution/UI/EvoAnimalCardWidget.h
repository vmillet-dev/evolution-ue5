// Evolution — card of an animal, tied to it in the world: what it wants, what it lacks, who is close to it.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoAnimalCardWidget.generated.h"

class UButton;
class UEvoPortraitDisc;
class UEvoTrack;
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
	/** "Brioumi, young adult", as it was last written. */
	FText GetWho() const;
	/** Relatives close to it, those of the small portraits. */
	const TArray<int32>& GetKin() const { return Kin; }

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	UFUNCTION() void HandleMore();
	UFUNCTION() void HandleFollow();
	UFUNCTION() void HandleKin0() { Meet(0); }
	UFUNCTION() void HandleKin1() { Meet(1); }
	UFUNCTION() void HandleKin2() { Meet(2); }
	/** A relative takes its place on the card. */
	void Meet(int32 Index);

	static constexpr int32 MaxNeeds = 3;
	static constexpr int32 MaxKin = 3;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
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
	/** "Need0", "NeedGauge0", "NeedWord0"..., "Kin0" (button), "KinPortrait0"... */
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NeedNames[MaxNeeds];
	UPROPERTY(Transient) TObjectPtr<UEvoTrack> NeedGauges[MaxNeeds];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NeedWords[MaxNeeds];
	UPROPERTY(Transient) TObjectPtr<UButton> KinButtons[MaxKin];
	UPROPERTY(Transient) TObjectPtr<UEvoPortraitDisc> KinPortraits[MaxKin];
};
