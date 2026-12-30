// Evolution — what a page repeats: a line, a tile, a card. Its layout is a Widget Blueprint of its own (Widgets/Rows), placed as many times as needed.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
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

namespace EvoRows
{
	/** Pieces of a class under a panel, in the order of the designer; what stands inside one of them is its own business. */
	template <typename T>
	void Find(UWidget* From, TArray<TObjectPtr<T>>& Out)
	{
		const UPanelWidget* Panel = Cast<UPanelWidget>(From);
		for (int32 I = 0; Panel && I < Panel->GetChildrenCount(); ++I)
		{
			if (T* Found = Cast<T>(Panel->GetChildAt(I))) { Out.Add(Found); } else { Find(Panel->GetChildAt(I), Out); }
		}
	}

	EVOLUTION_API void SayShort(const UWidget* Panel, const UClass* Class, int32 Found, int32 Expected);

	/**
	 * The rows a page writes in. It counts on Expected of them: when its Widget Blueprint holds fewer, the log says so and rows nobody sees take the place of
	 * those that are missing, so that nothing breaks.
	 */
	template <typename T>
	void Collect(UPanelWidget* Panel, int32 Expected, TArray<TObjectPtr<T>>& Out)
	{
		Out.Reset();
		Find(Panel, Out);
		if (Out.Num() >= Expected) { return; }
		SayShort(Panel, T::StaticClass(), Out.Num(), Expected);
		while (Out.Num() < Expected)
		{
			UClass* Class = Out.IsEmpty() ? T::StaticClass() : Out[0]->GetClass();
			if constexpr (std::is_base_of_v<UUserWidget, T>) { Out.Add(Cast<T>(UUserWidget::CreateWidgetInstance(*Panel, Class, NAME_None))); }
			else { Out.Add(NewObject<T>(Panel, Class)); }
			if (!Out.Last()) { Out.Pop(); return; }
		}
	}
}
