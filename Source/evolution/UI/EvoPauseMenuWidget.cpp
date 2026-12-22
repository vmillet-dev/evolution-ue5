// Evolution — the pause.

#include "UI/EvoPauseMenuWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoPlayerController.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoPause"

namespace
{
	/** "3 species, 45 animals", or nothing for a world kept before this was written. */
	FText Living(const FEvoSaveSummary* Summary)
	{
		return Summary ? FText::Format(LOCTEXT("Living", "{0} species, {1} {1}|plural(one=animal,other=animals)"), Summary->Species, Summary->Individuals) : FText::GetEmpty();
	}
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
	const UEvoSaveSubsystem* Saves = Game ? Game->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Saves || !Simulation || !Simulation->GetLevel()) { return; }
	auto SetPart = [](UWidget* Part, bool bShown) { Part->SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed); };
	const FString Current = Saves->GetSlotFor(Simulation->GetLevel());
	const FEvoSaveSummary* Last = Saves->GetSummary(Current);
	const FEvoSaveSummary* Before = Saves->GetSummary(Saves->BeforeChangeSlot);
	SetPart(LoadPart, Saves->HasSlot(Current));
	SetText(LoadValue, Last ? EvoTell::Ago(Last->SavedAt) : FText::GetEmpty());
	SetPart(BeforePart, Saves->CanGoBefore(Simulation->GetLevel()));
	SetText(BeforeValue, Before ? EvoTell::Ago(Before->SavedAt) : FText::GetEmpty());
	SetText(TextSizeValue, Game->bLargeText ? LOCTEXT("Large", "large") : LOCTEXT("NormalSize", "normal"));
	SetText(AutoPauseValue, Game->bAutoPauseOnMajorEvents ? LOCTEXT("Yes", "yes") : LOCTEXT("No", "no"));
	SetText(KeptText, Last ? FText::Format(LOCTEXT("Kept", "This planet was kept {0}. It will be again when leaving."), EvoTell::Ago(Last->SavedAt)) : LOCTEXT("NotKept", "This planet has not been kept yet. It will be when leaving."));
}

void UEvoPauseMenuWidget::Ask(EEvoPauseQuestion InQuestion)
{
	Question = InQuestion;
	const bool bAsked = Question != EEvoPauseQuestion::None;
	Column->SetVisibility(bAsked ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	QuestionPart->SetVisibility(bAsked ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	const UEvoSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!bAsked || !Saves || !Simulation || !Simulation->GetLevel()) { return; }
	const FEvoSaveSummary* Before = Saves->GetSummary(Saves->BeforeChangeSlot);
	switch (Question)
	{
	case EEvoPauseQuestion::Restart:
	{
		const int32 Species = Simulation->GetLivingSpeciesCount(1);
		const FText Where = Saves->HasSaveBeforeChange() ? LOCTEXT("InItsPlace", "This world, with {0} species in year {1}, stays in “Before the transformation”, in place of the one kept there.") : LOCTEXT("KeptThere", "This world, with {0} species in year {1}, stays in “Before the transformation”.");
		SetText(QuestionTitle, LOCTEXT("RestartTitle", "Back to the first day?"));
		SetText(QuestionText, FText::Format(LOCTEXT("RestartText", "Same planet, same first herd, another story. {0}"), FText::Format(Where, Species, Simulation->GetYear())));
		SetText(ConfirmText, LOCTEXT("RestartConfirm", "Keep it and start again"));
		break;
	}
	case EEvoPauseQuestion::LastSave:
	{
		const FEvoSaveSummary* Last = Saves->GetSummary(Saves->GetSlotFor(Simulation->GetLevel()));
		SetText(QuestionTitle, LOCTEXT("LoadTitle", "Back to the last save?"));
		SetText(QuestionText, Last ? FText::Format(LOCTEXT("LoadText", "This planet was kept {0}. What has happened since then will be lost."), EvoTell::Ago(Last->SavedAt)) : LOCTEXT("LoadTextOld", "What has happened since it was kept will be lost."));
		SetText(ConfirmText, LOCTEXT("LoadConfirm", "Go back to it"));
		break;
	}
	default:
		SetText(QuestionTitle, LOCTEXT("BeforeTitle", "Find the world of before?"));
		SetText(QuestionText, Before ? FText::Format(LOCTEXT("BeforeText", "It was kept {0}: {1}. This world takes its place, so the way back stays open."), EvoTell::Ago(Before->SavedAt), Living(Before)) : LOCTEXT("BeforeTextOld", "This world takes its place, so the way back stays open."));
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
	UEvoSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	const bool bSaved = Saves && Saves->SaveWorld(this);
	Say(bSaved ? LOCTEXT("Saved", "The game is kept.") : LOCTEXT("SaveFailed", "The game could not be kept."), !bSaved);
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
	if (Controller && !Controller->LeaveToMainMenu()) { Say(LOCTEXT("LeaveNotSaved", "The game could not be saved, so it stays open."), true); }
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
		// The save of this kind of game: a challenge does not resume the sandbox.
		bDone = Game->ContinueFrom(Game->GetSubsystem<UEvoSaveSubsystem>()->GetSlotFor(Simulation->GetLevel()));
		Refused = LOCTEXT("LoadRefused", "This save could not be read.");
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
