// Evolution — a node of the research tree: its disc and its name.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "UI/Kit/EvoIdButton.h"
#include "UI/EvoResearchTell.h"
#include "EvoResearchNodeWidget.generated.h"

class UEvoPortraitDisc;
class UImage;
class UTextBlock;
class UTexture2D;

/** Its disc never grows: nothing moves when a node opens. A discovery stands on the horizon without a disc. */
UCLASS(Abstract)
class EVOLUTION_API UEvoResearchNodeWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	void Setup(int32 InNode, const FText& Name, UTexture2D* Sign, bool bInHorizon);
	/** Carrier: a living animal that has what the node opens; it takes the place of the pictogram. */
	void SetLook(EEvoNodeState InState, bool bInChosen, int32 InCarrier);
	int32 GetNode() const { return Node; }
	EEvoNodeState GetState() const { return State; }
	bool IsHorizon() const { return bHorizon; }

	UPROPERTY(BlueprintAssignable, Category = "Research")
	FEvoIdPicked OnPicked;

protected:
	virtual void NativeConstruct() override;
	UFUNCTION() void HandlePicked(int32 Id) { OnPicked.Broadcast(Id); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoIdButton> Press;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class USizeBox> Room;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Halo;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Disc;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> SignImage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEvoPortraitDisc> Portrait;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;

private:
	int32 Node = INDEX_NONE;
	int32 Carrier = INDEX_NONE;
	EEvoNodeState State = EEvoNodeState::Later;
	bool bHorizon = false;
	bool bChosen = false;
	bool bDressed = false;
	bool bPictured = false;
};
