// Evolution — board of the common pieces of the interface (development: evo.Components).

#pragma once

#include "CoreMinimal.h"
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

protected:
	virtual void Refresh() override;

private:
	TArray<int32> Shown;
};
