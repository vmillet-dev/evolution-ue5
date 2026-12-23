// Evolution — save / load of the whole world.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/EvoRecords.h"
#include "EvoSaveSubsystem.generated.h"

class UEvoSimulationSubsystem;

/**
 * Writes and reads the save slot. Reads the state from the simulation, powers, objectives and
 * journal subsystems, and restores it into them.
 */
UCLASS()
class EVOLUTION_API UEvoSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Slot of the world kept just before a transformation of the whole planet or a restart (relief, life and time). */
	FString BeforeChangeSlot = TEXT("EvolutionBefore");

	UFUNCTION(BlueprintPure, Category = "Evolution|Save")
	bool HasSaveBeforeChange() const;
	/** Is it a world of this kind of game? A challenge never leads into the sandbox. */
	bool CanGoBefore(const class UEvoLevelDefinition* Level) const;
	/** Keeps the world of now in that slot, with what the menu says of it. */
	bool SaveBefore(const UObject* WorldContextObject);

	/**
	 * The world of now and the one kept before change places. StartSwap writes the first one apart; FinishSwap, once the other is on the screen, puts it where
	 * the other was. A game that stops in between has lost nothing.
	 */
	bool StartSwap(const UObject* WorldContextObject);
	void FinishSwap();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Save", meta = (WorldContext = "WorldContextObject"))
	bool SaveWorld(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "Evolution|Save", meta = (WorldContext = "WorldContextObject"))
	bool LoadWorld(const UObject* WorldContextObject);

	/** Is there a game to resume (sandbox or challenge)? */
	UFUNCTION(BlueprintPure, Category = "Evolution|Save")
	bool HasSave() const;

	/** Slot of the last game saved by the player, and the slot of a kind of level (a challenge never replaces the sandbox). */
	FString GetLastSlot() const;
	bool HasSlot(const FString& Slot) const;
	FString GetSlotFor(const class UEvoLevelDefinition* Level) const;
	/** What the menu says of a saved game (null: saved by an older version). */
	const FEvoSaveSummary* GetSummary(const FString& Slot) const;

	// Models of planets: relief, sea and lasting settings, without life.
	TArray<FEvoModelInfo> ListModels() const;
	bool SaveModel(const UObject* WorldContextObject, const FString& Name, FString* OutSlot = nullptr);
	bool LoadModel(const FString& Slot, FEvoPlanetModel& Out, FString* OutName = nullptr) const;
	void DeleteModel(const FString& Slot);

	// Records: games that started from the same planet, best first.
	void RecordGame(const UObject* WorldContextObject);
	TArray<FEvoGameRecord> GetRecords(const FEvoGameRecord& SameStart) const;
	/** The current game, as it would be recorded now. */
	static FEvoGameRecord Describe(const UEvoSimulationSubsystem& Simulation);

	/** Prefix of the slots of models and slot of the records (tests use their own). */
	FString ModelPrefix = TEXT("EvolutionModel");
	FString RecordsSlot = TEXT("EvolutionRecords");
	static constexpr int32 MaxModels = 24;

	UFUNCTION(BlueprintCallable, Category = "Evolution|Save")
	void DeleteSave();

	/** Same as SaveWorld / LoadWorld on another slot (development tools, tests). */
	bool SaveWorldToSlot(const UObject* WorldContextObject, const FString& SlotName);
	bool LoadWorldFromSlot(const UObject* WorldContextObject, const FString& SlotName);

private:
	/** Slots of a scripted run, at its start and at its end. Those of the player are never touched. */
	void ClearScriptSlots() const;
	/** Writes a world and its line in the menu. */
	bool Keep(const UObject* WorldContextObject, const FString& Slot);
	FString GetSwapSlot() const { return BeforeChangeSlot + TEXT("Swap"); }
	FString GetSlotName() const { return SandboxSlot; }
	/** Slot of the sandbox (UEvoProjectSettings::SaveSlotName); the challenges add their suffix. */
	FString SandboxSlot;
	UEvoRecordsSave* Records() const;
	UPROPERTY(Transient) mutable TObjectPtr<UEvoRecordsSave> LoadedRecords;
	mutable FString LoadedRecordsSlot;
};
