// Evolution — the planets of the player.

#include "Save/EvoPlanetSubsystem.h"
#include "Core/EvoProfile.h"
#include "Core/EvoTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Save/EvoFaceMaker.h"
#include "Save/EvoFormerSlots.h"
#include "Save/EvoMomentFile.h"
#include "Save/EvoPack.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UObject/GarbageCollection.h"
#include "UObject/Package.h"

#define LOCTEXT_NAMESPACE "EvoPlanets"

/** One moment on its way to the disk. */
struct UEvoPlanetSubsystem::FJob
{
	FEvoMomentCard Card;
	/** What it looks like, and what the player sees, to be made a picture of. */
	FEvoPlanetFace Face;
	FView Seen;
	/** The former file it comes from has none of its own: it is copied as it is. */
	TArray<uint8> FaceBytes;
	FString Path;
	/** The world, held by the subsystem until it is written; or its bytes, when they are there already. */
	UEvoSaveGame* Save = nullptr;
	TArray<uint8> Raw;
	UE::Tasks::FTask Work;
	EvoStore::FResult Result;
	/** Milliseconds: of the game to copy the world, then of another thread to write it; and its bytes before they are packed. */
	double CopyMs = 0.;
	double WriteMs = 0.;
	int64 RawBytes = 0;
	/** Of the game being played (an import and a copy are not). */
	bool bOfNow = true;
	/** What is written must give back the same bytes, or it is not kept (the save of a former version, which this file stands for). */
	bool bProveWorld = false;
	/** Room was made for it once already. */
	bool bRoomMade = false;

	/** On another thread: nothing of the subsystem is read here. */
	void Write(const FString& Root)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(Evo_WriteMoment);
		const double Start = FPlatformTime::Seconds();
		if (Raw.IsEmpty() && !SerialiseWorld())
		{
			// Half a world is no moment: nothing is written, and the refusal is told like that of a disk.
			Result = EvoStore::FResult();
			return;
		}
		if (FaceBytes.IsEmpty() && (Face.HasGlobe() || !Face.Animals.IsEmpty()))
		{
			if (Seen.Pixels)
			{
				Face.Picture = EvoFaceMaker::MakePicture(*Seen.Pixels, Seen.Width, Seen.Height);
			}
			FaceBytes = EvoPack::Pack(Face);
		}
		Result = EvoMomentFile::Write(Root, Path, Card, FaceBytes, Raw, Card.Bytes);
		if (Result && bProveWorld && !IsWorldTheSame())
		{
			EvoStore::Remove(Root, Path);
			Result.bDone = false;
			Result.Where = EEvoDiskStep::Check;
		}
		RawBytes = Raw.Num();
		WriteMs = 1000. * (FPlatformTime::Seconds() - Start);
	}

private:
	/**
	 * Off the game thread, where the engine writes its own saves: 15 ms there would be a late frame. The object was made for this job, the subsystem holds it, nobody else
	 * reads it, it loads nothing, and nothing is collected meanwhile. The engine promises none of this from one version to the next: Evolution.Sauvegardes.Disque compares
	 * the bytes with those of the game thread while the collector runs.
	 */
	bool SerialiseWorld()
	{
		if (!Save)
		{
			return false;
		}
		const FGCScopeGuard NothingIsCollected;
		const bool bWhole = UGameplayStatics::SaveGameToMemory(Save, Raw) && EvoMomentFile::IsWholeSave(Raw);
		if (!bWhole)
		{
			Raw.Reset();
			return false;
		}
		// Its genomes are given back here: on the game thread, the collector would take as long as a frame.
		Save->Simulation = FEvoSimulationSnapshot();
		Save->Journal.Empty();
		return true;
	}

	bool IsWorldTheSame() const
	{
		TArray<uint8> Again;
		return EvoMomentFile::ReadWorld(Path, Again) == EEvoReadResult::Read && Again == Raw;
	}
};

/** One world on its way back. */
struct UEvoPlanetSubsystem::FReading
{
	FString Path;
	UEvoSaveGame* Save = nullptr;
	std::atomic<float> Share{ 0.f };
	EEvoReadResult Result = EEvoReadResult::Missing;
	UE::Tasks::FTask Work;

	/** Part of the wait spent before the world itself is read. */
	static constexpr float ShareOfFile = 0.15f;

	/** Tells how far it is. */
	class FReader : public FMemoryReader
	{
	public:
		FReader(const TArray<uint8>& Bytes, std::atomic<float>& InShare) : FMemoryReader(Bytes, true), Share(InShare) {}
		virtual void Serialize(void* Data, int64 Num) override
		{
			constexpr int64 BytesBetweenTwoWords = 1 << 17;
			FMemoryReader::Serialize(Data, Num);
			if (Tell() >= Next)
			{
				Next = Tell() + BytesBetweenTwoWords;
				Share.store(ShareOfFile + (1.f - ShareOfFile) * static_cast<float>(static_cast<double>(Tell()) / FMath::Max<int64>(TotalSize(), 1)), std::memory_order_relaxed);
			}
		}

	private:
		std::atomic<float>& Share;
		int64 Next = 0;
	};

	/** On another thread; the object was made by the game thread, which holds it. */
	void Read()
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(Evo_ReadMoment);
		TArray<uint8> World;
		Result = EvoMomentFile::ReadWorld(Path, World);
		if (Result != EEvoReadResult::Read)
		{
			return;
		}
		Result = EEvoReadResult::Damaged;
		Share.store(ShareOfFile, std::memory_order_relaxed);
		// As UGameplayStatics::LoadGameFromMemory, but nothing here may be collected meanwhile, and a file cut short is noticed.
		FMemoryReader Header = UGameplayStatics::StripSaveGameHeader(World);
		if (Header.IsError())
		{
			return;
		}
		FReader Reader(World, Share);
		Reader.SetUEVer(Header.UEVer());
		Reader.SetLicenseeUEVer(Header.LicenseeUEVer());
		Reader.SetEngineVer(Header.EngineVer());
		Reader.SetCustomVersions(Header.GetCustomVersions());
		Reader.Seek(Header.Tell());
		const FGCScopeGuard NothingIsCollected;
		FObjectAndNameAsStringProxyArchive Archive(Reader, true);
		Save->Serialize(Archive);
		if (!Reader.IsError())
		{
			Result = EEvoReadResult::Read;
		}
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
	// Pictures are written on another thread, where no module can be loaded.
	FModuleManager::Get().LoadModule(TEXT("ImageWrapper"));
	ListOnDisk = MakeShared<FListOnDisk>();
	Reopen();
	bReady = true;
	if (FEvoProfile::IsPlayer())
	{
		// Another profile than the player's copies former saves only when it asks for it.
		ImportFormerSlots();
	}
}

void UEvoPlanetSubsystem::Deinitialize()
{
	bReady = false;
	Settle();
	if (ListOnDisk->bLate)
	{
		// The disk refused the last list: a last try, or a change the player saw would be forgotten.
		WriteList().Wait();
	}
	for (const EEvoReader Who : { EEvoReader::Loading, EEvoReader::Face, EEvoReader::Backdrop })
	{
		DropRead(Who);
	}
	FacesComing.Reset();
	Disk.Reset();
	Super::Deinitialize();
}

void UEvoPlanetSubsystem::Reopen()
{
	Settle();
	EvoStore::Revive();
	Faces.Reset();
	FacesComing.Reset();
	*ListOnDisk = FListOnDisk();
	TArray<uint8> List;
	EvoStore::ReadTwin(Root / TEXT("index"), ListOnDisk->Serial, List);
	if (Catalogue.Open(Root, List))
	{
		WriteList();
	}
	if (!GetDamaged().IsEmpty())
	{
		UE_LOG(LogEvolution, Display, TEXT("Planets: %d files cannot be read, they are left where they are"), GetDamaged().Num());
	}
}

void UEvoPlanetSubsystem::Tick(float DeltaTime)
{
	if (Writing && Writing->Work.IsCompleted())
	{
		FinishWriting();
	}
	for (const EEvoReader Who : { EEvoReader::Loading, EEvoReader::Face, EEvoReader::Backdrop })
	{
		if (GetReading(Who) == EEvoReading::Reading && Readers[int32(Who)].Job->Work.IsCompleted())
		{
			FinishReading(Who);
		}
	}
	for (auto It = FacesComing.CreateIterator(); It; ++It)
	{
		if (It.Value().IsCompleted())
		{
			Faces.Add(It.Key(), It.Value().GetResult());
			It.RemoveCurrent();
		}
	}

	const UEvoSimulation* Simulation = Watched.Get();
	if (!Simulation || !bLandmarks)
	{
		return;
	}
	Landmarks.NoteCold(*Simulation);
	if (Writing)
	{
		return;
	}
	if (const TOptional<FEvoLandmarks::FMark> Mark = Landmarks.Take(FPlatformTime::Seconds(), LandmarkEvery))
	{
		Keep(Simulation, Mark->Kind, Mark->Word, Mark->Sign);
	}
}

// ------------------------------------------------------------------------------------------------ What is there

const FEvoPlanetEntry* UEvoPlanetSubsystem::GetLast() const
{
	const TArray<const FEvoPlanetEntry*> All = GetPlanets();
	return All.IsEmpty() ? nullptr : All[0];
}

FText UEvoPlanetSubsystem::GetNameOfNow(const UEvoSimulation& Simulation) const
{
	if (const FEvoPlanetEntry* Entry = Watched.Get() == &Simulation ? GetCurrent() : nullptr)
	{
		return GetName(*Entry);
	}
	// Not kept yet: the name it will have in the list.
	FEvoPlanetEntry Now;
	Now.Seed = Simulation.GetSeed();
	Now.Setup = Simulation.GetSetup();
	Now.CreatedAt = FDateTime::UtcNow();
	Now.Id = MAX_uint32;
	return GetName(Now);
}

// ------------------------------------------------------------------------------------------------ Keeping

bool UEvoPlanetSubsystem::CanKeep(const UObject* WorldContextObject) const
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(WorldContextObject);
	return bReady && Simulation && Simulation->HasWorld() && Simulation->IsRunning() && Simulation->GetLevel() && !Simulation->GetLevel()->bIsBackgroundLevel
		&& !UEvoSimulationSubsystem::Get(WorldContextObject)->IsBackdrop();
}

double UEvoPlanetSubsystem::GetSinceKept() const
{
	return FPlatformTime::Seconds() - KeptAt;
}

bool UEvoPlanetSubsystem::TakeWarning()
{
	const bool bOut = bWarning;
	bWarning = false;
	return bOut;
}

bool UEvoPlanetSubsystem::TakeInterruption()
{
	const bool bOut = bInterrupted;
	bInterrupted = false;
	return bOut;
}

void UEvoPlanetSubsystem::Begin(const UObject* WorldContextObject, bool bSamePlanet, uint32 Home)
{
	Settle();
	if (Find(Home))
	{
		Current = Home;
	}
	else if (!bSamePlanet)
	{
		Current = 0;
	}
	CurrentMoment = 0;
	KeptAt = FPlatformTime::Seconds();
	bInterrupted = false;
	Watch(WorldContextObject);
}

void UEvoPlanetSubsystem::Resume(const UObject* WorldContextObject, uint32 Planet, int32 Number)
{
	Settle();
	Current = Planet;
	CurrentMoment = Number;
	KeptAt = FPlatformTime::Seconds();
	bInterrupted = false;
	if (FEvoPlanetEntry* Entry = Catalogue.FindMutable(Planet))
	{
		// Whoever goes back to an earlier day does not ask for the last one.
		bInterrupted = Catalogue.TakeInterruption(Planet) && Entry->GetNewest() && Entry->GetNewest()->Number == Number;
		Entry->PlayedAt = FDateTime::UtcNow();
		// Written now, while the disk writes: if this game cannot be kept as it is left, the next launch knows.
		Catalogue.SetPlayed(Planet);
		WriteList();
	}
	Watch(WorldContextObject);
}

void UEvoPlanetSubsystem::Watch(const UObject* WorldContextObject)
{
	UEvoSimulation* Simulation = UEvoSimulation::Get(WorldContextObject);
	if (Watched.Get() != Simulation && Watched.IsValid())
	{
		Watched->OnEventRecorded.RemoveDynamic(this, &ThisClass::HandleEvent);
	}
	Watched = Simulation;
	if (Simulation)
	{
		Simulation->OnEventRecorded.AddUniqueDynamic(this, &ThisClass::HandleEvent);
	}
	Landmarks.Reset();
}

void UEvoPlanetSubsystem::HandleEvent(const FEvoEvent& Event)
{
	if (const UEvoSimulation* Simulation = Watched.Get())
	{
		Landmarks.Note(*Simulation, Event);
	}
}

TSharedPtr<UEvoPlanetSubsystem::FJob> UEvoPlanetSubsystem::MakeJob(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word, FName Sign)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(WorldContextObject);
	const double Start = FPlatformTime::Seconds();
	TSharedPtr<FJob> Job = MakeShared<FJob>();
	Job->Save = Saves->Capture(WorldContextObject);
	if (!Job->Save)
	{
		return nullptr;
	}
	Held.Add(Job->Save);
	if (Current == 0)
	{
		Current = Catalogue.MakePlanetId();
	}
	const FEvoPlanetEntry* Planet = Find(Current);
	FEvoMomentCard& Card = Job->Card;
	Card.Planet = Current;
	Card.Number = Catalogue.TakeNumber(Current);
	Card.Kind = Kind;
	Card.Weight = EvoRetention::GetWeight(Kind);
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
	EvoFaceMaker::Take(WorldContextObject, *Simulation, Job->Face);
	if (Seen.Step == Simulation->GetStepCount() && Seen.Game == Simulation->GetSetup().GameId)
	{
		Job->Seen = Seen;
	}
	Job->Path = GetPath(Card.Planet, Card.Number);
	Job->CopyMs = 1000. * (FPlatformTime::Seconds() - Start);
	return Job;
}

bool UEvoPlanetSubsystem::Keep(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word, FName Sign)
{
	if (!CanKeep(WorldContextObject))
	{
		return false;
	}
	if (Writing && Waiting && Waiting->Card.Weight > EvoRetention::GetWeight(Kind))
	{
		// One waits already: the heavier of the two stays, the later one if they are worth the same.
		return true;
	}
	const TSharedPtr<FJob> Job = MakeJob(WorldContextObject, Kind, Word, Sign);
	if (!Job)
	{
		return false;
	}
	if (Writing)
	{
		if (Waiting)
		{
			Held.Remove(Waiting->Save);
		}
		Waiting = Job;
	}
	else
	{
		Launch(Job);
	}
	Saves->RecordGame(WorldContextObject);
	return true;
}

bool UEvoPlanetSubsystem::KeepNow(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word, FName Sign)
{
	Settle();
	if (!Keep(WorldContextObject, Kind, Word, Sign))
	{
		return false;
	}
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
	if (!Disk)
	{
		return;
	}
	while (Writing)
	{
		Writing->Work.Wait();
		FinishWriting();
	}
	Disk->WaitUntilEmpty();
}

void UEvoPlanetSubsystem::FinishWriting()
{
	const TSharedPtr<FJob> Done = MoveTemp(Writing);
	Writing.Reset();
	if (!Done->Result && Done->Result.bFull && !Done->bRoomMade && MakeRoom(*Done))
	{
		// No room left: what was kept by itself gives its place, once.
		Done->bRoomMade = true;
		Launch(Done);
		return;
	}
	Held.Remove(Done->Save);
	if (Done->Result)
	{
		HandleWritten(*Done);
	}
	else
	{
		HandleRefused(*Done);
	}
	if (Waiting)
	{
		const TSharedPtr<FJob> Next = MoveTemp(Waiting);
		Waiting.Reset();
		Launch(Next);
	}
}

void UEvoPlanetSubsystem::HandleRefused(FJob& Job)
{
	Keeping = EEvoKeeping::Refused;
	Refusal = DescribeRefusal(Job.Result);
	// Whoever asks for a moment is told on the spot; those that keep themselves are told once; the end of a game that closes is told at the next launch (TakeInterruption).
	const bool bNobodyAsked = Job.bOfNow && Job.Card.Weight <= EvoRetention::GetWeight(EEvoMomentKind::Born) && Job.Card.Kind != EEvoMomentKind::Left;
	if (bNobodyAsked && !bWarned)
	{
		bWarning = bWarned = true;
	}
	UE_LOG(LogEvolution, Display, TEXT("Planets: moment %06d of %08x not kept (step %d%s)"), Job.Card.Number, Job.Card.Planet, int32(Job.Result.Where), Job.Result.bFull ? TEXT(", disk full") : TEXT(""));
}

void UEvoPlanetSubsystem::HandleWritten(const FJob& Job)
{
	FEvoPlanetEntry& Planet = Catalogue.Add(Job.Card);
	const uint32 Id = Planet.Id;
	if (Job.bOfNow)
	{
		Planet.PlayedAt = FMath::Max(Planet.PlayedAt, Job.Card.SavedAt);
		// Kept as it is left: this game is whole. Otherwise it goes on, and its end is still to be written.
		Catalogue.SetPlayed(Job.Card.Kind == EEvoMomentKind::Left ? 0 : Id);
		if (Current == Id)
		{
			CurrentMoment = Job.Card.Number;
			KeptAt = FPlatformTime::Seconds();
		}
	}
	for (const int32 Number : EvoRetention::ChooseLeaving(Planet))
	{
		Retire(Id, Number);
	}
	WriteList();
	Keeping = EEvoKeeping::Kept;
	Refusal = FText::GetEmpty();
	bWarning = bWarned = false;
	UE_LOG(LogEvolution, Log, TEXT("Planets: moment %06d of %08x kept (%d animals, %.1f MB in %.1f; it held the game for %.1f ms, then took %.0f ms elsewhere)"), Job.Card.Number, Job.Card.Planet, Job.Card.Individuals,
		Job.RawBytes / 1048576., Job.Card.Bytes / 1048576., Job.CopyMs, Job.WriteMs);
}

FText UEvoPlanetSubsystem::DescribeRefusal(const EvoStore::FResult& Result)
{
	if (!Result.bFull)
	{
		return LOCTEXT("DiskRefuses", "The disk refuses to write.");
	}
	uint64 Total = 0;
	uint64 Free = 0;
	FPlatformMisc::GetDiskTotalAndFreeSpace(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Total, Free);
	return FText::Format(LOCTEXT("DiskFull", "The disk is full ({0} MB left)."), FText::AsNumber(int32(Free >> 20)));
}

UE::Tasks::TTask<EvoStore::FResult> UEvoPlanetSubsystem::WriteList()
{
	return Disk->Launch(TEXT("EvoIndex"), [Bytes = Catalogue.Pack(), Leaving = Catalogue.ListLeaving(), Folder = Root, List = ListOnDisk]()
	{
		// The list first, the files after: a game that stops in between still knows what must leave.
		const FString Stem = Folder / TEXT("index");
		EvoStore::FResult Listed = EvoStore::WriteTwin(Folder, Stem, List->Serial, Bytes);
		if (Listed || Listed.bFull)
		{
			for (const FString& One : Leaving)
			{
				EvoStore::Remove(Folder, Folder / One);
			}
		}
		if (!Listed && Listed.bFull)
		{
			// No room even for the list: what has just left makes some. Until it is written, the former one names files that are gone, and the next launch forgets them.
			Listed = EvoStore::WriteTwin(Folder, Stem, List->Serial, Bytes);
		}
		List->bLate = !Listed;
		if (!Listed)
		{
			UE_LOG(LogEvolution, Warning, TEXT("Planets: the list could not be written (step %d%s)"), int32(Listed.Where), Listed.bFull ? TEXT(", disk full") : TEXT(""));
		}
		return Listed;
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

bool UEvoPlanetSubsystem::ChangeNow(uint32 Id, TFunctionRef<void(FEvoPlanetEntry&)> Change)
{
	FEvoPlanetEntry* Planet = Catalogue.FindMutable(Id);
	if (!Planet || !Disk)
	{
		return false;
	}
	const FEvoPlanetEntry Before = *Planet;
	Change(*Planet);
	const EvoStore::FResult Written = WriteList().GetResult();
	Refusal = Written ? FText::GetEmpty() : DescribeRefusal(Written);
	if (!Written)
	{
		*Catalogue.FindMutable(Id) = Before;
	}
	return static_cast<bool>(Written);
}

void UEvoPlanetSubsystem::WriteAside(const FString& Name, TArray<uint8>&& Bytes)
{
	if (!Disk)
	{
		return;
	}
	Disk->Launch(TEXT("EvoAside"), [Bytes = MoveTemp(Bytes), Folder = Root, Name]()
	{
		uint32 Last = 0;
		if (!EvoStore::WriteTwin(Folder, Folder / Name, Last, Bytes))
		{
			UE_LOG(LogEvolution, Warning, TEXT("Planets: %s could not be written, its former copy stays"), *Name);
		}
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

bool UEvoPlanetSubsystem::MakeRoom(const FJob& Job)
{
	const TArray<EvoRetention::FPlace> Leaving = EvoRetention::ChooseForRoom(Catalogue.GetAll(), [&Job](int64 FreedBytes) { return EvoStore::HasRoom(Job.Path, Job.Card.Bytes - FreedBytes); });
	if (Leaving.IsEmpty())
	{
		return false;
	}
	for (const EvoRetention::FPlace& One : Leaving)
	{
		Retire(One.Planet, One.Number);
	}
	WriteList();
	return true;
}

void UEvoPlanetSubsystem::Retire(uint32 Planet, int32 Number)
{
	Catalogue.Retire(Planet, Number);
	Faces.Remove(FaceKey(Planet, Number));
}

// ------------------------------------------------------------------------------------------------ Coming back

UEvoSaveGame* UEvoPlanetSubsystem::Open(uint32 Planet, int32 Number, EEvoReadResult& Out)
{
	Settle();
	TArray<uint8> World;
	Out = EvoMomentFile::ReadWorld(GetPath(Planet, Number), World);
	if (Out != EEvoReadResult::Read)
	{
		return nullptr;
	}
	UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromMemory(World));
	return Saves->Check(Save, Out) ? Save : nullptr;
}

void UEvoPlanetSubsystem::Read(uint32 Planet, int32 Number, EEvoReader Who)
{
	DropRead(Who);
	FReaderSlot& Slot = Readers[int32(Who)];
	Slot.Job = MakeShared<FReading>();
	Slot.Job->Path = GetPath(Planet, Number);
	Slot.Job->Save = NewObject<UEvoSaveGame>(GetTransientPackage());
	Held.Add(Slot.Job->Save);
	Slot.State = EEvoReading::Reading;
	Slot.Job->Work = Disk->Launch(TEXT("EvoRead"), [Job = Slot.Job]() { Job->Read(); });
}

void UEvoPlanetSubsystem::FinishReading(EEvoReader Who)
{
	FReaderSlot& Slot = Readers[int32(Who)];
	if (Slot.Job->Result == EEvoReadResult::Read)
	{
		Saves->Check(Slot.Job->Save, Slot.Job->Result);
	}
	Slot.State = Slot.Job->Result == EEvoReadResult::Read ? EEvoReading::Ready : EEvoReading::Failed;
}

float UEvoPlanetSubsystem::GetReadingShare(EEvoReader Who) const
{
	const FReaderSlot& Slot = Readers[int32(Who)];
	if (!Slot.Job)
	{
		return 0.f;
	}
	return Slot.State == EEvoReading::Reading ? Slot.Job->Share.load(std::memory_order_relaxed) : 1.f;
}

UEvoSaveGame* UEvoPlanetSubsystem::TakeRead(EEvoReadResult& Out, EEvoReader Who)
{
	const FReaderSlot& Slot = Readers[int32(Who)];
	Out = Slot.Job ? Slot.Job->Result : EEvoReadResult::Missing;
	UEvoSaveGame* Save = GetReading(Who) == EEvoReading::Ready ? Slot.Job->Save : nullptr;
	DropRead(Who);
	return Save;
}

void UEvoPlanetSubsystem::DropRead(EEvoReader Who)
{
	FReaderSlot& Slot = Readers[int32(Who)];
	if (!Slot.Job)
	{
		return;
	}
	Slot.Job->Work.Wait();
	Held.Remove(Slot.Job->Save);
	Slot = FReaderSlot();
}

FText UEvoPlanetSubsystem::Describe(EEvoReadResult Result)
{
	switch (Result)
	{
	case EEvoReadResult::Read:
		return FText::GetEmpty();
	case EEvoReadResult::Missing:
		return LOCTEXT("ReadMissing", "This moment is no longer on the disk.");
	case EEvoReadResult::TooNew:
		return LOCTEXT("ReadTooNew", "This moment was kept by a later version of the game.");
	case EEvoReadResult::NoLevel:
		return LOCTEXT("ReadNoLevel", "The world this planet was made from no longer exists.");
	default:
		return LOCTEXT("ReadDamaged", "This moment is damaged: it cannot be read.");
	}
}

// ------------------------------------------------------------------------------------------------ What a planet looks like

TSharedPtr<const FEvoPlanetFace> UEvoPlanetSubsystem::GetFace(uint32 Planet, int32 Number)
{
	const uint64 Key = FaceKey(Planet, Number);
	if (const TSharedPtr<const FEvoPlanetFace>* Known = Faces.Find(Key))
	{
		return *Known;
	}
	if (Disk && !FacesComing.Contains(Key))
	{
		FacesComing.Add(Key, Disk->Launch(TEXT("EvoFace"), [Path = GetPath(Planet, Number)]() { return EvoMomentFile::ReadFace(Path); }));
	}
	return nullptr;
}

bool UEvoPlanetSubsystem::LacksFace(uint32 Planet, int32 Number) const
{
	const TSharedPtr<const FEvoPlanetFace>* Known = Faces.Find(FaceKey(Planet, Number));
	return Known && !Known->IsValid();
}

void UEvoPlanetSubsystem::GiveFace(uint32 Planet, int32 Number, FEvoPlanetFace&& Face)
{
	const TSharedRef<const FEvoPlanetFace> Kept = MakeShared<FEvoPlanetFace>(MoveTemp(Face));
	Faces.Add(FaceKey(Planet, Number), Kept);
	const FEvoPlanetEntry* Entry = Find(Planet);
	if (Disk && Entry && Entry->FindMoment(Number))
	{
		// Refused, it is only made again another time.
		Disk->Launch(TEXT("EvoGiveFace"), [Kept, Folder = Root, Path = GetPath(Planet, Number)]() { EvoMomentFile::WriteFaceBeside(Folder, Path, *Kept); }, UE::Tasks::ETaskPriority::BackgroundNormal);
	}
}

void UEvoPlanetSubsystem::SetPicture(const UObject* WorldContextObject, int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	Seen = FView();
	if (!CanKeep(WorldContextObject) || Pixels.Num() != Width * Height)
	{
		return;
	}
	const UEvoSimulation* Simulation = UEvoSimulation::Get(WorldContextObject);
	Seen.Step = Simulation->GetStepCount();
	Seen.Game = Simulation->GetSetup().GameId;
	Seen.Width = Width;
	Seen.Height = Height;
	Seen.Pixels = MakeShared<const TArray<FColor>>(Pixels);
}

// ------------------------------------------------------------------------------------------------ Tidying

bool UEvoPlanetSubsystem::NamePlanet(uint32 Id, const FString& Name)
{
	constexpr int32 LongestName = 32;
	return ChangeNow(Id, [&Name](FEvoPlanetEntry& Planet) { Planet.Name = Name.TrimStartAndEnd().Left(LongestName); });
}

bool UEvoPlanetSubsystem::Trash(uint32 Id)
{
	const FEvoPlanetEntry* Planet = Find(Id);
	return Planet && !Planet->IsTrashed() && ChangeNow(Id, [](FEvoPlanetEntry& Entry) { Entry.TrashedAt = FDateTime::UtcNow(); });
}

bool UEvoPlanetSubsystem::Restore(uint32 Id)
{
	const FEvoPlanetEntry* Planet = Find(Id);
	return Planet && Planet->IsTrashed() && ChangeNow(Id, [](FEvoPlanetEntry& Entry) { Entry.TrashedAt = FDateTime(); });
}

uint32 UEvoPlanetSubsystem::Copy(uint32 Id, int32 Number)
{
	Settle();
	const FEvoPlanetEntry* Planet = Find(Id);
	const FEvoMomentCard* Moment = Planet ? Planet->FindMoment(Number) : nullptr;
	TSharedPtr<FJob> Job = MakeShared<FJob>();
	if (!Moment || EvoMomentFile::ReadWorld(GetPath(Id, Number), Job->Raw) != EEvoReadResult::Read)
	{
		return 0;
	}
	if (const TSharedPtr<FEvoPlanetFace> Face = EvoMomentFile::ReadFace(GetPath(Id, Number)))
	{
		Job->FaceBytes = EvoPack::Pack(*Face);
	}
	Job->bOfNow = false;
	Job->Card = *Moment;
	Job->Card.PlanetName = FText::Format(LOCTEXT("CopyName", "{0}, copy"), GetName(*Planet)).ToString();
	Job->Card.Planet = Catalogue.MakePlanetId();
	Job->Card.Number = Catalogue.TakeNumber(Job->Card.Planet);
	Job->Path = GetPath(Job->Card.Planet, Job->Card.Number);
	Launch(Job);
	Settle();
	return Job->Result ? Job->Card.Planet : 0;
}

// ------------------------------------------------------------------------------------------------ The saves of the former versions

bool UEvoPlanetSubsystem::Import(const FString& File, const FString& Slot, FString* OutWhy)
{
	auto Refuse = [OutWhy](const TCHAR* Why)
	{
		if (OutWhy)
		{
			*OutWhy = Why;
		}
		return false;
	};
	Settle();
	const int64 Size = IFileManager::Get().FileSize(*File);
	const FDateTime WrittenAt = IFileManager::Get().GetTimeStamp(*File);
	if (Size <= 0)
	{
		return Refuse(TEXT("no such file"));
	}
	if (Catalogue.IsImported(Slot, Size, WrittenAt))
	{
		return Refuse(TEXT("already copied"));
	}
	TArray<uint8> Bytes;
	if (!EvoStore::Read(File, Bytes))
	{
		return Refuse(TEXT("it cannot be read"));
	}
	if (!EvoMomentFile::IsWholeSave(Bytes))
	{
		return Refuse(TEXT("it is cut"));
	}
	const uint32 Print = EvoStore::Print(Bytes);
	if (FEvoSlotImport* Same = Catalogue.FindImport(Slot, Print))
	{
		// The same world under another date: known at once the next time.
		Same->Bytes = Size;
		Same->WrittenAt = WrittenAt;
		WriteList();
		return Refuse(TEXT("already copied"));
	}
	const UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
	EEvoReadResult Read = EEvoReadResult::Damaged;
	if (!Saves->Check(Save, Read))
	{
		return Refuse(Read == EEvoReadResult::TooNew ? TEXT("it was written by a later version") : Read == EEvoReadResult::NoLevel ? TEXT("its level no longer exists") : TEXT("it is not a world"));
	}

	TSharedPtr<FJob> Job = MakeShared<FJob>();
	Job->bOfNow = false;
	Job->bProveWorld = true;
	Job->Card = EvoFormerSlots::MakeCard(*Save, Slot, Print, WrittenAt);
	const FEvoPlanetEntry* Own = Catalogue.FindSamePlanet(Job->Card);
	Job->Card.Planet = Own ? Own->Id : Catalogue.MakePlanetId();
	Job->Card.Number = Catalogue.TakeNumber(Job->Card.Planet);
	Job->Path = GetPath(Job->Card.Planet, Job->Card.Number);
	Job->Raw = MoveTemp(Bytes);
	Launch(Job);
	Settle();
	if (!Job->Result)
	{
		return Refuse(TEXT("it could not be written"));
	}
	Catalogue.AddImport({ Slot, Size, WrittenAt, Print, Job->Card.Planet });
	WriteList();
	return true;
}

int32 UEvoPlanetSubsystem::ImportFormerSlots()
{
	int32 Copied = 0;
	uint32 Last = 0;
	FDateTime Newest;
	for (const FString& Slot : EvoFormerSlots::List())
	{
		const FString File = EvoFormerSlots::GetPath(Slot);
		FString Why;
		if (!IFileManager::Get().FileExists(*File))
		{
			continue;
		}
		if (!Import(File, Slot, &Why))
		{
			UE_LOG(LogEvolution, Log, TEXT("Planets: %s not copied: %s"), *Slot, *Why);
			continue;
		}
		++Copied;
		Last = Catalogue.FindImportedPlanet(Slot);
		const FEvoPlanetEntry* Planet = Find(Last);
		if (Planet)
		{
			Newest = FMath::Max(Newest, Planet->PlayedAt);
		}
		UE_LOG(LogEvolution, Display, TEXT("Planets: %s copied as a moment of %s; the file itself is left as it is"), *Slot, Planet ? *GetName(*Planet).ToString() : TEXT("?"));
	}
	if (FEvoPlanetEntry* Planet = Catalogue.FindMutable(Last))
	{
		// The one "Resume" would have opened is the planet played last.
		Planet->PlayedAt = Newest + FTimespan::FromSeconds(1);
		WriteList();
	}
	Settle();
	return Copied;
}

#undef LOCTEXT_NAMESPACE
