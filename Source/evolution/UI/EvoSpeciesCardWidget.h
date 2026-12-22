// Evolution — small card of the species chosen among the portraits: how it is doing, go there, its page.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoSpeciesCardWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS(Abstract)
class EVOLUTION_API UEvoSpeciesCardWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** INDEX_NONE: closes. */
	void Show(int32 SpeciesId);
	int32 GetSpecies() const { return Species; }

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;

	/** Flies to its largest herd, then to the next one at each click. */
	UFUNCTION() void HandleGo();
	UFUNCTION() void HandleSheet();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StateText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GoButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SheetButton;

private:
	int32 Species = INDEX_NONE;
	int32 NextHerd = 0;
};
