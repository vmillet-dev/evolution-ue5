// Evolution — save / load.

#include "Save/EvoSaveSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Core/EvoSettings.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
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

void UEvoSaveSubsystem::DeleteSave()
{
	UGameplayStatics::DeleteGameInSlot(GetSlotName(), 0);
}

bool UEvoSaveSubsystem::SaveWorld(const UObject* WorldContextObject)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Simulation || !Simulation->IsRunning() || !Simulation->GetLevel() || Simulation->GetLevel()->bIsBackgroundLevel)
	{
		return false;
	}

	UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::CreateSaveGameObject(UEvoSaveGame::StaticClass()));
	Save->LevelAsset = FSoftObjectPath(Simulation->GetLevel());
	Simulation->CaptureSnapshot(Save->Simulation);
	if (const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(WorldContextObject))
	{
		Save->DivineEnergy = Powers->GetEnergy();
	}
	if (const UEvoObjectiveSubsystem* Objectives = UEvoObjectiveSubsystem::Get(WorldContextObject))
	{
		Save->ObjectiveIndex = Objectives->GetCurrentObjectiveIndex();
	}
	if (const UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(WorldContextObject))
	{
		Save->Journal = Journal->GetEntries();
	}
	Save->SavedAt = FDateTime::Now();

	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, GetSlotName(), 0);
	UE_LOG(LogEvolution, Log, TEXT("Save %s (%d creatures)"), bSaved ? TEXT("written") : TEXT("FAILED"), Save->Simulation.Creatures.Num());
	return bSaved;
}

bool UEvoSaveSubsystem::LoadWorld(const UObject* WorldContextObject)
{
	UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromSlot(GetSlotName(), 0));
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
	if (UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(WorldContextObject))
	{
		Powers->InitializeForLevel(Level, Save->DivineEnergy);
	}
	if (UEvoObjectiveSubsystem* Objectives = UEvoObjectiveSubsystem::Get(WorldContextObject))
	{
		Objectives->StartLevel(Level, Save->ObjectiveIndex);
	}
	return true;
}
