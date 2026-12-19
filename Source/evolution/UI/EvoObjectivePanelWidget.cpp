// Evolution — objective panel.

#include "UI/EvoObjectivePanelWidget.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Objectives/EvoObjective.h"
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
	SetText(StepText, FText::Format(LOCTEXT("ObjectiveStep", "OBJECTIVE {0} / {1}"), FText::AsNumber(Objectives->GetCurrentObjectiveIndex() + 1), FText::AsNumber(Count)));
	SetText(DescriptionText, Objective ? Objective->Description : FText::GetEmpty());
	SetText(ProgressText, Objectives->GetCurrentProgressText());
	ProgressBar->SetPercent(Objectives->GetCurrentProgress());
	ProgressBar->SetFillColorAndOpacity(ProgressColor);
}

#undef LOCTEXT_NAMESPACE
