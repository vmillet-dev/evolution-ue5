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
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "UI/EvoMainMenuWidget.h"
#include "UI/EvoNewsSubsystem.h"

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
	UEvoPlanetSubsystem* Planets = GameInstance ? GameInstance->GetSubsystem<UEvoPlanetSubsystem>() : nullptr;
	uint32 Planet = 0;
	int32 Moment = 0;
	// Read and checked before the other world was left.
	const UEvoSaveGame* Save = bAllowLoading && GameInstance ? GameInstance->ConsumePendingSave(Planet, Moment) : nullptr;
	const bool bLoaded = Save && GameInstance->GetSubsystem<UEvoSaveSubsystem>()->Restore(this, *Save);
	if (bLoaded) { Planets->Resume(this, Planet, Moment); }
	else if (Save)
	{
		// Never a new game in place of the one asked for: this world is there for the actors only, nothing of it is kept, and the menu comes back.
		bAbandoned = true;
		UE_LOG(LogEvolution, Error, TEXT("The moment %06d of %08x could not be put back"), Moment, Planet);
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
		// A planet of its own, written with its first moment: opening this map never replaces another game.
		if (bAllowLoading && Planets) { Planets->Begin(this, false, GameInstance->ConsumePendingHome()); }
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
	// Another story of the same planet: its moments follow those of the first one.
	if (UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this)) { Planets->Begin(this, true); }
}

void AEvoGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	// The window is closed, or the editor stops the game: what was played since the last keeping is kept, unless it was only a glance at a new planet.
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	if (Planets && bAutoSave && !bAbandoned && !UEvoProjectSettings::IsScriptedRun() && (Reason == EEndPlayReason::Quit || Reason == EEndPlayReason::EndPlayInEditor))
	{
		if (Planets->GetSinceKept() > (Planets->GetCurrent() ? 5. : 60.)) { Planets->KeepNow(this, EEvoMomentKind::Left); }
	}
	Super::EndPlay(Reason);
}

void AEvoGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bAbandoned)
	{
		if (UEvoGameInstance* GameInstance = GetGameInstance<UEvoGameInstance>()) { GameInstance->ReturnToMainMenu(); }
		return;
	}

	// The disk no longer takes what keeps itself: nobody asked, so it must be said.
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	if (Planets && Planets->TakeWarning()) { if (UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(this)) { News->Tell(UEvoNewsSubsystem::WriteRefusal(Planets->GetRefusal())); } }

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
		if (Planets) { Planets->Keep(this, EEvoMomentKind::Auto); }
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
