// Evolution — objective panel.

#include "UI/EvoObjectivePanelWidget.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Objectives/EvoObjective.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Narrative/EvoDirectorSubsystem.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoObjectivePanelWidget::Refresh()
{
	const UEvoObjectiveSubsystem* Objectives = GetObjectives();
	if (!Objectives)
	{
		return;
	}

	TArray<FText> Lines;
	if (const auto* Director = UEvoDirectorSubsystem::Get(this))
	{
		for (const auto& View : Director->GetActiveChallenges())
		{
			Lines.Add(FText::Format(LOCTEXT("OptionalGoal", "◇ {0} · {1}"), View.Description, View.Progress));
		}
	}
	SetText(ChallengeText, FText::Join(FText::FromString(TEXT("\n")), Lines));
	const int32 Count = Objectives->GetObjectiveCount();
	if (Objectives->IsLevelComplete())
	{
		SetText(StepText, LOCTEXT("ObjectivesDone", "OBJECTIVES COMPLETE"));
		SetText(DescriptionText, LOCTEXT("FreePlay", "Keep shaping your world freely."));
		SetText(ProgressText, FText::GetEmpty());
		ProgressBar->SetPercent(1.f);
		ProgressBar->SetFillColorAndOpacity(CompleteColor);
		return;
	}

	const UEvoObjective* Objective = Objectives->GetCurrentObjective();
	FText Step = FText::Format(LOCTEXT("ObjectiveStep", "OBJECTIVE {0} / {1}"), FText::AsNumber(Objectives->GetCurrentObjectiveIndex() + 1), FText::AsNumber(Count));
	if (const auto* Sim = GetSimulation(); Sim && Sim->GetLevel() && Sim->GetLevel()->Challenge.bEnabled)
	{
		const float Limit = Sim->GetLevel()->Challenge.MinutesLimit;
		const FText Name = Sim->GetLevel()->Title;
		Step = Sim->GetSetup().Outcome == EEvoGameOutcome::Lost ? FText::Format(LOCTEXT("StepLost", "{0} · lost"), Name)
			: Limit > 0.f ? FText::Format(LOCTEXT("StepTime", "{0} · {1}/{2} · {3} min left"), Name, Objectives->GetCurrentObjectiveIndex() + 1, Count, FMath::Max(0, FMath::CeilToInt(Limit - Sim->GetSimTime() / 60.f)))
			: FText::Format(LOCTEXT("StepChallenge", "{0} · {1}/{2}"), Name, Objectives->GetCurrentObjectiveIndex() + 1, Count);
	}
	SetText(StepText, Step);
	SetText(DescriptionText, Objective ? Objective->Description : FText::GetEmpty());
	// Measured now, like the census next to it. A decided challenge keeps the numbers it was decided on.
	const UEvoSimulationSubsystem* Now = GetSimulation();
	const bool bLive = Objective && Now && Now->HasWorld() && Now->GetSetup().Outcome == EEvoGameOutcome::Running;
	SetText(ProgressText, bLive ? Objective->GetProgressText(Now) : Objectives->GetCurrentProgressText());
	ProgressBar->SetPercent(bLive ? FMath::Clamp(Objective->EvaluateProgress(Now), 0.f, 1.f) : Objectives->GetCurrentProgress());
	ProgressBar->SetFillColorAndOpacity(ProgressColor);
}

#undef LOCTEXT_NAMESPACE
