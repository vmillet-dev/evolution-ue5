// Evolution — season and speed.

#include "UI/EvoTimePanelWidget.h"
#include "UI/Kit/EvoStyled.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Core/EvoInputSettings.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoTime"

void UEvoTimePanelWidget::NativeConstruct()
{
	PauseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePause);
	NormalButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNormal);
	FastButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFast);
	VeryFastButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleVeryFast);
	Super::NativeConstruct();
}

void UEvoTimePanelWidget::SetSpeed(EEvoTimeSpeed Speed)
{
	if (UEvoSimulationSubsystem* Clock = GetClock())
	{
		Clock->SetTimeSpeed(Speed);
		Refresh();
	}
}

bool UEvoTimePanelWidget::CoversPoint(const FVector2D& ScreenPoint) const { return IsUnder(Speeds, ScreenPoint); }

void UEvoTimePanelWidget::Refresh()
{
	const UEvoSimulation* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	if (!Simulation || !Simulation->HasWorld() || !Controller) { return; }
	SetText(SeasonText, GetClock()->IsPaused() ? LOCTEXT("Stopped", "Time is stopped") : DescribeNow());

	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const EEvoTimeSpeed Speed = GetClock()->GetTimeSpeed();
	auto Mark = [&Style, Speed](EEvoTimeSpeed Value, UWidget* Line, UImage* Sign, UTextBlock* Text)
	{
		const bool bActive = Speed == Value;
		Line->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		const EEvoTone Ink = bActive ? EEvoTone::Ivory : EEvoTone::Quiet;
		if (Sign) { EvoKit::SetTone(Sign, Ink); }
		if (Text) { EvoKit::SetTone(Text, Ink); }
	};
	Mark(EEvoTimeSpeed::Paused, PauseMark, PauseSign, nullptr);
	Mark(EEvoTimeSpeed::Normal, NormalMark, NormalSign, nullptr);
	Mark(EEvoTimeSpeed::Fast, FastMark, nullptr, FastText);
	Mark(EEvoTimeSpeed::VeryFast, VeryFastMark, nullptr, VeryFastText);
}

FText UEvoTimePanelWidget::DescribeNow() const
{
	// Seasons are opposite on the two sides of the planet: that of the ground in the middle of the screen. Without any, only the year.
	const UEvoSimulation* Simulation = GetSimulation();
	const FText Season = Simulation->DescribeSeason(GetEvoController()->GetFocusCell());
	return Season.IsEmpty() ? FText::Format(LOCTEXT("YearOnly", "Year {0}"), Simulation->GetYear()) : FText::Format(LOCTEXT("SeasonYear", "{0}, year {1}"), EvoTell::Capital(Season), Simulation->GetYear());
}

bool UEvoTimePanelWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld()) { return false; }
	if (IsUnder(SeasonText, ScreenPoint))
	{
		// Under the whole panel: the speeds stay in sight.
		OutAnchor = GetCachedGeometry();
		int32 Generation = 0;
		for (const FEvoSpecies& S : Simulation->GetAllSpecies()) { Generation = FMath::Max(Generation, S.MaxGeneration); }
		// While time is stopped, the season is told here.
		OutTip.Title = GetClock()->IsPaused() && GetEvoController() ? DescribeNow() : Simulation->GetCalendar().GetTilt() > 0.f ? LOCTEXT("SeasonTip", "The season here") : LOCTEXT("NoSeasonTip", "A planet without seasons");
		OutTip.Body = FText::Format(LOCTEXT("SeasonTipBody", "Life began {0} ago and has reached generation {1}. A day lasts {2}, a year {3}."), UEvoJournalSubsystem::FormatDuration(Simulation->GetSimTime()), Generation,
			UEvoJournalSubsystem::FormatDuration(Simulation->GetCalendar().GetDaySeconds()), UEvoJournalSubsystem::FormatDuration(Simulation->GetCalendar().GetYearSeconds()));
		return true;
	}
	struct FSpeed { const UButton* Button; FText Title; FText Key; };
	const FSpeed Items[] = {
		{ PauseButton, GetClock()->IsPaused() ? LOCTEXT("ResumeTip", "Let time run") : LOCTEXT("PauseTip", "Stop time"), UEvoInputSettings::Word(this, TEXT("TogglePause")) },
		{ NormalButton, LOCTEXT("NormalTip", "Normal speed"), FText::GetEmpty() },
		{ FastButton, LOCTEXT("FastTip", "Ten times faster"), UEvoInputSettings::Word(this, TEXT("SpeedUp")) },
		{ VeryFastButton, LOCTEXT("VeryFastTip", "A hundred times faster"), UEvoInputSettings::Word(this, TEXT("SpeedUp")) } };
	for (const FSpeed& Item : Items)
	{
		if (!IsUnder(Item.Button, ScreenPoint)) { continue; }
		OutAnchor = Item.Button->GetCachedGeometry();
		OutTip.Title = Item.Title;
		if (!Item.Key.IsEmpty()) { OutTip.Keys.Add(Item.Key); }
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
