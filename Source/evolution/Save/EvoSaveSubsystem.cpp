// Evolution — save / load.

#include "Save/EvoSaveSubsystem.h"
#include "Save/EvoPack.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoStore.h"
#include "Core/EvoSettings.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Paths.h"

void UEvoSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const FString Saves = FPaths::ProjectSavedDir() / TEXT("SaveGames");
	Folder = Saves / TEXT("Planets");
	if (UEvoProjectSettings::IsScriptedRun())
	{
		// Scripts leave, restart, keep models and break records like a player: in a folder and on slots of their own, one set per launch (several run at the
		// same time, sometimes the same script on several shapes of screen), the same from one launch to the next.
		const FString Own = FString::Printf(TEXT("EvoScript%08x"), FCrc::StrCrc32(FCommandLine::Get()));
		Folder = Saves / Own + TEXT("Planets");
		ModelPrefix = Own + TEXT("Model");
		// Every scripted run starts from nothing, whatever the previous one left.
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
	if (!UEvoProjectSettings::IsScriptedRun() || !ModelPrefix.StartsWith(TEXT("EvoScript"))) { return; }
	for (int32 I = 1; I <= MaxModels; ++I) { UGameplayStatics::DeleteGameInSlot(FString::Printf(TEXT("%s%d"), *ModelPrefix, I), 0); }
}

TArray<FString> UEvoSaveSubsystem::GetFormerSlots() const
{
	const FString Sandbox = UEvoProjectSettings::Get().SaveSlotName, Challenge = Sandbox + TEXT("Challenge");
	TArray<FString> Out = { TEXT("EvolutionBeforeSwap"), TEXT("EvolutionBefore") };
	// The later of the two games is the one the player would have resumed.
	auto Date = [](const FString& Slot) { return IFileManager::Get().GetTimeStamp(*(FPaths::ProjectSavedDir() / TEXT("SaveGames") / Slot + TEXT(".sav"))); };
	if (Date(Challenge) > Date(Sandbox)) { Out.Append({ Sandbox, Challenge }); } else { Out.Append({ Challenge, Sandbox }); }
	return Out;
}

// ------------------------------------------------------------------------------------------------
// The world

UEvoSaveGame* UEvoSaveSubsystem::Capture(const UObject* WorldContextObject) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Simulation || !Simulation->IsRunning() || !Simulation->GetLevel() || Simulation->GetLevel()->bIsBackgroundLevel) { return nullptr; }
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
	if (const UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(WorldContextObject)) { Save->Journal = Journal->GetEntries(); }
	if (auto* Director = UEvoDirectorSubsystem::Get(WorldContextObject)) { Save->Director = Director->GetState(); }
	Save->SavedAt = FDateTime::Now();
	return Save;
}

bool UEvoSaveSubsystem::Check(const UEvoSaveGame* Save, EEvoReadResult& Out) const
{
	Out = EEvoReadResult::Damaged;
	if (!Save) { return false; }
	const FEvoSimulationSnapshot& World = Save->Simulation;
	if (Save->FormatVersion > UEvoSaveGame::CurrentFormatVersion || World.Version > FEvoSimulationSnapshot::CurrentVersion) { Out = EEvoReadResult::TooNew; return false; }
	if (!Cast<UEvoLevelDefinition>(Save->LevelAsset.TryLoad())) { Out = EEvoReadResult::NoLevel; return false; }
	// A grid of n subdivisions has 10 n² + 2 cells.
	const int32 N = World.GridSubdivisions;
	if (N < 1 || N > 256 || World.Altitude.Num() != 10 * N * N + 2) { return false; }
	Out = EEvoReadResult::Read;
	return true;
}

bool UEvoSaveSubsystem::Restore(const UObject* WorldContextObject, const UEvoSaveGame& Save)
{
	UEvoLevelDefinition* Level = Cast<UEvoLevelDefinition>(Save.LevelAsset.TryLoad());
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Level || !Simulation || !Simulation->RestoreSnapshot(Level, Save.Simulation)) { return false; }
	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(WorldContextObject)) { Journal->SetEntries(Save.Journal); }
	if (auto* Director = UEvoDirectorSubsystem::Get(WorldContextObject)) { Director->Reset(Save.Simulation.Version >= 11 ? &Save.Director : nullptr); }
	if (UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(WorldContextObject))
	{
		Powers->InitializeForLevel(Level, Save.DivineEnergy);
		Powers->RestoreHistory(Save.UndoStack, Save.RedoStack);
	}
	if (UEvoObjectiveSubsystem* Objectives = UEvoObjectiveSubsystem::Get(WorldContextObject)) { Objectives->StartLevel(Level, Save.ObjectiveIndex, Save.ObjectiveStartTime); }
	return true;
}

bool UEvoSaveSubsystem::SaveWorldToSlot(const UObject* WorldContextObject, const FString& SlotName) const
{
	UEvoSaveGame* Save = Capture(WorldContextObject);
	if (!Save) { return false; }
	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
	UE_LOG(LogEvolution, Log, TEXT("Save %s to slot %s (version %d, %d creatures)"), bSaved ? TEXT("written") : TEXT("FAILED"), *SlotName, Save->Simulation.Version, Save->Simulation.Creatures.Num());
	return bSaved;
}

bool UEvoSaveSubsystem::LoadWorldFromSlot(const UObject* WorldContextObject, const FString& SlotName)
{
	const UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	EEvoReadResult Result;
	return Check(Save, Result) && Restore(WorldContextObject, *Save);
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
	// Written apart, then named: a full disk leaves no model cut in the middle.
	TArray<uint8> Bytes;
	if (!UGameplayStatics::SaveGameToMemory(Saved, Bytes)) { return false; }
	const FString Saves = FPaths::ProjectSavedDir() / TEXT("SaveGames");
	const TConstArrayView<uint8> Blocks[] = { TConstArrayView<uint8>(Bytes) };
	return bool(EvoStore::WriteNew(Saves, Saves / Slot + TEXT(".sav"), Blocks));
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

FEvoRecordBook& UEvoSaveSubsystem::Book() const
{
	if (LoadedName != RecordsName)
	{
		// What is still being written first.
		if (auto* Planets = GetGameInstance()->GetSubsystem<UEvoPlanetSubsystem>()) { Planets->Settle(); }
		Loaded = FEvoRecordBook();
		LoadedName = RecordsName;
		uint32 Serial = 0;
		TArray<uint8> Bytes;
		if (EvoStore::ReadTwin(Folder / RecordsName, Serial, Bytes)) { if (!EvoPack::Unpack(Bytes, Loaded)) { Loaded = FEvoRecordBook(); } }
		// Those of the former versions, read once: their file is left as it is.
		else if (!UEvoProjectSettings::IsScriptedRun() && UGameplayStatics::DoesSaveGameExist(TEXT("EvolutionRecords"), 0))
		{
			if (const auto* Old = Cast<UEvoRecordsSave>(UGameplayStatics::LoadGameFromSlot(TEXT("EvolutionRecords"), 0))) { Loaded.Games = Old->Games; }
		}
	}
	return Loaded;
}

void UEvoSaveSubsystem::ForgetRecords()
{
	if (!UEvoProjectSettings::IsScriptedRun()) { return; }
	if (auto* Planets = GetGameInstance()->GetSubsystem<UEvoPlanetSubsystem>()) { Planets->Settle(); }
	for (const TCHAR* Copy : { TEXT("_a.evo"), TEXT("_b.evo") }) { EvoStore::Remove(Folder, Folder / RecordsName + Copy); }
	LoadedName.Reset();
}

FEvoGameRecord UEvoSaveSubsystem::Describe(const UEvoSimulationSubsystem& Simulation)
{
	const FEvoGameSetup& Setup = Simulation.GetSetup();
	FEvoGameRecord Out;
	Out.GameId = Setup.GameId;
	Out.Level = Simulation.GetLevel() ? Simulation.GetLevel()->GetFName() : NAME_None;
	Out.World = Setup.World;
	Out.ModelPrint = Setup.GetPrint();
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
	// A game decided keeps the numbers of its last day, whatever the planet became afterwards.
	const bool bEnd = Setup.Outcome != EEvoGameOutcome::Running && Setup.EndIndividuals >= 0;
	Out.LivingSpecies = bEnd ? Setup.EndSpecies : Simulation.GetLivingSpeciesCount(1);
	Out.LivingIndividuals = bEnd ? Setup.EndIndividuals : Simulation.GetTotalPopulation();
	Out.Milestones = Simulation.GetResearch().Milestones.Num();
	Out.Choices = Simulation.GetResearch().Nodes;
	Out.Gestures = Simulation.GetChronicle().Interventions.Num();
	Out.Firsts = Simulation.GetChronicle().Firsts.Num();
	return Out;
}

void UEvoSaveSubsystem::RecordGame(const UObject* WorldContextObject)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (!Simulation || !Simulation->HasWorld() || !Simulation->GetLevel() || Simulation->GetLevel()->bIsBackgroundLevel || Simulation->IsBackdrop() || Simulation->GetSetup().GameId == 0) { return; }
	TArray<FEvoGameRecord>& Games = Book().Games;
	const FEvoGameRecord Now = Describe(*Simulation);
	FEvoGameRecord* Known = Games.FindByPredicate([&Now](const FEvoGameRecord& G) { return G.GameId == Now.GameId; });
	// Reloading an earlier save must not erase what this game already reached.
	if (Known && (Known->Minutes > Now.Minutes || (Known->Outcome != EEvoGameOutcome::Running && Now.Outcome == EEvoGameOutcome::Running))) { return; }
	if (Known) { *Known = Now; }
	else { Games.Add(Now); }
	// Eight games per planet, the most recent ones kept; the list stays small whatever happens.
	int32 Same = 0;
	for (int32 I = Games.Num() - 1; I >= 0; --I) { if (Games[I].SameStart(Now) && ++Same > 8) { Games.RemoveAt(I); } }
	while (Games.Num() > 400) { Games.RemoveAt(0); }
	if (auto* Planets = GetGameInstance()->GetSubsystem<UEvoPlanetSubsystem>()) { Planets->WriteAside(RecordsName, EvoPack::Pack(Book())); }
}

TArray<FEvoGameRecord> UEvoSaveSubsystem::GetRecords(const FEvoGameRecord& SameStart) const
{
	TArray<FEvoGameRecord> Out = Book().Games.FilterByPredicate([&SameStart](const FEvoGameRecord& G) { return G.SameStart(SameStart); });
	Out.StableSort([](const FEvoGameRecord& A, const FEvoGameRecord& B)
	{
		const bool bA = A.Outcome == EEvoGameOutcome::Won, bB = B.Outcome == EEvoGameOutcome::Won;
		if (bA != bB) { return bA; }
		if (bA) { return A.EndMinutes < B.EndMinutes; }
		return A.BestSpecies != B.BestSpecies ? A.BestSpecies > B.BestSpecies : A.BestIndividuals > B.BestIndividuals;
	});
	return Out;
}
