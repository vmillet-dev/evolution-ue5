// Evolution — catalogues of charters: body parts, fields and senses. Read by the tools only (validator, gallery, benches).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Charter/EvoCharterTypes.h"
#include "EvoCharterCatalog.generated.h"

/** Charter of the living parts (DA_PartCharter): one sheet per part. Duplicate a ready sheet to start a new one. */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoPartCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Charter", meta = (TitleProperty = "Id"))
	TArray<FEvoPartSpec> Parts;

	/** Version of the default sheets already received: the content builder only adds newer ones, by Id. */
	UPROPERTY(VisibleAnywhere, Category = "Charter", AdvancedDisplay)
	int32 DefaultsVersion = 0;

	const FEvoPartSpec* Find(FName Id) const { return Parts.FindByPredicate([Id](const FEvoPartSpec& P) { return P.Id == Id; }); }
};

/** Charter of the fields of the world and of the senses that read them (DA_FieldSenseCharter). */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoFieldSenseCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Charter", meta = (TitleProperty = "Id"))
	TArray<FEvoFieldSenseSpec> Entries;

	UPROPERTY(VisibleAnywhere, Category = "Charter", AdvancedDisplay)
	int32 DefaultsVersion = 0;

	const FEvoFieldSenseSpec* Find(FName Id) const { return Entries.FindByPredicate([Id](const FEvoFieldSenseSpec& E) { return E.Id == Id; }); }
};
