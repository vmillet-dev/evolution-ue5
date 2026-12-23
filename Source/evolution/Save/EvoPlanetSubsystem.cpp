// Evolution — the planets of the player.

#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoPack.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoNames.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Compression.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "EvoPlanets"

namespace EvoPlanetFile
{
	/** At the head of a moment: sizes and prints of what follows (card, face, world). */
	struct FHead
	{
		uint32 Mark = 0x4D4F5645u; // "EVOM"
		uint32 Format = 1;
		/** Of the world. 0: as it is; 1: zlib; 2: Oodle. */
		uint32 Packing = 0;
		uint32 CardSize = 0, CardPrint = 0;
		/** Room for what paints the globe and the portraits without opening the world. */
		uint32 FaceSize = 0, FacePrint = 0;
		uint32 PackedPrint = 0;
		int64 WorldSize = 0, PackedSize = 0;
		/** Of the world itself, once unpacked. */
		uint32 WorldPrint = 0;
		uint32 Spare[2] = { 0, 0 };
		/** Of everything above. */
		uint32 HeadPrint = 0;
	};
	static_assert(sizeof(FHead) == 64, "a head of 64 bytes");

	static uint32 PrintOf(const FHead& Head) { return EvoStore::Print(TConstArrayView<uint8>(reinterpret_cast<const uint8*>(&Head), sizeof(FHead) - sizeof(uint32))); }

	static bool ReadHead(const TArray<uint8>& Bytes, FHead& Out)
	{
		if (Bytes.Num() < int32(sizeof(FHead))) { return false; }
		FMemory::Memcpy(&Out, Bytes.GetData(), sizeof(FHead));
		return Out.Mark == FHead().Mark && Out.HeadPrint == PrintOf(Out) && Out.WorldSize >= 0 && Out.WorldSize < MAX_int32 && Out.PackedSize >= 0 && Out.PackedSize < MAX_int32;
	}

	static void Compress(const TArray<uint8>& Raw, TArray<uint8>& Out, uint32& Packing)
	{
		int64 Size = 0;
		if (FCompression::CompressMemoryBound(NAME_Oodle, Size, Raw.Num()) && Size > 0)
		{
			Out.SetNumUninitialized(Size);
			if (FCompression::CompressMemory(NAME_Oodle, Out.GetData(), Size, Raw.GetData(), int64(Raw.Num()), COMPRESS_BiasSpeed) && Size < Raw.Num())
			{
				Out.SetNum(Size, EAllowShrinking::No);
				Packing = 2;
				return;
			}
		}
		Out = Raw;
		Packing = 0;
	}

	static bool Expand(TConstArrayView<uint8> Packed, const FHead& Head, TArray<uint8>& Out)
	{
		if (Head.Packing == 0) { Out = TArray<uint8>(Packed); }
		else
		{
			Out.SetNumUninitialized(Head.WorldSize);
			if (!FCompression::UncompressMemory(Head.Packing == 2 ? NAME_Oodle : NAME_Zlib, Out.GetData(), Head.WorldSize, Packed.GetData(), int64(Packed.Num()))) { return false; }
		}
		return Out.Num() == Head.WorldSize && EvoStore::Print(Out) == Head.WorldPrint;
	}

	/** Checks a whole file, and gives its world back exactly as it was. */
	static bool ReadWorld(const TArray<uint8>& All, TArray<uint8>& Out)
	{
		FHead Head;
		if (!ReadHead(All, Head) || All.Num() != int64(sizeof(FHead)) + Head.CardSize + Head.FaceSize + Head.PackedSize) { return false; }
		const TConstArrayView<uint8> Packed = TConstArrayView<uint8>(All).RightChop(sizeof(FHead) + Head.CardSize + Head.FaceSize);
		return EvoStore::Print(Packed) == Head.PackedPrint && Expand(Packed, Head, Out);
	}

	static int32 WeightOf(EEvoMomentKind Kind)
	{
		switch (Kind)
		{
		case EEvoMomentKind::Auto: return 0;
		case EEvoMomentKind::Left: return 1;
		case EEvoMomentKind::Era: case EEvoMomentKind::BeforeCold: return 2;
		case EEvoMomentKind::Born: case EEvoMomentKind::First: return 3;
		case EEvoMomentKind::BeforeChange: case EEvoMomentKind::BeforeRestart: case EEvoMomentKind::BeforeReturn: return 4;
		default: return 5;
		}
	}

	/** The same planet: the same relief and the same first animals. */
	static bool IsSamePlanet(const FEvoPlanetEntry& Planet, const FEvoMomentCard& Card)
	{
		return Planet.Level == Card.Level && Planet.Seed == Card.Seed && Planet.Setup.World == Card.Setup.World && Planet.Setup.GetPrint() == Card.Setup.GetPrint()
			&& Planet.Setup.bFreeEvolution == Card.Setup.bFreeEvolution && Planet.Setup.bWithLife == Card.Setup.bWithLife;
	}
}

using EvoPlanetFile::FHead;

struct UEvoPlanetSubsystem::FJob
{
	FEvoMomentCard Card;
	FString Path;
	/** The world, held by the subsystem until it is written; or its bytes, when they are there already. */
	UEvoSaveGame* Save = nullptr;
	TArray<uint8> Raw;
	UE::Tasks::FTask Work;
	EvoStore::FResult Result;
	FCost Cost;
	/** Of the game being played (an import and a copy are not). */
	bool bOfNow = true;
	/** Room was made for it once already. */
	bool bAgain = false;

	/** On another thread: nothing of the subsystem is read here. */
	void Write(const FString& Root)
	{
		double Clock = FPlatformTime::Seconds();
		auto Lap = [&Clock]() { const double Now = FPlatformTime::Seconds(), Ms = 1000. * (Now - Clock); Clock = Now; return Ms; };
		if (Raw.IsEmpty() && Save)
		{
			UGameplayStatics::SaveGameToMemory(Save, Raw);
			// Its genomes are given back here: on the game thread, the collector would take as long as a frame.
			Save->Simulation = FEvoSimulationSnapshot();
			Save->Journal.Empty();
		}
		Cost.SerialMs = Lap();
		FHead Head;
		TArray<uint8> Packed;
		EvoPlanetFile::Compress(Raw, Packed, Head.Packing);
		const TArray<uint8> CardBytes = EvoPack::Pack(Card);
		Head.CardSize = CardBytes.Num();
		Head.CardPrint = EvoStore::Print(CardBytes);
		Head.WorldSize = Raw.Num();
		Head.WorldPrint = EvoStore::Print(Raw);
		Head.PackedSize = Packed.Num();
		Head.PackedPrint = EvoStore::Print(Packed);
		Head.HeadPrint = EvoPlanetFile::PrintOf(Head);
		Cost.PackMs = Lap();
		const TConstArrayView<uint8> Blocks[] = { TConstArrayView<uint8>(reinterpret_cast<const uint8*>(&Head), sizeof(Head)), CardBytes, Packed };
		Result = Raw.IsEmpty() ? EvoStore::FResult() : EvoStore::WriteNew(Root, Path, Blocks);
		Card.Bytes = int64(sizeof(Head)) + CardBytes.Num() + Packed.Num();
		Cost.WriteMs = Lap();
		Cost.Raw = Raw.Num();
		Cost.Written = Card.Bytes;
	}
};

UEvoPlanetSubsystem* UEvoPlanetSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UEvoPlanetSubsystem>() : nullptr;
}

// ------------------------------------------------------------------------------------------------ Life of the subsystem

void UEvoPlanetSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Saves = Collection.InitializeDependency<UEvoSaveSubsystem>();
	Root = Saves->GetFolder();
	Disk = MakeUnique<UE::Tasks::FPipe>(TEXT("EvoPlanets"));
	Serial = MakeShared<uint32>(0);
	ClearScriptFolder();
	Reopen();
	bReady = true;
	// A script copies former saves when it asks for it, from slots of its own.
	if (!UEvoProjectSettings::IsScriptedRun()) { ImportFormerSlots(); }
}

void UEvoPlanetSubsystem::Deinitialize()
{
	bReady = false;
	Settle();
	ClearScriptFolder();
	Disk.Reset();
	Super::Deinitialize();
}

void UEvoPlanetSubsystem::ClearScriptFolder() const
{
	// The only folder ever removed whole: that of a scripted run, by its exact name.
	const FString Name = FPaths::GetCleanFilename(Root);
	if (!UEvoProjectSettings::IsScriptedRun() || !Name.StartsWith(TEXT("EvoScript")) || !Name.EndsWith(TEXT("Planets")) || Name.Len() != 9 + 8 + 7 || FPaths::GetCleanFilename(FPaths::GetPath(Root)) != TEXT("SaveGames")) { return; }
	IFileManager::Get().DeleteDirectory(*Root, false, true);
}

void UEvoPlanetSubsystem::Reopen()
{
	Settle();
	EvoStore::Revive();
	Index = FEvoPlanetIndex();
	Greatest.Reset();
	Damaged.Reset();
	*Serial = 0;
	TArray<uint8> Bytes;
	if (EvoStore::ReadTwin(Root / TEXT("index"), *Serial, Bytes) && !EvoPack::Unpack(Bytes, Index)) { Index = FEvoPlanetIndex(); }
	Repair();
}

FString UEvoPlanetSubsystem::GetPath(uint32 Planet, int32 Number) const { return Root / FString::Printf(TEXT("%08x/%06d.evo"), Planet, Number); }

bool UEvoPlanetSubsystem::ReadCard(const FString& Path, FEvoMomentCard& Out) const
{
	TArray<uint8> Bytes;
	FHead Head;
	if (!EvoStore::ReadHead(Path, sizeof(FHead), Bytes) || !EvoPlanetFile::ReadHead(Bytes, Head) || Head.CardSize > (1u << 20)) { return false; }
	if (!EvoStore::ReadHead(Path, int64(sizeof(FHead)) + Head.CardSize, Bytes) || Bytes.Num() != int32(sizeof(FHead) + Head.CardSize)) { return false; }
	const TArray<uint8> Card(Bytes.GetData() + sizeof(FHead), Head.CardSize);
	// The end of the file is there too: a card in good state does not make a whole world.
	const int64 Whole = int64(sizeof(FHead)) + Head.CardSize + Head.FaceSize + Head.PackedSize;
	return EvoStore::Print(Card) == Head.CardPrint && IFileManager::Get().FileSize(*Path) == Whole && EvoPack::Unpack(Card, Out) && ((Out.Bytes = Whole), true);
}

void UEvoPlanetSubsystem::Repair()
{
	IFileManager& Files = IFileManager::Get();
	bool bChanged = !Index.ToRemove.IsEmpty();
	for (const FString& One : Index.ToRemove) { EvoStore::Remove(Root, Root / One); }
	Index.ToRemove.RemoveAll([this, &Files](const FString& One) { return !Files.FileExists(*(Root / One)); });

	TArray<FString> Folders;
	Files.FindFiles(Folders, *(Root / TEXT("*")), false, true);
	TSet<FString> There;
	for (const FString& Folder : Folders)
	{
		const uint32 Id = FParse::HexNumber(*Folder);
		if (Folder != FString::Printf(TEXT("%08x"), Id) || Id == 0) { continue; }
		TArray<FString> Names;
		Files.FindFiles(Names, *(Root / Folder / TEXT("*")), true, false);
		Names.Sort();
		for (const FString& Name : Names)
		{
			const FString Path = Root / Folder / Name;
			// A draft: the game stopped while it was being written.
			if (Name.EndsWith(TEXT(".tmp"))) { EvoStore::Remove(Root, Path); continue; }
			const int32 Number = FCString::Atoi(*Name);
			if (Name != FString::Printf(TEXT("%06d.evo"), Number)) { continue; }
			int32& Last = Greatest.FindOrAdd(Id);
			Last = FMath::Max(Last, Number);
			There.Add(Folder / Name);
			const FEvoPlanetEntry* Known = Find(Id);
			if ((Known && Known->FindMoment(Number)) || Index.ToRemove.Contains(Folder / Name)) { continue; }
			// Written, but the game stopped before the list knew it.
			FEvoMomentCard Card;
			if (!ReadCard(Path, Card) || Card.Planet != Id || Card.Number != Number) { Damaged.Add(Folder / Name); continue; }
			FEvoPlanetEntry& Planet = EntryOf(Card);
			Planet.Moments.Add(Card);
			Planet.Moments.Sort([](const FEvoMomentCard& A, const FEvoMomentCard& B) { return A.Number < B.Number; });
			Planet.PlayedAt = FMath::Max(Planet.PlayedAt, Card.SavedAt);
			// A former save already copied: known by its print, not to be copied twice.
			if (!Card.From.IsEmpty() && !Index.Imports.ContainsByPredicate([&Card](const FEvoSlotImport& I) { return I.Slot == Card.From && I.Print == Card.FromPrint; }))
			{
				FEvoSlotImport& Copied = Index.Imports.AddDefaulted_GetRef();
				Copied.Slot = Card.From;
				Copied.Print = Card.FromPrint;
				Copied.Planet = Id;
			}
			bChanged = true;
		}
	}
	for (FEvoPlanetEntry& Planet : Index.Planets)
	{
		bChanged |= Planet.Moments.RemoveAll([&](const FEvoMomentCard& M) { return !There.Contains(FString::Printf(TEXT("%08x/%06d.evo"), Planet.Id, M.Number)); }) > 0;
		// Taken away long ago: the list first, the files after.
		if (Planet.IsTrashed() && FDateTime::UtcNow() - Planet.TrashedAt > FTimespan::FromDays(TrashDays))
		{
			for (const FEvoMomentCard& M : Planet.Moments) { Index.ToRemove.Add(FString::Printf(TEXT("%08x/%06d.evo"), Planet.Id, M.Number)); }
			Planet.Moments.Reset();
			bChanged = true;
		}
	}
	bChanged |= Index.Planets.RemoveAll([](const FEvoPlanetEntry& P) { return P.Moments.IsEmpty(); }) > 0;
	if (bChanged) { WriteIndex(); }
	if (!Damaged.IsEmpty()) { UE_LOG(LogEvolution, Display, TEXT("Planets: %d files cannot be read, they are left where they are"), Damaged.Num()); }
}

void UEvoPlanetSubsystem::Tick(float DeltaTime)
{
	if (Writing && Writing->Work.IsCompleted())
	{
		const TSharedPtr<FJob> Done = MoveTemp(Writing);
		Writing.Reset();
		Finish(*Done);
		if (Done->bAgain && !Done->Result && Keeping == EEvoKeeping::Writing) { Launch(Done); }
		else if (Waiting) { const TSharedPtr<FJob> Next = MoveTemp(Waiting); Waiting.Reset(); Launch(Next); }
	}

	// ---- Landmarks: outside of a step of the simulation, one a minute at most
	const UEvoSimulationSubsystem* Simulation = Watched.Get();
	if (!Simulation || (UEvoProjectSettings::IsScriptedRun() && !bLandmarksInScripts)) { return; }
	const UEvoObjectiveSubsystem* Goals = UEvoObjectiveSubsystem::Get(Simulation);
	const UEvoObjective* Goal = Goals ? Goals->GetCurrentObjective() : nullptr;
	const bool bCold = Goal && Goal->ClimateDriftPerMinute != 0.f;
	if (bCold && !bColdAhead && Simulation->GetSimTime() > 60.f) { Mark = FMark{ EEvoMomentKind::BeforeCold, LOCTEXT("BeforeCold", "Before the great cold"), TEXT("Night") }; }
	bColdAhead = bCold;
	if (Mark.IsSet() && !Writing && FPlatformTime::Seconds() - MarkedAt > LandmarkEvery)
	{
		const FMark Now = Mark.GetValue();
		Mark.Reset();
		MarkedAt = FPlatformTime::Seconds();
		Keep(Simulation, Now.Kind, Now.Word, Now.Sign);
	}
}

// ------------------------------------------------------------------------------------------------ What is there

const FEvoPlanetEntry* UEvoPlanetSubsystem::Find(uint32 Id) const { return Id == 0 ? nullptr : Index.Planets.FindByPredicate([Id](const FEvoPlanetEntry& P) { return P.Id == Id; }); }

TArray<const FEvoPlanetEntry*> UEvoPlanetSubsystem::GetPlanets(bool bTrashed) const
{
	TArray<const FEvoPlanetEntry*> Out;
	for (const FEvoPlanetEntry& P : Index.Planets) { if (P.IsTrashed() == bTrashed && !P.Moments.IsEmpty()) { Out.Add(&P); } }
	Out.StableSort([](const FEvoPlanetEntry& A, const FEvoPlanetEntry& B) { return A.PlayedAt > B.PlayedAt; });
	return Out;
}

const FEvoPlanetEntry* UEvoPlanetSubsystem::GetLast() const
{
	const TArray<const FEvoPlanetEntry*> All = GetPlanets();
	return All.IsEmpty() ? nullptr : All[0];
}

FText UEvoPlanetSubsystem::GetName(const FEvoPlanetEntry& Planet) const
{
	if (!Planet.Name.IsEmpty()) { return FText::AsCultureInvariant(Planet.Name); }
	auto Read = [](const FEvoPlanetEntry& P) { return EvoNames::OfPlanet(P.Seed, P.Setup.World, P.Setup.GetPrint()); };
	const FText Name = Read(Planet);
	// The same seed played twice: "Selthoire", "Selthoire 2".
	int32 Rank = 1;
	for (const FEvoPlanetEntry& P : Index.Planets)
	{
		if (&P != &Planet && !P.IsTrashed() && P.Name.IsEmpty() && (P.CreatedAt < Planet.CreatedAt || (P.CreatedAt == Planet.CreatedAt && P.Id < Planet.Id)) && Read(P).EqualTo(Name)) { ++Rank; }
	}
	return Rank > 1 ? FText::Format(LOCTEXT("NameAgain", "{0} {1}"), Name, Rank) : Name;
}

int32 UEvoPlanetSubsystem::NextNumber(uint32 Planet) { return ++Greatest.FindOrAdd(Planet); }

uint32 UEvoPlanetSubsystem::NewId() const
{
	// Out of the clock: never the random stream of the simulation.
	uint32 Id = HashCombine(GetTypeHash(FDateTime::UtcNow().GetTicks()), GetTypeHash(FPlatformTime::Cycles64()));
	while (Id == 0 || Find(Id) || Greatest.Contains(Id)) { Id = Id * 2654435761u + 1u; }
	return Id;
}

FEvoPlanetEntry& UEvoPlanetSubsystem::EntryOf(const FEvoMomentCard& Card)
{
	if (FEvoPlanetEntry* Known = FindMutable(Card.Planet)) { return *Known; }
	FEvoPlanetEntry& Out = Index.Planets.AddDefaulted_GetRef();
	Out.Id = Card.Planet;
	Out.Name = Card.PlanetName;
	Out.Level = Card.Level;
	Out.Setup = Card.Setup;
	// How it started, not how it went.
	Out.Setup.Outcome = EEvoGameOutcome::Running;
	Out.Setup.Reason = EEvoLossReason::None;
	Out.Setup.EndTime = 0.f;
	Out.Setup.EndSpecies = Out.Setup.EndIndividuals = -1;
	Out.Seed = Card.Seed;
	Out.CreatedAt = Out.PlayedAt = Card.SavedAt;
	return Out;
}

// ------------------------------------------------------------------------------------------------ Keeping

bool UEvoPlanetSubsystem::CanKeep(const UObject* WorldContextObject) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	return bReady && Simulation && Simulation->HasWorld() && Simulation->IsRunning() && Simulation->GetLevel() && !Simulation->GetLevel()->bIsBackgroundLevel;
}

double UEvoPlanetSubsystem::GetSinceKept() const { return FPlatformTime::Seconds() - KeptAt; }

void UEvoPlanetSubsystem::Begin(const UObject* WorldContextObject, bool bSamePlanet)
{
	Settle();
	if (!bSamePlanet) { Current = 0; }
	CurrentMoment = 0;
	KeptAt = FPlatformTime::Seconds();
	Watch(WorldContextObject);
}

void UEvoPlanetSubsystem::Resume(const UObject* WorldContextObject, uint32 Planet, int32 Number)
{
	Settle();
	Current = Planet;
	CurrentMoment = Number;
	KeptAt = FPlatformTime::Seconds();
	if (FEvoPlanetEntry* Entry = FindMutable(Planet)) { Entry->PlayedAt = FDateTime::UtcNow(); }
	Watch(WorldContextObject);
}

void UEvoPlanetSubsystem::Watch(const UObject* WorldContextObject)
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	if (Watched.Get() != Simulation && Watched.IsValid()) { Watched->OnEventRecorded.RemoveDynamic(this, &ThisClass::HandleEvent); }
	Watched = Simulation;
	if (Simulation) { Simulation->OnEventRecorded.AddUniqueDynamic(this, &ThisClass::HandleEvent); }
	Mark.Reset();
	MarkedAt = -1000.;
	bColdAhead = true;
}

void UEvoPlanetSubsystem::HandleEvent(const FEvoEvent& Event)
{
	// In the middle of a step: only written down, kept once the step is over.
	const UEvoSimulationSubsystem* Simulation = Watched.Get();
	if (!Simulation || Event.Importance == EEvoEventImportance::Minor) { return; }
	FMark New;
	if (Event.Type == EEvoEventType::Speciation)
	{
		const FEvoSpecies* Born = Simulation->FindSpecies(Event.GetSpecies(EEvoEventRole::Subject));
		if (!Born) { return; }
		New = { EEvoMomentKind::Born, FText::Format(LOCTEXT("TheSpecies", "The {0}"), Born->Name), TEXT("Research") };
	}
	else if (Event.Type == EEvoEventType::HistoricFirst) { New = { EEvoMomentKind::First, Event.Cause.SourceName, TEXT("Wings") }; }
	else if (Event.Type == EEvoEventType::Era) { New = { EEvoMomentKind::Era, Event.Cause.SourceName, TEXT("Season") }; }
	else { return; }
	if (!Mark.IsSet() || EvoPlanetFile::WeightOf(New.Kind) >= EvoPlanetFile::WeightOf(Mark->Kind)) { Mark = New; }
}

TSharedPtr<UEvoPlanetSubsystem::FJob> UEvoPlanetSubsystem::MakeJob(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word, FName Sign)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(WorldContextObject);
	const double Start = FPlatformTime::Seconds();
	TSharedPtr<FJob> Job = MakeShared<FJob>();
	Job->Save = Saves->Capture(WorldContextObject);
	if (!Job->Save) { return nullptr; }
	Held.Add(Job->Save);
	if (Current == 0) { Current = NewId(); }
	const FEvoPlanetEntry* Planet = Find(Current);
	FEvoMomentCard& Card = Job->Card;
	Card.Planet = Current;
	Card.Number = NextNumber(Current);
	Card.Kind = Kind;
	Card.Weight = EvoPlanetFile::WeightOf(Kind);
	Card.SavedAt = FDateTime::UtcNow();
	Card.Seconds = Simulation->GetSimTime();
	Card.Year = Simulation->GetYear();
	Card.Species = Simulation->GetLivingSpeciesCount(1);
	Card.Individuals = Simulation->GetTotalPopulation();
	Card.Word = Word;
	Card.Sign = Sign;
	Card.Level = FSoftObjectPath(Simulation->GetLevel());
	Card.Setup = Simulation->GetSetup();
	Card.Seed = Simulation->GetSeed();
	Card.PlanetName = Planet ? Planet->Name : FString();
	Card.Version = Job->Save->Simulation.Version;
	Job->Path = GetPath(Card.Planet, Card.Number);
	Job->Cost.CopyMs = 1000. * (FPlatformTime::Seconds() - Start);
	return Job;
}

bool UEvoPlanetSubsystem::Keep(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word, FName Sign)
{
	if (!CanKeep(WorldContextObject)) { return false; }
	// One waits already: the heavier of the two stays, the later one if they are worth the same.
	if (Writing && Waiting && Waiting->Card.Weight > EvoPlanetFile::WeightOf(Kind)) { return true; }
	const TSharedPtr<FJob> Job = MakeJob(WorldContextObject, Kind, Word, Sign);
	if (!Job) { return false; }
	if (Writing) { if (Waiting) { Held.Remove(Waiting->Save); } Waiting = Job; }
	else { Launch(Job); }
	Saves->RecordGame(WorldContextObject);
	return true;
}

bool UEvoPlanetSubsystem::KeepNow(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word, FName Sign)
{
	Settle();
	if (!Keep(WorldContextObject, Kind, Word, Sign)) { return false; }
	Settle();
	return Keeping == EEvoKeeping::Kept;
}

void UEvoPlanetSubsystem::Launch(const TSharedPtr<FJob>& Job)
{
	Writing = Job;
	Keeping = EEvoKeeping::Writing;
	Job->Work = Disk->Launch(TEXT("EvoKeep"), [Job, Folder = Root]() { Job->Write(Folder); }, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void UEvoPlanetSubsystem::Settle()
{
	if (!Disk) { return; }
	while (Writing)
	{
		Writing->Work.Wait();
		const TSharedPtr<FJob> Done = MoveTemp(Writing);
		Writing.Reset();
		Finish(*Done);
		if (Done->bAgain && !Done->Result && Keeping == EEvoKeeping::Writing) { Launch(Done); }
		else if (Waiting) { const TSharedPtr<FJob> Next = MoveTemp(Waiting); Waiting.Reset(); Launch(Next); }
	}
	Disk->WaitUntilEmpty();
}

void UEvoPlanetSubsystem::Finish(FJob& Job)
{
	const double Start = FPlatformTime::Seconds();
	if (!Job.Result)
	{
		// No room left: what was kept by itself gives its place, once.
		if (Job.Result.bFull && !Job.bAgain && MakeRoom()) { Job.bAgain = true; Keeping = EEvoKeeping::Writing; return; }
		Held.Remove(Job.Save);
		Keeping = EEvoKeeping::Refused;
		// Whoever asks for a moment is told on the spot; those that keep themselves are told once.
		if (Job.bOfNow && !bWarned && Job.Card.Weight <= EvoPlanetFile::WeightOf(EEvoMomentKind::Born) && Job.Card.Kind != EEvoMomentKind::Left) { bWarning = bWarned = true; }
		uint64 Total = 0, Free = 0;
		FPlatformMisc::GetDiskTotalAndFreeSpace(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Total, Free);
		Refusal = Job.Result.bFull ? FText::Format(LOCTEXT("DiskFull", "The disk is full ({0} MB left)."), FText::AsNumber(int32(Free >> 20))) : LOCTEXT("DiskRefuses", "The disk refuses to write.");
		UE_LOG(LogEvolution, Display, TEXT("Planets: moment %06d of %08x not kept (step %d%s)"), Job.Card.Number, Job.Card.Planet, int32(Job.Result.Where), Job.Result.bFull ? TEXT(", disk full") : TEXT(""));
		return;
	}
	Held.Remove(Job.Save);
	FEvoPlanetEntry& Planet = EntryOf(Job.Card);
	Planet.Moments.Add(Job.Card);
	if (Job.bOfNow)
	{
		Planet.PlayedAt = FMath::Max(Planet.PlayedAt, Job.Card.SavedAt);
		if (Current == Planet.Id) { CurrentMoment = Job.Card.Number; KeptAt = FPlatformTime::Seconds(); }
	}
	Thin(Planet);
	WriteIndex();
	Keeping = EEvoKeeping::Kept;
	Refusal = FText::GetEmpty();
	bWarning = bWarned = false;
	LastCost = Job.Cost;
	LastCost.EndMs = 1000. * (FPlatformTime::Seconds() - Start);
	UE_LOG(LogEvolution, Log, TEXT("Planets: moment %06d of %08x kept (%d animals, %.1f MB in %.1f; copy %.1f ms, then %.0f ms elsewhere, end %.1f ms)"), Job.Card.Number, Job.Card.Planet, Job.Card.Individuals,
		Job.Cost.Raw / 1048576., Job.Cost.Written / 1048576., Job.Cost.CopyMs, Job.Cost.SerialMs + Job.Cost.PackMs + Job.Cost.WriteMs, LastCost.EndMs);
}

void UEvoPlanetSubsystem::WriteIndex()
{
	// Gone since the last time: no longer named.
	Index.ToRemove.RemoveAll([this](const FString& One) { return !IFileManager::Get().FileExists(*(Root / One)); });
	Disk->Launch(TEXT("EvoIndex"), [Bytes = EvoPack::Pack(Index), Leaving = Index.ToRemove, Folder = Root, Last = Serial]()
	{
		// The list first, the files after: a game that stops in between still knows what must leave.
		if (!EvoStore::WriteTwin(Folder, Folder / TEXT("index"), *Last, Bytes)) { return; }
		for (const FString& One : Leaving) { EvoStore::Remove(Folder, Folder / One); }
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void UEvoPlanetSubsystem::WriteAside(const FString& Name, TArray<uint8>&& Bytes)
{
	if (!Disk) { return; }
	Disk->Launch(TEXT("EvoAside"), [Bytes = MoveTemp(Bytes), Folder = Root, Name]() { uint32 Last = 0; EvoStore::WriteTwin(Folder, Folder / Name, Last, Bytes); }, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void UEvoPlanetSubsystem::Thin(FEvoPlanetEntry& Planet)
{
	TArray<FEvoMomentCard>& Moments = Planet.Moments;
	auto Leave = [&](int32 At) { Index.ToRemove.Add(FString::Printf(TEXT("%08x/%06d.evo"), Planet.Id, Moments[At].Number)); Moments.RemoveAt(At); };
	// Those kept by themselves follow one another.
	auto Turns = [](const FEvoMomentCard& M) { return M.Weight <= 1; };
	int32 Turning = 0;
	for (const FEvoMomentCard& M : Moments) { Turning += Turns(M); }
	for (; Turning > MaxTurning; --Turning) { Leave(Moments.IndexOfByPredicate(Turns)); }
	while (Moments.Num() > MaxMoments)
	{
		// Never the last one, nor the last world of before. Then the lightest, the one closest in time to a neighbour, the oldest.
		const int32 Before = Moments.FindLastByPredicate([](const FEvoMomentCard& M) { return FEvoPlanetEntry::IsBefore(M.Kind); });
		int32 Out = INDEX_NONE;
		float Gap = 0.f;
		for (int32 I = 0; I < Moments.Num() - 1; ++I)
		{
			if (I == Before) { continue; }
			float Near = MAX_flt;
			for (int32 J = 0; J < Moments.Num(); ++J) { if (J != I && Moments[J].Setup.GameId == Moments[I].Setup.GameId) { Near = FMath::Min(Near, FMath::Abs(Moments[J].Seconds - Moments[I].Seconds)); } }
			if (Out == INDEX_NONE || Moments[I].Weight < Moments[Out].Weight || (Moments[I].Weight == Moments[Out].Weight && Near < Gap)) { Out = I; Gap = Near; }
		}
		if (Out == INDEX_NONE) { return; }
		Leave(Out);
	}
}

bool UEvoPlanetSubsystem::MakeRoom()
{
	// The oldest moment kept by itself, of any planet, as long as another one remains there.
	FEvoPlanetEntry* From = nullptr;
	int32 Which = INDEX_NONE;
	for (FEvoPlanetEntry& P : Index.Planets)
	{
		for (int32 I = 0; I < P.Moments.Num() - 1; ++I) { if (P.Moments[I].Weight <= 1 && (!From || P.Moments[I].SavedAt < From->Moments[Which].SavedAt)) { From = &P; Which = I; } }
	}
	if (!From) { return false; }
	Index.ToRemove.Add(FString::Printf(TEXT("%08x/%06d.evo"), From->Id, From->Moments[Which].Number));
	From->Moments.RemoveAt(Which);
	WriteIndex();
	return true;
}

// ------------------------------------------------------------------------------------------------ Coming back

UEvoSaveGame* UEvoPlanetSubsystem::Open(uint32 Planet, int32 Number, EEvoReadResult& Out)
{
	Settle();
	TArray<uint8> All, World;
	Out = EEvoReadResult::Missing;
	if (!EvoStore::Read(GetPath(Planet, Number), All)) { return nullptr; }
	Out = EEvoReadResult::Damaged;
	if (!EvoPlanetFile::ReadWorld(All, World)) { return nullptr; }
	All.Empty();
	UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromMemory(World));
	return Saves->Check(Save, Out) ? Save : nullptr;
}

FText UEvoPlanetSubsystem::Describe(EEvoReadResult Result)
{
	switch (Result)
	{
	case EEvoReadResult::Read: return FText::GetEmpty();
	case EEvoReadResult::Missing: return LOCTEXT("ReadMissing", "This moment is no longer on the disk.");
	case EEvoReadResult::TooNew: return LOCTEXT("ReadTooNew", "This moment was kept by a later version of the game.");
	case EEvoReadResult::NoLevel: return LOCTEXT("ReadNoLevel", "The world this planet was made from no longer exists.");
	default: return LOCTEXT("ReadDamaged", "This moment is damaged: it cannot be read.");
	}
}

// ------------------------------------------------------------------------------------------------ Tidying

void UEvoPlanetSubsystem::NamePlanet(uint32 Id, const FString& Name)
{
	if (FEvoPlanetEntry* Planet = FindMutable(Id)) { Planet->Name = Name.TrimStartAndEnd().Left(32); WriteIndex(); }
}

bool UEvoPlanetSubsystem::Trash(uint32 Id)
{
	FEvoPlanetEntry* Planet = FindMutable(Id);
	if (!Planet || Planet->IsTrashed()) { return false; }
	Planet->TrashedAt = FDateTime::UtcNow();
	WriteIndex();
	return true;
}

bool UEvoPlanetSubsystem::Restore(uint32 Id)
{
	FEvoPlanetEntry* Planet = FindMutable(Id);
	if (!Planet || !Planet->IsTrashed()) { return false; }
	Planet->TrashedAt = FDateTime();
	WriteIndex();
	return true;
}

uint32 UEvoPlanetSubsystem::Copy(uint32 Id, int32 Number)
{
	Settle();
	const FEvoPlanetEntry* Planet = Find(Id);
	const FEvoMomentCard* Moment = Planet ? Planet->FindMoment(Number) : nullptr;
	TArray<uint8> All;
	TSharedPtr<FJob> Job = MakeShared<FJob>();
	if (!Moment || !EvoStore::Read(GetPath(Id, Number), All) || !EvoPlanetFile::ReadWorld(All, Job->Raw)) { return 0; }
	Job->bOfNow = false;
	Job->Card = *Moment;
	Job->Card.PlanetName = FText::Format(LOCTEXT("CopyName", "{0}, copy"), GetName(*Planet)).ToString();
	Job->Card.Planet = NewId();
	Job->Card.Number = NextNumber(Job->Card.Planet);
	Job->Path = GetPath(Job->Card.Planet, Job->Card.Number);
	Launch(Job);
	Settle();
	return Job->Result ? Job->Card.Planet : 0;
}

// ------------------------------------------------------------------------------------------------ The saves of the former versions

bool UEvoPlanetSubsystem::Import(const FString& File, const FString& Slot, FString* OutWhy)
{
	auto No = [OutWhy](const TCHAR* Why) { if (OutWhy) { *OutWhy = Why; } return false; };
	Settle();
	IFileManager& Files = IFileManager::Get();
	const int64 Size = Files.FileSize(*File);
	const FDateTime WrittenAt = Files.GetTimeStamp(*File);
	if (Size <= 0) { return No(TEXT("no such file")); }
	if (Index.Imports.ContainsByPredicate([&](const FEvoSlotImport& I) { return I.Slot == Slot && I.Bytes == Size && I.WrittenAt == WrittenAt; })) { return No(TEXT("already copied")); }
	TArray<uint8> Bytes;
	if (!EvoStore::Read(File, Bytes)) { return No(TEXT("it cannot be read")); }
	// The engine empties a save before filling it: cut in the middle, it would be read as half a world.
	static const uint8 Tail[13] = { 5, 0, 0, 0, 'N', 'o', 'n', 'e', 0, 0, 0, 0, 0 };
	if (Bytes.Num() < 64 || FMemory::Memcmp(Bytes.GetData() + Bytes.Num() - sizeof(Tail), Tail, sizeof(Tail)) != 0) { return No(TEXT("it is cut")); }
	const uint32 Print = EvoStore::Print(Bytes);
	if (FEvoSlotImport* Same = Index.Imports.FindByPredicate([&](const FEvoSlotImport& I) { return I.Slot == Slot && I.Print == Print; }))
	{
		Same->Bytes = Size;
		Same->WrittenAt = WrittenAt;
		WriteIndex();
		return No(TEXT("already copied"));
	}
	UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
	EEvoReadResult Read = EEvoReadResult::Damaged;
	if (!Saves->Check(Save, Read)) { return No(Read == EEvoReadResult::TooNew ? TEXT("it was written by a later version") : Read == EEvoReadResult::NoLevel ? TEXT("its level no longer exists") : TEXT("it is not a world")); }

	const FEvoSimulationSnapshot& World = Save->Simulation;
	TSharedPtr<FJob> Job = MakeShared<FJob>();
	Job->bOfNow = false;
	FEvoMomentCard& Card = Job->Card;
	Card.Kind = EEvoMomentKind::Imported;
	Card.Weight = EvoPlanetFile::WeightOf(Card.Kind);
	Card.SavedAt = WrittenAt;
	Card.Seconds = float(World.SimTime);
	Card.Year = 1 + FMath::FloorToInt32(World.SimTime / 1800.);
	TSet<int32> Alive;
	for (const FEvoCreatureSave& C : World.Creatures) { Alive.Add(C.SpeciesId); }
	Card.Species = Alive.Num();
	Card.Individuals = World.Creatures.Num();
	Card.Level = Save->LevelAsset;
	Card.Setup = World.Setup;
	Card.Seed = World.Seed;
	if (Card.Setup.Seed == 0) { Card.Setup.Seed = World.Seed; }
	Card.Version = World.Version;
	Card.From = Slot;
	Card.FromPrint = Print;
	const FEvoPlanetEntry* Own = Index.Planets.FindByPredicate([&Card](const FEvoPlanetEntry& P) { return !P.IsTrashed() && EvoPlanetFile::IsSamePlanet(P, Card); });
	Card.Planet = Own ? Own->Id : NewId();
	Card.Number = NextNumber(Card.Planet);
	Job->Path = GetPath(Card.Planet, Card.Number);
	Job->Raw = Bytes;
	Launch(Job);
	Writing->Work.Wait();
	// Byte for byte the same as the former file, or it is not kept.
	TArray<uint8> All, Again;
	if (Job->Result && (!EvoStore::Read(Job->Path, All) || !EvoPlanetFile::ReadWorld(All, Again) || Again != Bytes)) { EvoStore::Remove(Root, Job->Path); Job->Result.bDone = false; }
	Settle();
	if (!Job->Result) { return No(TEXT("it could not be written")); }
	Index.Imports.RemoveAll([&Slot](const FEvoSlotImport& I) { return I.Slot == Slot; });
	Index.Imports.Add({ Slot, Size, WrittenAt, Print, Card.Planet });
	WriteIndex();
	return true;
}

int32 UEvoPlanetSubsystem::ImportFormerSlots()
{
	// The one that "Resume" used to open comes last: it is the newest moment of its planet, and the planet played last.
	const TArray<FString> Slots = Saves->GetFormerSlots();
	int32 Copied = 0;
	uint32 Last = 0;
	FDateTime Newest;
	for (const FString& Slot : Slots)
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("SaveGames") / Slot + TEXT(".sav");
		FString Why;
		if (!IFileManager::Get().FileExists(*File)) { continue; }
		if (!Import(File, Slot, &Why)) { UE_LOG(LogEvolution, Log, TEXT("Planets: %s not copied: %s"), *Slot, *Why); continue; }
		++Copied;
		Last = Index.Imports.Last().Planet;
		if (const FEvoPlanetEntry* Planet = Find(Last)) { Newest = FMath::Max(Newest, Planet->PlayedAt); }
		UE_LOG(LogEvolution, Display, TEXT("Planets: %s copied as a moment of %s; the file itself is left as it is"), *Slot, Find(Last) ? *GetName(*Find(Last)).ToString() : TEXT("?"));
	}
	if (FEvoPlanetEntry* Planet = FindMutable(Last)) { Planet->PlayedAt = Newest + FTimespan::FromSeconds(1); WriteIndex(); }
	Settle();
	return Copied;
}

#undef LOCTEXT_NAMESPACE
