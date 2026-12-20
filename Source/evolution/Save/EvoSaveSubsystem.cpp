// Evolution — save / load.

#include "Save/EvoSaveSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Core/EvoSettings.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Kismet/GameplayStatics.h"

FString UEvoSaveSubsystem::GetSlotName() const
{
	return UEvoProjectSettings::Get().SaveSlotName;
}

bool UEvoSaveSubsystem::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(GetSlotName(), 0);
}

bool UEvoSaveSubsystem::HasSaveBeforeChange() const
{
	return UGameplayStatics::DoesSaveGameExist(BeforeChangeSlot, 0);
}

void UEvoSaveSubsystem::DeleteSave()
{
	UGameplayStatics::DeleteGameInSlot(GetSlotName(), 0);
}

bool UEvoSaveSubsystem::SaveWorld(const UObject* WorldContextObject)
{
	return SaveWorldToSlot(WorldContextObject, GetSlotName());
}

bool UEvoSaveSubsystem::LoadWorld(const UObject* WorldContextObject)
{
	return LoadWorldFromSlot(WorldContextObject, GetSlotName());
}

bool UEvoSaveSubsystem::SaveWorldToSlot(const UObject* WorldContextObject, const FString& SlotName)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Simulation || !Simulation->IsRunning() || !Simulation->GetLevel() || Simulation->GetLevel()->bIsBackgroundLevel)
	{
		return false;
	}

	UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::CreateSaveGameObject(UEvoSaveGame::StaticClass()));
	Save->FormatVersion = UEvoSaveGame::CurrentFormatVersion;
	Save->LevelAsset = FSoftObjectPath(Simulation->GetLevel());
	Simulation->CaptureSnapshot(Save->Simulation);
	if (const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(WorldContextObject))
	{
		Save->DivineEnergy = Powers->GetEnergy();
		Save->UndoStack = Powers->GetUndoStack();
		Save->RedoStack = Powers->GetRedoStack();
	}
	if (const UEvoObjectiveSubsystem* Objectives = UEvoObjectiveSubsystem::Get(WorldContextObject))
	{
		Save->ObjectiveIndex = Objectives->GetCurrentObjectiveIndex();
		if (const auto* Current = Objectives->GetCurrentObjective()) { Save->ObjectiveStartTime = Current->StartTime; }
	}
	if (const UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(WorldContextObject))
	{
		Save->Journal = Journal->GetEntries();
	}
	if (auto* Director = UEvoDirectorSubsystem::Get(WorldContextObject)) { Save->Director = Director->GetState(); }
	Save->SavedAt = FDateTime::Now();

	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
	UE_LOG(LogEvolution, Log, TEXT("Save %s to slot %s (version %d, %d creatures)"), bSaved ? TEXT("written") : TEXT("FAILED"), *SlotName, Save->Simulation.Version, Save->Simulation.Creatures.Num());
	return bSaved;
}

bool UEvoSaveSubsystem::LoadWorldFromSlot(const UObject* WorldContextObject, const FString& SlotName)
{
	UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Save || Save->FormatVersion > UEvoSaveGame::CurrentFormatVersion)
	{
		return false;
	}

	UEvoLevelDefinition* Level = Cast<UEvoLevelDefinition>(Save->LevelAsset.TryLoad());
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Level || !Simulation || !Simulation->RestoreSnapshot(Level, Save->Simulation))
	{
		return false;
	}

	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(WorldContextObject))
	{
		Journal->SetEntries(Save->Journal);
	}
	if (auto* Director = UEvoDirectorSubsystem::Get(WorldContextObject))
	{
		Director->Reset(Save->Simulation.Version >= 11 ? &Save->Director : nullptr);
	}
	if (UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(WorldContextObject))
	{
		Powers->InitializeForLevel(Level, Save->DivineEnergy);
		Powers->RestoreHistory(Save->UndoStack, Save->RedoStack);
	}
	if (UEvoObjectiveSubsystem* Objectives = UEvoObjectiveSubsystem::Get(WorldContextObject))
	{
		Objectives->StartLevel(Level, Save->ObjectiveIndex, Save->ObjectiveStartTime);
	}
	return true;
}
