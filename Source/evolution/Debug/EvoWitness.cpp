// Evolution — witnesses: fixed bodies written number by number, memory of the model, cost of each system per step.

#include "Core/EvoTypes.h"
#include "Charter/EvoBodyQuantities.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Debug/EvoBodyProbe.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/ArchiveCountMem.h"

#if !UE_BUILD_SHIPPING
#include "HAL/PlatformStackWalk.h"
#include "Windows/WindowsHWrapper.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include <atomic>

namespace EvoFrameBench { int32 TopUp(UEvoSimulationSubsystem& Sim, int32 Target); }

namespace EvoWitness
{
	struct FCase
	{
		FString Name;
		FEvoGenome Genome;
	};

	/** Fixed bodies: default and real founders, every level of every structure, limits of the four lengths for each number
	 *  of legs. Same list, same order as long as the genome config lists the same structures. */
	static TArray<FCase> MakeCases(const UEvoSimulationSubsystem& Sim, int32 ArchetypeIndex)
	{
		const UEvoGenomeConfig& Config = *Sim.GetGenomeConfig();
		const UEvoSpeciesArchetype& Archetype = *Sim.GetArchetype(ArchetypeIndex);
		TArray<FCase> Out;
		const FEvoGenome Default = Config.MakeDefaultGenome();
		Out.Add({ TEXT("default"), Default });
		Out.Add({ TEXT("founder"), Config.MakeGenome(Archetype.FounderGenes, Archetype.FounderLegPairs) });
		if (const UEvoLevelDefinition* Level = Sim.GetLevel())
		{
			for (int32 I = 0; I < Level->InitialSpecies.Num(); ++I)
			{
				const FEvoSpeciesSpawn& Spawn = Level->InitialSpecies[I];
				if (Spawn.Archetype && Spawn.Archetype != &Archetype) { continue; }
				FEvoGenome Genome = Spawn.Genome;
				Config.Sanitize(Genome);
				Out.Add({ FString::Printf(TEXT("level_species_%d"), I), Genome });
			}
		}
		for (int32 M = 0; M < Config.NumModules(); ++M)
		{
			for (int32 Level = Config.Modules[M].MinLevel; Level <= Config.Modules[M].MaxLevel; ++Level)
			{
				FEvoGenome Genome = Default;
				Genome.SetModule(M, Level);
				Out.Add({ FString::Printf(TEXT("%s_%d"), *Config.Modules[M].Id.ToString(), Level), Genome });
			}
		}
		const int32 Legs = Config.FindModule(Config.LegsModule);
		const FName Lengths[] = { Config.BodyPlan.BodyLengthTrait, Config.BodyPlan.NeckLengthTrait, Config.BodyPlan.TailLengthTrait, Config.BodyPlan.LegLengthTrait };
		for (int32 Pairs = 0; Legs != INDEX_NONE && Pairs <= Config.Modules[Legs].MaxLevel; ++Pairs)
		{
			for (const FName Length : Lengths)
			{
				for (const float Value : { 0.f, 1.f })
				{
					FEvoGenome Genome = Default;
					Genome.SetModule(Legs, Pairs);
					Genome.Set(Config.FindGene(Length), Value);
					Out.Add({ FString::Printf(TEXT("legs%d_%s_%s"), Pairs, *Length.ToString(), Value > 0.5f ? TEXT("max") : TEXT("min")), Genome });
				}
			}
		}
		return Out;
	}

	/** Enough digits to tell two floats apart. */
	static FString Number(double Value) { return FString::Printf(TEXT("%.9g"), Value); }

	static void Bodies(const TArray<FString>& Args, UWorld* World)
	{
		const auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		if (!Config) { return; }
		const FString Folder = FPaths::ProjectSavedDir() / TEXT("Witness") / (Args.Num() ? Args[0] : TEXT("bodies"));
		FString Plans = TEXT("archetype,case,abilities");
		for (const FName Name : EvoBody::GetBodyPlanNames()) { Plans += TEXT(",") + Name.ToString(); }
		for (const FName Name : EvoBody::GetPhysiologyNames()) { Plans += TEXT(",") + Name.ToString(); }
		Plans += TEXT("\n");
		FString Joints = TEXT("archetype,case,piece,index,x,y,z,extent_x,extent_y,extent_z\n");
		int32 Rows = 0, Pieces = 0, Invalid = 0;
		for (int32 A = 0; A < Sim->GetNumArchetypes(); ++A)
		{
			const UEvoSpeciesArchetype* Archetype = Sim->GetArchetype(A);
			if (!Archetype || !Archetype->Visuals) { continue; }
			const FString Id = Archetype->Id.ToString();
			for (const FCase& Case : MakeCases(*Sim, A))
			{
				FEvoCreature C;
				C.Genome = Case.Genome;
				C.Archetype = static_cast<uint8>(A);
				C.Phenotype = Sim->ComputePhenotype(C.Genome, A);
				Plans += FString::Printf(TEXT("%s,%s,%d"), *Id, *Case.Name, Sim->AbilitiesOf(C));
				for (const TConstArrayView<FName> Names : { TConstArrayView<FName>(EvoBody::GetBodyPlanNames()), EvoBody::GetPhysiologyNames() })
				{
					for (const FName Name : Names)
					{
						float Value = 0.f;
						EvoBody::Read(Name, *Config, C.Genome, C.Phenotype, Value);
						Plans += TEXT(",") + Number(Value);
					}
				}
				Plans += TEXT("\n");
				++Rows;

				// Joints at rest, on flat ground: bones, feet, head, and the two ends and middle of the spine.
				FEvoSkeletonPose Pose;
				EvoSkeleton::Build(Archetype->Visuals->Skeleton, EvoProbe::MakeInput(*Archetype->Visuals, *Config, C.Genome, C.Phenotype, EvoProbe::EAction::Rest, 0.f, true), Pose);
				TArray<const FEvoSkeletonBead*> Spine;
				int32 Index[static_cast<int32>(EEvoSkeletonPiece::Count)] = {};
				auto Write = [&](const FString& Piece, int32 I, const FVector& P, const FVector& E)
				{
					Joints += FString::Printf(TEXT("%s,%s,%s,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n"), *Id, *Case.Name, *Piece, I, P.X, P.Y, P.Z, E.X, E.Y, E.Z);
					++Pieces;
				};
				for (const FEvoSkeletonBead& Bead : Pose.Beads)
				{
					if (Bead.Piece == EEvoSkeletonPiece::Segment) { if (Bead.Tube != 0.4f) { Spine.Add(&Bead); } continue; }
					Write(StaticEnum<EEvoSkeletonPiece>()->GetNameStringByValue(static_cast<int64>(Bead.Piece)), Index[static_cast<int32>(Bead.Piece)]++, Bead.Center, Bead.Extent);
				}
				if (Spine.Num() > 2) { for (const int32 I : { 0, Spine.Num() / 2, Spine.Num() - 1 }) { Write(TEXT("Spine"), I, Spine[I]->Center, Spine[I]->Extent); } }
				const EvoProbe::FPoseReport Report = EvoProbe::CheckBody(*Archetype->Visuals, *Config, C.Genome, C.Phenotype);
				Invalid += Report.Errors.Num() > 0;
				for (const FString& Error : Report.Errors) { UE_LOG(LogEvolution, Warning, TEXT("evo.WitnessBodies %s %s: %s"), *Id, *Case.Name, *Error); }
			}
		}
		const bool bSaved = FFileHelper::SaveStringToFile(Plans, *(Folder / TEXT("bodies.csv"))) && FFileHelper::SaveStringToFile(Joints, *(Folder / TEXT("joints.csv")));
		UE_LOG(LogEvolution, Display, TEXT("evo.WitnessBodies: %s (%d bodies, %d pieces, %d with an invalid pose) in %s"), bSaved && Rows > 0 && Invalid == 0 ? TEXT("PASSED") : TEXT("FAILED"),
			Rows, Pieces, Invalid, *FPaths::ConvertRelativePathToFull(Folder));
	}

	template <typename T>
	static SIZE_T Allocated(const T& Value)
	{
		FArchiveCountMem Count(nullptr);
		T::StaticStruct()->SerializeBin(Count, const_cast<T*>(&Value));
		return Count.GetMax();
	}

	static void Memory(const TArray<FString>& Args, UWorld* World)
	{
		const auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Sim || !Sim->HasWorld()) { return; }
		const int32 Max = Sim->GetConfig()->MaxCreatures;
		UE_LOG(LogEvolution, Display, TEXT("evo.Memory sizes (bytes): genome=%d body plan=%d phenotype=%d creature=%d creature save=%d species=%d event=%d bead=%d pose=%d"),
			int32(sizeof(FEvoGenome)), int32(sizeof(FEvoBodyPlan)), int32(sizeof(FEvoPhenotype)), int32(sizeof(FEvoCreature)), int32(sizeof(FEvoCreatureSave)), int32(sizeof(FEvoSpecies)), int32(sizeof(FEvoEvent)),
			int32(sizeof(FEvoSkeletonBead)), int32(sizeof(FEvoSkeletonPose)));
		// UpdateCreatures reserves three times the population plus 16 so births never move the array.
		SIZE_T Owned = 0;
		for (const FEvoCreature& C : Sim->GetCreatures()) { Owned += C.Ecology.Trail.GetAllocatedSize(); }
		UE_LOG(LogEvolution, Display, TEXT("evo.Memory creatures: %d alive, array %.2f MB for %d slots, owned arrays %.2f MB; at the cap of %d: %.2f MB reserved"),
			Sim->GetTotalPopulation(), Sim->GetCreatures().GetAllocatedSize() / 1048576.0, Sim->GetCreatures().Max(), Owned / 1048576.0, Max, (3.0 * Max + 16) * sizeof(FEvoCreature) / 1048576.0);
		FEvoSimulationSnapshot Snapshot;
		Sim->CaptureSnapshot(Snapshot);
		SIZE_T Creatures = 0, Species = 0, Events = 0;
		for (const FEvoCreatureSave& C : Snapshot.Creatures) { Creatures += sizeof(C) + Allocated(C); }
		for (const FEvoSpecies& S : Snapshot.Species) { Species += sizeof(S) + Allocated(S); }
		for (const FEvoEvent& E : Snapshot.Events) { Events += sizeof(E) + Allocated(E); }
		const SIZE_T Total = sizeof(Snapshot) + Allocated(Snapshot);
		UE_LOG(LogEvolution, Display, TEXT("evo.Memory snapshot v%d: %.2f MB (creatures %.2f, species %.2f, events %.2f, families %d); RestoreSnapshot copies it before remapping: %.2f MB more at its peak"),
			Snapshot.Version, Total / 1048576.0, Creatures / 1048576.0, Species / 1048576.0, Events / 1048576.0, Snapshot.Life.Num(), Total / 1048576.0);
	}

	static double Percentile(const TArray<float>& Sorted, double Share)
	{
		return Sorted.IsEmpty() ? 0.0 : Sorted[FMath::Clamp(FMath::CeilToInt(Share * Sorted.Num()) - 1, 0, Sorted.Num() - 1)];
	}

	static void StepCost(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Sim || !Sim->IsRunning()) { return; }
		const float Minutes = Args.Num() ? FCString::Atof(*Args[0]) : 1.f;
		const int32 Target = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0;
		const EEvoTimeSpeed Speed = Sim->GetTimeSpeed();
		FEvoStepProfile Profile;
		Profile.bParts = Args.Num() > 2 && FCString::Atoi(*Args[2]) != 0;
		Sim->DevResetFieldProfile();
		Sim->SetStepProfile(&Profile);
		const uint64 CyclesBefore = __rdtsc();
		const double SecondsBefore = FPlatformTime::Seconds();
		if (Target <= 0) { Sim->RunHeadless(Minutes * 60.f); }
		else
		{
			// Kept at the population asked for: topped up every simulated second (a disposable world).
			for (int32 Second = 0; Second < FMath::CeilToInt(Minutes * 60.f); ++Second)
			{
				EvoFrameBench::TopUp(*Sim, Target);
				Sim->RunHeadless(1.f);
			}
		}
		const double CyclesPerMs = (__rdtsc() - CyclesBefore) / FMath::Max(1.0e-6, (FPlatformTime::Seconds() - SecondsBefore) * 1000.0);
		Sim->SetStepProfile(nullptr);
		Sim->SetTimeSpeed(Speed);
		const int32 Steps = FMath::Max(1, Profile.Population.Num());
		double Population = 0.0;
		for (const int32 P : Profile.Population) { Population += P; }
		UE_LOG(LogEvolution, Display, TEXT("evo.StepCost: %d steps, %.0f creatures on average (%d at the end), %d cells"), Steps, Population / Steps, Sim->GetTotalPopulation(), Sim->GetNumCells());
		static const TCHAR* Names[] = { TEXT("climate"), TEXT("plants"), TEXT("foods"), TEXT("trees"), TEXT("creatures"), TEXT("experiments"), TEXT("statistics"), TEXT("speciation"), TEXT("reports"), TEXT("fields"), TEXT("whole step") };
		for (int32 S = 0; S < static_cast<int32>(EEvoStepSystem::Count); ++S)
		{
			TArray<float>& Samples = Profile.Samples[S];
			if (Samples.IsEmpty()) { continue; }
			double Sum = 0.0;
			for (const float Ms : Samples) { Sum += Ms; }
			Samples.Sort();
			UE_LOG(LogEvolution, Display, TEXT("  %-16s %.4f ms/step  (%.4f ms per run, p95 %.4f, p99 %.4f, max %.4f, %d runs)"), Names[S], Sum / Steps, Sum / Samples.Num(),
				Percentile(Samples, 0.95), Percentile(Samples, 0.99), Samples.Last(), Samples.Num());
		}
		// Parts of the creature system: the rest is the loop itself.
		static const TCHAR* CreatureParts[] = { TEXT("lists"), TEXT("ecology"), TEXT("moves"), TEXT("meals"), TEXT("hunting"), TEXT("breeding"), TEXT("thinking"), TEXT("tallies"), TEXT("removal") };
		FString Detail;
		for (int32 P = 0; P < UE_ARRAY_COUNT(CreatureParts); ++P)
		{
			Detail += FString::Printf(TEXT(" %s %.4f (%.1f runs, %.2f us each)"), CreatureParts[P], Profile.PartCycles[P] / CyclesPerMs / Steps, double(Profile.PartRuns[P]) / Steps,
				Profile.PartCycles[P] / CyclesPerMs * 1000.0 / FMath::Max<int64>(1, Profile.PartRuns[P]));
		}
		if (Profile.bParts) { UE_LOG(LogEvolution, Display, TEXT("  creatures by part (ms/step, timers included):%s"), *Detail); }
		// Fields of the world by part (phase 7E).
		static const TCHAR* Parts[] = { TEXT("light"), TEXT("wind"), TEXT("weather"), TEXT("living"), TEXT("scent"), TEXT("substrate"), TEXT("felt heat"), TEXT("ambient") };
		FString Line;
		for (int32 P = 0; P < UE_ARRAY_COUNT(Parts); ++P) { Line += FString::Printf(TEXT(" %s %.4f"), Parts[P], Sim->GetWorldFields().ProfileMs[P] / Steps); }
		UE_LOG(LogEvolution, Display, TEXT("  fields by part (ms/step):%s"), *Line);
	}

#if PLATFORM_WINDOWS
	/** Reads where the game thread stands about a thousand times per second while Work runs, then logs the lines met most. */
	static void SampleGameThread(TFunctionRef<void()> Work, int32 Lines)
	{
		struct FSampler : FRunnable
		{
			std::atomic<bool> bStop{ false };
			TArray<uint64> Counters;
			TArray<uint64> Callers;
			virtual uint32 Run() override
			{
				// Only the registers are read while the thread is stopped: it may hold any lock (allocator, symbols), so nothing
				// is allocated and the stack is not walked before it runs again.
				Counters.Reserve(1 << 18);
				Callers.Reserve(1 << 18);
				HANDLE Thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, 0, GGameThreadId);
				if (!Thread) { return 0; }
				while (!bStop && Counters.Num() < (1 << 18))
				{
					CONTEXT Context = {};
					Context.ContextFlags = CONTEXT_CONTROL;
					uint64 Caller = 0;
					bool bRead = false;
					if (SuspendThread(Thread) != static_cast<DWORD>(-1))
					{
						bRead = GetThreadContext(Thread, &Context) != 0;
						// The return address of a leaf function (memory copies) is on top of the stack.
						if (bRead) { Caller = *reinterpret_cast<const uint64*>(Context.Rsp); }
						ResumeThread(Thread);
					}
					if (bRead) { Counters.Add(Context.Rip); Callers.Add(Caller); }
					FPlatformProcess::Sleep(0.0005f);
				}
				CloseHandle(Thread);
				return 0;
			}
		} Sampler;
		FPlatformStackWalk::InitStackWalking();
		FRunnableThread* Thread = FRunnableThread::Create(&Sampler, TEXT("EvoSampler"), 0, TPri_AboveNormal);
		Work();
		Sampler.bStop = true;
		Thread->WaitForCompletion();
		delete Thread;
		TMap<FString, int32> Functions, Places;
		TMap<uint64, FProgramCounterSymbolInfo> Known;
		auto Resolve = [&Known](uint64 Counter) -> const FProgramCounterSymbolInfo&
		{
			FProgramCounterSymbolInfo* Info = Known.Find(Counter);
			if (!Info)
			{
				Info = &Known.Add(Counter);
				FPlatformStackWalk::ProgramCounterToSymbolInfo(Counter, *Info);
			}
			return *Info;
		};
		for (int32 I = 0; I < Sampler.Counters.Num(); ++I)
		{
			const FProgramCounterSymbolInfo& Info = Resolve(Sampler.Counters[I]);
			FString Function = ANSI_TO_TCHAR(Info.FunctionName);
			// Engine and system code (allocator, memory copies) is told with the function that called it.
			if (!Function.Contains(TEXT("UEvo")) && !Function.Contains(TEXT("FEvo"))) { Function += FString(TEXT(" < ")) + ANSI_TO_TCHAR(Resolve(Sampler.Callers[I]).FunctionName); }
			++Functions.FindOrAdd(Function);
			++Places.FindOrAdd(FString::Printf(TEXT("%s:%d"), *FPaths::GetCleanFilename(ANSI_TO_TCHAR(Info.Filename)), Info.LineNumber));
		}
		const int32 Total = FMath::Max(1, Sampler.Counters.Num());
		auto Print = [Total, Lines](TMap<FString, int32>& Table, const TCHAR* Title)
		{
			Table.ValueSort(TGreater<int32>());
			UE_LOG(LogEvolution, Display, TEXT("evo.StepSamples: %d samples by %s"), Total, Title);
			int32 Left = Lines;
			for (const TPair<FString, int32>& Entry : Table)
			{
				if (--Left < 0) { break; }
				UE_LOG(LogEvolution, Display, TEXT("  %5.1f %%  %s"), 100.0 * Entry.Value / Total, *Entry.Key);
			}
		};
		Print(Functions, TEXT("function"));
		Print(Places, TEXT("line"));
	}

	static void StepSamples(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		if (!Sim || !Sim->IsRunning()) { return; }
		const float Minutes = Args.Num() ? FCString::Atof(*Args[0]) : 10.f;
		const EEvoTimeSpeed Speed = Sim->GetTimeSpeed();
		SampleGameThread([Sim, Minutes] { Sim->RunHeadless(Minutes * 60.f); }, Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 45);
		Sim->SetTimeSpeed(Speed);
	}

#endif

	/** Time to turn a genome into a body: paid once per birth. Random genomes from their own stream. */
	static void PhenotypeCost(const TArray<FString>& Args, UWorld* World)
	{
		const auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		if (!Config) { return; }
		const int32 Count = FMath::Max(1, Args.Num() ? FCString::Atoi(*Args[0]) : 20000);
		FRandomStream Random(7);
		TArray<FEvoGenome> Genomes;
		for (int32 I = 0; I < 256; ++I)
		{
			FEvoGenome& G = Genomes.Add_GetRef(Config->MakeDefaultGenome());
			for (int32 Gene = 0; Gene < Config->NumGenes(); ++Gene) { G.Set(Gene, Random.FRand()); }
			for (int32 M = 0; M < Config->NumModules(); ++M) { G.SetModule(M, Random.RandRange(Config->Modules[M].MinLevel, Config->Modules[M].MaxLevel)); }
		}
		double Sum = 0.0;
		const double Start = FPlatformTime::Seconds();
		for (int32 I = 0; I < Count; ++I) { Sum += Sim->ComputePhenotype(Genomes[I % Genomes.Num()], 0).BaseBurn; }
		const double Micro = (FPlatformTime::Seconds() - Start) * 1.0e6 / Count;
		UE_LOG(LogEvolution, Display, TEXT("evo.PhenotypeCost: %.3f us per phenotype over %d computations of %d random genomes (mean burn %.3f)"), Micro, Count, Genomes.Num(), Sum / Count);
	}

	static FAutoConsoleCommandWithWorldAndArgs PhenotypeCommand(TEXT("evo.PhenotypeCost"), TEXT("evo.PhenotypeCost [count]: time to compute a phenotype (once per birth)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PhenotypeCost));
	static FAutoConsoleCommandWithWorldAndArgs BodiesCommand(TEXT("evo.WitnessBodies"), TEXT("evo.WitnessBodies [name]: write fixed bodies (body plan, physiology, abilities, joints at rest) to Saved/Witness/<name>"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Bodies));
	static FAutoConsoleCommandWithWorldAndArgs MemoryCommand(TEXT("evo.Memory"), TEXT("evo.Memory: size of genomes, phenotypes, creatures, poses and saves, now and at the population cap"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Memory));
#if PLATFORM_WINDOWS
	static FAutoConsoleCommandWithWorldAndArgs StepSamplesCommand(TEXT("evo.StepSamples"), TEXT("evo.StepSamples [minutes] [lines]: simulate headless while sampling the game thread, and log the functions and source lines where it was met most"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StepSamples));
#endif
	static FAutoConsoleCommandWithWorldAndArgs StepCostCommand(TEXT("evo.StepCost"), TEXT("evo.StepCost [minutes] [population] [parts]: simulate headless, topped up to that population, and time each system of every step (mean, p95, p99, max)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StepCost));
}
#endif
