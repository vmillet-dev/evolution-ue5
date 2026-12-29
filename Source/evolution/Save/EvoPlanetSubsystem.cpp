// Evolution — the planets of the player.

#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoPack.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Core/EvoProfile.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Planet/EvoGlobePainter.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Narrative/EvoStory.h"
#include "Narrative/EvoNames.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Compression.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "UObject/GarbageCollection.h"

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

	/** A picture of the world, small enough for a file: the mean of the pixels each of its own covers. */
	static TArray<uint8> Shrink(const TArray<FColor>& Pixels, int32 Width, int32 Height)
	{
		constexpr int32 Widest = 1600;
		const int32 W = FMath::Min(Width, Widest), H = FMath::Max(1, FMath::RoundToInt(float(Height) * W / FMath::Max(Width, 1)));
		if (Pixels.Num() != Width * Height || W < 16) { return TArray<uint8>(); }
		TArray<FColor> Small;
		Small.SetNumUninitialized(W * H);
		for (int32 Y = 0; Y < H; ++Y)
		{
			const int32 Y0 = int64(Y) * Height / H, Y1 = FMath::Max<int32>(Y0 + 1, int64(Y + 1) * Height / H);
			for (int32 X = 0; X < W; ++X)
			{
				const int32 X0 = int64(X) * Width / W, X1 = FMath::Max<int32>(X0 + 1, int64(X + 1) * Width / W);
				int32 R = 0, G = 0, B = 0, N = 0;
				for (int32 V = Y0; V < Y1; ++V) { for (int32 U = X0; U < X1; ++U) { const FColor& C = Pixels[V * Width + U]; R += C.R; G += C.G; B += C.B; ++N; } }
				Small[Y * W + X] = FColor(uint8(R / N), uint8(G / N), uint8(B / N), 255);
			}
		}
		TArray64<uint8> Out;
		if (!FImageUtils::CompressImage(Out, TEXT("jpg"), FImageView(Small.GetData(), W, H), 85)) { return TArray<uint8>(); }
		return TArray<uint8>(Out);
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
	FCost Cost;
	/** Of the game being played (an import and a copy are not). */
	bool bOfNow = true;
	/** Room was made for it once already. */
	bool bAgain = false;

	/** On another thread: nothing of the subsystem is read here. */
	void Write(const FString& Root)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(Evo_WriteMoment);
		double Clock = FPlatformTime::Seconds();
		auto Lap = [&Clock]() { const double Now = FPlatformTime::Seconds(), Ms = 1000. * (Now - Clock); Clock = Now; return Ms; };
		if (Raw.IsEmpty() && Save)
		{
			// Off the game thread, where the engine writes its own saves: 15 ms there would be a late frame. The object is made for this job and held by
			// the subsystem, nobody else reads it, and nothing is collected while it is written.
			const FGCScopeGuard Hold;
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
		if (FaceBytes.IsEmpty() && (Face.HasGlobe() || !Face.Animals.IsEmpty()))
		{
			if (Seen.Pixels) { Face.Picture = EvoPlanetFile::Shrink(*Seen.Pixels, Seen.Width, Seen.Height); }
			FaceBytes = EvoPack::Pack(Face);
		}
		Head.FaceSize = FaceBytes.Num();
		Head.FacePrint = EvoStore::Print(FaceBytes);
		Head.WorldSize = Raw.Num();
		Head.WorldPrint = EvoStore::Print(Raw);
		Head.PackedSize = Packed.Num();
		Head.PackedPrint = EvoStore::Print(Packed);
		Head.HeadPrint = EvoPlanetFile::PrintOf(Head);
		Cost.PackMs = Lap();
		const TConstArrayView<uint8> Blocks[] = { TConstArrayView<uint8>(reinterpret_cast<const uint8*>(&Head), sizeof(Head)), CardBytes, FaceBytes, Packed };
		Result = Raw.IsEmpty() ? EvoStore::FResult() : EvoStore::WriteNew(Root, Path, Blocks);
		Card.Bytes = int64(sizeof(Head)) + CardBytes.Num() + FaceBytes.Num() + Packed.Num();
		Cost.WriteMs = Lap();
		Cost.Raw = Raw.Num();
		Cost.Written = Card.Bytes;
	}
};

struct UEvoPlanetSubsystem::FReading
{
	FString Path;
	UEvoSaveGame* Save = nullptr;
	std::atomic<float> Share{ 0.f };
	EEvoReadResult Result = EEvoReadResult::Missing;
	UE::Tasks::FTask Work;

	/** Tells how far it is. */
	class FReader : public FMemoryReader
	{
	public:
		FReader(const TArray<uint8>& Bytes, std::atomic<float>& InShare) : FMemoryReader(Bytes, true), Share(InShare) {}
		virtual void Serialize(void* Data, int64 Num) override
		{
			FMemoryReader::Serialize(Data, Num);
			if (Tell() >= Next) { Next = Tell() + (1 << 17); Share.store(0.15f + 0.85f * float(double(Tell()) / double(FMath::Max<int64>(TotalSize(), 1))), std::memory_order_relaxed); }
		}
	private:
		std::atomic<float>& Share;
		int64 Next = 0;
	};

	/** On another thread; the object was made by the game thread, which holds it. */
	void Read()
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(Evo_ReadMoment);
		TArray<uint8> All, World;
		if (!EvoStore::Read(Path, All)) { return; }
		Result = EEvoReadResult::Damaged;
		Share.store(0.05f, std::memory_order_relaxed);
		if (!EvoPlanetFile::ReadWorld(All, World)) { return; }
		All.Empty();
		Share.store(0.15f, std::memory_order_relaxed);
		// As UGameplayStatics::LoadGameFromMemory, but nothing here may be collected meanwhile, and a file cut short is noticed.
		FMemoryReader Header = UGameplayStatics::StripSaveGameHeader(World);
		if (Header.IsError()) { return; }
		FReader Reader(World, Share);
		Reader.SetUEVer(Header.UEVer());
		Reader.SetLicenseeUEVer(Header.LicenseeUEVer());
		Reader.SetEngineVer(Header.EngineVer());
		Reader.SetCustomVersions(Header.GetCustomVersions());
		Reader.Seek(Header.Tell());
		FGCScopeGuard Hold;
		FObjectAndNameAsStringProxyArchive Archive(Reader, true);
		Save->Serialize(Archive);
		if (!Reader.IsError()) { Result = EEvoReadResult::Read; }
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
	// A scripted run starts from nothing. Another profile than the player's copies former saves only when it asks for it.
	if (UEvoProjectSettings::IsScriptedRun()) { FEvoProfile::RemoveFolder(TEXT("Planets")); }
	Reopen();
	bReady = true;
	if (FEvoProfile::IsPlayer()) { ImportFormerSlots(); }
}

void UEvoPlanetSubsystem::Deinitialize()
{
	bReady = false;
	Settle();
	// The disk refused the last list: a last try, or a change the player saw would be forgotten.
	if (ListOnDisk->bLate) { WriteIndex().Wait(); }
	for (const EEvoReader Who : { EEvoReader::Loading, EEvoReader::Face, EEvoReader::Backdrop }) { DropRead(Who); }
	FacesComing.Reset();
	if (UEvoProjectSettings::IsScriptedRun()) { FEvoProfile::RemoveFolder(TEXT("Planets")); }
	Disk.Reset();
	Super::Deinitialize();
}

void UEvoPlanetSubsystem::Reopen()
{
	Settle();
	EvoStore::Revive();
	Faces.Reset();
	FacesComing.Reset();
	Index = FEvoPlanetIndex();
	Greatest.Reset();
	Damaged.Reset();
	*ListOnDisk = FListOnDisk();
	TArray<uint8> Bytes;
	if (EvoStore::ReadTwin(Root / TEXT("index"), ListOnDisk->Serial, Bytes) && !EvoPack::Unpack(Bytes, Index)) { Index = FEvoPlanetIndex(); }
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
			for (const FEvoMomentCard& M : Planet.Moments) { Retire(Planet.Id, M.Number); }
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

	for (const EEvoReader Who : { EEvoReader::Loading, EEvoReader::Face, EEvoReader::Backdrop }) { if (GetReading(Who) == EEvoReading::Reading && Readers[int32(Who)].Job->Work.IsCompleted()) { FinishReading(Who); } }
	for (auto It = FacesComing.CreateIterator(); It; ++It)
	{
		if (It.Value().IsCompleted()) { Faces.Add(It.Key(), It.Value().GetResult()); It.RemoveCurrent(); }
	}

	// ---- Landmarks: outside of a step of the simulation, one a minute at most
	const UEvoSimulation* Simulation = Watched.Get();
	if (!Simulation || (!FEvoProfile::IsPlayer() && !bLandmarksInTests)) { return; }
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

FText UEvoPlanetSubsystem::GetNameOfNow(const UEvoSimulation& Simulation) const
{
	const FEvoPlanetEntry* Entry = Watched.Get() == &Simulation ? GetCurrent() : nullptr;
	if (Entry) { return GetName(*Entry); }
	// Not kept yet: the name it will have in the list.
	FEvoPlanetEntry Now;
	Now.Seed = Simulation.GetSeed();
	Now.Setup = Simulation.GetSetup();
	Now.CreatedAt = FDateTime::UtcNow();
	Now.Id = MAX_uint32;
	return GetName(Now);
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
	const UEvoSimulation* Simulation = UEvoSimulation::Get(WorldContextObject);
	return bReady && Simulation && Simulation->HasWorld() && Simulation->IsRunning() && Simulation->GetLevel() && !Simulation->GetLevel()->bIsBackgroundLevel && !UEvoSimulationSubsystem::Get(WorldContextObject)->IsBackdrop();
}

double UEvoPlanetSubsystem::GetSinceKept() const { return FPlatformTime::Seconds() - KeptAt; }

void UEvoPlanetSubsystem::Begin(const UObject* WorldContextObject, bool bSamePlanet, uint32 Home)
{
	Settle();
	if (Find(Home)) { Current = Home; }
	else if (!bSamePlanet) { Current = 0; }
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
	UEvoSimulation* Simulation = UEvoSimulation::Get(WorldContextObject);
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
	const UEvoSimulation* Simulation = Watched.Get();
	if (!Simulation || Event.Importance == EEvoEventImportance::Minor) { return; }
	FMark New;
	if (Event.Type == EEvoEventType::Speciation)
	{
		const FEvoSpecies* Born = Simulation->FindSpecies(Event.GetSpecies(EEvoEventRole::Subject));
		if (!Born) { return; }
		New = { EEvoMomentKind::Born, FText::Format(LOCTEXT("TheSpecies", "The {0}"), Born->Name), TEXT("Research") };
	}
	else if (Event.Type == EEvoEventType::HistoricFirst)
	{
		const UEvoChronicleDefinition* Definition = Simulation->GetChronicleDefinition();
		const FEvoFirstDefinition* First = Definition ? Definition->FindFirst(Event.Cause.Source) : nullptr;
		New = { EEvoMomentKind::First, Event.Cause.SourceName, First && !First->Sign.IsNone() ? First->Sign : FName(TEXT("Star")) };
	}
	else if (Event.Type == EEvoEventType::Era) { New = { EEvoMomentKind::Era, Event.Cause.SourceName, TEXT("Sun") }; }
	else { return; }
	if (!Mark.IsSet() || EvoPlanetFile::WeightOf(New.Kind) >= EvoPlanetFile::WeightOf(Mark->Kind)) { Mark = New; }
}

TSharedPtr<UEvoPlanetSubsystem::FJob> UEvoPlanetSubsystem::MakeJob(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word, FName Sign)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(WorldContextObject);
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
	MakeFace(WorldContextObject, *Simulation, Job->Face);
	if (Seen.Step == Simulation->GetStepCount() && Seen.Game == Simulation->GetSetup().GameId) { Job->Seen = Seen; }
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
		if (Job.Result.bFull && !Job.bAgain && MakeRoom(Job)) { Job.bAgain = true; Keeping = EEvoKeeping::Writing; return; }
		Held.Remove(Job.Save);
		Keeping = EEvoKeeping::Refused;
		// Whoever asks for a moment is told on the spot; those that keep themselves are told once.
		if (Job.bOfNow && !bWarned && Job.Card.Weight <= EvoPlanetFile::WeightOf(EEvoMomentKind::Born) && Job.Card.Kind != EEvoMomentKind::Left) { bWarning = bWarned = true; }
		Refusal = DescribeRefusal(Job.Result);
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

FText UEvoPlanetSubsystem::DescribeRefusal(const EvoStore::FResult& Result)
{
	if (!Result.bFull) { return LOCTEXT("DiskRefuses", "The disk refuses to write."); }
	uint64 Total = 0, Free = 0;
	FPlatformMisc::GetDiskTotalAndFreeSpace(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Total, Free);
	return FText::Format(LOCTEXT("DiskFull", "The disk is full ({0} MB left)."), FText::AsNumber(int32(Free >> 20)));
}

UE::Tasks::TTask<EvoStore::FResult> UEvoPlanetSubsystem::WriteIndex()
{
	// Gone since the last time: no longer named.
	Index.ToRemove.RemoveAll([this](const FString& One) { return !IFileManager::Get().FileExists(*(Root / One)); });
	return Disk->Launch(TEXT("EvoIndex"), [Bytes = EvoPack::Pack(Index), Leaving = Index.ToRemove, Folder = Root, List = ListOnDisk]()
	{
		// The list first, the files after: a game that stops in between still knows what must leave.
		EvoStore::FResult Listed = EvoStore::WriteTwin(Folder, Folder / TEXT("index"), List->Serial, Bytes);
		if (Listed || Listed.bFull) { for (const FString& One : Leaving) { EvoStore::Remove(Folder, Folder / One); } }
		// No room even for the list: what has just left makes some. Until it is written, the former one names files that are gone, and Repair forgets them.
		if (!Listed && Listed.bFull) { Listed = EvoStore::WriteTwin(Folder, Folder / TEXT("index"), List->Serial, Bytes); }
		List->bLate = !Listed;
		if (!Listed) { UE_LOG(LogEvolution, Warning, TEXT("Planets: the list could not be written (step %d%s)"), int32(Listed.Where), Listed.bFull ? TEXT(", disk full") : TEXT("")); }
		return Listed;
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

bool UEvoPlanetSubsystem::ChangeNow(uint32 Id, TFunctionRef<void(FEvoPlanetEntry&)> Change)
{
	FEvoPlanetEntry* Planet = FindMutable(Id);
	if (!Planet || !Disk) { return false; }
	const FEvoPlanetEntry Before = *Planet;
	Change(*Planet);
	const EvoStore::FResult Written = WriteIndex().GetResult();
	Refusal = Written ? FText::GetEmpty() : DescribeRefusal(Written);
	if (!Written) { *FindMutable(Id) = Before; }
	return bool(Written);
}

void UEvoPlanetSubsystem::WriteAside(const FString& Name, TArray<uint8>&& Bytes)
{
	if (!Disk) { return; }
	Disk->Launch(TEXT("EvoAside"), [Bytes = MoveTemp(Bytes), Folder = Root, Name]() { uint32 Last = 0; EvoStore::WriteTwin(Folder, Folder / Name, Last, Bytes); }, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void UEvoPlanetSubsystem::Thin(FEvoPlanetEntry& Planet)
{
	TArray<FEvoMomentCard>& Moments = Planet.Moments;
	auto Leave = [&](int32 At) { Retire(Planet.Id, Moments[At].Number); Moments.RemoveAt(At); };
	// Those kept by themselves follow one another.
	auto Turns = [](const FEvoMomentCard& M) { return M.Weight <= 1; };
	int32 Turning = 0;
	for (const FEvoMomentCard& M : Moments) { Turning += Turns(M); }
	for (; Turning > MaxTurning; --Turning)
	{
		// While time is stopped, or once nothing lives any more, the same world is kept again and again: it takes the place of the one before, never that of an earlier day.
		const FEvoMomentCard& New = Moments.Last();
		const int32 Same = !Turns(New) ? INDEX_NONE : Moments.IndexOfByPredicate([&](const FEvoMomentCard& M)
		{
			return M.Number != New.Number && Turns(M) && M.Setup.GameId == New.Setup.GameId && (M.Seconds == New.Seconds || (M.Individuals == 0 && New.Individuals == 0));
		});
		Leave(Same != INDEX_NONE ? Same : Moments.IndexOfByPredicate(Turns));
	}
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

bool UEvoPlanetSubsystem::MakeRoom(const FJob& Job)
{
	// The oldest moments kept by themselves, of any planet, as long as another one remains there: as many as it takes, or none. Nothing is lost for a moment that would be refused all the same.
	struct FOld { uint32 Planet; int32 Number; int64 Bytes; FDateTime SavedAt; };
	TArray<FOld> Old;
	for (const FEvoPlanetEntry& P : Index.Planets)
	{
		for (int32 I = 0; I < P.Moments.Num() - 1; ++I) { if (const FEvoMomentCard& M = P.Moments[I]; M.Weight <= 1) { Old.Add({ P.Id, M.Number, M.Bytes, M.SavedAt }); } }
	}
	Old.StableSort([](const FOld& A, const FOld& B) { return A.SavedAt < B.SavedAt; });
	int32 Num = 0;
	for (int64 Needed = Job.Card.Bytes; Num == 0 || !EvoStore::HasRoom(Job.Path, Needed); ++Num)
	{
		if (Num == Old.Num()) { return false; }
		Needed -= Old[Num].Bytes;
	}
	for (int32 I = 0; I < Num; ++I)
	{
		Retire(Old[I].Planet, Old[I].Number);
		FindMutable(Old[I].Planet)->Moments.RemoveAll([&](const FEvoMomentCard& M) { return M.Number == Old[I].Number; });
	}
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
	if (Slot.Job->Result == EEvoReadResult::Read) { Saves->Check(Slot.Job->Save, Slot.Job->Result); }
	Slot.State = Slot.Job->Result == EEvoReadResult::Read ? EEvoReading::Ready : EEvoReading::Failed;
}

float UEvoPlanetSubsystem::GetReadingShare(EEvoReader Who) const
{
	const FReaderSlot& Slot = Readers[int32(Who)];
	return !Slot.Job ? 0.f : Slot.State == EEvoReading::Reading ? Slot.Job->Share.load(std::memory_order_relaxed) : 1.f;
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
	if (!Slot.Job) { return; }
	Slot.Job->Work.Wait();
	Held.Remove(Slot.Job->Save);
	Slot = FReaderSlot();
}

// ------------------------------------------------------------------------------------------------ What a planet looks like

TSharedPtr<FEvoPlanetFace> UEvoPlanetSubsystem::ReadFace(const FString& Path)
{
	TArray<uint8> Bytes;
	FHead Head;
	TSharedPtr<FEvoPlanetFace> Out = MakeShared<FEvoPlanetFace>();
	if (!EvoStore::ReadHead(Path, sizeof(FHead), Bytes) || !EvoPlanetFile::ReadHead(Bytes, Head)) { return nullptr; }
	if (Head.FaceSize > 0 && Head.FaceSize < (1u << 26))
	{
		const int64 From = int64(sizeof(FHead)) + Head.CardSize;
		if (!EvoStore::ReadHead(Path, From + Head.FaceSize, Bytes) || Bytes.Num() != From + Head.FaceSize) { return nullptr; }
		const TArray<uint8> Face(Bytes.GetData() + From, Head.FaceSize);
		return EvoStore::Print(Face) == Head.FacePrint && EvoPack::Unpack(Face, *Out) ? Out : nullptr;
	}
	// A save of the former versions was copied byte for byte: its face was made afterwards, in a file beside.
	if (!EvoStore::Read(FPaths::ChangeExtension(Path, TEXT("face")), Bytes) || Bytes.Num() < 8) { return nullptr; }
	uint32 Print = 0;
	FMemory::Memcpy(&Print, Bytes.GetData(), sizeof(Print));
	const TArray<uint8> Face(Bytes.GetData() + sizeof(Print), Bytes.Num() - int32(sizeof(Print)));
	return EvoStore::Print(Face) == Print && EvoPack::Unpack(Face, *Out) ? Out : nullptr;
}

TSharedPtr<const FEvoPlanetFace> UEvoPlanetSubsystem::GetFace(uint32 Planet, int32 Number)
{
	const uint64 Key = FaceKey(Planet, Number);
	if (const TSharedPtr<const FEvoPlanetFace>* Known = Faces.Find(Key)) { return *Known; }
	if (Disk && !FacesComing.Contains(Key)) { FacesComing.Add(Key, Disk->Launch(TEXT("EvoFace"), [Path = GetPath(Planet, Number)]() { return ReadFace(Path); })); }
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
	if (!Disk || !Entry || !Entry->FindMoment(Number)) { return; }
	Disk->Launch(TEXT("EvoGiveFace"), [Kept, Folder = Root, Path = FPaths::ChangeExtension(GetPath(Planet, Number), TEXT("face"))]()
	{
		const TArray<uint8> Bytes = EvoPack::Pack(*Kept);
		const uint32 Print = EvoStore::Print(Bytes);
		const TConstArrayView<uint8> Blocks[] = { TConstArrayView<uint8>(reinterpret_cast<const uint8*>(&Print), sizeof(Print)), Bytes };
		EvoStore::WriteNew(Folder, Path, Blocks);
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void UEvoPlanetSubsystem::Retire(uint32 Planet, int32 Number)
{
	const FString File = FString::Printf(TEXT("%08x/%06d."), Planet, Number);
	Index.ToRemove.Add(File + TEXT("evo"));
	if (IFileManager::Get().FileExists(*(Root / File + TEXT("face")))) { Index.ToRemove.Add(File + TEXT("face")); }
	Faces.Remove(FaceKey(Planet, Number));
}

void UEvoPlanetSubsystem::SetPicture(const UObject* WorldContextObject, int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(WorldContextObject);
	Seen = FView();
	if (!CanKeep(WorldContextObject) || Pixels.Num() != Width * Height) { return; }
	Seen.Step = Simulation->GetStepCount();
	Seen.Game = Simulation->GetSetup().GameId;
	Seen.Width = Width;
	Seen.Height = Height;
	Seen.Pixels = MakeShared<const TArray<FColor>>(Pixels);
}

void UEvoPlanetSubsystem::ReadWorld(const UEvoSimulation& Simulation, const UEvoCreatureRendererComponent* Renderer, FEvoPlanetFace& Out)
{
	Out.Lines = EvoStory::Tell(Simulation);
	for (const FEvoFirstRecord& First : Simulation.GetChronicle().Firsts) { Out.Firsts.Add(First.Id); }
	const UEvoGenomeConfig* Config = Simulation.GetGenomeConfig();
	if (!Config) { return; }
	Out.GeneLayout = Config->MakeGeneLayout();
	Out.ModuleLayout = Config->MakeModuleLayout();
	TMap<int32, int32> Living;
	for (const FEvoCreature& C : Simulation.GetCreatures()) { if (C.bAlive) { ++Living.FindOrAdd(C.SpeciesId); } }
	Living.ValueStableSort([](int32 A, int32 B) { return A > B; });
	for (const TPair<int32, int32>& One : Living)
	{
		const FEvoSpecies* S = Simulation.FindSpecies(One.Key);
		if (!S || Out.Animals.Num() >= 5) { continue; }
		FEvoFaceAnimal& Animal = Out.Animals.AddDefaulted_GetRef();
		Animal.Species = S->Name;
		Animal.Archetype = S->ArchetypeId;
		Animal.Living = One.Value;
		// The one its portrait shows; in a world nobody sees, the first of its living.
		const FEvoCreature* Model = Renderer ? Renderer->ChooseModel(*S) : Simulation.GetCreatures().FindByPredicate([S](const FEvoCreature& C) { return C.bAlive && C.SpeciesId == S->Id; });
		Animal.Genome = Model ? Model->Genome : S->TypeSpecimen.Genome;
	}
}

void UEvoPlanetSubsystem::MakeFace(const UObject* WorldContextObject, const UEvoSimulation& Simulation, FEvoPlanetFace& Out) const
{
	UWorld* World = WorldContextObject->GetWorld();
	const TActorIterator<AEvoPlanet> Planet(World);
	FEvoGlobeSource Source;
	if (Planet && FEvoGlobePainter::Read(Simulation, **Planet, FEvoGlobePainter::GetWoods(), Source)) { Out.SetGlobe(Source); }
	ReadWorld(Simulation, Planet ? Planet->GetCreatureRenderer() : nullptr, Out);
	const APlayerController* Player = World->GetFirstPlayerController();
	if (const AEvoOrbitCameraPawn* Camera = Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr)
	{
		const AEvoOrbitCameraPawn::FPlace Place = Camera->GetPlace();
		Out.View = Place.Orientation;
		Out.ViewAltitude = Place.Altitude;
	}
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

bool UEvoPlanetSubsystem::NamePlanet(uint32 Id, const FString& Name)
{
	return ChangeNow(Id, [&Name](FEvoPlanetEntry& Planet) { Planet.Name = Name.TrimStartAndEnd().Left(32); });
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
	TArray<uint8> All;
	TSharedPtr<FJob> Job = MakeShared<FJob>();
	if (!Moment || !EvoStore::Read(GetPath(Id, Number), All) || !EvoPlanetFile::ReadWorld(All, Job->Raw)) { return 0; }
	if (const TSharedPtr<FEvoPlanetFace> Face = ReadFace(GetPath(Id, Number))) { Job->FaceBytes = EvoPack::Pack(*Face); }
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
