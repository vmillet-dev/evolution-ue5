// Evolution — a pictogram, a rule or a picture of the interface, tinted by the style.

#pragma once

#include "CoreMinimal.h"
#include "Components/Image.h"
#include "UI/EvoUIStyle.h"
#include "UI/Kit/EvoStyled.h"
#include "EvoPicture.generated.h"

/** Use it in the designer instead of Image: a pictogram takes the colour of its role. White leaves a picture as it is. */
UCLASS(meta = (DisplayName = "Evo Picture"))
class EVOLUTION_API UEvoPicture : public UImage, public IEvoStyled
{
	GENERATED_BODY()

public:
	/** Role of its tint. Own: the colour chosen under Appearance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") EEvoTone Tone = EEvoTone::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "0", ClampMax = "1")) float ToneOpacity = 1.f;

	void SetTone(EEvoTone InTone, float InOpacity = 1.f);

	virtual void ApplyStyle() override;
	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
};
