// Evolution — the planet of a world, and the time that goes by on it.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "DynamicRHI.h"
#include "Engine/World.h"
#include "RenderTimer.h"

UEvoSimulationSubsystem* UEvoSimulationSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
}

UEvoSimulation* UEvoSimulation::Get(const UObject* WorldContextObject)
{
	const UEvoSimulationSubsystem* Owner = UEvoSimulationSubsystem::Get(WorldContextObject);
	return Owner ? Owner->GetSimulation() : nullptr;
}

bool UEvoSimulationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UEvoSimulationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Simulation = NewObject<UEvoSimulation>(this);
	// The first to be told: whoever hears of a new planet after it finds its time at the start.
	Simulation->OnSimulationStarted.AddDynamic(this, &UEvoSimulationSubsystem::HandleSimulationStarted);
}

void UEvoSimulationSubsystem::Deinitialize()
{
	Simulation->Close();
	Super::Deinitialize();
}

TStatId UEvoSimulationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoSimulationSubsystem, STATGROUP_Tickables);
}

void UEvoSimulationSubsystem::HandleSimulationStarted()
{
	Accumulator = 0.f;
	SplitSeconds = 0.f;
	TimeSpeed = EEvoTimeSpeed::Normal;
	SpeedBeforePause = EEvoTimeSpeed::Normal;
	UE_LOG(LogEvolution, Log, TEXT("Simulation %s: seed %d, t=%.1fs, %d cells, %d creatures, %d species"), Simulation->GetStepCount() == 0 ? TEXT("started") : TEXT("restored"), Simulation->GetSeed(),
		Simulation->GetSimTime(), Simulation->GetNumCells(), Simulation->GetTotalPopulation(), Simulation->GetAllSpecies().Num());
}

double UEvoSimulationSubsystem::ComputeFrameBudget(const UEvoSimulationConfig& Config)
{
	const float Goal = FrameGoal >= 0.f ? FrameGoal : Config.TargetFrameRate;
	if (Goal <= 0.f) { return Config.FrameBudgetMs; }
	// The last frame of the game thread without its steps: up at once, down slowly, so a costly frame is not followed by a worse one.
	const double Rest = FMath::Max(0.0, FPlatformTime::ToMilliseconds(GGameThreadTime) - LastTickMs);
	RestOfFrameMs = Rest > RestOfFrameMs ? FMath::Lerp(RestOfFrameMs, Rest, 0.5) : FMath::Lerp(RestOfFrameMs, Rest, 0.05);
	// A frame the render thread or the graphics card holds back anyway leaves its time to the steps: when they do so frame after
	// frame, not after a single late one (the steps would then make a second late frame).
	const double Drawing = FMath::Max<double>(FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
	DrawingMs = FMath::Lerp(DrawingMs, Drawing, Drawing > DrawingMs ? 0.05 : 0.5);
	return FMath::Clamp(FMath::Max(1000.0 / Goal, DrawingMs) - RestOfFrameMs, FMath::Min(Config.MinFrameBudgetMs, Config.FrameBudgetMs), Config.FrameBudgetMs);
}

void UEvoSimulationSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UEvoSimulationConfig* Config = Simulation->GetConfig();
	const double BudgetMs = Config ? ComputeFrameBudget(*Config) : 0.0;
	LastTickSteps = 0;
	LastTickMs = 0.0;

	if (!Simulation->IsRunning() || IsPaused() || !Config)
	{
		return;
	}

	const float StepDt = Simulation->GetStepDuration();
	if (SplitSeconds > 0.f)
	{
		SplitSeconds -= DeltaTime;
		if (SplitSeconds <= 0.f && bPauseAfterSplit)
		{
			SetTimeSpeed(EEvoTimeSpeed::Paused);
			return;
		}
	}
	Accumulator += DeltaTime * GetTimeScale();

	const double StartSeconds = FPlatformTime::Seconds();
	int32 Steps = 0;
	while (Accumulator >= StepDt && Steps < Config->MaxStepsPerFrame)
	{
		Simulation->Step();
		++LastTickSteps;
		Accumulator -= StepDt;
		if (PauseStep > 0 && Simulation->GetStepCount() >= PauseStep)
		{
			PauseStep = 0;
			SetTimeSpeed(EEvoTimeSpeed::Paused);
		}
		if (SplitSeconds > 0.f || IsPaused()) { break; }
		++Steps;
		// Stops before the step that would not fit (as long as the mean of this frame's).
		const double SpentMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
		if (SpentMs + SpentMs / Steps > BudgetMs)
		{
			break;
		}
	}

	// Never accumulate a backlog we cannot catch up with: the simulation slows down instead of freezing the game.
	LastTickMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
	DroppedSeconds += FMath::Max(0.f, Accumulator - StepDt);
	Accumulator = FMath::Min(Accumulator, StepDt);
}

float UEvoSimulationSubsystem::GetInterpolationAlpha() const
{
	return IsPaused() ? 0.f : FMath::Clamp(Accumulator / Simulation->GetStepDuration(), 0.f, 1.f);
}

float UEvoSimulationSubsystem::GetTimeScale() const
{
	const UEvoSimulationConfig* Config = Simulation->GetConfig();
	if (!Config)
	{
		return 1.f;
	}
	if (SplitSeconds > 0.f && !IsPaused()) { return Config->SpeciationSlowMotionSpeed; }
	switch (TimeSpeed)
	{
	case EEvoTimeSpeed::Paused:		return 0.f;
	case EEvoTimeSpeed::Normal:		return Config->NormalSpeed;
	case EEvoTimeSpeed::Fast:		return Config->FastSpeed;
	case EEvoTimeSpeed::VeryFast:	return Config->VeryFastSpeed;
	}
	return 1.f;
}

void UEvoSimulationSubsystem::PresentSplit(bool bPauseAfter)
{
	const UEvoSimulationConfig* Config = Simulation->GetConfig();
	if (IsPaused() || !Config) { return; }
	SplitSeconds = Config->SpeciationSlowMotionSeconds;
	bPauseAfterSplit = bPauseAfter;
	if (SplitSeconds <= 0.f && bPauseAfter) { SetTimeSpeed(EEvoTimeSpeed::Paused); }
}

void UEvoSimulationSubsystem::SetTimeSpeed(EEvoTimeSpeed NewSpeed)
{
	SplitSeconds = 0.f;
	if (NewSpeed == TimeSpeed)
	{
		return;
	}
	if (NewSpeed == EEvoTimeSpeed::Paused)
	{
		SpeedBeforePause = TimeSpeed;
	}
	TimeSpeed = NewSpeed;
	OnTimeSpeedChanged.Broadcast(TimeSpeed);
}

void UEvoSimulationSubsystem::TogglePause()
{
	SetTimeSpeed(IsPaused() ? (SpeedBeforePause == EEvoTimeSpeed::Paused ? EEvoTimeSpeed::Normal : SpeedBeforePause) : EEvoTimeSpeed::Paused);
}

void UEvoSimulationSubsystem::IncreaseSpeed()
{
	switch (TimeSpeed)
	{
	case EEvoTimeSpeed::Paused:	SetTimeSpeed(EEvoTimeSpeed::Normal); break;
	case EEvoTimeSpeed::Normal:	SetTimeSpeed(EEvoTimeSpeed::Fast); break;
	default:					SetTimeSpeed(EEvoTimeSpeed::VeryFast); break;
	}
}

void UEvoSimulationSubsystem::DecreaseSpeed()
{
	switch (TimeSpeed)
	{
	case EEvoTimeSpeed::VeryFast:	SetTimeSpeed(EEvoTimeSpeed::Fast); break;
	case EEvoTimeSpeed::Fast:		SetTimeSpeed(EEvoTimeSpeed::Normal); break;
	default:						SetTimeSpeed(EEvoTimeSpeed::Paused); break;
	}
}
