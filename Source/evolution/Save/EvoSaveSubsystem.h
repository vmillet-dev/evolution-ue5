// Evolution — what a save holds, the models of planets, the records per seed.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/EvoRecords.h"
#include "EvoSaveSubsystem.generated.h"

class UEvoSaveGame;
class UEvoSimulationSubsystem;
enum class EEvoReadResult : uint8;

/**
 * Takes the state of a world out of the simulation, the powers, the goals and the journal, and gives it back to them. The planets of the player and their files are
 * the business of UEvoPlanetSubsystem.
 */
UCLASS()
class EVOLUTION_API UEvoSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Folder of the planets and of the records: Saved/SaveGames/Planets, or that of a script. */
	const FString& GetFolder() const { return Folder; }
	/** Slots of the versions that knew one planet; the one "Resume" would have opened comes last. They are only read. */
	TArray<FString> GetFormerSlots() const;

	/** The world of now, as a save that nobody else holds. Null: no world, or that of a menu. */
	UEvoSaveGame* Capture(const UObject* WorldContextObject) const;
	/** Can this world be put back? Read before anything of the present one is lost. */
	bool Check(const UEvoSaveGame* Save, EEvoReadResult& Out) const;
	bool Restore(const UObject* WorldContextObject, const UEvoSaveGame& Save);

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

	/** Prefix of the slots of models, and name of the records in the folder (tests use their own). */
	FString ModelPrefix = TEXT("EvolutionModel");
	FString RecordsName = TEXT("records");
	/** Records of a test, forgotten (scripted runs only). */
	void ForgetRecords();
	static constexpr int32 MaxModels = 24;

	/** One world in one slot of the engine (development tools, tests, saves of former versions). */
	bool SaveWorldToSlot(const UObject* WorldContextObject, const FString& SlotName) const;
	bool LoadWorldFromSlot(const UObject* WorldContextObject, const FString& SlotName);

private:
	/** Slots of a scripted run, at its start and at its end. Those of the player are never touched. */
	void ClearScriptSlots() const;
	FEvoRecordBook& Book() const;

	FString Folder;
	mutable FEvoRecordBook Loaded;
	mutable FString LoadedName;
};
