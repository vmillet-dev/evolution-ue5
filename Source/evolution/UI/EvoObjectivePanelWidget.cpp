// Evolution — the goal.

#include "UI/EvoObjectivePanelWidget.h"
#include "UI/Kit/EvoStyled.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Objectives/EvoDirectorSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoGoal"

void UEvoObjectivePanelWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	Super::NativeConstruct();
}

void UEvoObjectivePanelWidget::HandleClicked()
{
	const AEvoPlayerController* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowBook(EEvoBookPage::Planet, 0); }
}

bool UEvoObjectivePanelWidget::CoversPoint(const FVector2D& ScreenPoint) const { return IsUnder(Button, ScreenPoint); }

void UEvoObjectivePanelWidget::Refresh()
{
	const UEvoObjectiveSubsystem* Objectives = GetObjectives();
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Objectives || !Simulation) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	auto Say = [](UTextBlock* Block, const FText& Text)
	{
		SetText(Block, Text);
		Block->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	};

	// The line under the gauge: time left in a challenge, otherwise the bonus goals proposed.
	const UEvoLevelDefinition* Level = Simulation->GetLevel();
	const bool bChallenge = Level && Level->Challenge.bEnabled, bLost = Simulation->GetSetup().Outcome == EEvoGameOutcome::Lost;
	const UEvoDirectorSubsystem* Director = UEvoDirectorSubsystem::Get(this);
	const int32 Bonus = Director ? Director->GetActiveChallenges().Num() : 0;
	FText Side;
	if (bChallenge && bLost) { Side = LOCTEXT("ChallengeLost", "Challenge lost"); }
	else if (bChallenge && Level->Challenge.MinutesLimit > 0.f && Simulation->GetSetup().Outcome == EEvoGameOutcome::Running)
	{
		Side = FText::Format(LOCTEXT("ChallengeLeft", "{0}, {1} min left"), Level->Title, FMath::Max(0, FMath::CeilToInt(Level->Challenge.MinutesLimit - Simulation->GetSimTime() / 60.f)));
	}
	else if (bChallenge) { Side = Level->Title; }
	else if (Bonus > 0)
	{
		Side = Bonus == 1 ? LOCTEXT("BonusOne", "One bonus goal under way") : Bonus == 2 ? LOCTEXT("BonusTwo", "Two bonus goals under way")
			: FText::Format(LOCTEXT("BonusMany", "{0} bonus goals under way"), Bonus);
	}
	Say(SideText, Side);
	EvoKit::SetTone(SideText, bChallenge && bLost ? EEvoTone::Ember : EEvoTone::Ivory);

	const UEvoObjective* Objective = Objectives->IsLevelComplete() ? nullptr : Objectives->GetCurrentObjective();
	Gauge->SetVisibility(Objective ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Say(ValueText, FText::GetEmpty());
	Say(ProgressText, FText::GetEmpty());
	Button->SetVisibility(Objective || Objectives->GetObjectiveCount() > 0 || !Side.IsEmpty() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (!Objective)
	{
		// Without a goal to reach the planet is simply lived in.
		Say(GoalText, Objectives->GetObjectiveCount() > 0 ? LOCTEXT("GoalsDone", "Every goal is reached") : FText::GetEmpty());
		return;
	}
	Say(GoalText, Objective->Description);
	// Measured now, like the species of the line below. A decided challenge keeps the numbers it was decided on.
	const bool bLive = Simulation->HasWorld() && Simulation->GetSetup().Outcome == EEvoGameOutcome::Running;
	const float Progress = bLive ? FMath::Clamp(Objective->EvaluateProgress(Simulation), 0.f, 1.f) : Objectives->GetCurrentProgress();
	const FText Told = bLive ? Objective->GetProgressText(Simulation) : Objectives->GetCurrentProgressText();
	const FText Number = bLive ? Objective->GetProgressValue(Simulation) : FText::GetEmpty();
	const FText Value = Number.IsEmpty() ? FText::AsPercent(FMath::FloorToFloat(Progress * 100.f) / 100.f) : Number;
	Say(ValueText, Value);
	if (Number.IsEmpty() && !Told.EqualTo(Value)) { Say(ProgressText, Told); }
	Gauge->SetValue(Progress);
}

bool UEvoObjectivePanelWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoObjectiveSubsystem* Objectives = GetObjectives();
	if (!Objectives || !IsUnder(Button, ScreenPoint)) { return false; }
	OutAnchor = Button->GetCachedGeometry();
	const int32 Count = Objectives->GetObjectiveCount();
	OutTip.Title = Count > 0 && !Objectives->IsLevelComplete() ? FText::Format(LOCTEXT("GoalTip", "Goal {0} of {1}"), Objectives->GetCurrentObjectiveIndex() + 1, Count) : LOCTEXT("GoalTipFree", "Goals");
	TArray<FText> Lines;
	if (const UEvoDirectorSubsystem* Director = UEvoDirectorSubsystem::Get(this))
	{
		for (const FEvoChallengeView& View : Director->GetActiveChallenges()) { Lines.Add(FText::Format(LOCTEXT("BonusTip", "Bonus: {0} ({1})"), View.Description, View.Progress)); }
	}
	OutTip.Body = FText::Join(FText::FromString(TEXT("\n")), Lines);
	OutTip.Note = LOCTEXT("GoalTipNote", "Click to read them all");
	return true;
}

#undef LOCTEXT_NAMESPACE
