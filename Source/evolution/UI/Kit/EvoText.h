// Evolution — a text of the interface: its colour, its size and its weight are roles of the style.

#pragma once

#include "CoreMinimal.h"
#include "Components/TextBlock.h"
#include "UI/EvoUIStyle.h"
#include "UI/Kit/EvoStyled.h"
#include "EvoText.generated.h"

/** Use it in the designer instead of Text: the font, its size and its colour then follow DA_UIStyle and the reading options of the player. */
UCLASS(meta = (DisplayName = "Evo Text"))
class EVOLUTION_API UEvoText : public UTextBlock, public IEvoStyled
{
	GENERATED_BODY()

public:
	/** Role of its colour. Own: the colour chosen under Appearance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") EEvoTone Tone = EEvoTone::Ivory;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (ClampMin = "0", ClampMax = "1")) float ToneOpacity = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") EEvoTextSize Size = EEvoTextSize::Body;
	/** Height of the letters, in pixels at 1080p. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style", meta = (EditCondition = "Size == EEvoTextSize::Own", EditConditionHides, ClampMin = "8")) float Pixels = 19.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style") EEvoFontWeight Weight = EEvoFontWeight::Regular;

	void SetTone(EEvoTone InTone, float InOpacity = 1.f);
	void SetWeight(EEvoFontWeight InWeight);

	virtual void ApplyStyle() override;
	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	/** What the style decides is not edited by hand. */
	virtual bool CanEditChange(const FProperty* InProperty) const override;
#endif
};
