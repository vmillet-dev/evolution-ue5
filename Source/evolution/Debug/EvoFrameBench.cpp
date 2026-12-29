// Evolution — cost of a rendered frame at a given population and speed: frame, game thread, render thread, GPU, simulation,
// and the speed really reached (decision 11: 144 frames per second at least, 2 000 animals, x100).

#include "Core/EvoTypes.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"

#if !UE_BUILD_SHIPPING
namespace EvoFrameBench
{
	struct FSample
	{
		float Frame = 0.f, Game = 0.f, Render = 0.f, Gpu = 0.f, Sim = 0.f;
		int32 Steps = 0, Population = 0;
	};

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		float Seconds = 20.f;
		float Warmup = 3.f;
		int32 Target = 2000;
		/** Real seconds between two top-ups: at x100 the animals added starve within a second. */
		float Hold = 1.f;
		EEvoTimeSpeed Speed = EEvoTimeSpeed::VeryFast;
		/** The game paused itself (birth of a species...): resumed, and the frame not counted. */
		int32 Resumed = 0;
		float Elapsed = 0.f;
		double SimStart = 0.0, SimLast = 0.0, Dropped = 0.0;
		bool bTopUp = false;
		TArray<FSample> Samples;
		FTSTicker::FDelegateHandle Handle;
	};
	static TUniquePtr<FRun> Current;

	/** Brings the population up to Target with copies of the founders of the first species, spread over the land (disposable world). */
	int32 TopUp(UEvoSimulation& Sim, int32 Target)
	{
		const int32 Missing = FMath::Min(Target, Sim.GetConfig()->MaxCreatures) - Sim.GetTotalPopulation();
		if (Missing <= 0 || Sim.GetAllSpecies().IsEmpty()) { return 0; }
		const FEvoHexGrid& Grid = Sim.GetGrid();
		int32 Added = 0;
		for (int32 Cell = 0, Tries = 0; Added < Missing && Tries < 4 * Grid.Num(); ++Tries, Cell = (Cell + 97) % Grid.Num())
		{
			if (Sim.GetAltitudes()[Cell] < 0.f || Sim.GetBiomass()[Cell] < 20.f) { continue; }
			Added += Sim.SpawnCreatures(0, Sim.GetAllSpecies()[0].FounderGenome, Cell, FMath::Min(4, Missing - Added), 1.f);
		}
		return Added;
	}

	static double Percentile(TArray<float> Values, double Share)
	{
		if (Values.IsEmpty()) { return 0.0; }
		Values.Sort();
		return Values[FMath::Clamp(FMath::CeilToInt(Share * Values.Num()) - 1, 0, Values.Num() - 1)];
	}

	static void Report(FRun& Run, UEvoSimulation& Sim)
	{
		const int32 Count = Run.Samples.Num();
		if (Count == 0) { return; }
		TArray<float> Frame, Game, Render, Gpu, SimMs;
		double FrameSum = 0.0, Steps = 0.0, Population = 0.0, SimSum = 0.0;
		int32 Slow = 0, Late = 0;
		for (const FSample& S : Run.Samples)
		{
			Frame.Add(S.Frame); Game.Add(S.Game); Render.Add(S.Render); Gpu.Add(S.Gpu); SimMs.Add(S.Sim);
			FrameSum += S.Frame; Steps += S.Steps; Population += S.Population; SimSum += S.Sim;
			Slow += S.Frame > 1000.f / 144.f;
			Late += S.Frame > 9.f;
		}
		const double RealSeconds = FrameSum / 1000.0;
		const double Speed = (Run.SimLast - Run.SimStart) / FMath::Max(RealSeconds, 1e-3);
		const double MeanFrame = FrameSum / Count;
		UE_LOG(LogEvolution, Display, TEXT("evo.FrameCost: %d frames over %.1f s, %.0f animals on average, asked x%.0f, reached x%.1f (%.2f steps per frame, %.0f simulated seconds given up, game resumed %d times)"),
			Count, RealSeconds, Population / Count, UEvoSimulationSubsystem::Get(&Sim)->GetTimeScale(), Speed, Steps / Count, Run.Dropped, Run.Resumed);
		UE_LOG(LogEvolution, Display, TEXT("  frame %.2f ms mean (%.0f fps), p95 %.2f, p99 %.2f, max %.2f; %.1f %% of frames slower than 144 fps (6.94 ms), %.1f %% over 9 ms"),
			MeanFrame, 1000.0 / MeanFrame, Percentile(Frame, 0.95), Percentile(Frame, 0.99), Percentile(Frame, 1.0), 100.0 * Slow / Count, 100.0 * Late / Count);
		UE_LOG(LogEvolution, Display, TEXT("  game thread %.2f ms p50, %.2f p95 (simulation %.2f ms mean, %.2f p95, %.3f ms per step); render thread %.2f p50, %.2f p95; GPU %.2f p50, %.2f p95"),
			Percentile(Game, 0.5), Percentile(Game, 0.95), SimSum / Count, Percentile(SimMs, 0.95), Steps > 0 ? SimSum / Steps : 0.0, Percentile(Render, 0.5), Percentile(Render, 0.95), Percentile(Gpu, 0.5), Percentile(Gpu, 0.95));
		UE_LOG(LogEvolution, Display, TEXT("  without the simulation the game thread needs %.2f ms p50, %.2f p95: what the frame leaves to the simulation at 144 fps is %.2f ms"),
			Percentile(Game, 0.5) - Percentile(SimMs, 0.5), Percentile(Game, 0.95) - Percentile(SimMs, 0.95), 1000.0 / 144.0 - (Percentile(Game, 0.95) - Percentile(SimMs, 0.95)));
		// When the slowest ones came: alone, all together, or at regular intervals.
		TArray<int32> Order;
		for (int32 I = 0; I < Count; ++I) { if (Run.Samples[I].Frame > 9.f) { Order.Add(I); } }
		Order.Sort([&Run](int32 A, int32 B) { return Run.Samples[A].Frame > Run.Samples[B].Frame; });
		Order.SetNum(FMath::Min(Order.Num(), 12));
		Order.Sort();
		FString Slowest;
		double At = 0.0;
		for (int32 I = 0; I < Count; ++I)
		{
			const FSample& S = Run.Samples[I];
			At += S.Frame / 1000.0;
			if (Order.Contains(I)) { Slowest += FString::Printf(TEXT(" %.1f ms at %.2f s (game %.1f, render %.1f, GPU %.1f);"), S.Frame, At, S.Game, S.Render, S.Gpu); }
		}
		if (!Slowest.IsEmpty()) { UE_LOG(LogEvolution, Display, TEXT("  slowest frames:%s"), *Slowest); }
	}

	static bool Tick(float DeltaTime)
	{
		FRun& Run = *Current;
		UWorld* World = Run.World.Get();
		UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim) { Current.Reset(); return false; }
		// A frame that prepared a world (evo.BenchRun) is no part of the warm-up.
		Run.Elapsed += FMath::Min(DeltaTime, 0.1f);
		if (UEvoSimulationSubsystem::Get(Sim)->GetTimeSpeed() != Run.Speed)
		{
			UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(Run.Speed);
			++Run.Resumed;
			Run.bTopUp = true;
		}
		// Births and deaths move the population: the frames spent adding animals are not counted.
		const bool bAdded = Run.Elapsed > 0.5f && FMath::Fmod(Run.Elapsed, Run.Hold) < DeltaTime && TopUp(*Sim, Run.Target) > 0;
		if (Run.Elapsed < Run.Warmup)
		{
			Run.SimStart = Run.SimLast = Sim->GetSimTime();
			Run.Dropped = UEvoSimulationSubsystem::Get(Sim)->GetDroppedSeconds();
			return true;
		}
		if (!bAdded && !Run.bTopUp)
		{
			FSample& S = Run.Samples.AddDefaulted_GetRef();
			S.Frame = DeltaTime * 1000.f;
			S.Game = FPlatformTime::ToMilliseconds(GGameThreadTime);
			S.Render = FPlatformTime::ToMilliseconds(GRenderThreadTime);
			S.Gpu = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
			S.Sim = static_cast<float>(UEvoSimulationSubsystem::Get(Sim)->GetLastTickMs());
			S.Steps = UEvoSimulationSubsystem::Get(Sim)->GetLastTickSteps();
			S.Population = Sim->GetTotalPopulation();
			Run.SimLast = Sim->GetSimTime();
		}
		else
		{
			// The speed reached is measured on the counted frames only.
			Run.SimStart += Sim->GetSimTime() - Run.SimLast;
			Run.SimLast = Sim->GetSimTime();
		}
		Run.bTopUp = bAdded;
		if (Run.Elapsed < Run.Warmup + Run.Seconds) { return true; }
		Run.Dropped = UEvoSimulationSubsystem::Get(Sim)->GetDroppedSeconds() - Run.Dropped;
		Report(Run, *Sim);
		Current.Reset();
		return false;
	}

	/** evo.FrameCost <seconds> [population] [speed] [hold]: needs a rendered game; the camera stays where it is. */
	static void Start(const TArray<FString>& Args, UWorld* World)
	{
		UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Sim || !Sim->IsRunning() || Current) { return; }
		Current = MakeUnique<FRun>();
		Current->World = World;
		Current->Seconds = Args.Num() ? FCString::Atof(*Args[0]) : 20.f;
		Current->Target = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 2000;
		const int32 Speed = Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 100;
		Current->Hold = FMath::Max(0.02f, Args.Num() > 3 ? FCString::Atof(*Args[3]) : 1.f);
		Current->Speed = Speed >= 100 ? EEvoTimeSpeed::VeryFast : Speed >= 10 ? EEvoTimeSpeed::Fast : Speed > 0 ? EEvoTimeSpeed::Normal : EEvoTimeSpeed::Paused;
		UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(Current->Speed);
		TopUp(*Sim, Current->Target);
		UE_LOG(LogEvolution, Display, TEXT("evo.FrameCost: %d animals, x%d, frame budget of the simulation %.1f ms at most (aiming at %.0f fps), %d steps per frame at most"), Sim->GetTotalPopulation(), Speed, Sim->GetConfig()->FrameBudgetMs, Sim->GetConfig()->TargetFrameRate, Sim->GetConfig()->MaxStepsPerFrame);
		Current->Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Tick));
	}

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.FrameCost"), TEXT("evo.FrameCost <seconds> [population] [speed] [hold]: measure rendered frames (frame, game thread, render, GPU, simulation) at that population and speed, and the speed reached; the population is topped up every <hold> real seconds (default 1)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Start));
}
#endif
