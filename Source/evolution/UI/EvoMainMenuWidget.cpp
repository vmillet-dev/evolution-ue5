// Evolution — main menu and pause menu.

#include "UI/EvoMainMenuWidget.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoGameMode.h"
#include "Core/EvoPlayerController.h"
#include "Save/EvoSaveSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/CheckBox.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoMainMenuWidget::NativeConstruct()
{
	NewGameButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNewGame);
	ContinueButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleContinue);
	LanguageButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLanguage);
	QuitButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleQuit);
	Super::NativeConstruct();
}

void UEvoMainMenuWidget::Refresh()
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UEvoSaveSubsystem* SaveSubsystem = GameInstance ? GameInstance->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	ContinueButton->SetIsEnabled(SaveSubsystem && SaveSubsystem->HasSave());

	const UEvoGameInstance* EvoInstance = Cast<UEvoGameInstance>(GameInstance);
	const bool bFrench = EvoInstance && EvoInstance->GetLanguage() == TEXT("fr");
	SetText(LanguageText, bFrench ? FText::FromString(TEXT("Langue : Fran\u00E7ais")) : FText::FromString(TEXT("Language: English")));
}

void UEvoMainMenuWidget::HandleNewGame()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->StartNewGame(nullptr);
	}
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
	LoadButton->SetIsEnabled(SaveSubsystem && SaveSubsystem->HasSave());
	BeforeButton->GetParent()->SetVisibility(SaveSubsystem && SaveSubsystem->HasSaveBeforeChange() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UEvoPauseMenuWidget::HandleResume()
{
	if (AEvoPlayerController* Controller = GetEvoController())
	{
		Controller->TogglePauseMenu();
	}
}

void UEvoPauseMenuWidget::HandleSave()
{
	UEvoSaveSubsystem* SaveSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	const bool bSaved = SaveSubsystem && SaveSubsystem->SaveWorld(this);
	StatusText->SetText(bSaved ? LOCTEXT("Saved", "Game saved.") : LOCTEXT("SaveFailed", "Could not save."));
}

void UEvoPauseMenuWidget::HandleLoad()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->ContinueGame();
	}
}

void UEvoPauseMenuWidget::HandleRestart()
{
	if (AEvoGameMode* GameMode = Cast<AEvoGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->RestartLevel();
	}
	HandleResume();
}

void UEvoPauseMenuWidget::HandleBefore()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->ContinueFrom(UEvoSaveSubsystem::BeforeChangeSlot);
	}
}

void UEvoPauseMenuWidget::HandleMainMenu()
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->ReturnToMainMenu();
	}
}

void UEvoPauseMenuWidget::HandleAutoPause(bool bIsChecked)
{
	if (UEvoGameInstance* GameInstance = Cast<UEvoGameInstance>(GetGameInstance()))
	{
		GameInstance->SetAutoPause(bIsChecked);
	}
}

#undef LOCTEXT_NAMESPACE
