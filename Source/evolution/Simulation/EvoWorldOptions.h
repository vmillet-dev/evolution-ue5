// Evolution — the names of the world, for the editor.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "EvoWorldOptions.generated.h"

/** Names of the simulation config of the project, offered and required in the assets that borrow them: see UEvoGeneOptions. */
UCLASS()
class EVOLUTION_API UEvoWorldOptions : public UObject
{
	GENERATED_BODY()

#if WITH_EDITOR
public:
	UFUNCTION() static TArray<FName> GetFactors();
	/** What the player can plant: the foods that wait for it, and the features of the land. */
	UFUNCTION() static TArray<FName> GetPlantings();
	/** Every food, and every feature of the land. */
	UFUNCTION() static TArray<FName> GetFoodsAndPlantings();
	UFUNCTION() static TArray<FName> GetSubstrates();
	UFUNCTION() static TArray<FName> GetScents();
#endif
};
