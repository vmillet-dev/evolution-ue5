// Evolution — inherited requirements and local opportunity for a biological innovation.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvoInnovationDefinition.generated.h"

/** The trait is an expressed combination of genes, evaluated on the same body as the module. */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoInnovationDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morphology", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetModules"))
	FName RequiredModule;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morphology", meta = (ClampMin = "1"))
	int32 MinLevel = 1;

	/**
	 * Wings of the body graph instead of the module: lift of the winged limbs, in levels of the module
	 * (FEvoBodyPlan::Lift). 0: only the module counts.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morphology", meta = (ClampMin = "0"))
	float MinLift = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Genetics", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetTraits"))
	FName RequiredTrait;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Genetics")
	float MinTrait = 0.f;

	/** Canopy take-off also requires enough trees to support the animal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habitat", meta = (ClampMin = "0", ClampMax = "1"))
	float MinTreeCover = 0.f;
};
