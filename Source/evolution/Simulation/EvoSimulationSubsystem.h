// Evolution — the planet of a world, and the time that goes by on it.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvoSimulationSubsystem.generated.h"

class UEvoSimulation;
class UEvoSimulationConfig;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoTimeSpeedEvent, EEvoTimeSpeed, NewSpeed);

/**
 * Owns the simulation of a world and makes its time go by: the speed the player chose, as many fixed steps as a frame has room for, the slow motion
 * of a split. Pace only: whatever the machine and the speed, the same steps give the same planet.
 */
UCLASS()
class EVOLUTION_API UEvoSimulationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null outside game worlds. UEvoSimulation::Get gives the planet itself. */
	static UEvoSimulationSubsystem* Get(const UObject* WorldContextObject);

	/** The same object as long as the world lives: a new game starts again inside it. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Simulation")
	UEvoSimulation* GetSimulation() const { return Simulation; }

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** A planet behind a menu: it lives, but nothing of it is ever kept nor written in the records, whatever level it comes from. */
	void SetBackdrop(bool bInBackdrop) { bBackdrop = bInBackdrop; }
	bool IsBackdrop() const { return bBackdrop; }

	// ---------------------------------------------------------------- Speed

	UFUNCTION(BlueprintCallable, Category = "Evolution|Time")
	void SetTimeSpeed(EEvoTimeSpeed NewSpeed);

	UFUNCTION(BlueprintPure, Category = "Evolution|Time")
	EEvoTimeSpeed GetTimeSpeed() const { return TimeSpeed; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Time")
	bool IsPaused() const { return TimeSpeed == EEvoTimeSpeed::Paused; }

	UFUNCTION(BlueprintCallable, Category = "Evolution|Time")
	void TogglePause();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Time")
	void IncreaseSpeed();

	UFUNCTION(BlueprintCallable, Category = "Evolution|Time")
	void DecreaseSpeed();

	/** Simulated seconds per second (0 when paused). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Time")
	float GetTimeScale() const;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Time")
	FEvoTimeSpeedEvent OnTimeSpeedChanged;

	/** Two species part: a short slow motion (UEvoSimulationConfig), then the chosen speed again, or a pause. */
	void PresentSplit(bool bPauseAfter);

	/** Pauses once the step counter reaches Step (0: never). For tests that compare two games at the same step. */
	void PauseAtStep(int64 Step) { PauseStep = Step; }

	// ---------------------------------------------------------------- Frames

	/** Frames per second to leave room for (below 0: those of the config). */
	void SetFrameGoal(float Frames) { FrameGoal = Frames; }

	/** Share of a step gone by but not simulated yet, to draw smoothly between two steps. */
	float GetInterpolationAlpha() const;

	/** Costs of the last frame: steps run, milliseconds they took, and simulated seconds given up since the start because the budget was too short (0: the chosen speed is really reached). */
	int32 GetLastTickSteps() const { return LastTickSteps; }
	double GetLastTickMs() const { return LastTickMs; }
	double GetDroppedSeconds() const { return DroppedSeconds; }

private:
	/** A new planet stands there: time starts again at the normal speed. */
	UFUNCTION() void HandleSimulationStarted();
	/** Milliseconds this frame may spend on steps. */
	double ComputeFrameBudget(const UEvoSimulationConfig& Config);

	UPROPERTY(Transient)
	TObjectPtr<UEvoSimulation> Simulation;

	bool bBackdrop = false;
	EEvoTimeSpeed TimeSpeed = EEvoTimeSpeed::Normal;
	EEvoTimeSpeed SpeedBeforePause = EEvoTimeSpeed::Normal;
	float SplitSeconds = 0.f;
	bool bPauseAfterSplit = false;
	int64 PauseStep = 0;
	/** Simulated seconds waiting for a step. */
	float Accumulator = 0.f;

	float FrameGoal = -1.f;
	int32 LastTickSteps = 0;
	double LastTickMs = 0.0;
	double DroppedSeconds = 0.0;
	/** What the game thread needs per frame besides the steps (milliseconds, smoothed). */
	double RestOfFrameMs = 0.0;
	/** Time the render thread or the graphics card needs for a frame, single late frames smoothed out. */
	double DrawingMs = 0.0;
};
