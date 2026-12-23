// Evolution — breakdowns of the disk, former saves, moments that come and go (test folders of scripted runs only).

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Core/EvoGameInstance.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoPack.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UObjectGlobals.h"

namespace EvoPlanetTests
{
	struct FRig
	{
		UWorld* World = nullptr;
		UEvoSimulationSubsystem* Sim = nullptr;
		UEvoPlanetSubsystem* Planets = nullptr;
		UEvoSaveSubsystem* Saves = nullptr;
		bool bOK = true;

		void Check(bool bGood, const FString& What) { if (!bGood) { bOK = false; UE_LOG(LogEvolution, Warning, TEXT("  planets: %s"), *What); } }

		void Start(int32 Seed)
		{
			static int64 Ids = 900000;
			FEvoGameSetup Setup;
			Setup.Seed = Seed;
			Setup.GameId = Ids++;
			UEvoLevelDefinition* Level = UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous();
			Sim->StartGame(Level, Setup);
			UEvoPowerSubsystem::Get(World)->InitializeForLevel(Level);
			UEvoObjectiveSubsystem::Get(World)->StartLevel(Level);
			Planets->Begin(World, false);
			Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
		}

		/** The world of a moment, put on the planet: its checksum (0: it could not be read). */
		uint32 Load(uint32 Planet, int32 Number)
		{
			EEvoReadResult Result = EEvoReadResult::Missing;
			const UEvoSaveGame* Save = Planets->Open(Planet, Number, Result);
			return Save && Saves->Restore(World, *Save) ? Sim->ComputeStateChecksum() : 0;
		}

		TArray<FString> Files(const TCHAR* Pattern) const
		{
			TArray<FString> Out;
			IFileManager::Get().FindFilesRecursive(Out, *Planets->GetRoot(), Pattern, true, false);
			return Out;
		}

		/** Every moment has its file, every file its moment, no draft anywhere. */
		void Tidy(const FString& When)
		{
			int32 Moments = 0;
			for (const bool bTrashed : { false, true })
			{
				for (const FEvoPlanetEntry* P : Planets->GetPlanets(bTrashed))
				{
					for (const FEvoMomentCard& M : P->Moments) { ++Moments; Check(IFileManager::Get().FileExists(*Planets->GetPath(P->Id, M.Number)), When + TEXT(": a moment without its file")); }
				}
			}
			int32 Kept = 0;
			for (const FString& File : Files(TEXT("*.evo"))) { Kept += FPaths::GetBaseFilename(File).IsNumeric(); }
			Check(Kept == Moments + Planets->GetDamaged().Num(), FString::Printf(TEXT("%s: %d files for %d moments"), *When, Kept, Moments));
			Check(Files(TEXT("*.tmp")).IsEmpty(), When + TEXT(": a draft is left"));
		}
	};

	static const TCHAR* StepNames[] = { TEXT("open"), TEXT("write"), TEXT("flush"), TEXT("check"), TEXT("rename"), TEXT("index"), TEXT("remove") };

	static void Break(EEvoDiskStep Step, EEvoDiskFault How, int64 From = 0)
	{
		EvoStore::Fault = [Step, How, From](EEvoDiskStep At, const FString&, int64 Bytes) { return At == Step && Bytes >= From ? How : EEvoDiskFault::None; };
	}
	static void Mend() { EvoStore::Fault = nullptr; }

	/** The game dies at each step of a keeping: once started again, the last whole moment is there, bit for bit, and nothing is left lying about. */
	static void Stops(FRig& R)
	{
		R.Start(1000);
		R.Sim->RunHeadless(20.f);
		R.Check(R.Planets->KeepNow(R.World, EEvoMomentKind::Kept), TEXT("the first moment is not kept"));
		const uint32 Id = R.Planets->GetCurrent() ? R.Planets->GetCurrent()->Id : 0;
		// Enough of them for one to leave at the next keeping: the step "remove" is met too.
		for (int32 I = 0; I < 3; ++I) { R.Sim->RunHeadless(1.f); R.Planets->KeepNow(R.World, EEvoMomentKind::Auto); }
		for (int32 Step = 0; Step < UE_ARRAY_COUNT(StepNames); ++Step)
		{
			const FString Name = FString::Printf(TEXT("stop at %s"), StepNames[Step]);
			const uint32 Good = R.Sim->ComputeStateChecksum();
			const int32 Last = R.Planets->Find(Id)->GetNewest()->Number;
			R.Sim->RunHeadless(3.f);
			const uint32 Next = R.Sim->ComputeStateChecksum();
			Break(static_cast<EEvoDiskStep>(Step), EEvoDiskFault::Stop);
			R.Planets->Keep(R.World, EEvoMomentKind::Auto);
			R.Planets->Settle();
			R.Check(EvoStore::IsDead(), Name + TEXT(": this step is never met"));
			Mend();
			R.Planets->Reopen();
			R.Tidy(Name);
			const FEvoPlanetEntry* Planet = R.Planets->Find(Id);
			if (!Planet) { R.Check(false, Name + TEXT(": the planet is lost")); return; }
			// Once it has its name the file is whole: it is found again, even if the list never knew it.
			const bool bWritten = Step > static_cast<int32>(EEvoDiskStep::Rename);
			R.Check((Planet->GetNewest()->Number != Last) == bWritten, Name + (bWritten ? TEXT(": the moment written is lost") : TEXT(": half a moment is taken for a whole one")));
			R.Check(R.Load(Id, Planet->GetNewest()->Number) == (bWritten ? Next : Good), Name + TEXT(": another world comes back"));
			R.Planets->Resume(R.World, Id, Planet->GetNewest()->Number);
			R.Check(R.Planets->KeepNow(R.World, EEvoMomentKind::Auto), Name + TEXT(": nothing can be kept afterwards"));
			R.Tidy(Name + TEXT(", then kept"));
		}
	}

	/** A full disk at the beginning, in the middle, at the end; a disk that refuses at each step: it is said, the last moment is intact, the next keeping works. */
	static void Full(FRig& R)
	{
		R.Start(1000);
		R.Sim->RunHeadless(20.f);
		R.Check(R.Planets->KeepNow(R.World, EEvoMomentKind::Kept), TEXT("the first moment is not kept"));
		const FEvoPlanetEntry* Planet = R.Planets->GetCurrent();
		const uint32 Id = Planet->Id, Good = R.Sim->ComputeStateChecksum();
		const int32 Number = Planet->GetNewest()->Number;
		const int64 Size = Planet->GetNewest()->Bytes;
		R.Sim->RunHeadless(5.f);
		for (const float Part : { 0.f, 0.5f, 0.95f })
		{
			Break(EEvoDiskStep::Write, EEvoDiskFault::Full, int64(Part * Size));
			R.Check(!R.Planets->KeepNow(R.World, EEvoMomentKind::Auto) && R.Planets->GetKeeping() == EEvoKeeping::Refused && !R.Planets->GetRefusal().IsEmpty(), FString::Printf(TEXT("full at %.0f %%: nobody is told"), 100.f * Part));
			Mend();
			R.Tidy(FString::Printf(TEXT("full at %.0f %%"), 100.f * Part));
		}
		for (const EEvoDiskStep Step : { EEvoDiskStep::Open, EEvoDiskStep::Write, EEvoDiskStep::Flush, EEvoDiskStep::Check, EEvoDiskStep::Rename })
		{
			Break(Step, EEvoDiskFault::Refuse);
			R.Check(!R.Planets->KeepNow(R.World, EEvoMomentKind::Auto), FString::Printf(TEXT("refused at %s, and yet kept"), StepNames[static_cast<int32>(Step)]));
			Mend();
			R.Tidy(FString::Printf(TEXT("refused at %s"), StepNames[static_cast<int32>(Step)]));
		}
		R.Check(R.Planets->Find(Id)->Moments.Num() == 1, TEXT("moments that were never written"));
		const uint32 Now = R.Sim->ComputeStateChecksum();
		R.Check(R.Planets->KeepNow(R.World, EEvoMomentKind::Auto), TEXT("nothing can be kept once there is room again"));
		R.Check(R.Load(Id, R.Planets->Find(Id)->GetNewest()->Number) == Now, TEXT("the moment kept afterwards is another world"));
		R.Check(R.Load(Id, Number) == Good, TEXT("the first moment has changed"));
		// The oldest kept by itself gives its place when there is no room for a new one.
		R.Planets->Resume(R.World, Id, Number);
		for (int32 I = 0; I < 2; ++I) { R.Sim->RunHeadless(1.f); R.Planets->KeepNow(R.World, EEvoMomentKind::Auto); }
		const int32 Before = R.Planets->Find(Id)->Moments.Num();
		int32 Tries = 0;
		EvoStore::Fault = [&Tries](EEvoDiskStep At, const FString&, int64) { return At == EEvoDiskStep::Open && ++Tries == 1 ? EEvoDiskFault::Full : EEvoDiskFault::None; };
		R.Check(R.Planets->KeepNow(R.World, EEvoMomentKind::Kept) && R.Planets->Find(Id)->Moments.Num() == Before, TEXT("no room is made for a moment the player asked for"));
		Mend();
		R.Tidy(TEXT("room made"));
	}

	/** Former saves: copied byte for byte, once, their file untouched; the same world comes out of both. */
	static void Import(FRig& R)
	{
		const FString Folder = FPaths::ProjectDir() / TEXT("Tools/Fixtures/Saves");
		for (const TCHAR* Name : { TEXT("EvoV2"), TEXT("EvoV12"), TEXT("EvoV17"), TEXT("EvoV18") })
		{
			const FString File = Folder / Name + TEXT(".sav");
			TArray<uint8> Before, After;
			if (!FFileHelper::LoadFileToArray(Before, *File)) { R.Check(false, FString(Name) + TEXT(" is missing")); continue; }
			const FDateTime Stamp = IFileManager::Get().GetTimeStamp(*File);
			const int32 Known = R.Files(TEXT("*.evo")).Num();
			// The game dies in the middle of the copy, at each step: started again, it copies it, once.
			for (int32 Step = 0; Step <= static_cast<int32>(EEvoDiskStep::Index); ++Step)
			{
				Break(static_cast<EEvoDiskStep>(Step), EEvoDiskFault::Stop);
				R.Planets->Import(File, Name);
				R.Planets->Settle();
				Mend();
				R.Planets->Reopen();
				R.Tidy(FString::Printf(TEXT("%s, stop at %s"), Name, StepNames[Step]));
			}
			FString Why;
			R.Planets->Import(File, Name, &Why);
			R.Planets->Reopen();
			R.Check(!R.Planets->Import(File, Name, &Why) && Why == TEXT("already copied"), FString::Printf(TEXT("%s is copied again (%s)"), Name, *Why));
			const FEvoPlanetEntry* Planet = nullptr;
			const FEvoMomentCard* Card = nullptr;
			int32 Copies = 0;
			for (const FEvoPlanetEntry* P : R.Planets->GetPlanets()) { for (const FEvoMomentCard& M : P->Moments) { if (M.From == Name) { Planet = P; Card = &M; ++Copies; } } }
			R.Check(Copies == 1, FString::Printf(TEXT("%s: %d copies"), Name, Copies));
			if (!Card) { continue; }
			const uint32 Mine = R.Load(Planet->Id, Card->Number);
			const auto* Old = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromMemory(Before));
			const uint32 Theirs = Old && R.Saves->Restore(R.World, *Old) ? R.Sim->ComputeStateChecksum() : 1;
			R.Check(Mine == Theirs && Mine != 0, FString::Printf(TEXT("%s: another world comes out of the copy"), Name));
			R.Check(Card->Individuals == R.Sim->GetTotalPopulation() && FMath::IsNearlyEqual(Card->Seconds, R.Sim->GetSimTime(), 0.5f), FString::Printf(TEXT("%s: the card says %d animals at %.0f s"), Name, Card->Individuals, Card->Seconds));
			R.Check(FFileHelper::LoadFileToArray(After, *File) && After == Before && IFileManager::Get().GetTimeStamp(*File) == Stamp, FString::Printf(TEXT("the former file %s was touched"), Name));
			UE_LOG(LogEvolution, Display, TEXT("  planets: %s copied as a moment of %s (%.1f MB instead of %.1f)"), Name, *R.Planets->GetName(*Planet).ToString(), Card->Bytes / 1048576., Before.Num() / 1048576.);
		}
		// A save cut in the middle, something else than a save: refused, and nothing is made of it.
		TArray<uint8> Whole;
		FFileHelper::LoadFileToArray(Whole, *(Folder / TEXT("EvoV18.sav")));
		const FString Bad = R.Planets->GetRoot() / TEXT("cut.sav");
		const int32 Files = R.Files(TEXT("*.evo")).Num();
		for (const int32 Size : { 0, 100, Whole.Num() / 2, Whole.Num() - 1 })
		{
			FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Whole.GetData(), Size), *Bad);
			R.Check(!R.Planets->Import(Bad, TEXT("Cut")), FString::Printf(TEXT("a save of %d bytes out of %d is copied"), Size, Whole.Num()));
		}
		IFileManager::Get().Delete(*Bad);
		R.Check(R.Files(TEXT("*.evo")).Num() == Files, TEXT("something was made of a save cut in the middle"));
	}

	/** A file changed, cut, or written by a later version: said, never replaced, never erased; a lost list is made again. */
	static void Damaged(FRig& R)
	{
		R.Start(1000);
		R.Sim->RunHeadless(10.f);
		R.Planets->KeepNow(R.World, EEvoMomentKind::Kept);
		const uint32 First = R.Planets->GetCurrent()->Id, Good = R.Sim->ComputeStateChecksum();
		R.Sim->RunHeadless(5.f);
		R.Planets->KeepNow(R.World, EEvoMomentKind::Kept);
		R.Planets->NamePlanet(First, TEXT("Test world"));
		R.Start(2026);
		R.Sim->RunHeadless(5.f);
		R.Planets->KeepNow(R.World, EEvoMomentKind::Kept);
		R.Planets->Settle();
		const int32 Planets = R.Planets->GetPlanets().Num();
		// The list lost: one copy, then both.
		const FString Root = R.Planets->GetRoot();
		for (const bool bBoth : { false, true })
		{
			IFileManager::Get().Delete(*(Root / TEXT("index_a.evo")));
			if (bBoth) { IFileManager::Get().Delete(*(Root / TEXT("index_b.evo"))); }
			R.Planets->Reopen();
			R.Check(R.Planets->GetPlanets().Num() == Planets && R.Planets->Find(First) && R.Planets->Find(First)->Moments.Num() == 2, bBoth ? TEXT("without its list, the folder is not found again") : TEXT("without one copy of the list, something is lost"));
			R.Tidy(bBoth ? TEXT("no list") : TEXT("one list"));
			R.Planets->NamePlanet(First, TEXT("Test world"));
			R.Planets->Settle();
		}
		const FString Path = R.Planets->GetPath(First, R.Planets->Find(First)->GetNewest()->Number);
		TArray<uint8> Whole;
		FFileHelper::LoadFileToArray(Whole, *Path);
		auto Read = [&]() { EEvoReadResult Result = EEvoReadResult::Read; return R.Planets->Open(First, R.Planets->Find(First)->GetNewest()->Number, Result) ? EEvoReadResult::Read : Result; };
		for (const float At : { 0.3f, 0.6f, 0.999f })
		{
			TArray<uint8> Changed = Whole;
			Changed[int32(At * (Whole.Num() - 1))] ^= 0x10;
			FFileHelper::SaveArrayToFile(Changed, *Path);
			R.Check(Read() == EEvoReadResult::Damaged, FString::Printf(TEXT("a byte changed at %.0f %% is not seen"), 100.f * At));
		}
		FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Whole.GetData(), Whole.Num() / 2), *Path);
		R.Check(Read() == EEvoReadResult::Damaged && IFileManager::Get().FileExists(*Path), TEXT("a file cut in the middle is not seen, or has been erased"));
		FFileHelper::SaveArrayToFile(Whole, *Path);
		R.Check(Read() == EEvoReadResult::Read, TEXT("the file put back is not read"));
		R.Check(R.Load(First, R.Planets->Find(First)->Moments[0].Number) == Good, TEXT("its neighbour has changed"));
		IFileManager::Get().Delete(*Path);
		R.Check(Read() == EEvoReadResult::Missing, TEXT("a file that is gone is not seen"));
		R.Planets->Reopen();
		R.Check(R.Planets->Find(First) && R.Planets->Find(First)->Moments.Num() == 1, TEXT("the moment whose file is gone is still listed"));
		// Of a later version: said, and left alone.
		auto* Later = R.Saves->Capture(R.World);
		Later->Simulation.Version = FEvoSimulationSnapshot::CurrentVersion + 1;
		EEvoReadResult Result = EEvoReadResult::Read;
		R.Check(!R.Saves->Check(Later, Result) && Result == EEvoReadResult::TooNew, TEXT("a later version is not seen"));
	}

	/** Forty keepings: never more than eight files, the last one always, the last world of before, what the player asked for longer than the rest. */
	static void Turning(FRig& R)
	{
		R.Start(1000);
		const EEvoMomentKind Kinds[] = { EEvoMomentKind::Auto, EEvoMomentKind::Auto, EEvoMomentKind::Born, EEvoMomentKind::Auto, EEvoMomentKind::BeforeChange, EEvoMomentKind::Era, EEvoMomentKind::Auto, EEvoMomentKind::Kept, EEvoMomentKind::First, EEvoMomentKind::Left };
		int32 LastBefore = 0;
		for (int32 I = 0; I < 40; ++I)
		{
			R.Sim->RunHeadless(0.5f);
			const EEvoMomentKind Kind = Kinds[I % UE_ARRAY_COUNT(Kinds)];
			R.Check(R.Planets->KeepNow(R.World, Kind), TEXT("a moment is not kept"));
			const FEvoPlanetEntry* Planet = R.Planets->GetCurrent();
			if (Kind == EEvoMomentKind::BeforeChange) { LastBefore = Planet->GetNewest()->Number; }
			int32 Turns = 0;
			for (const FEvoMomentCard& M : Planet->Moments) { Turns += M.Weight <= 1; }
			R.Check(Planet->Moments.Num() <= UEvoPlanetSubsystem::MaxMoments && Turns <= UEvoPlanetSubsystem::MaxTurning && Planet->GetNewest()->Kind == Kind, FString::Printf(TEXT("%d moments, %d in turn"), Planet->Moments.Num(), Turns));
			R.Check(LastBefore == 0 || (Planet->GetBefore() && Planet->GetBefore()->Number == LastBefore), TEXT("the last world of before has left"));
		}
		R.Planets->Settle();
		R.Tidy(TEXT("forty keepings"));
		int32 Asked = 0;
		for (const FEvoMomentCard& M : R.Planets->GetCurrent()->Moments) { Asked += M.Kind == EEvoMomentKind::Kept; }
		R.Check(Asked == 4, FString::Printf(TEXT("%d of the 4 moments the player asked for"), Asked));
		// The next game, on the same seed, is another planet with a name of its own.
		const uint32 Id = R.Planets->GetCurrent()->Id;
		R.Start(1000);
		R.Planets->KeepNow(R.World, EEvoMomentKind::Auto);
		R.Check(R.Planets->GetCurrent()->Id != Id && R.Planets->Find(Id)->Moments.Num() == UEvoPlanetSubsystem::MaxMoments, TEXT("a new game takes the place of the first one"));
		R.Check(!R.Planets->GetName(*R.Planets->GetCurrent()).EqualTo(R.Planets->GetName(*R.Planets->Find(Id))), TEXT("two planets have the same name"));
	}

	/** Taken away, put back, taken away for long; copied; renamed. */
	static void Trash(FRig& R)
	{
		R.Start(1000);
		R.Sim->RunHeadless(5.f);
		R.Planets->KeepNow(R.World, EEvoMomentKind::Kept);
		const uint32 Id = R.Planets->GetCurrent()->Id, Good = R.Sim->ComputeStateChecksum();
		const int32 Number = R.Planets->GetCurrent()->GetNewest()->Number, Count = R.Planets->GetPlanets().Num();
		const uint32 Copy = R.Planets->Copy(Id, Number);
		R.Check(Copy != 0 && Copy != Id && R.Planets->GetPlanets().Num() == Count + 1 && R.Load(Copy, R.Planets->Find(Copy)->GetNewest()->Number) == Good, TEXT("the copy is not the same world"));
		R.Planets->NamePlanet(Copy, TEXT("  The other one  "));
		R.Planets->Reopen();
		R.Check(R.Planets->GetName(*R.Planets->Find(Copy)).ToString() == TEXT("The other one"), TEXT("its new name is lost"));
		R.Check(R.Planets->Trash(Id), TEXT("it cannot be taken away"));
		R.Planets->Reopen();
		R.Check(R.Planets->GetPlanets().Num() == Count && R.Planets->GetPlanets(true).Num() == 1 && IFileManager::Get().FileExists(*R.Planets->GetPath(Id, Number)), TEXT("taking it away touched its files, or did nothing"));
		R.Check(R.Planets->Restore(Id) && R.Planets->GetPlanets().Num() == Count + 1 && R.Load(Id, Number) == Good, TEXT("it does not come back whole"));
		R.Planets->Trash(Id);
		const_cast<FEvoPlanetEntry*>(R.Planets->Find(Id))->TrashedAt = FDateTime::UtcNow() - FTimespan::FromDays(UEvoPlanetSubsystem::TrashDays + 1);
		R.Planets->NamePlanet(Copy, TEXT("Still there"));
		R.Planets->Reopen();
		R.Planets->Settle();
		R.Check(!R.Planets->Find(Id) && !IFileManager::Get().FileExists(*R.Planets->GetPath(Id, Number)) && R.Planets->Find(Copy), TEXT("after a month, it is still there, or took the other one along"));
		R.Tidy(TEXT("trash"));
	}

	/** Written by another thread while the collector passes and the game goes on: the bytes are those of the game thread. */
	static void Threads(FRig& R)
	{
		R.Start(8919);
		R.Sim->RunHeadless(120.f);
		for (int32 I = 0; I < 12; ++I)
		{
			TArray<uint8> Here;
			FDateTime At;
			{
				// Nobody holds this one: it is gone once the collector has passed.
				UEvoSaveGame* Mine = R.Saves->Capture(R.World);
				UGameplayStatics::SaveGameToMemory(Mine, Here);
				At = Mine->SavedAt;
			}
			R.Planets->Keep(R.World, EEvoMomentKind::Auto);
			CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
			R.Sim->RunHeadless(5.f);
			R.Planets->Settle();
			EEvoReadResult Result;
			UEvoSaveGame* There = R.Planets->Open(R.Planets->GetCurrent()->Id, R.Planets->GetCurrentMoment(), Result);
			TArray<uint8> Bytes;
			if (There) { There->SavedAt = At; UGameplayStatics::SaveGameToMemory(There, Bytes); }
			R.Check(There && Bytes == Here, FString::Printf(TEXT("the world written by another thread differs (%d bytes, %d here)"), Bytes.Num(), Here.Num()));
		}
	}

	/** Moments that keep themselves: a birth, a first, an era, the eve of a great cold. With a title, at the very step they speak of, never two in a minute. */
	static void Landmarks(FRig& R)
	{
		TGuardValue<bool> Allow(R.Planets->bLandmarksInScripts, true);
		TGuardValue<double> Every(R.Planets->LandmarkEvery, 0.);
		auto Count = [&R]() { return R.Planets->GetCurrent() ? R.Planets->GetCurrent()->Moments.Num() : 0; };
		auto Newest = [&R]() { return R.Planets->GetCurrent()->GetNewest(); };
		TMap<EEvoMomentKind, FString> Seen;
		auto Look = [&](const FString& Name)
		{
			const int32 Last = Count() > 0 ? Newest()->Number : 0;
			const uint32 Now = R.Sim->ComputeStateChecksum();
			R.Planets->Tick(0.f);
			R.Planets->Settle();
			if (Count() == 0 || Newest()->Number == Last) { return false; }
			const FEvoMomentCard Card = *Newest();
			Seen.Add(Card.Kind, Card.Word.ToString());
			R.Check(!Card.Word.IsEmpty() && !Card.Sign.IsNone() && FMath::IsNearlyEqual(Card.Seconds, R.Sim->GetSimTime(), 0.01f), Name + TEXT(": a landmark without a title, or of another day"));
			R.Check(Count() <= UEvoPlanetSubsystem::MaxMoments, Name + TEXT(": too many moments"));
			R.Check(R.Load(R.Planets->GetCurrent()->Id, Card.Number) == Now, Name + TEXT(": another world than that of the landmark"));
			return true;
		};
		for (const int32 Seed : { 64352, 8919 })
		{
			R.Start(Seed);
			for (int32 I = 0; I < 120; ++I) { R.Sim->RunHeadless(10.f); Look(FString::Printf(TEXT("seed %d, %.0f s"), Seed, R.Sim->GetSimTime())); }
		}
		// A birth: rare in twenty minutes, so the event is written as the simulation writes it.
		FEvoEvent Birth;
		Birth.Type = EEvoEventType::Speciation;
		Birth.Importance = EEvoEventImportance::Major;
		FEvoEventSpecies& Subject = Birth.Species.AddDefaulted_GetRef();
		Subject.SpeciesId = R.Sim->GetAllSpecies().Last().Id;
		Subject.Role = EEvoEventRole::Subject;
		R.Sim->RecordEvent(Birth);
		R.Check(Look(TEXT("a birth")) && Seen.Contains(EEvoMomentKind::Born), TEXT("the birth of a species is not kept"));
		// The eve of the great cold: when the goal that brings it arrives.
		const UEvoLevelDefinition* Level = R.Sim->GetLevel();
		const int32 Cold = Level->Objectives.IndexOfByPredicate([](const UEvoObjective* O) { return O && O->ClimateDriftPerMinute != 0.f; });
		if (Cold != INDEX_NONE)
		{
			R.Planets->Tick(0.f);
			UEvoObjectiveSubsystem::Get(R.World)->StartLevel(R.Sim->GetLevel(), Cold, R.Sim->GetSimTime());
			R.Check(Look(TEXT("the eve of the cold")) && Seen.Contains(EEvoMomentKind::BeforeCold), TEXT("the eve of the great cold is not kept"));
		}
		for (const TPair<EEvoMomentKind, FString>& S : Seen) { UE_LOG(LogEvolution, Display, TEXT("  landmark %d: %s"), int32(S.Key), *S.Value); }
		R.Check(Seen.Contains(EEvoMomentKind::Born) && Seen.Contains(EEvoMomentKind::First) && Seen.Contains(EEvoMomentKind::Era), TEXT("a kind of landmark was never met"));
		// A rush of events makes one moment, not ten.
		R.Planets->LandmarkEvery = 60.;
		R.Start(64352);
		int32 Kept = 0;
		for (int32 I = 0; I < 120; ++I) { R.Sim->RunHeadless(10.f); const int32 Before = Count(); R.Planets->Tick(0.f); R.Planets->Settle(); Kept += Count() > Before; }
		R.Check(Kept == 1, FString::Printf(TEXT("%d landmarks in a few seconds"), Kept));
	}

	/** What keeps itself and is refused is told once, until the disk takes something again; what the player asks for is not told twice. */
	static void Told(FRig& R)
	{
		R.Start(1000);
		R.Sim->RunHeadless(5.f);
		auto Keep = [&R](EEvoMomentKind Kind) { R.Planets->Keep(R.World, Kind); R.Planets->Settle(); return R.Planets->TakeWarning(); };
		R.Check(!Keep(EEvoMomentKind::Auto), TEXT("a warning without a reason"));
		Break(EEvoDiskStep::Open, EEvoDiskFault::Refuse);
		R.Check(!Keep(EEvoMomentKind::Kept), TEXT("what the player asked for is told twice"));
		R.Check(Keep(EEvoMomentKind::Auto) && !R.Planets->GetRefusal().IsEmpty(), TEXT("a refusal nobody hears of"));
		R.Check(!Keep(EEvoMomentKind::Auto) && !Keep(EEvoMomentKind::Born), TEXT("the same refusal told again and again"));
		Mend();
		R.Check(!Keep(EEvoMomentKind::Auto) && R.Planets->GetKeeping() == EEvoKeeping::Kept, TEXT("the disk is back, the planet is not kept"));
		Break(EEvoDiskStep::Write, EEvoDiskFault::Full);
		R.Check(Keep(EEvoMomentKind::Auto), TEXT("a second refusal, later, is not told"));
	}

	static FAutoConsoleCommandWithWorldAndArgs TestCommand(TEXT("evo.TestPlanets"), TEXT("evo.TestPlanets stops|full|import|damaged|turning|trash|threads|landmarks|told (scripted runs only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Step = Args.IsEmpty() ? TEXT("stops") : Args[0];
			FRig R;
			R.World = World;
			R.Sim = UEvoSimulationSubsystem::Get(World);
			R.Planets = UEvoPlanetSubsystem::Get(World);
			R.Saves = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
			const double Start = FPlatformTime::Seconds();
			// Never in the folder of the player.
			if (!UEvoProjectSettings::IsScriptedRun() || !R.Sim || !R.Planets || !R.Saves || !R.Planets->GetRoot().Contains(TEXT("EvoScript"))) { R.bOK = false; }
			else if (Step == TEXT("stops")) { Stops(R); }
			else if (Step == TEXT("full")) { Full(R); }
			else if (Step == TEXT("import")) { Import(R); }
			else if (Step == TEXT("damaged")) { Damaged(R); }
			else if (Step == TEXT("turning")) { Turning(R); }
			else if (Step == TEXT("trash")) { Trash(R); }
			else if (Step == TEXT("threads")) { Threads(R); }
			else if (Step == TEXT("landmarks")) { Landmarks(R); }
			else if (Step == TEXT("told")) { Told(R); }
			else { R.bOK = false; }
			Mend();
			UE_LOG(LogEvolution, Display, TEXT("evo.TestPlanets %s: %s (%.1f s)"), *Step, R.bOK ? TEXT("PASSED") : TEXT("FAILED"), FPlatformTime::Seconds() - Start);
		}));

	static FAutoConsoleCommandWithWorld ListCommand(TEXT("evo.Planets"), TEXT("evo.Planets: the planets kept and their moments"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
			if (!Planets) { return; }
			for (const bool bTrashed : { false, true })
			{
				for (const FEvoPlanetEntry* P : Planets->GetPlanets(bTrashed))
				{
					UE_LOG(LogEvolution, Display, TEXT("%s%08x %s, seed %d, played %s%s"), bTrashed ? TEXT("(taken away) ") : TEXT(""), P->Id, *Planets->GetName(*P).ToString(), P->Seed, *P->PlayedAt.ToString(), P == Planets->GetCurrent() ? TEXT(", this one") : TEXT(""));
					for (const FEvoMomentCard& M : P->Moments)
					{
						UE_LOG(LogEvolution, Display, TEXT("  %06d %s \"%s\" minute %.0f, %d species, %d animals, version %d, %.1f MB%s"), M.Number, *StaticEnum<EEvoMomentKind>()->GetNameStringByValue(int64(M.Kind)), *M.Word.ToString(), M.Seconds / 60.f, M.Species, M.Individuals,
							M.Version, M.Bytes / 1048576., M.Number == Planets->GetCurrentMoment() && P == Planets->GetCurrent() ? TEXT(", the world of now") : TEXT(""));
					}
				}
			}
			for (const FString& One : Planets->GetDamaged()) { UE_LOG(LogEvolution, Display, TEXT("damaged: %s"), *One); }
		}));

	/** What a keeping costs: on the game thread, elsewhere, and the longest frame around it. */
	static FAutoConsoleCommandWithWorld CheckCommand(TEXT("evo.CheckMoments"), TEXT("evo.CheckMoments: puts back every moment kept, one after the other, and writes its checksum (the world on the screen is replaced)"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			FRig R;
			R.World = World;
			R.Sim = UEvoSimulationSubsystem::Get(World);
			R.Planets = UEvoPlanetSubsystem::Get(World);
			R.Saves = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
			if (!R.Sim || !R.Planets || !R.Saves) { return; }
			for (const FEvoPlanetEntry* P : R.Planets->GetPlanets())
			{
				for (const FEvoMomentCard& M : P->Moments)
				{
					const uint32 Sum = R.Load(P->Id, M.Number);
					UE_LOG(LogEvolution, Display, TEXT("evo.CheckMoments: %s, moment %d (%s, version %d), %.0f s, %d animals, checksum %08x"), *R.Planets->GetName(*P).ToString(), M.Number,
						*StaticEnum<EEvoMomentKind>()->GetNameStringByValue(int64(M.Kind)), M.Version, M.Seconds, M.Individuals, Sum);
				}
			}
			R.Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
			UE_LOG(LogEvolution, Display, TEXT("evo.CheckMoments: %d planets, %d files that cannot be read, last %s"), R.Planets->GetPlanets().Num(), R.Planets->GetDamaged().Num(), R.Planets->GetLast() ? *R.Planets->GetName(*R.Planets->GetLast()).ToString() : TEXT("none"));
		}));

	static FAutoConsoleCommandWithWorldAndArgs KeepCommand(TEXT("evo.Keep"), TEXT("evo.Keep [Auto|Kept|Left|Born|First|Era|BeforeCold|BeforeChange|BeforeRestart|BeforeReturn] [word]: keeps the world now, as that kind of moment"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
			const int64 Kind = StaticEnum<EEvoMomentKind>()->GetValueByNameString(Args.IsEmpty() ? TEXT("Kept") : Args[0]);
			if (!Planets || Kind == INDEX_NONE) { return; }
			FString Word;
			for (int32 I = 1; I < Args.Num(); ++I) { Word += (I > 1 ? TEXT(" ") : TEXT("")) + Args[I]; }
			const EEvoMomentKind As = static_cast<EEvoMomentKind>(Kind);
			const FName Sign = As == EEvoMomentKind::Born ? FName(TEXT("Research")) : As == EEvoMomentKind::First ? FName(TEXT("Wings")) : As == EEvoMomentKind::Era ? FName(TEXT("Sun")) : As == EEvoMomentKind::BeforeCold ? FName(TEXT("Night")) : FName();
			const bool bKept = Planets->KeepNow(World, As, FText::AsCultureInvariant(Word), Sign);
			UE_LOG(LogEvolution, Display, TEXT("evo.Keep: %s"), bKept ? TEXT("kept") : TEXT("refused"));
		}));

	static FAutoConsoleCommandWithWorldAndArgs CostCommand(TEXT("evo.KeepCost"), TEXT("evo.KeepCost [n]: keeps the world n times while the game goes on, and times it (alone on the machine)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			struct FState { int32 Left = 5, Phase = 0; double At = 0., Last = 0., Quiet = 0., Worst = 0.; double Copy = 0., End = 0., Away = 0.; int32 Done = 0; };
			const TSharedRef<FState> S = MakeShared<FState>();
			S->Left = Args.IsEmpty() ? 5 : FCString::Atoi(*Args[0]);
			S->At = S->Last = FPlatformTime::Seconds();
			const TWeakObjectPtr<UWorld> Weak = World;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([S, Weak](float)
			{
				UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(Weak.Get());
				if (!Planets) { return false; }
				const double Now = FPlatformTime::Seconds(), Frame = 1000. * (Now - S->Last);
				S->Last = Now;
				if (S->Phase == 0) { S->Quiet = FMath::Max(S->Quiet, Now - S->At > 0.2 ? Frame : 0.); } else { S->Worst = FMath::Max(S->Worst, Frame); }
				if (S->Phase == 0 && Now - S->At > 1.5) { if (S->Left-- == 0) { return false; } S->Phase = 1; Planets->Keep(Weak.Get(), EEvoMomentKind::Auto); return true; }
				if (S->Phase == 1 && Planets->GetKeeping() != EEvoKeeping::Writing)
				{
					const UEvoPlanetSubsystem::FCost& C = Planets->GetLastCost();
					S->Copy += C.CopyMs; S->End += C.EndMs; S->Away += C.SerialMs + C.PackMs + C.WriteMs; ++S->Done;
					UE_LOG(LogEvolution, Display, TEXT("  keeping: copy %.1f ms and end %.1f ms on the game thread; serialise %.0f, pack %.0f, write %.0f ms elsewhere; %.1f MB kept in %.1f"), C.CopyMs, C.EndMs, C.SerialMs, C.PackMs, C.WriteMs, C.Raw / 1048576., C.Written / 1048576.);
					S->Phase = 0;
					S->At = Now;
					if (S->Left == 0)
					{
						UE_LOG(LogEvolution, Display, TEXT("evo.KeepCost: %d keepings, on average %.1f ms on the game thread and %.0f ms elsewhere; longest frame %.1f ms, %.1f ms without keeping"), S->Done, (S->Copy + S->End) / S->Done, S->Away / S->Done, S->Worst, S->Quiet);
						return false;
					}
				}
				return true;
			}));
		}));

	/** Brings back a save of any folder as a planet: the file is only read. */
	static FAutoConsoleCommandWithWorldAndArgs ImportCommand(TEXT("evo.ImportSave"), TEXT("evo.ImportSave <file.sav>: copies a former save as a planet; the file itself is never touched"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
			if (!Planets || Args.IsEmpty()) { return; }
			const FString Given = FString::Join(Args, TEXT(" ")).TrimQuotes(), File = FPaths::IsRelative(Given) ? FPaths::ProjectDir() / Given : Given;
			FString Why;
			const bool bDone = Planets->Import(File, FPaths::ConvertRelativePathToFull(File), &Why);
			UE_LOG(LogEvolution, Display, TEXT("evo.ImportSave: %s"), bDone ? TEXT("copied, it is in your planets") : *(TEXT("not copied: ") + Why));
		}));
}
#endif
