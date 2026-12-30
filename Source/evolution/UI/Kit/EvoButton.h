// Evolution — a button of the interface, by what it is for.

#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "UI/EvoUIStyle.h"
#include "UI/Kit/EvoStyled.h"
#include "EvoButton.generated.h"

/** Use it in the designer instead of Button. */
UCLASS(meta = (DisplayName = "Evo Button"))
class EVOLUTION_API UEvoButton : public UButton, public IEvoStyled
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") EEvoButtonLook Look = EEvoButtonLook::Quiet;
	/** Below 0: the radius of the style. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") float Radius = -1.f;
	/** Room around its content. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") FMargin Inside;

	void SetLook(EEvoButtonLook InLook);

	virtual void ApplyStyle() override;
	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual bool CanEditChange(const FProperty* InProperty) const override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void ShowKeys(bool bHasKeys);
	/** It has the keys, and that must be seen. */
	bool bRinged = false;
};
