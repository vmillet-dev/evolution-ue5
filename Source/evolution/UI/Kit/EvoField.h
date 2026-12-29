// Evolution — where the player types, and a part longer than its room.

#pragma once

#include "CoreMinimal.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "UI/EvoUIStyle.h"
#include "UI/Kit/EvoStyled.h"
#include "EvoField.generated.h"

/** Dark, with a line around it while it listens. Use it in the designer instead of Text Box. */
UCLASS(meta = (DisplayName = "Evo Field"))
class EVOLUTION_API UEvoField : public UEditableTextBox, public IEvoStyled
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") EEvoTextSize Size = EEvoTextSize::Body;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (EditCondition = "Size == EEvoTextSize::Own", EditConditionHides, ClampMin = "8")) float Pixels = 19.f;

	virtual void ApplyStyle() override;
	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
};

/** A thin bar on its right, quiet until the mouse is on it. Use it in the designer instead of Scroll Box. */
UCLASS(meta = (DisplayName = "Evo Scroll"))
class EVOLUTION_API UEvoScroll : public UScrollBox, public IEvoStyled
{
	GENERATED_BODY()

public:
	UEvoScroll();

	virtual void ApplyStyle() override;
	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
};
