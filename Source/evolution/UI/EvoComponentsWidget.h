// Evolution — board of the common pieces of the interface (development: evo.Components).

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "UI/EvoUserWidget.h"
#include "EvoComponentsWidget.generated.h"

class UEvoMiniPlanetWidget;

/** Fills the live pieces of WBP_Components: portraits "Portrait<n>" and numbers "Count<n>" with the species of the world, the most numerous first,
 *  then those that died out. Everything else on the board is a still sample. */
UCLASS()
class EVOLUTION_API UEvoComponentsWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Species shown, in order. */
	const TArray<int32>& GetShown() const { return Shown; }

	/** Figures of the page on screen, and how many have their picture. */
	int32 GetNumFigures() const { return Figures; }
	int32 GetNumFiguresShown() const { return FiguresShown; }

protected:
	virtual void Refresh() override;

private:
	/** The first of the lineage, a form on the way, the species now: three bodies of the records at one scale. */
	bool ReadLineage(TArray<FEvoForm>& Out) const;

	TArray<int32> Shown;
	int32 Figures = 0;
	int32 FiguresShown = 0;
};
