// Evolution — what no data asset can see alone: the names it borrows, the objects it lists, whether a level can be played.

#pragma once

#include "CoreMinimal.h"
#include "EditorValidatorBase.h"
#include "EvoContentValidator.generated.h"

/**
 * Checks the data assets of the game when one is saved, with Validate Assets in the Content Browser, or with the DataValidation commandlet. After what an asset says of
 * itself (IsDataValid), it refuses, with the asset, the place, the value and what is expected:
 *  - a name that its property does not offer (meta GetOptions, GetKeyOptions): the game would ignore it in silence;
 *  - an empty place in a list of objects;
 *  - what the objects made inside the asset say of themselves;
 *  - for a level, what would keep it from being played or won.
 */
UCLASS()
class UEvoContentValidator : public UEditorValidatorBase
{
	GENERATED_BODY()

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};
