// Evolution — the pause.

#include "UI/EvoPauseMenuWidget.h"
#include "UI/Kit/EvoStyled.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoGameInstance.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoInputSettings.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoPause"

namespace
{
	/** The moment the world of now comes from; without it (it left to make room), the last one of its planet. */
	const FEvoMomentCard* LastOf(const UEvoPlanetSubsystem* Planets)
	{
		const FEvoPlanetEntry* Planet = Planets ? Planets->GetCurrent() : nullptr;
		const FEvoMomentCard* Own = Planet ? Planet->FindMoment(Planets->GetCurrentMoment()) : nullptr;
		return Own ? Own : Planet ? Planet->GetNewest() : nullptr;
	}

}

void UEvoPauseMenuWidget::NativeConstruct()
{
	ResumeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleResume);
	SaveButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSave);
	PlanetsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePlanets);
	PlanetsPage->OnGo = [this](const FEvoWayBack& Way)
	{
		TWeakObjectPtr<UEvoPauseMenuWidget> Self = this;
		if (AEvoPlayerController* Controller = GetEvoController()) { Controller->GoTo(Way, [Self](const FText& Why) { if (Self.IsValid()) { Self->PlanetsPage->Say(FText::Format(LOCTEXT("GoRefused", "{0} Nothing has moved."), Why), true); } }); }
	};
	RestartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRestart);
	ObserveButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleObserve);
	OptionsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleOptions);
	MainMenuButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleMainMenu);
	StayButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleStay);
	ConfirmButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleConfirm);
	SetVisibility(ESlateVisibility::Visible);
	Super::NativeConstruct();
}

void UEvoPauseMenuWidget::Open(EEvoPauseQuestion InQuestion)
{
	bAlone = InQuestion != EEvoPauseQuestion::None;
	PlanetsPage->Close();
	OptionsPage->Close();
	ForgetFocus();
	Say(FText::GetEmpty());
	Ask(InQuestion);
	RefreshNow();
}

UEvoScreenWidget* UEvoPauseMenuWidget::GetFront() const
{
	for (UEvoPageWidget* Page : TArray<UEvoPageWidget*>{ PlanetsPage, OptionsPage }) { if (Page->IsOpen()) { return Page; } }
	return nullptr;
}

// To a question, the answer that changes nothing.
UWidget* UEvoPauseMenuWidget::GetFirstFocus() const { return Question == EEvoPauseQuestion::None ? Super::GetFirstFocus() : StayButton; }

bool UEvoPauseMenuWidget::GoBack()
{
	if (UEvoPageWidget* Page = Cast<UEvoPageWidget>(GetFront()))
	{
		if (!Page->GoBack()) { Page->Close(); }
		return true;
	}
	if (Question == EEvoPauseQuestion::None || bAlone) { return false; }
	Ask(EEvoPauseQuestion::None);
	return true;
}

void UEvoPauseMenuWidget::Say(const FText& Text, bool bFailed)
{
	SetText(StatusText, Text);
	EvoKit::SetTone(StatusText, bFailed ? EEvoTone::Ember : EEvoTone::Ivory);
}

void UEvoPauseMenuWidget::Refresh()
{
	const UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Game || !Planets || !Simulation || !Simulation->GetLevel()) { return; }
	const FEvoMomentCard* Last = LastOf(Planets);
	const int32 Kept = Planets->GetPlanets().Num();
	SetText(PlanetsValue, Kept > 0 ? FText::Format(LOCTEXT("PlanetsKept", "{0} kept"), Kept) : FText::GetEmpty());
	SetText(ObserveKey, UEvoInputSettings::Word(this, TEXT("Observe")));
	SetText(KeptText, Last ? FText::Format(LOCTEXT("Kept", "This planet was kept {0}. It will be again when leaving."), EvoTell::AgoFrom(Last->SavedAt)) : LOCTEXT("NotKept", "This planet has not been kept yet. It will be when leaving."));
}

void UEvoPauseMenuWidget::Ask(EEvoPauseQuestion InQuestion)
{
	const bool bAsked = InQuestion != EEvoPauseQuestion::None, bWalking = EvoKit::IsWalking();
	if (bAsked && Question == EEvoPauseQuestion::None) { Asker = GetLastFocus(); }
	Question = InQuestion;
	Column->SetVisibility(bAsked ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	QuestionPart->SetVisibility(bAsked ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bAsked) { ForgetFocus(); }
	TakeFocus(bWalking, bAsked ? TWeakPtr<SWidget>() : Asker);
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const UEvoSimulation* Simulation = GetSimulation();
	if (!bAsked || !Planets || !Simulation || !Simulation->GetLevel()) { return; }
	switch (Question)
	{
	case EEvoPauseQuestion::Restart:
	{
		const int32 Species = Simulation->GetLivingSpeciesCount(1);
		const FText Where = LOCTEXT("StaysAround", "This world, with {0} species in year {1}, is kept: “My planets”, in this menu, leads back to it.");
		SetText(QuestionTitle, LOCTEXT("RestartTitle", "Back to the first day?"));
		SetText(QuestionText, FText::Format(LOCTEXT("RestartText", "Same planet, same first herd, another story. {0}"), FText::Format(Where, Species, Simulation->GetYear())));
		SetText(ConfirmText, LOCTEXT("RestartConfirm", "Keep it and start again"));
		break;
	}
	default:
	{
		const FEvoMomentCard* Last = LastOf(Planets);
		SetText(QuestionTitle, LOCTEXT("LeaveTitle", "Leave without keeping it?"));
		SetText(QuestionText, Last ? FText::Format(LOCTEXT("LeaveText", "{0} What has happened here since it was kept, {1}, will be lost."), Planets->GetRefusal(), EvoTell::AgoFrom(Last->SavedAt))
			: FText::Format(LOCTEXT("LeaveTextNever", "{0} This planet was never kept: it will be lost."), Planets->GetRefusal()));
		SetText(ConfirmText, LOCTEXT("LeaveConfirm", "Leave without keeping it"));
		break;
	}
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

void UEvoPauseMenuWidget::HandlePlanets() { ShowPlanets(0); }

void UEvoPauseMenuWidget::ShowPlanets(uint32 Planet)
{
	PlanetsPage->SetWayBack(LOCTEXT("PauseBack", "Pause"));
	PlanetsPage->Open();
	if (Planet != 0) { PlanetsPage->Choose(Planet); }
}

void UEvoPauseMenuWidget::HandleSave()
{
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const bool bSaved = Planets && Planets->KeepNow(this, EEvoMomentKind::Kept);
	Say(bSaved ? LOCTEXT("Saved", "The game is kept.") : FText::Format(LOCTEXT("SaveRefused", "{0} The game could not be kept; its last moment is safe."), Planets ? Planets->GetRefusal() : FText::GetEmpty()), !bSaved);
	RefreshNow();
}

void UEvoPauseMenuWidget::HandleOptions() { OptionsPage->Open(); }

// Leaving, restarting and going back all keep the world of now first. If it cannot be written, nothing is left and the menu says so.
void UEvoPauseMenuWidget::HandleMainMenu()
{
	AEvoPlayerController* Controller = GetEvoController();
	if (Controller && !Controller->LeaveToMainMenu()) { bAlone = false; Ask(EEvoPauseQuestion::LeaveAnyway); }
}

void UEvoPauseMenuWidget::HandleConfirm()
{
	AEvoPlayerController* Controller = GetEvoController();
	UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	const UEvoSimulation* Simulation = GetSimulation();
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
	default:
		Controller->ClosePauseMenu();
		Game->ReturnToMainMenu();
		bDone = true;
		break;
	}
	if (bDone) { return; }
	bAlone = false;
	Ask(EEvoPauseQuestion::None);
	Say(Refused, true);
}

#undef LOCTEXT_NAMESPACE
