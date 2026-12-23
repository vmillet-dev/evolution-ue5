// Evolution — the pause.

#include "UI/EvoPauseMenuWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoPlayerController.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoPause"

namespace
{
	/** "3 species, 45 animals". */
	FText Living(const FEvoMomentCard& Moment) { return FText::Format(LOCTEXT("Living", "{0} species, {1} {1}|plural(one=animal,other=animals)"), Moment.Species, Moment.Individuals); }

	/** The moment the world of now comes from; without it (it left to make room), the last one of its planet. */
	const FEvoMomentCard* LastOf(const UEvoPlanetSubsystem* Planets)
	{
		const FEvoPlanetEntry* Planet = Planets ? Planets->GetCurrent() : nullptr;
		const FEvoMomentCard* Own = Planet ? Planet->FindMoment(Planets->GetCurrentMoment()) : nullptr;
		return Own ? Own : Planet ? Planet->GetNewest() : nullptr;
	}

	const FEvoMomentCard* BeforeOf(const UEvoPlanetSubsystem* Planets) { const FEvoPlanetEntry* Planet = Planets ? Planets->GetCurrent() : nullptr; return Planet ? Planet->GetBefore() : nullptr; }
}

void UEvoPauseMenuWidget::NativeConstruct()
{
	ResumeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleResume);
	SaveButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSave);
	LoadButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLoad);
	BeforeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBefore);
	RestartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRestart);
	ObserveButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleObserve);
	AutoPauseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleAutoPause);
	MainMenuButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleMainMenu);
	StayButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleStay);
	ConfirmButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleConfirm);
	Super::NativeConstruct();
}

void UEvoPauseMenuWidget::Open(EEvoPauseQuestion InQuestion)
{
	bAlone = InQuestion != EEvoPauseQuestion::None;
	Say(FText::GetEmpty());
	Ask(InQuestion);
	RefreshNow();
}

bool UEvoPauseMenuWidget::GoBack()
{
	if (Question == EEvoPauseQuestion::None || bAlone) { return false; }
	Ask(EEvoPauseQuestion::None);
	return true;
}

void UEvoPauseMenuWidget::Say(const FText& Text, bool bFailed)
{
	SetText(StatusText, Text);
	StatusText->SetColorAndOpacity(FSlateColor(bFailed ? UEvoUIStyle::Get().Ember : UEvoUIStyle::Get().Ivory));
}

void UEvoPauseMenuWidget::Refresh()
{
	const UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Game || !Planets || !Simulation || !Simulation->GetLevel()) { return; }
	auto SetPart = [](UWidget* Part, bool bShown) { Part->SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed); };
	const FEvoMomentCard* Last = LastOf(Planets);
	const FEvoMomentCard* Before = BeforeOf(Planets);
	SetPart(LoadPart, Last != nullptr);
	SetText(LoadValue, Last ? EvoTell::AgoFrom(Last->SavedAt) : FText::GetEmpty());
	SetPart(BeforePart, Before != nullptr);
	SetText(BeforeValue, Before ? EvoTell::AgoFrom(Before->SavedAt) : FText::GetEmpty());
	SetText(TextSizeValue, Game->bLargeText ? LOCTEXT("Large", "large") : LOCTEXT("NormalSize", "normal"));
	SetText(AutoPauseValue, Game->bAutoPauseOnMajorEvents ? LOCTEXT("Yes", "yes") : LOCTEXT("No", "no"));
	SetText(KeptText, Last ? FText::Format(LOCTEXT("Kept", "This planet was kept {0}. It will be again when leaving."), EvoTell::AgoFrom(Last->SavedAt)) : LOCTEXT("NotKept", "This planet has not been kept yet. It will be when leaving."));
}

void UEvoPauseMenuWidget::Ask(EEvoPauseQuestion InQuestion)
{
	Question = InQuestion;
	const bool bAsked = Question != EEvoPauseQuestion::None;
	Column->SetVisibility(bAsked ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	QuestionPart->SetVisibility(bAsked ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!bAsked || !Planets || !Simulation || !Simulation->GetLevel()) { return; }
	const FEvoMomentCard* Before = BeforeOf(Planets);
	switch (Question)
	{
	case EEvoPauseQuestion::Restart:
	{
		const int32 Species = Simulation->GetLivingSpeciesCount(1);
		const FText Where = LOCTEXT("StaysAround", "This world, with {0} species in year {1}, is kept: “Before the transformation”, in this menu, leads back to it.");
		SetText(QuestionTitle, LOCTEXT("RestartTitle", "Back to the first day?"));
		SetText(QuestionText, FText::Format(LOCTEXT("RestartText", "Same planet, same first herd, another story. {0}"), FText::Format(Where, Species, Simulation->GetYear())));
		SetText(ConfirmText, LOCTEXT("RestartConfirm", "Keep it and start again"));
		break;
	}
	case EEvoPauseQuestion::LastSave:
	{
		const FEvoMomentCard* Last = LastOf(Planets);
		SetText(QuestionTitle, LOCTEXT("LoadTitle", "Back to the last save?"));
		SetText(QuestionText, Last ? FText::Format(LOCTEXT("LoadText", "This planet was kept {0}. What has happened since then will be lost."), EvoTell::AgoFrom(Last->SavedAt)) : LOCTEXT("LoadTextOld", "What has happened since it was kept will be lost."));
		SetText(ConfirmText, LOCTEXT("LoadConfirm", "Go back to it"));
		break;
	}
	default:
		SetText(QuestionTitle, LOCTEXT("BeforeTitle", "Find the world of before?"));
		SetText(QuestionText, Before ? FText::Format(LOCTEXT("BeforeText", "It was kept {0}: {1}. This world takes its place, so the way back stays open."), EvoTell::AgoFrom(Before->SavedAt), Living(*Before)) : LOCTEXT("BeforeTextOld", "This world takes its place, so the way back stays open."));
		SetText(ConfirmText, LOCTEXT("BeforeConfirm", "Find it"));
		break;
	}
}

// ------------------------------------------------------------------------------------------------ Answers

void UEvoPauseMenuWidget::HandleResume()
{
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->ClosePauseMenu(); }
}

void UEvoPauseMenuWidget::HandleStay()
{
	if (!GoBack()) { HandleResume(); }
}

void UEvoPauseMenuWidget::HandleObserve()
{
	AEvoPlayerController* Controller = GetEvoController();
	if (!Controller) { return; }
	Controller->ClosePauseMenu();
	if (UEvoHUDWidget* Hud = Controller->GetHUDWidget(); Hud && !Hud->IsObserving()) { Hud->ToggleObservation(); }
}

void UEvoPauseMenuWidget::HandleSave()
{
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const bool bSaved = Planets && Planets->KeepNow(this, EEvoMomentKind::Kept);
	Say(bSaved ? LOCTEXT("Saved", "The game is kept.") : FText::Format(LOCTEXT("SaveRefused", "{0} The game could not be kept; its last moment is safe."), Planets ? Planets->GetRefusal() : FText::GetEmpty()), !bSaved);
	RefreshNow();
}

void UEvoPauseMenuWidget::HandleAutoPause()
{
	if (UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>()) { Game->SetAutoPause(!Game->bAutoPauseOnMajorEvents); }
	RefreshNow();
}

// Leaving, restarting and going back all keep the world of now first. If it cannot be written, nothing is left and the menu says so.
void UEvoPauseMenuWidget::HandleMainMenu()
{
	AEvoPlayerController* Controller = GetEvoController();
	if (Controller && !Controller->LeaveToMainMenu())
	{
		const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
		Say(FText::Format(LOCTEXT("LeaveRefused", "{0} The game could not be kept, so it stays open."), Planets ? Planets->GetRefusal() : FText::GetEmpty()), true);
	}
}

void UEvoPauseMenuWidget::HandleConfirm()
{
	AEvoPlayerController* Controller = GetEvoController();
	UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Controller || !Game || !Simulation) { return; }
	const EEvoPauseQuestion Asked = Question;
	bool bDone = false;
	FText Refused = LOCTEXT("LeaveNotSaved", "The game could not be saved, so it stays open.");
	switch (Asked)
	{
	case EEvoPauseQuestion::Restart:
		bDone = Controller->RestartPlanet();
		Refused = LOCTEXT("RestartNotKept", "This world could not be kept: nothing was restarted.");
		break;
	case EEvoPauseQuestion::LastSave:
		// The moment this very world comes from, on its own planet.
		if (const FEvoMomentCard* Last = LastOf(UEvoPlanetSubsystem::Get(this))) { bDone = Game->ContinueFrom(Last->Planet, Last->Number); }
		Refused = Game->GetRefusal();
		break;
	default:
		bDone = Controller->ReturnToWorldBefore();
		break;
	}
	if (bDone) { return; }
	bAlone = false;
	Ask(EEvoPauseQuestion::None);
	Say(Refused, true);
}

#undef LOCTEXT_NAMESPACE
