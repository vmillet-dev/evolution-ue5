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
#include "HAL/PlatformFileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

void UEvoSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SandboxSlot = UEvoProjectSettings::Get().SaveSlotName;
	if (UEvoProjectSettings::IsScriptedRun())
	{
		// Scripts leave, restart, keep models and break records like a player: on slots of their own, one set per launch (several run at the
		// same time, sometimes the same script on several shapes of screen), the same from one launch to the next.
		const FString Own = FString::Printf(TEXT("EvoScript%08x"), FCrc::StrCrc32(FCommandLine::Get()));
		SandboxSlot = Own + TEXT("Save");
		BeforeChangeSlot = Own + TEXT("Before");
		ModelPrefix = Own + TEXT("Model");
		RecordsSlot = Own + TEXT("Records");
		// Every scripted run starts from nothing, whatever the previous one left (evo.LockSaves included).
		ClearScriptSlots();
	}
}

void UEvoSaveSubsystem::Deinitialize()
{
	ClearScriptSlots();
	Super::Deinitialize();
}

void UEvoSaveSubsystem::ClearScriptSlots() const
{
	// Never those of the player.
	if (!UEvoProjectSettings::IsScriptedRun() || !SandboxSlot.StartsWith(TEXT("EvoScript"))) { return; }
	TArray<FString> Slots = { SandboxSlot, SandboxSlot + TEXT("Challenge"), BeforeChangeSlot, GetSwapSlot(), RecordsSlot };
	for (int32 I = 1; I <= MaxModels; ++I) { Slots.Add(FString::Printf(TEXT("%s%d"), *ModelPrefix, I)); }
	for (const FString& Slot : Slots)
	{
		if (!Slot.StartsWith(TEXT("EvoScript"))) { continue; }
		FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*(FPaths::ProjectSavedDir() / TEXT("SaveGames") / Slot + TEXT(".sav")), false);
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
	}
}

FString UEvoSaveSubsystem::GetSlotFor(const UEvoLevelDefinition* Level) const
{
	return Level && Level->Challenge.bEnabled ? GetSlotName() + TEXT("Challenge") : GetSlotName();
}

bool UEvoSaveSubsystem::HasSlot(const FString& Slot) const { return UGameplayStatics::DoesSaveGameExist(Slot, 0); }

FString UEvoSaveSubsystem::GetLastSlot() const
{
	const FString Sandbox = GetSlotName(), Challenge = GetSlotName() + TEXT("Challenge");
	const bool bSandbox = UGameplayStatics::DoesSaveGameExist(Sandbox, 0), bChallenge = UGameplayStatics::DoesSaveGameExist(Challenge, 0);
	if (!bSandbox || !bChallenge) { return bChallenge ? Challenge : Sandbox; }
	const FEvoSaveSummary* A = GetSummary(Sandbox);
	const FEvoSaveSummary* B = GetSummary(Challenge);
	return B && (!A || B->SavedAt > A->SavedAt) ? Challenge : Sandbox;
}

bool UEvoSaveSubsystem::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(GetLastSlot(), 0);
}

const FEvoSaveSummary* UEvoSaveSubsystem::GetSummary(const FString& Slot) const
{
	return Records()->Saves.FindByPredicate([&Slot](const FEvoSaveSummary& S) { return S.Slot == Slot; });
}

// ------------------------------------------------------------------------------------------------
// Models of planets

TArray<FEvoModelInfo> UEvoSaveSubsystem::ListModels() const
{
	TArray<FEvoModelInfo> Out;
	for (int32 I = 1; I <= MaxModels; ++I)
	{
		const FString Slot = FString::Printf(TEXT("%s%d"), *ModelPrefix, I);
		const auto* Saved = UGameplayStatics::DoesSaveGameExist(Slot, 0) ? Cast<UEvoPlanetModelSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0)) : nullptr;
		if (!Saved || !Saved->Planet.IsSet()) { continue; }
		Out.Add({ Slot, Saved->Name, Saved->SavedAt, Saved->Seed, float(Saved->LandCells) / Saved->Planet.Altitude.Num(), Saved->Lands, Saved->Planet.World, Saved->Planet.Print() });
	}
	Out.StableSort([](const FEvoModelInfo& A, const FEvoModelInfo& B) { return A.SavedAt > B.SavedAt; });
	return Out;
}

bool UEvoSaveSubsystem::SaveModel(const UObject* WorldContextObject, const FString& Name, FString* OutSlot)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Simulation || !Simulation->HasWorld()) { return false; }
	FString Slot;
	for (int32 I = 1; I <= MaxModels && Slot.IsEmpty(); ++I)
	{
		const FString Candidate = FString::Printf(TEXT("%s%d"), *ModelPrefix, I);
		if (!UGameplayStatics::DoesSaveGameExist(Candidate, 0)) { Slot = Candidate; }
	}
	if (Slot.IsEmpty()) { return false; }
	auto* Saved = Cast<UEvoPlanetModelSave>(UGameplayStatics::CreateSaveGameObject(UEvoPlanetModelSave::StaticClass()));
	Simulation->CapturePlanet(Saved->Planet);
	Saved->Name = Name;
	Saved->SavedAt = FDateTime::Now();
	Saved->Seed = Simulation->GetSeed();
	for (const float Altitude : Saved->Planet.Altitude) { Saved->LandCells += Altitude >= 0.f; }
	Saved->Lands = Simulation->GetLandCount();
	if (OutSlot) { *OutSlot = Slot; }
	return UGameplayStatics::SaveGameToSlot(Saved, Slot, 0);
}

bool UEvoSaveSubsystem::LoadModel(const FString& Slot, FEvoPlanetModel& Out, FString* OutName) const
{
	const auto* Saved = UGameplayStatics::DoesSaveGameExist(Slot, 0) ? Cast<UEvoPlanetModelSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0)) : nullptr;
	if (!Saved || !Saved->Planet.IsSet()) { return false; }
	Out = Saved->Planet;
	if (OutName) { *OutName = Saved->Name; }
	return true;
}

void UEvoSaveSubsystem::DeleteModel(const FString& Slot)
{
	if (Slot.StartsWith(ModelPrefix)) { UGameplayStatics::DeleteGameInSlot(Slot, 0); }
}

// ------------------------------------------------------------------------------------------------
// Records

UEvoRecordsSave* UEvoSaveSubsystem::Records() const
{
	if (!LoadedRecords || LoadedRecordsSlot != RecordsSlot)
	{
		LoadedRecords = UGameplayStatics::DoesSaveGameExist(RecordsSlot, 0) ? Cast<UEvoRecordsSave>(UGameplayStatics::LoadGameFromSlot(RecordsSlot, 0)) : nullptr;
		if (!LoadedRecords) { LoadedRecords = NewObject<UEvoRecordsSave>(const_cast<UEvoSaveSubsystem*>(this)); }
		LoadedRecordsSlot = RecordsSlot;
	}
	return LoadedRecords;
}

FEvoGameRecord UEvoSaveSubsystem::Describe(const UEvoSimulationSubsystem& Simulation)
{
	const FEvoGameSetup& Setup = Simulation.GetSetup();
	FEvoGameRecord Out;
	Out.GameId = Setup.GameId;
	Out.Level = Simulation.GetLevel() ? Simulation.GetLevel()->GetFName() : NAME_None;
	Out.World = Setup.World;
	Out.ModelPrint = Setup.ModelPrint;
	Out.Seed = Simulation.GetSeed();
	Out.bFreeEvolution = Setup.bFreeEvolution;
	Out.bWithLife = Setup.bWithLife;
	Out.Date = FDateTime::Now();
	Out.Minutes = Simulation.GetSimTime() / 60.f;
	Out.Outcome = Setup.Outcome;
	Out.Reason = Setup.Reason;
	Out.EndMinutes = Setup.EndTime / 60.f;
	Out.BestSpecies = FMath::Max(Simulation.GetResearch().BestSpecies, Simulation.GetLivingSpeciesCount(1));
	Out.BestIndividuals = FMath::Max(Simulation.GetResearch().BestIndividuals, Simulation.GetTotalPopulation());
	Out.KnownSpecies = Simulation.GetAllSpecies().Num();
	Out.LivingSpecies = Simulation.GetLivingSpeciesCount(1);
	Out.LivingIndividuals = Simulation.GetTotalPopulation();
	Out.Milestones = Simulation.GetResearch().Milestones.Num();
	Out.Choices = Simulation.GetResearch().Nodes;
	Out.Gestures = Simulation.GetChronicle().Interventions.Num();
	Out.Firsts = Simulation.GetChronicle().Firsts.Num();
	return Out;
}

void UEvoSaveSubsystem::RecordGame(const UObject* WorldContextObject)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Simulation || !Simulation->HasWorld() || !Simulation->GetLevel() || Simulation->GetLevel()->bIsBackgroundLevel || Simulation->GetSetup().GameId == 0) { return; }
	UEvoRecordsSave* Save = Records();
	const FEvoGameRecord Now = Describe(*Simulation);
	FEvoGameRecord* Known = Save->Games.FindByPredicate([&Now](const FEvoGameRecord& G) { return G.GameId == Now.GameId; });
	// Reloading an earlier save must not erase what this game already reached.
	if (Known && (Known->Minutes > Now.Minutes || (Known->Outcome != EEvoGameOutcome::Running && Now.Outcome == EEvoGameOutcome::Running))) { return; }
	if (Known) { *Known = Now; }
	else { Save->Games.Add(Now); }
	// Eight games per planet, the most recent ones kept; the list stays small whatever happens.
	int32 Same = 0;
	for (int32 I = Save->Games.Num() - 1; I >= 0; --I) { if (Save->Games[I].SameStart(Now) && ++Same > 8) { Save->Games.RemoveAt(I); } }
	while (Save->Games.Num() > 400) { Save->Games.RemoveAt(0); }
	UGameplayStatics::SaveGameToSlot(Save, RecordsSlot, 0);
}

TArray<FEvoGameRecord> UEvoSaveSubsystem::GetRecords(const FEvoGameRecord& SameStart) const
{
	TArray<FEvoGameRecord> Out = Records()->Games.FilterByPredicate([&SameStart](const FEvoGameRecord& G) { return G.SameStart(SameStart); });
	Out.StableSort([](const FEvoGameRecord& A, const FEvoGameRecord& B)
	{
		const bool bA = A.Outcome == EEvoGameOutcome::Won, bB = B.Outcome == EEvoGameOutcome::Won;
		if (bA != bB) { return bA; }
		if (bA) { return A.EndMinutes < B.EndMinutes; }
		return A.BestSpecies != B.BestSpecies ? A.BestSpecies > B.BestSpecies : A.BestIndividuals > B.BestIndividuals;
	});
	return Out;
}

bool UEvoSaveSubsystem::HasSaveBeforeChange() const
{
	return UGameplayStatics::DoesSaveGameExist(BeforeChangeSlot, 0);
}

void UEvoSaveSubsystem::DeleteSave()
{
	UGameplayStatics::DeleteGameInSlot(GetSlotName(), 0);
}

bool UEvoSaveSubsystem::CanGoBefore(const UEvoLevelDefinition* Level) const
{
	if (!HasSaveBeforeChange()) { return false; }
	const FEvoSaveSummary* Before = GetSummary(BeforeChangeSlot);
	const auto* Other = Before ? Cast<UEvoLevelDefinition>(Before->Level.TryLoad()) : nullptr;
	return !Other || GetSlotFor(Other) == GetSlotFor(Level);
}

bool UEvoSaveSubsystem::SaveWorld(const UObject* WorldContextObject)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Simulation || !Keep(WorldContextObject, GetSlotFor(Simulation->GetLevel()))) { return false; }
	RecordGame(WorldContextObject);
	return true;
}

bool UEvoSaveSubsystem::SaveBefore(const UObject* WorldContextObject) { return Keep(WorldContextObject, BeforeChangeSlot); }
bool UEvoSaveSubsystem::StartSwap(const UObject* WorldContextObject) { return Keep(WorldContextObject, GetSwapSlot()); }

void UEvoSaveSubsystem::FinishSwap()
{
	const FString Swap = GetSwapSlot();
	USaveGame* Left = HasSlot(Swap) ? UGameplayStatics::LoadGameFromSlot(Swap, 0) : nullptr;
	if (!Left || !UGameplayStatics::SaveGameToSlot(Left, BeforeChangeSlot, 0)) { return; }
	UGameplayStatics::DeleteGameInSlot(Swap, 0);
	UEvoRecordsSave* Save = Records();
	Save->Saves.RemoveAll([this](const FEvoSaveSummary& S) { return S.Slot == BeforeChangeSlot; });
	if (FEvoSaveSummary* Summary = Save->Saves.FindByPredicate([&Swap](const FEvoSaveSummary& S) { return S.Slot == Swap; })) { Summary->Slot = BeforeChangeSlot; }
	UGameplayStatics::SaveGameToSlot(Save, RecordsSlot, 0);
}

bool UEvoSaveSubsystem::Keep(const UObject* WorldContextObject, const FString& Slot)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Simulation || !SaveWorldToSlot(WorldContextObject, Slot)) { return false; }
	FEvoSaveSummary Summary;
	Summary.Slot = Slot;
	Summary.Level = FSoftObjectPath(Simulation->GetLevel());
	Summary.SavedAt = FDateTime::Now();
	Summary.Minutes = Simulation->GetSimTime() / 60.f;
	Summary.Species = Simulation->GetLivingSpeciesCount(1);
	Summary.Individuals = Simulation->GetTotalPopulation();
	UEvoRecordsSave* Save = Records();
	Save->Saves.RemoveAll([&Slot](const FEvoSaveSummary& S) { return S.Slot == Slot; });
	Save->Saves.Add(Summary);
	UGameplayStatics::SaveGameToSlot(Save, RecordsSlot, 0);
	return true;
}

bool UEvoSaveSubsystem::LoadWorld(const UObject* WorldContextObject)
{
	return LoadWorldFromSlot(WorldContextObject, GetLastSlot());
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
