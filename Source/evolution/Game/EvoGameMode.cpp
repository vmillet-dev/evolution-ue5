// Evolution — game modes.

#include "Game/EvoGameMode.h"
#include "Game/EvoGameInstance.h"
#include "Core/EvoSettings.h"
#include "Core/EvoOptions.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPhotoSubsystem.h"
#include "Game/EvoPlayerController.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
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
	if (UEvoSimulation* Simulation = UEvoSimulation::Get(this))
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
	else if (const UEvoSimulation* Simulation = UEvoSimulation::Get(this))
	{
		Level = Simulation->GetLevel();
	}

	AutoSaveTimer = UEvoProjectSettings::Get().AutoSaveInterval;
	Super::StartPlay();
	OnLevelStarted(Level, bLoaded);
}

void AEvoGameMode::RestartLevel()
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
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
	// The window is closed, or the editor stops the game: the planet is kept as it is left, even just after another keeping (five seconds at x100 are five of its minutes),
	// unless it was only a glance at a new planet: less than a minute, for the player and for the planet.
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	if (Planets && bAutoSave && !bAbandoned && (Reason == EEndPlayReason::Quit || Reason == EEndPlayReason::EndPlayInEditor))
	{
		const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
		const bool bLived = Planets->GetCurrent() || Planets->GetSinceKept() > 60. || (Simulation && Simulation->GetSimTime() > 60.f);
		if (bLived && !Planets->KeepNow(this, EEvoMomentKind::Left))
		{
			// Nobody can be told any more. Its last whole moment stays, and the next launch says what is missing (UEvoPlanetSubsystem::TakeInterruption).
			UE_LOG(LogEvolution, Error, TEXT("The planet could not be kept as it was left: %s"), *Planets->GetRefusal().ToString());
		}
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

	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(this);
	if (Planets && News)
	{
		if (Planets->TakeWarning())
		{
			// The disk no longer takes what keeps itself: nobody asked, so it must be said.
			News->Tell(UEvoNewsSubsystem::WriteRefusal(Planets->GetRefusal()));
		}
		const FEvoPlanetEntry* Planet = Planets->GetCurrent();
		if (Planet && Planet->GetNewest() && Planets->TakeInterruption())
		{
			News->Tell(UEvoNewsSubsystem::WriteInterruption(Planet->GetNewest()->SavedAt));
		}
	}

	const float Interval = UEvoOptions::GetKeepSeconds(UEvoProjectSettings::Get().AutoSaveInterval);
	if (!bAutoSave || Interval <= 0.f)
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

void AEvoMenuGameMode::StartPlay()
{
	// The young planet first: it stays if there is nothing else, or if the other one cannot be read.
	Super::StartPlay();
	if (UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this)) { Clock->SetBackdrop(true); }
	AskLeft();
}

void AEvoMenuGameMode::AskLeft()
{
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const FEvoPlanetEntry* Last = Planets ? Planets->GetLast() : nullptr;
	Asked = Shown = 0;
	Frames = 0;
	bDressed = false;
	if (Last)
	{
		Asked = Last->Id;
		Planets->Read(Last->Id, Last->GetNewest()->Number, EEvoReader::Backdrop);
	}
	Since = Opened = FPlatformTime::Seconds();
}

float AEvoMenuGameMode::ShowMade(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FEvoPlanetModel& Model)
{
	UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	if (!Simulation || !Level) { return 0.f; }
	const double Start = FPlatformTime::Seconds();
	if (!bMaking) { if (AEvoMenuPlayerController* Player = Cast<AEvoMenuPlayerController>(GetWorld()->GetFirstPlayerController())) { Player->SetMaking(true); } }
	bMaking = bDressed = true;
	FEvoGameSetup Empty = Setup;
	Empty.bWithLife = false;
	Simulation->StartGame(Level, Empty, &Model);
	UEvoSimulationSubsystem::Get(this)->SetTimeSpeed(EEvoTimeSpeed::Paused);
	return float(1000. * (FPlatformTime::Seconds() - Start));
}

void AEvoMenuGameMode::ShowLeft()
{
	if (!bMaking) { return; }
	bMaking = false;
	if (AEvoMenuPlayerController* Player = Cast<AEvoMenuPlayerController>(GetWorld()->GetFirstPlayerController())) { Player->SetMaking(false); }
	// The young planet stands there until the other one is read, or if there is none.
	StartLevel(ChooseLevel(), FEvoGameSetup(), FEvoPlanetModel());
	AskLeft();
}

void AEvoMenuGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	if (Asked != 0 && Planets && Simulation && Planets->GetReading(EEvoReader::Backdrop) != EEvoReading::Reading)
	{
		EEvoReadResult Result = EEvoReadResult::Missing;
		const UEvoSaveGame* Save = Planets->TakeRead(Result, EEvoReader::Backdrop);
		UEvoLevelDefinition* Level = Save ? Cast<UEvoLevelDefinition>(Save->LevelAsset.TryLoad()) : nullptr;
		const double Start = FPlatformTime::Seconds();
		// Read too late: a new planet is being made there.
		if (!bMaking && Level && Simulation->RestoreSnapshot(Level, Save->Simulation))
		{
			RestoreMs = float(1000. * (FPlatformTime::Seconds() - Start));
			Shown = Asked;
			// Seen from the side it was left at.
			const FEvoPlanetEntry* Entry = Planets->Find(Shown);
			const TSharedPtr<const FEvoPlanetFace> Face = Entry ? Planets->GetFace(Shown, Entry->GetNewest()->Number) : nullptr;
			AEvoMenuPlayerController* Player = Cast<AEvoMenuPlayerController>(GetWorld()->GetFirstPlayerController());
			if (Player && Face && Face->ViewAltitude > 0.f) { Player->LookFrom(Face->View); }
		}
		Asked = 0;
		Since = FPlatformTime::Seconds();
		Frames = 0;
	}
	++Frames;
	if (bDressed || Asked != 0 || Frames <= 8 || FPlatformTime::Seconds() - Since <= Dressing) { return; }
	bDressed = true;
	UE_LOG(LogEvolution, Display, TEXT("Menu: %s with %d animals behind it after %.1f s (put back in %.0f ms), %.0f MB used"), Shown != 0 ? TEXT("the planet left") : TEXT("a young planet"),
		Simulation ? Simulation->GetTotalPopulation() : 0, FPlatformTime::Seconds() - Opened, RestoreMs, FPlatformMemory::GetStats().UsedPhysical / 1048576.);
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

void AEvoMenuPlayerController::LookFrom(const FQuat& View)
{
	AEvoOrbitCameraPawn* CameraPawn = Cast<AEvoOrbitCameraPawn>(GetPawn());
	if (!CameraPawn) { return; }
	CameraPawn->bAutoRotate = !UEvoOptions::Values().bCalm;
	CameraPawn->AutoRotateSpeed = MenuTurn;
	CameraPawn->FramingOffset = MenuFraming;
	AEvoOrbitCameraPawn::FPlace Place;
	// The poles stay at the top and at the bottom: the planet turns under the eyes.
	const FVector Side = View.GetAxisX();
	Place.Orientation = FRotationMatrix::MakeFromXZ(FVector(Side.X, Side.Y, FMath::Clamp(Side.Z, -0.35, 0.35)).GetSafeNormal(), FVector::UpVector).ToQuat();
	Place.Altitude = Place.TargetAltitude = MenuAltitude;
	CameraPawn->SetPlace(Place);
}

void AEvoMenuPlayerController::SetMaking(bool bInMaking, bool bInLeaving)
{
	bMaking = bInMaking;
	bLeaving = bInMaking && bInLeaving;
	AEvoOrbitCameraPawn* CameraPawn = Cast<AEvoOrbitCameraPawn>(GetPawn());
	if (!CameraPawn) { return; }
	AEvoOrbitCameraPawn::FPlace Place = CameraPawn->GetPlace();
	Place.TargetAltitude = bMaking ? MakingAltitude : MenuAltitude;
	CameraPawn->SetPlace(Place);
	if (bLeaving) { CameraPawn->bAutoRotate = false; } else { CameraPawn->bAutoRotate = !UEvoOptions::Values().bCalm; }
}

void AEvoMenuPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (AEvoOrbitCameraPawn* CameraPawn = Cast<AEvoOrbitCameraPawn>(GetPawn()))
	{
		const FVector2D To = !bMaking ? MenuFraming : bLeaving ? FVector2D::ZeroVector : MakingFraming;
		CameraPawn->FramingOffset = UEvoOptions::Values().bCalm ? To : FMath::Vector2DInterpTo(CameraPawn->FramingOffset, To, FMath::Min(DeltaSeconds, 0.05f), bLeaving ? 12.f : 5.f);
	}
	// It turns in front of a light that does not move: the side that is seen is never the night. The life of the planet keeps its own sun.
	if (const UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this)) { Photos->HoldSun(true); }
}

void AEvoMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	LookFrom(FQuat::Identity);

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
