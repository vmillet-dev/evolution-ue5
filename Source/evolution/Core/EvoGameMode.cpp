// Evolution — game modes.

#include "Core/EvoGameMode.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoSettings.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "UI/EvoMainMenuWidget.h"

AEvoGameMode::AEvoGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AEvoOrbitCameraPawn::StaticClass();
	PlayerControllerClass = AEvoPlayerController::StaticClass();
}

UEvoLevelDefinition* AEvoGameMode::ChooseLevel() const
{
	return LevelOverride ? LevelOverride.Get() : UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous();
}

void AEvoGameMode::StartLevel(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FEvoPlanetModel& Model)
{
	if (UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this))
	{
		// A new game in the records, whatever planet it starts from.
		FEvoGameSetup Chosen = Setup;
		Chosen.GameId = FDateTime::UtcNow().GetTicks();
		Simulation->StartGame(Level, Chosen, &Model);
	}
	if (UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this))
	{
		Powers->InitializeForLevel(Level);
	}
	if (UEvoObjectiveSubsystem* Objectives = UEvoObjectiveSubsystem::Get(this))
	{
		Objectives->StartLevel(Level);
	}
}

void AEvoGameMode::StartPlay()
{
	// The world is generated before actors begin play: renderers and HUD find it ready.
	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
	{
		Journal->Reset();
	}

	UEvoGameInstance* GameInstance = GetGameInstance<UEvoGameInstance>();
	bool bLoaded = false;
	if (bAllowLoading && GameInstance && GameInstance->ConsumePendingLoad())
	{
		if (UEvoSaveSubsystem* SaveSubsystem = GameInstance->GetSubsystem<UEvoSaveSubsystem>())
		{
			const FString Slot = GameInstance->GetPendingSlot();
			bLoaded = Slot.IsEmpty() ? SaveSubsystem->LoadWorld(this) : SaveSubsystem->LoadWorldFromSlot(this, Slot);
			// The world left for the one of before takes its place.
			if (bLoaded && Slot == SaveSubsystem->BeforeChangeSlot) { SaveSubsystem->FinishSwap(); }
		}
	}

	UEvoLevelDefinition* Level = nullptr;
	if (!bLoaded)
	{
		FEvoGameSetup Setup;
		FEvoPlanetModel Model;
		Level = (bAllowLoading && GameInstance) ? GameInstance->ConsumePendingLevel(Setup, Model) : nullptr;
		if (!Level)
		{
			Level = ChooseLevel();
		}
		StartLevel(Level, Setup, Model);
	}
	else if (const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this))
	{
		Level = Simulation->GetLevel();
	}

	AutoSaveTimer = UEvoProjectSettings::Get().AutoSaveInterval;
	Super::StartPlay();
	OnLevelStarted(Level, bLoaded);
}

void AEvoGameMode::RestartLevel()
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	UEvoLevelDefinition* Level = Simulation ? Simulation->GetLevel() : ChooseLevel();
	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
	{
		Journal->Reset();
	}
	// The same planet again: same world, same seed, same model.
	const FEvoGameSetup Setup = Simulation ? Simulation->GetSetup() : FEvoGameSetup();
	const FEvoPlanetModel Model = Simulation ? Simulation->GetStartModel() : FEvoPlanetModel();
	StartLevel(Level, Setup, Model);
}

void AEvoGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Interval = UEvoProjectSettings::Get().AutoSaveInterval;
	// A scripted run saves only when its script asks.
	if (!bAutoSave || Interval <= 0.f || UEvoProjectSettings::IsScriptedRun())
	{
		return;
	}
	AutoSaveTimer -= DeltaSeconds;
	if (AutoSaveTimer <= 0.f)
	{
		AutoSaveTimer = Interval;
		if (UEvoSaveSubsystem* SaveSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr)
		{
			SaveSubsystem->SaveWorld(this);
		}
	}
}

// ------------------------------------------------------------------------------------------------

AEvoMenuGameMode::AEvoMenuGameMode()
{
	bAllowLoading = false;
	bAutoSave = false;
	PlayerControllerClass = AEvoMenuPlayerController::StaticClass();
}

UEvoLevelDefinition* AEvoMenuGameMode::ChooseLevel() const
{
	return LevelOverride ? LevelOverride.Get() : UEvoProjectSettings::Get().MenuBackgroundLevel.LoadSynchronous();
}

// ------------------------------------------------------------------------------------------------

AEvoMenuPlayerController::AEvoMenuPlayerController()
{
	bShowMouseCursor = true;
}

void AEvoMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	if (AEvoOrbitCameraPawn* CameraPawn = Cast<AEvoOrbitCameraPawn>(GetPawn()))
	{
		CameraPawn->bAutoRotate = true;
		CameraPawn->FramingOffset = MenuFramingOffset;
		CameraPawn->Zoom(-2.f);
	}

	if (MainMenuClass)
	{
		MainMenu = CreateWidget<UEvoMainMenuWidget>(this, MainMenuClass);
		if (MainMenu)
		{
			MainMenu->SetIsFocusable(true);
			MainMenu->AddToViewport(0);
			FInputModeUIOnly InputMode;
			InputMode.SetWidgetToFocus(MainMenu->TakeWidget());
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			SetInputMode(InputMode);
		}
	}
}
