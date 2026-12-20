// Evolution — save / load of the whole world.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EvoSaveSubsystem.generated.h"

/**
 * Writes and reads the save slot. Reads the state from the simulation, powers, objectives and
 * journal subsystems, and restores it into them.
 */
UCLASS()
class EVOLUTION_API UEvoSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Slot of the world kept just before a transformation of the whole planet (relief, life and time). */
	static inline const FString BeforeChangeSlot = TEXT("EvolutionBefore");

	UFUNCTION(BlueprintPure, Category = "Evolution|Save")
	bool HasSaveBeforeChange() const;

	UFUNCTION(BlueprintCallable, Category = "Evolution|Save", meta = (WorldContext = "WorldContextObject"))
	bool SaveWorld(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "Evolution|Save", meta = (WorldContext = "WorldContextObject"))
	bool LoadWorld(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Evolution|Save")
	bool HasSave() const;

	UFUNCTION(BlueprintCallable, Category = "Evolution|Save")
	void DeleteSave();

	/** Same as SaveWorld / LoadWorld on another slot (development tools, tests). */
	bool SaveWorldToSlot(const UObject* WorldContextObject, const FString& SlotName);
	bool LoadWorldFromSlot(const UObject* WorldContextObject, const FString& SlotName);

private:
	FString GetSlotName() const;
};
