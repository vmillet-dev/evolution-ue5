// Evolution — what a page repeats: a line, a tile, a card. Its layout is a Widget Blueprint of its own (Widgets/Rows), placed as many times as needed.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "UI/Kit/EvoLayout.h"
#include "EvoRow.generated.h"

class UBorder;
class UButton;
class UImage;
class UPanelWidget;
class USizeBox;
class UTextBlock;
class UTexture2D;
class UEvoFigure;
class UEvoGlobeDisc;
class UEvoIdButton;
class UEvoPane;
class UEvoPortraitDisc;
class UEvoTrack;
class UEvoText;
class UEvoYearBand;

/**
 * A row holds its pieces and nothing else: the page that repeats it writes in them. The pieces are bound by name when the Widget Blueprint of the row is
 * compiled: one that is missing is said in the designer. Changed once, a row changes everywhere it stands.
 */
UCLASS(Abstract, meta = (DisableNativeTick))
class EVOLUTION_API UEvoRow : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Word of this one, when it never changes. Empty: the page writes it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row") FText Label;
	/** Pictogram of this one, when it never changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Row") TObjectPtr<UTexture2D> Icon;

	/** Its pieces ask the style again. */
	void Restyle();

protected:
	/** Also called in the designer. */
	virtual void NativePreConstruct() override;
	virtual void Dress() {}
};
