// Evolution — names of forms: labels recognised afterwards on an expressed body, never read by the simulation.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoGenome.h"
#include "EvoFormCatalog.generated.h"

class UEvoGenomeConfig;

/** A number of the expressed body within a range. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoFormPredicate
{
	GENERATED_BODY()

	/** See EvoBody::Read: LegPairs, Elongation, Stature, Balance, Module.Membrane... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	FName Quantity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	float Min = -1.0e6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	float Max = 1.0e6f;
};

/**
 * A label: every condition must hold. Labels combine (a body can be erect and prehensile at once). The parent only files the
 * label in the taxonomy: its conditions are required too, so a daughter never applies without its parent.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoFormRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form")
	FName Parent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form")
	TArray<FEvoFormPredicate> Conditions;

	/** When set, the label needs a history: an ancestor met Conditions, a later one met all of these, and the body meets
	 *  Conditions again (legs lost, then found again). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form")
	TArray<FEvoFormPredicate> LostThrough;

	/** Waits for a quantity the body does not have yet: never applied. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form")
	bool bDraft = false;
};

/** Taxonomy of the forms (DA_FormCatalog). */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoFormCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Forms", meta = (TitleProperty = "Id"))
	TArray<FEvoFormRule> Rules;

	UPROPERTY(VisibleAnywhere, Category = "Forms", AdvancedDisplay)
	int32 DefaultsVersion = 0;

	const FEvoFormRule* Find(FName Id) const { return Rules.FindByPredicate([Id](const FEvoFormRule& R) { return R.Id == Id; }); }
};

/** An expressed body to name: its genome and what it became. */
struct FEvoFormSubject
{
	const FEvoGenome* Genome = nullptr;
	const FEvoPhenotype* Phenotype = nullptr;
};

namespace EvoForms
{
	/** Labels of a body, in catalogue order. Ancestors: from the oldest to the latest (empty: labels needing a history do not
	 *  apply). Pure function: draws nothing, changes nothing. */
	EVOLUTION_API TArray<FName> Classify(const UEvoFormCatalog& Catalog, const UEvoGenomeConfig& Config, const FEvoFormSubject& Body, TConstArrayView<FEvoFormSubject> Ancestors = {});
}
