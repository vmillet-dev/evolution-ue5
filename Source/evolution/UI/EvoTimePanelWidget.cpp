// Evolution — season and speed.

#include "UI/EvoTimePanelWidget.h"
#include "UI/EvoKeys.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Narrative/EvoJournalSubsystem.h"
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
	if (UEvoSimulationSubsystem* Simulation = GetSimulation())
	{
		Simulation->SetTimeSpeed(Speed);
		Refresh();
	}
}

bool UEvoTimePanelWidget::CoversPoint(const FVector2D& ScreenPoint) const { return IsUnder(Speeds, ScreenPoint); }

void UEvoTimePanelWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	if (!Simulation || !Simulation->HasWorld() || !Controller) { return; }
	SetText(SeasonText, Simulation->IsPaused() ? LOCTEXT("Stopped", "Time is stopped") : DescribeNow());

	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const EEvoTimeSpeed Speed = Simulation->GetTimeSpeed();
	auto Mark = [&Style, Speed](EEvoTimeSpeed Value, UWidget* Line, UImage* Sign, UTextBlock* Text)
	{
		const bool bActive = Speed == Value;
		Line->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		const FLinearColor Ink = bActive ? Style.Ivory : Style.Quiet;
		if (Sign) { Sign->SetColorAndOpacity(Ink); }
		if (Text) { Text->SetColorAndOpacity(FSlateColor(Ink)); }
	};
	Mark(EEvoTimeSpeed::Paused, PauseMark, PauseSign, nullptr);
	Mark(EEvoTimeSpeed::Normal, NormalMark, NormalSign, nullptr);
	Mark(EEvoTimeSpeed::Fast, FastMark, nullptr, FastText);
	Mark(EEvoTimeSpeed::VeryFast, VeryFastMark, nullptr, VeryFastText);
}

FText UEvoTimePanelWidget::DescribeNow() const
{
	// Seasons are opposite on the two sides of the planet: that of the ground in the middle of the screen. Without any, only the year.
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FText Season = Simulation->DescribeSeason(GetEvoController()->GetFocusCell());
	return Season.IsEmpty() ? FText::Format(LOCTEXT("YearOnly", "Year {0}"), Simulation->GetYear()) : FText::Format(LOCTEXT("SeasonYear", "{0}, year {1}"), EvoTell::Capital(Season), Simulation->GetYear());
}

bool UEvoTimePanelWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld()) { return false; }
	if (IsUnder(SeasonText, ScreenPoint))
	{
		// Under the whole panel: the speeds stay in sight.
		OutAnchor = GetCachedGeometry();
		int32 Generation = 0;
		for (const FEvoSpecies& S : Simulation->GetAllSpecies()) { Generation = FMath::Max(Generation, S.MaxGeneration); }
		// While time is stopped, the season is told here.
		OutTip.Title = Simulation->IsPaused() && GetEvoController() ? DescribeNow() : Simulation->GetSeasonTilt() > 0.f ? LOCTEXT("SeasonTip", "The season here") : LOCTEXT("NoSeasonTip", "A planet without seasons");
		OutTip.Body = FText::Format(LOCTEXT("SeasonTipBody", "Life began {0} ago and has reached generation {1}. A day lasts {2}, a year {3}."), UEvoJournalSubsystem::FormatDuration(Simulation->GetSimTime()), Generation,
			UEvoJournalSubsystem::FormatDuration(Simulation->GetDaySeconds()), UEvoJournalSubsystem::FormatDuration(Simulation->GetYearSeconds()));
		return true;
	}
	struct FSpeed { const UButton* Button; FText Title; FText Key; };
	const FSpeed Items[] = {
		{ PauseButton, Simulation->IsPaused() ? LOCTEXT("ResumeTip", "Let time run") : LOCTEXT("PauseTip", "Stop time"), EvoKeys::Word(TEXT("TogglePause")) },
		{ NormalButton, LOCTEXT("NormalTip", "Normal speed"), FText::GetEmpty() },
		{ FastButton, LOCTEXT("FastTip", "Ten times faster"), EvoKeys::Word(TEXT("SpeedUp")) },
		{ VeryFastButton, LOCTEXT("VeryFastTip", "A hundred times faster"), EvoKeys::Word(TEXT("SpeedUp")) } };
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
