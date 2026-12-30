// Evolution — the names of the genome, for the editor.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "EvoGeneOptions.generated.h"

/**
 * Names of the genome of the project (Project Settings > Evolution), offered wherever an asset borrows one (meta GetOptions) and required there by the validation: a
 * name typed wrong would be ignored by the game in silence.
 */
UCLASS()
class EVOLUTION_API UEvoGeneOptions : public UObject
{
	GENERATED_BODY()

#if WITH_EDITOR
public:
	UFUNCTION() static TArray<FName> GetGenes();
	UFUNCTION() static TArray<FName> GetModules();
	UFUNCTION() static TArray<FName> GetGenesAndModules();
	UFUNCTION() static TArray<FName> GetTraits();
#endif
};
