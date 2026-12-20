// Evolution — player controller.

#include "Core/EvoPlayerController.h"
#include "Core/EvoInputConfig.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoGameInstance.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoMainMenuWidget.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "EvoController"

AEvoPlayerController::AEvoPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
	DefaultMouseCursor = EMouseCursor::Default;
}

AEvoPlanet* AEvoPlayerController::GetPlanet() const
{
	if (!CachedPlanet.IsValid())
	{
		for (TActorIterator<AEvoPlanet> It(GetWorld()); It; ++It)
		{
			CachedPlanet = *It;
			break;
		}
	}
	return CachedPlanet.Get();
}

AEvoOrbitCameraPawn* AEvoPlayerController::GetCameraPawn() const
{
	return Cast<AEvoOrbitCameraPawn>(GetPawn());
}

void AEvoPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	if (const ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(); Subsystem && InputConfig && InputConfig->MappingContext)
		{
			Subsystem->AddMappingContext(InputConfig->MappingContext, InputConfig->MappingPriority);
		}
	}

	if (const UEvoGameInstance* GameInstance = GetGameInstance<UEvoGameInstance>())
	{
		bAutoPauseOnMajorEvents = GameInstance->bAutoPauseOnMajorEvents;
	}

	if (HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UEvoHUDWidget>(this, HUDWidgetClass);
		if (HUDWidget)
		{
			HUDWidget->AddToViewport(0);
		}
	}

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
	{
		Journal->OnEntryAdded.AddDynamic(this, &ThisClass::HandleJournalEntry);
	}
}

void AEvoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input || !InputConfig)
	{
		return;
	}

	if (InputConfig->UsePower)
	{
		Input->BindAction(InputConfig->UsePower, ETriggerEvent::Started, this, &ThisClass::HandleUsePowerStarted);
		Input->BindAction(InputConfig->UsePower, ETriggerEvent::Completed, this, &ThisClass::HandleUsePowerCompleted);
	}
	if (InputConfig->Cancel)
	{
		Input->BindAction(InputConfig->Cancel, ETriggerEvent::Started, this, &ThisClass::HandleCancel);
	}
	if (InputConfig->TogglePause)
	{
		Input->BindAction(InputConfig->TogglePause, ETriggerEvent::Started, this, &ThisClass::HandleTogglePause);
	}
	if (InputConfig->SpeedUp)
	{
		Input->BindAction(InputConfig->SpeedUp, ETriggerEvent::Started, this, &ThisClass::HandleSpeedUp);
	}
	if (InputConfig->SpeedDown)
	{
		Input->BindAction(InputConfig->SpeedDown, ETriggerEvent::Started, this, &ThisClass::HandleSpeedDown);
	}
	if (InputConfig->Undo)
	{
		Input->BindAction(InputConfig->Undo, ETriggerEvent::Started, this, &ThisClass::HandleUndo);
	}
	if (InputConfig->CycleHeatmap)
	{
		Input->BindAction(InputConfig->CycleHeatmap, ETriggerEvent::Started, this, &ThisClass::HandleCycleHeatmap);
	}
	for (int32 Slot = 0; Slot < InputConfig->PowerSlots.Num(); ++Slot)
	{
		if (InputConfig->PowerSlots[Slot])
		{
			Input->BindActionValueLambda(InputConfig->PowerSlots[Slot], ETriggerEvent::Started, [this, Slot](const FInputActionValue&) { HandlePowerSlot(Slot); });
		}
	}
}

void AEvoPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (StatusRemaining > 0.f)
	{
		StatusRemaining -= DeltaTime;
		if (StatusRemaining <= 0.f)
		{
			StatusMessage = FText::GetEmpty();
		}
	}

	if (PendingConfirmCell != INDEX_NONE && GetWorld()->GetRealTimeSeconds() - PendingConfirmTime > ConfirmationTimeout)
	{
		PendingConfirmCell = INDEX_NONE;
	}

	UpdateHover();
	UpdateBrush();

	if (bApplyingPower)
	{
		RepeatTimer -= DeltaTime;
		if (RepeatTimer <= 0.f)
		{
			const UEvoPowerDefinition* Power = GetSelectedPower();
			RepeatTimer = Power ? Power->RepeatInterval : 0.2f;
			ApplySelectedPower();
		}
	}
}

void AEvoPlayerController::UpdateHover()
{
	HoveredCell = INDEX_NONE;
	// Also guard a held stroke that started on the planet and crossed a panel.
	if (IsPauseMenuOpen() || (HUDWidget && HUDWidget->BlocksPlanetInput()))
	{
		if (bApplyingPower) { HandleUsePowerCompleted(FInputActionValue()); }
		return;
	}
	const AEvoPlanet* Planet = GetPlanet();
	FVector WorldLocation, WorldDirection;
	if (Planet && DeprojectMousePositionToWorld(WorldLocation, WorldDirection))
	{
		FVector Hit;
		Planet->TraceCell(WorldLocation, WorldDirection, HoveredCell, Hit);
	}
}

void AEvoPlayerController::UpdateBrush()
{
	AEvoPlanet* Planet = GetPlanet();
	if (!Planet)
	{
		return;
	}
	if (const UEvoPowerDefinition* Power = GetSelectedPower())
	{
		const int32 Cell = PendingConfirmCell != INDEX_NONE ? PendingConfirmCell : HoveredCell;
		if (Cell != INDEX_NONE)
		{
			FLinearColor Color = PendingConfirmCell != INDEX_NONE ? ConfirmBrushColor : Power->Color;
			Color.A = 1.f;
			Planet->ShowBrush(Cell, Power->RadiusCells, Color);
			return;
		}
	}
	else if (HoveredCell != INDEX_NONE)
	{
		Planet->ShowBrush(HoveredCell, 0.f, ObserveBrushColor);
		return;
	}
	Planet->HideBrush();
}

UEvoPowerDefinition* AEvoPlayerController::GetSelectedPower() const
{
	const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	if (!Powers || !Powers->GetAvailablePowers().IsValidIndex(SelectedPowerIndex))
	{
		return nullptr;
	}
	return Powers->GetAvailablePowers()[SelectedPowerIndex];
}

void AEvoPlayerController::SelectPower(int32 Index)
{
	const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	if (Index == SelectedPowerIndex || !Powers || !Powers->GetAvailablePowers().IsValidIndex(Index))
	{
		Index = INDEX_NONE;
	}
	if (Index == SelectedPowerIndex)
	{
		return;
	}
	SelectedPowerIndex = Index;
	if (auto* Tool = UEvoPowerSubsystem::Get(this)) { Tool->FirstSite = INDEX_NONE; }
	PendingConfirmCell = INDEX_NONE;
	bApplyingPower = false;
	OnSelectedPowerChanged.Broadcast(SelectedPowerIndex);
}

void AEvoPlayerController::ApplySelectedPower()
{
	UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	UEvoPowerDefinition* Power = GetSelectedPower();
	if (!Powers || !Power || HoveredCell == INDEX_NONE)
	{
		return;
	}
	FText Reason;
	if (!Powers->ExecutePower(Power, HoveredCell, Reason))
	{
		ShowStatus(Reason);
		bApplyingPower = false;
	}
}

void AEvoPlayerController::HandleUsePowerStarted(const FInputActionValue& Value)
{
	UpdateHover();
	if (HoveredCell == INDEX_NONE)
	{
		return;
	}
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	if (!Simulation || !Simulation->HasWorld() || !Powers)
	{
		return;
	}

	// Double click: follow the nearest creature.
	const double Now = GetWorld()->GetRealTimeSeconds();
	const bool bSameArea = LastClickCell == HoveredCell || Simulation->GetGrid().GetNeighbors(LastClickCell >= 0 ? LastClickCell : HoveredCell).Contains(HoveredCell);
	const bool bDoubleClick = (Now - LastClickTime) < DoubleClickTime && bSameArea;
	LastClickTime = Now;
	LastClickCell = HoveredCell;
	if (bDoubleClick && !GetSelectedPower())
	{
		const int32 Creature = Simulation->FindCreatureNearCell(HoveredCell, 1);
		if (Creature != INDEX_NONE)
		{
			FollowCreature(Creature);
			return;
		}
	}

	UEvoPowerDefinition* Power = GetSelectedPower();
	if (!Power)
	{
		// Observe mode: clicking a creature shows its species in the inspector.
		const int32 Creature = Simulation->FindCreatureNearCell(HoveredCell, 1);
		FEvoCreatureView View;
		if (Creature != INDEX_NONE && Simulation->GetCreatureView(Creature, View))
		{
			SetInspectedSpecies(View.SpeciesId);
		}
		return;
	}

	if (Power->FindAction<UEvoAction_PairedRelease>())
	{
		if (Powers->FirstSite == INDEX_NONE)
		{
			if (!Simulation->IsCellLayerOpen(HoveredCell, 0))
			{
				ShowStatus(LOCTEXT("PairLand", "Choose a land cell."));
				return;
			}
			Powers->FirstSite = HoveredCell;
			Powers->ReleaseSpecies = InspectedSpecies;
			ShowStatus(LOCTEXT("PairNext", "Site A marked. Choose site B to release both groups."));
			return;
		}
		ApplySelectedPower();
		if (Powers->FirstSite == INDEX_NONE)
		{
			SetInspectedSpecies(Powers->ReleaseSpecies);
			ShowStatus(LOCTEXT("PairDone", "Both colonies are in place. Compare them in the species inspector."));
			ClearPower();
		}
		return;
	}

	if (Power->bRequiresConfirmation)
	{
		const bool bConfirming = PendingConfirmCell != INDEX_NONE
			&& (PendingConfirmCell == HoveredCell || Simulation->GetGrid().GetNeighbors(PendingConfirmCell).Contains(HoveredCell));
		if (!bConfirming)
		{
			PendingConfirmCell = HoveredCell;
			PendingConfirmTime = Now;
			ShowStatus(FText::Format(LOCTEXT("ConfirmPower", "{0}: click again on the zone to confirm."), Power->DisplayName), ConfirmationTimeout);
			return;
		}
		HoveredCell = PendingConfirmCell;
		PendingConfirmCell = INDEX_NONE;
		StatusMessage = FText::GetEmpty();
		ApplySelectedPower();
		return;
	}

	Powers->BeginStroke();
	ApplySelectedPower();
	if (Power->bContinuous)
	{
		bApplyingPower = true;
		RepeatTimer = Power->RepeatInterval;
	}
}

void AEvoPlayerController::HandleUsePowerCompleted(const FInputActionValue& Value)
{
	bApplyingPower = false;
	if (UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this))
	{
		Powers->EndStroke();
	}
}

void AEvoPlayerController::HandleCancel(const FInputActionValue& Value)
{
	if (IsPauseMenuOpen()) { TogglePauseMenu(); return; }
	if (HUDWidget && HUDWidget->CloseLineage()) { return; }
	if (PendingConfirmCell != INDEX_NONE)
	{
		PendingConfirmCell = INDEX_NONE;
		StatusMessage = FText::GetEmpty();
	}
	else if (SelectedPowerIndex != INDEX_NONE)
	{
		ClearPower();
	}
	else if (GetFollowedCreature() != INDEX_NONE)
	{
		StopFollowing();
	}
	else
	{
		TogglePauseMenu();
	}
}

void AEvoPlayerController::HandleTogglePause(const FInputActionValue& Value)
{
	if (UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this))
	{
		Simulation->TogglePause();
	}
}

void AEvoPlayerController::HandleSpeedUp(const FInputActionValue& Value)
{
	if (UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this))
	{
		Simulation->IncreaseSpeed();
	}
}

void AEvoPlayerController::HandleSpeedDown(const FInputActionValue& Value)
{
	if (UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this))
	{
		Simulation->DecreaseSpeed();
	}
}

bool AEvoPlayerController::IsCtrlDown() const
{
	return IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl);
}

void AEvoPlayerController::HandleUndo(const FInputActionValue& Value)
{
	if (IsCtrlDown()) { UndoTerraform(); }
}

void AEvoPlayerController::UndoTerraform()
{
	UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	if (Powers && Powers->UndoLastTerraform())
	{
		ShowStatus(LOCTEXT("UndoDone", "Terraforming undone, energy refunded."));
	}
	else
	{
		ShowStatus(LOCTEXT("UndoNothing", "Nothing to undo (terraforming can be undone for 10 seconds)."));
	}
}

void AEvoPlayerController::HandleCycleHeatmap(const FInputActionValue& Value)
{
	CycleHeatmap();
}

void AEvoPlayerController::HandlePowerSlot(int32 Slot)
{
	SelectPower(Slot);
}

void AEvoPlayerController::HandleJournalEntry(const FEvoJournalEntry& Entry)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const bool bBackground = Simulation && Simulation->GetLevel() && Simulation->GetLevel()->bIsBackgroundLevel;
	const UEvoGameInstance* GameInstance = GetGameInstance<UEvoGameInstance>();
	const bool bAutoPause = GameInstance ? GameInstance->bAutoPauseOnMajorEvents : bAutoPauseOnMajorEvents;
	FEvoEvent Event;
	if (!bBackground && Simulation && Entry.bMajor && Simulation->GetEvent(Entry.EventId, Event) && Event.Type == EEvoEventType::Speciation)
	{
		StopFollowing();
		FocusCell(Entry.Cell);
		SetInspectedSpecies(Entry.SpeciesId);
		if (HUDWidget) { HUDWidget->ShowLineage(Entry.SpeciesId, true); }
		UEvoSimulationSubsystem::Get(this)->PresentSplit(bAutoPause);
		return;
	}
	if (Entry.bMajor && bAutoPause && !bBackground)
	{
		if (UEvoSimulationSubsystem* MutableSimulation = UEvoSimulationSubsystem::Get(this))
		{
			MutableSimulation->SetTimeSpeed(EEvoTimeSpeed::Paused);
		}
	}
}

void AEvoPlayerController::SetHeatmap(int32 LayerIndex)
{
	if (AEvoPlanet* Planet = GetPlanet())
	{
		Planet->SetHeatmapLayer(LayerIndex);
	}
}

void AEvoPlayerController::CycleHeatmap()
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const int32 Count = Simulation ? FMath::Max(1, Simulation->GetHeatmapLayers().Num()) : 1;
	SetHeatmap((GetHeatmap() + 1) % Count);
}

int32 AEvoPlayerController::GetHeatmap() const
{
	const AEvoPlanet* Planet = GetPlanet();
	return Planet ? Planet->GetHeatmapLayer() : 0;
}

void AEvoPlayerController::FocusCell(int32 Cell)
{
	AEvoPlanet* Planet = GetPlanet();
	AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn();
	if (Planet && CameraPawn && Planet->GetGrid() && Planet->GetGrid()->IsValidCell(Cell))
	{
		CameraPawn->FocusOnLocation(Planet->GetCellWorldPosition(Cell), 0.3f);
	}
}

void AEvoPlayerController::FollowCreature(int32 CreatureId)
{
	if (AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->FollowCreature(CreatureId);
	}
	FEvoCreatureView View;
	if (const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this); Simulation && Simulation->GetCreatureView(CreatureId, View))
	{
		SetInspectedSpecies(View.SpeciesId);
	}
}

void AEvoPlayerController::StopFollowing()
{
	if (AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->StopFollowing();
	}
}

int32 AEvoPlayerController::GetFollowedCreature() const
{
	const AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn();
	return CameraPawn ? CameraPawn->GetFollowedCreature() : INDEX_NONE;
}

void AEvoPlayerController::SetInspectedSpecies(int32 SpeciesId)
{
	if (SpeciesId != InspectedSpecies)
	{
		InspectedSpecies = SpeciesId;
		OnInspectedSpeciesChanged.Broadcast(SpeciesId);
	}
}

void AEvoPlayerController::ShowStatus(const FText& Message, float Duration)
{
	StatusMessage = Message;
	StatusRemaining = Duration;
}

bool AEvoPlayerController::IsPauseMenuOpen() const
{
	return PauseMenu && PauseMenu->IsInViewport();
}

void AEvoPlayerController::TogglePauseMenu()
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (IsPauseMenuOpen())
	{
		PauseMenu->RemoveFromParent();
		if (bPausedByMenu && Simulation)
		{
			Simulation->TogglePause();
		}
		bPausedByMenu = false;
		return;
	}

	if (!PauseMenu && PauseMenuClass)
	{
		PauseMenu = CreateWidget<UEvoPauseMenuWidget>(this, PauseMenuClass);
	}
	if (PauseMenu)
	{
		PauseMenu->AddToViewport(10);
		bPausedByMenu = Simulation && !Simulation->IsPaused();
		if (bPausedByMenu)
		{
			Simulation->SetTimeSpeed(EEvoTimeSpeed::Paused);
		}
	}
}

#undef LOCTEXT_NAMESPACE
