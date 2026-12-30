// Evolution — living features the player can plant (thickets, healing herbs...): shelter, protection, resistance.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Ecology/EvoFoodResource.h"
#include "EvoLandFeature.generated.h"

/**
 * Something planted in a cell that changes the conditions of life there without feeding anyone. It has a cover per cell
 * (0..1) that lives by the same rules as planted foods: it takes root where its drivers suit it, spreads slowly to the
 * neighbours and dies back elsewhere. Listed in UEvoSimulationConfig::LandFeatures; placed by UEvoAction_Plant.
 * Every benefit has its price: cover that hides prey starves hunters, herbs that heal take the room of the grass.
 */
UCLASS(EditInlineNew, DefaultToInstanced, Blueprintable, CollapseCategories)
class EVOLUTION_API UEvoLandFeature : public UObject
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Stable name (saves store the cover by Id). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feature") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feature") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feature", meta = (MultiLine = true)) FText Description;

	/** Where it can live (multiplied together, like the drivers of a produced food). Land only unless bAquatic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feature") TArray<FEvoFoodDriver> Drivers;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feature") bool bAquatic = false;

	/** Success of hunts in a fully covered cell (1 = unchanged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "2")) float HuntingFactor = 1.f;
	/** Chance to catch fever or parasites, and how long fever lasts, in a fully covered cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "2")) float DiseaseFactor = 1.f;
	/** Share of the stress of the environment (cold, heat, drought) still felt in a fully covered cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "2")) float StressFactor = 1.f;
	/** Grass a fully covered cell can still hold (the price of the room it takes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", ClampMax = "1.5")) float GrassFactor = 1.f;
};
