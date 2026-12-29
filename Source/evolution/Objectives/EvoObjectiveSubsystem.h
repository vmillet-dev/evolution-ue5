// Evolution — tracks the level's objectives and contextual hints.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvoObjectiveSubsystem.generated.h"

class UEvoLevelDefinition;
class UEvoObjective;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEvoObjectiveEvent, int32, ObjectiveIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FEvoLevelEvent);

/**
 * Evaluates the current objective a few times per second, rewards completion, and moves to
 * the next one. Objectives are completed in order.
 */
UCLASS()
class EVOLUTION_API UEvoObjectiveSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoObjectiveSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	void StartLevel(UEvoLevelDefinition* InLevel, int32 StartObjectiveIndex = 0, float StartTime = -1.f);

	UFUNCTION(BlueprintPure, Category = "Evolution|Objectives")
	UEvoObjective* GetCurrentObjective() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Objectives")
	int32 GetCurrentObjectiveIndex() const { return CurrentIndex; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Objectives")
	int32 GetObjectiveCount() const;

	/** Cached progress of the current objective in [0, 1]. */
	UFUNCTION(BlueprintPure, Category = "Evolution|Objectives")
	float GetCurrentProgress() const { return CurrentProgress; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Objectives")
	FText GetCurrentProgressText() const { return CurrentProgressText; }

	UFUNCTION(BlueprintPure, Category = "Evolution|Objectives")
	bool IsLevelComplete() const { return bLevelComplete; }

	/** Hint to display now (empty if none). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Objectives")
	FText GetActiveHint() const { return ActiveHint; }

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Objectives")
	FEvoObjectiveEvent OnObjectiveCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Evolution|Objectives")
	FEvoLevelEvent OnLevelCompleted;

	/** The challenge has just been won or lost: the report can be read. */
	UPROPERTY(BlueprintAssignable, Category = "Evolution|Objectives")
	FEvoLevelEvent OnChallengeEnded;

	bool IsChallenge() const;

private:
	/** Reads how far the objective is, for the screen. Decides nothing. */
	void Measure();
	/** Is it reached? Then its reward, and the next one. */
	void Judge();
	/** Objectives and challenges are judged at fixed steps of the simulation (its statistics), never at the pace of the screen: two identical games reach them at
	 *  the same step, whatever the speed and the machine. */
	UFUNCTION() void HandleStatistics();
	void JudgeChallenge();
	/** World these objectives were started for: a new one begins to count before they are started again. */
	uint32 JudgedWorld = 0;
	void ApplyClimateEvent();
	void UpdateHints(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UEvoLevelDefinition> Level;

	UPROPERTY(Transient) TObjectPtr<UEvoObjective> ActiveObjective;
	void ActivateCurrent();
	int32 CurrentIndex = 0;
	float CurrentProgress = 0.f;
	FText CurrentProgressText;
	bool bLevelComplete = false;
	float MeasureTimer = 0.f;

	float TimeInObjective = 0.f;
	TSet<int32> ShownHints;
	int32 ActiveHintIndex = INDEX_NONE;
	float ActiveHintRemaining = 0.f;
	FText ActiveHint;
};
