// Evolution — a surface of the interface: pane of glass, card, cap of a key, veil over the world.

#pragma once

#include "CoreMinimal.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "UI/EvoUIStyle.h"
#include "UI/Kit/EvoStyled.h"
#include "EvoPane.generated.h"

UENUM(BlueprintType, meta = (ScriptName = "EvoPaneRole"))
enum class EEvoPane : uint8
{
	/** The panels: night seen through, thin outline (DA_UIStyle > Glass). */
	Glass,
	/** Darker, under a long text. */
	DenseGlass,
	/** Filled and outlined as said under Shape. */
	Shape
};

/** Use it in the designer instead of Border. */
UCLASS(meta = (DisplayName = "Evo Pane"))
class EVOLUTION_API UEvoPane : public UBorder, public IEvoStyled
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") EEvoPane Kind = EEvoPane::Glass;
	/** Of the glass only: below 0, the radius of the style. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (EditCondition = "Kind != EEvoPane::Shape", EditConditionHides)) float GlassRadius = -1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (EditCondition = "Kind == EEvoPane::Shape", EditConditionHides)) FEvoShape Shape;
	/** It stands on something: its lower corners are square. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") bool bStands = false;

	void SetShape(const FEvoShape& InShape);

	virtual void ApplyStyle() override;
	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual bool CanEditChange(const FProperty* InProperty) const override;
#endif
};

/** The world out of focus behind the glass; gone when the player asks for a stronger contrast. */
UCLASS(meta = (DisplayName = "Evo Blur"))
class EVOLUTION_API UEvoBlur : public UBackgroundBlur, public IEvoStyled
{
	GENERATED_BODY()

public:
	/** Blur of the panels (DA_UIStyle > Glass). Otherwise the strength chosen under Appearance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") bool bAsGlass = true;

	virtual void ApplyStyle() override;
	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
};
