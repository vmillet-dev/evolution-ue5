// Evolution — objective tracking.

#include "Objectives/EvoObjectiveSubsystem.h"
#include "Core/EvoOptions.h"
#include "Objectives/EvoObjective.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "EvoObjectives"

UEvoObjectiveSubsystem* UEvoObjectiveSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvoObjectiveSubsystem>() : nullptr;
}

bool UEvoObjectiveSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UEvoObjectiveSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoObjectiveSubsystem, STATGROUP_Tickables);
}

void UEvoObjectiveSubsystem::StartLevel(UEvoLevelDefinition* InLevel, int32 StartObjectiveIndex, float StartTime)
{
	Level = InLevel;
	CurrentIndex = FMath::Max(0, StartObjectiveIndex);
	CurrentProgress = 0.f;
	CurrentProgressText = FText::GetEmpty();
	bLevelComplete = Level == nullptr || Level->bIsBackgroundLevel || CurrentIndex >= GetObjectiveCount();
	TimeInObjective = 0.f;
	ShownHints.Reset();
	ActiveHintIndex = INDEX_NONE;
	ActiveHint = FText::GetEmpty();
	ActivateCurrent();
	if (ActiveObjective && StartTime >= 0.f) { ActiveObjective->StartTime = StartTime; }
	ApplyClimateEvent();
	if (UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this))
	{
		JudgedWorld = Simulation->GetWorldGeneration();
		Simulation->OnStatisticsUpdated.AddUniqueDynamic(this, &ThisClass::HandleStatistics);
	}
	Measure();
}

bool UEvoObjectiveSubsystem::IsChallenge() const { return Level && Level->Challenge.bEnabled; }

void UEvoObjectiveSubsystem::HandleStatistics()
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Level || Level->bIsBackgroundLevel || !Simulation || Simulation->GetLevel() != Level || Simulation->GetWorldGeneration() != JudgedWorld
		|| Simulation->GetSetup().Outcome != EEvoGameOutcome::Running)
	{
		return;
	}
	Judge();
	if (IsChallenge()) { JudgeChallenge(); }
}

void UEvoObjectiveSubsystem::JudgeChallenge()
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const FEvoChallengeRules& Rules = Level->Challenge;
	EEvoGameOutcome Outcome = EEvoGameOutcome::Running;
	EEvoLossReason Reason = EEvoLossReason::None;
	if (bLevelComplete) { Outcome = EEvoGameOutcome::Won; }
	else if (Simulation->GetTotalPopulation() == 0 && Simulation->GetSimTime() > 1.f) { Outcome = EEvoGameOutcome::Lost; Reason = EEvoLossReason::Extinction; }
	else if (Rules.bLineageMustSurvive && Simulation->GetSimTime() > 1.f && Simulation->CountFirstLineage() == 0) { Outcome = EEvoGameOutcome::Lost; Reason = EEvoLossReason::Lineage; }
	else if (Rules.MinutesLimit > 0.f && Simulation->GetSimTime() >= 60.f * Rules.MinutesLimit) { Outcome = EEvoGameOutcome::Lost; Reason = EEvoLossReason::Time; }
	if (Outcome == EEvoGameOutcome::Running) { return; }
	Simulation->SetOutcome(Outcome, Reason);
	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
	{
		const bool bWon = Outcome == EEvoGameOutcome::Won;
		FEvoJournalEntry Entry;
		Entry.Title = bWon ? LOCTEXT("TitleChallengeWon", "Challenge won") : LOCTEXT("TitleChallengeLost", "Challenge lost");
		Entry.Brief = Level->Title;
		Entry.Message = FText::Format(bWon ? LOCTEXT("ChallengeWon", "Challenge won: {0}.") : LOCTEXT("ChallengeLost", "Challenge lost: {0}. The planet goes on living."), Level->Title);
		Entry.Category = bWon ? EEvoJournalCategory::Objective : EEvoJournalCategory::Danger;
		Entry.bMajor = true;
		Journal->AddWritten(MoveTemp(Entry));
	}
	OnChallengeEnded.Broadcast();
}

void UEvoObjectiveSubsystem::ApplyClimateEvent()
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !Level)
	{
		return;
	}
	const UEvoObjective* Objective = bLevelComplete ? nullptr : GetCurrentObjective();
	if (Objective && Objective->ClimateDriftPerMinute != 0.f)
	{
		Simulation->SetClimateDrift(Objective->ClimateDriftPerMinute, Objective->MaxClimateDrift);
	}
	else
	{
		Simulation->SetClimateDrift(Simulation->GetPlanetParams().TemperatureDriftPerMinute, Simulation->GetPlanetParams().MaxTemperatureDrift);
	}
}

UEvoObjective* UEvoObjectiveSubsystem::GetCurrentObjective() const
{
	return ActiveObjective;
}

void UEvoObjectiveSubsystem::ActivateCurrent()
{
	ActiveObjective = !bLevelComplete && Level->Objectives[CurrentIndex] ? DuplicateObject<UEvoObjective>(Level->Objectives[CurrentIndex].Get(), this) : nullptr;
	if (ActiveObjective) { ActiveObjective->Activate(UEvoSimulationSubsystem::Get(this)); }
}

int32 UEvoObjectiveSubsystem::GetObjectiveCount() const
{
	return Level ? Level->Objectives.Num() : 0;
}

void UEvoObjectiveSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Level || Level->bIsBackgroundLevel)
	{
		return;
	}

	UpdateHints(DeltaTime);

	// A relief changed while time is stopped is read too.
	MeasureTimer -= DeltaTime;
	if (MeasureTimer <= 0.f)
	{
		MeasureTimer = 0.25f;
		Measure();
	}
}

void UEvoObjectiveSubsystem::Measure()
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const UEvoObjective* Objective = GetCurrentObjective();
	// A challenge already decided keeps what it was decided on: loaded again, with more animals than on its last day, it does not reach its goal afterwards.
	if (bLevelComplete || !Objective || !Simulation || !Simulation->IsRunning() || Simulation->GetSetup().Outcome != EEvoGameOutcome::Running)
	{
		return;
	}
	CurrentProgress = FMath::Clamp(Objective->EvaluateProgress(Simulation), 0.f, 1.f);
	CurrentProgressText = Objective->GetProgressText(Simulation);
}

void UEvoObjectiveSubsystem::Judge()
{
	Measure();
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const UEvoObjective* Objective = GetCurrentObjective();
	if (bLevelComplete || !Objective || CurrentProgress < 1.f || Simulation->GetSimTime() - Objective->StartTime < Objective->MinActiveSeconds)
	{
		return;
	}

	const int32 CompletedIndex = CurrentIndex;
	if (UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this))
	{
		Powers->AddEnergy(Objective->EnergyReward);
	}
	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
	{
		FEvoJournalEntry Entry;
		Entry.Brief = Objective->Description;
		Entry.Message = FText::Format(LOCTEXT("ObjectiveDone", "Objective complete: {0}"), Objective->Description);
		Entry.Category = EEvoJournalCategory::Objective;
		Entry.bMajor = true;
		Journal->AddWritten(MoveTemp(Entry));
	}

	++CurrentIndex;
	TimeInObjective = 0.f;
	CurrentProgress = 0.f;
	bLevelComplete = CurrentIndex >= GetObjectiveCount();
	ActivateCurrent();
	ApplyClimateEvent();
	UEvoSimulationSubsystem::Get(this)->CompleteResearchObjective();
	OnObjectiveCompleted.Broadcast(CompletedIndex);

	if (bLevelComplete)
	{
		if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this); Journal && !IsChallenge())
		{
			FEvoJournalEntry Entry;
			Entry.Title = LOCTEXT("LevelDoneTitle", "Every objective is reached");
			Entry.Brief = LOCTEXT("LevelDoneBrief", "This world is alive");
			Entry.Message = LOCTEXT("LevelDone", "All objectives are complete. Your world is alive!");
			Entry.Category = EEvoJournalCategory::Objective;
			Entry.bMajor = true;
			Journal->AddWritten(MoveTemp(Entry));
		}
		OnLevelCompleted.Broadcast();
	}
	else if (ActiveObjective)
	{
		CurrentProgressText = ActiveObjective->GetProgressText(Simulation);
	}
}

void UEvoObjectiveSubsystem::UpdateHints(float DeltaTime)
{
	TimeInObjective += DeltaTime;
	if (!UEvoOptions::Values().bHints)
	{
		ActiveHintIndex = INDEX_NONE;
		ActiveHint = FText::GetEmpty();
		return;
	}

	if (ActiveHintIndex != INDEX_NONE)
	{
		ActiveHintRemaining -= DeltaTime;
		if (ActiveHintRemaining <= 0.f)
		{
			ActiveHintIndex = INDEX_NONE;
			ActiveHint = FText::GetEmpty();
		}
		return;
	}

	for (int32 Index = 0; Index < Level->Hints.Num(); ++Index)
	{
		const FEvoTutorialHint& Hint = Level->Hints[Index];
		const bool bObjectiveMatches = Hint.ObjectiveIndex < 0 || Hint.ObjectiveIndex == CurrentIndex;
		if (!ShownHints.Contains(Index) && bObjectiveMatches && TimeInObjective >= Hint.Delay)
		{
			ShownHints.Add(Index);
			ActiveHintIndex = Index;
			ActiveHintRemaining = Hint.Duration;
			ActiveHint = Hint.Text;
			break;
		}
	}
}

#undef LOCTEXT_NAMESPACE
