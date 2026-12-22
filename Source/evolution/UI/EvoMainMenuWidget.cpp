// Evolution — main menu and pause menu.

#include "UI/EvoMainMenuWidget.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoPlayerController.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBookText.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoNewGameWidget.h"
#include "Components/EditableTextBox.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/CheckBox.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoMainMenuWidget::NativeConstruct()
{
	NewGameButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNewGame);
	ContinueButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleContinue);
	LanguageButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLanguage);
	QuitButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleQuit);
	NewGame->OnClosed.BindWeakLambda(this, [this]() { MenuFrame->SetVisibility(ESlateVisibility::SelfHitTestInvisible); });
	Super::NativeConstruct();
}

void UEvoMainMenuWidget::Refresh()
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UEvoSaveSubsystem* SaveSubsystem = GameInstance ? GameInstance->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	ContinueButton->SetIsEnabled(SaveSubsystem && SaveSubsystem->HasSave());

	const FEvoSaveSummary* Last = SaveSubsystem && SaveSubsystem->HasSave() ? SaveSubsystem->GetSummary(SaveSubsystem->GetLastSlot()) : nullptr;
	if (Last)
	{
		const auto* Level = Cast<UEvoLevelDefinition>(Last->Level.TryLoad());
		SetText(ContinueInfo, FText::Format(LOCTEXT("ContinueInfo", "{0} · {1} min · {2} {2}|plural(one=species,other=species), {3} animals"), Level ? Level->Title : FText::GetEmpty(), FMath::RoundToInt(Last->Minutes), Last->Species, FText::AsNumber(Last->Individuals)));
	}
	ContinueInfo->SetVisibility(Last ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	const UEvoGameInstance* EvoInstance = Cast<UEvoGameInstance>(GameInstance);
	const bool bFrench = EvoInstance && EvoInstance->GetLanguage() == TEXT("fr");
	SetText(LanguageText, bFrench ? FText::FromString(TEXT("Langue : Fran\u00E7ais")) : FText::FromString(TEXT("Language: English")));
}

void UEvoMainMenuWidget::HandleNewGame()
{
	MenuFrame->SetVisibility(ESlateVisibility::Collapsed);
	NewGame->Open();
}

void UEvoMainMenuWidget::HandleContinue()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->ContinueGame();
	}
}

void UEvoMainMenuWidget::HandleLanguage()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->SetLanguage(GameInstance->GetLanguage() == TEXT("fr") ? TEXT("en") : TEXT("fr"));
	}
	Refresh();
}

void UEvoMainMenuWidget::HandleQuit()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->QuitGame();
	}
}

// ------------------------------------------------------------------------------------------------

void UEvoPauseMenuWidget::NativeConstruct()
{
	ResumeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleResume);
	SaveButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSave);
	LoadButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLoad);
	RestartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRestart);
	BeforeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBefore);
	MainMenuButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleMainMenu);
	AutoPauseCheck->OnCheckStateChanged.AddUniqueDynamic(this, &ThisClass::HandleAutoPause);
	ModelButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleModel);
	ObserveButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleObserve);
	if (const UEvoSimulationSubsystem* Sim = GetSimulation())
	{
		ModelName->SetText(FText::Format(LOCTEXT("ModelDefaultName", "Planet {0}"), EvoBookText::Id(Sim->GetSeed())));
	}
	if (const UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		AutoPauseCheck->SetIsChecked(GameInstance->bAutoPauseOnMajorEvents);
	}
	StatusText->SetText(FText::GetEmpty());
	Super::NativeConstruct();
}

void UEvoPauseMenuWidget::Refresh()
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UEvoSaveSubsystem* SaveSubsystem = GameInstance ? GameInstance->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	LoadButton->SetIsEnabled(SaveSubsystem && Sim && SaveSubsystem->HasSlot(SaveSubsystem->GetSlotFor(Sim->GetLevel())));
	BeforeButton->GetParent()->SetVisibility(SaveSubsystem && SaveSubsystem->HasSaveBeforeChange() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UEvoPauseMenuWidget::HandleResume()
{
	if (AEvoPlayerController* Controller = GetEvoController())
	{
		Controller->TogglePauseMenu();
	}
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
	UEvoSaveSubsystem* SaveSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	const bool bSaved = SaveSubsystem && SaveSubsystem->SaveWorld(this);
	StatusText->SetText(bSaved ? LOCTEXT("Saved", "Game saved.") : LOCTEXT("SaveFailed", "Could not save."));
}

void UEvoPauseMenuWidget::HandleLoad()
{
	// The save of this kind of game: a challenge does not resume the sandbox.
	UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance());
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	if (GameInstance && Sim) { GameInstance->ContinueFrom(GameInstance->GetSubsystem<UEvoSaveSubsystem>()->GetSlotFor(Sim->GetLevel())); }
}

void UEvoPauseMenuWidget::HandleModel()
{
	UEvoSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
	const FString Name = ModelName->GetText().ToString().TrimStartAndEnd().Left(40);
	StatusText->SetText(!Name.IsEmpty() && Saves->SaveModel(this, Name) ? LOCTEXT("ModelSaved", "Kept as a model: choose it in New game.") : LOCTEXT("ModelFailed", "Could not keep it (24 models at most)."));
}

// Leaving, restarting and going back all keep the world of now first. If it cannot be written, nothing is left and the menu says so.
void UEvoPauseMenuWidget::HandleRestart()
{
	AEvoPlayerController* Controller = GetEvoController();
	if (Controller && !Controller->RestartPlanet()) { SetText(StatusText, LOCTEXT("RestartNotKept", "This world could not be kept: nothing was restarted.")); }
}

void UEvoPauseMenuWidget::HandleBefore()
{
	AEvoPlayerController* Controller = GetEvoController();
	if (Controller && !Controller->ReturnToWorldBefore()) { SetText(StatusText, LOCTEXT("LeaveNotSaved", "The game could not be saved, so it stays open.")); }
}

void UEvoPauseMenuWidget::HandleMainMenu()
{
	AEvoPlayerController* Controller = GetEvoController();
	if (Controller && !Controller->LeaveToMainMenu()) { SetText(StatusText, LOCTEXT("LeaveNotSaved", "The game could not be saved, so it stays open.")); }
}

void UEvoPauseMenuWidget::HandleAutoPause(bool bIsChecked)
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->SetAutoPause(bIsChecked);
	}
}

#undef LOCTEXT_NAMESPACE
