// Evolution — the charters checked by the editor: Validate Assets in the Content Browser, or when one of them is saved.

#pragma once

#include "CoreMinimal.h"
#include "EditorValidatorBase.h"
#include "EvoCharterValidator.generated.h"

/** Says on each asset what EvoEvolutionValidator finds wrong in it: the sheets only make sense together. The drafts only give warnings. */
UCLASS()
class UEvoCharterValidator : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};
