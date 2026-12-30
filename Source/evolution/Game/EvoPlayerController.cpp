// Evolution — player controller.

#include "Game/EvoPlayerController.h"
#include "Core/EvoInputConfig.h"
#include "Core/EvoOptions.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoSelectionComponent.h"
#include "Powers/EvoToolComponent.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoJourneySubsystem.h"
#include "UI/EvoObserveWidget.h"
#include "UI/EvoPagesWidget.h"
#include "UI/EvoPauseMenuWidget.h"
#include "UI/EvoScreensComponent.h"
#include "UI/EvoWorldLayerWidget.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"

AEvoPlayerController::AEvoPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
	DefaultMouseCursor = EMouseCursor::Default;

	Selection = CreateDefaultSubobject<UEvoSelectionComponent>(TEXT("Selection"));
	Tools = CreateDefaultSubobject<UEvoToolComponent>(TEXT("Tools"));
	Screens = CreateDefaultSubobject<UEvoScreensComponent>(TEXT("Screens"));
}

void AEvoPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	ApplyOptions();
	UEvoOptions::Get().OnChanged.AddUObject(this, &ThisClass::ApplyOptions);
	Tools->OnSaid.BindUObject(Screens.Get(), &UEvoScreensComponent::Say);
	Tools->OnTaken.AddWeakLambda(this, [this](int32 Index) { OnSelectedPowerChanged.Broadcast(Index); });
	Selection->OnSpeciesInspected.AddWeakLambda(this, [this](int32 SpeciesId) { OnInspectedSpeciesChanged.Broadcast(SpeciesId); });
	Screens->Open(HUDWidgetClass, PauseMenuClass);

	// Coming from another world: its screen stays until this one is dressed.
	if (UEvoJourneySubsystem* Journeys = UEvoJourneySubsystem::Get(this))
	{
		Journeys->Arrive(this);
	}

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	if (UEvoSimulation* Simulation = UEvoSimulation::Get(this))
	{
		Simulation->OnSimulationStarted.AddUniqueDynamic(this, &ThisClass::HandleSimulationStarted);
	}
}

void AEvoPlayerController::ApplyOptions()
{
	if (UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this))
	{
		const UEvoSimulationConfig* Config = Clock->GetSimulation()->GetConfig();
		Clock->SetFrameGoal(UEvoOptions::GetTargetFrames(Config ? Config->TargetFrameRate : 0.f));
	}
}

void AEvoPlayerController::HandleSimulationStarted()
{
	Tools->StartOver();
	Selection->StartOver();
	Screens->Say(FText::GetEmpty());
	LastClickCell = INDEX_NONE;
}

void AEvoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input || !InputConfig)
	{
		return;
	}
	auto Bind = [this, Input](const UInputAction* Action, void (ThisClass::*Handler)(const FInputActionValue&), ETriggerEvent When = ETriggerEvent::Started)
	{
		if (Action)
		{
			Input->BindAction(Action, When, this, Handler);
		}
	};
	Bind(InputConfig->UsePower, &ThisClass::HandlePress);
	Bind(InputConfig->UsePower, &ThisClass::HandleRelease, ETriggerEvent::Completed);
	Bind(InputConfig->Cancel, &ThisClass::HandleCancel);
	Bind(InputConfig->TogglePause, &ThisClass::HandleTogglePause);
	Bind(InputConfig->SpeedUp, &ThisClass::HandleSpeedUp);
	Bind(InputConfig->SpeedDown, &ThisClass::HandleSpeedDown);
	Bind(InputConfig->Undo, &ThisClass::HandleUndo);
	Bind(InputConfig->CycleHeatmap, &ThisClass::HandleCycleHeatmap);
	Bind(InputConfig->Observe, &ThisClass::HandleObserve);
	Bind(InputConfig->NextHerd, &ThisClass::HandleNextHerd);
	Bind(InputConfig->KeyboardOrbit, &ThisClass::HandleWalk);
	Bind(InputConfig->Follow, &ThisClass::HandleFollow);
	Bind(InputConfig->Book, &ThisClass::HandleBook);
	for (int32 Slot = 0; Slot < InputConfig->PowerSlots.Num(); ++Slot)
	{
		if (const UInputAction* Action = InputConfig->PowerSlots[Slot])
		{
			Input->BindAction(Action, ETriggerEvent::Started, this, &ThisClass::HandlePowerSlot, Slot);
		}
	}
	// Return is nobody's key in the game (UEvoInputSettings::IsFree): while watching, it takes the picture.
	static_cast<UInputComponent*>(Input)->BindKey(EKeys::Enter, IE_Pressed, this, &ThisClass::HandleShutter);
}

void AEvoPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	AEvoOrbitCameraPawn* Camera = Selection->GetCamera();
	if (Camera && UEvoOptions::Values().bEdges && !Screens->CoversWorld())
	{
		Camera->TurnAtEdges(DeltaTime);
	}
	ReadMouse();
	Tools->Follow(Selection->GetHoveredCell(), !Screens->BlocksMouse(), DeltaTime);
}

// ------------------------------------------------------------------------------------------------ The mouse

void AEvoPlayerController::ReadMouse()
{
	Selection->ReadMouse(!Screens->BlocksMouse());
}

bool AEvoPlayerController::IsDoubleClick(int32 Cell)
{
	const FEvoHexGrid& Grid = UEvoSimulation::Get(this)->GetGrid();
	const double Now = GetWorld()->GetRealTimeSeconds();
	const bool bNear = LastClickCell == Cell || (LastClickCell != INDEX_NONE && Grid.GetNeighbors(LastClickCell).Contains(Cell));
	const bool bDouble = bNear && Now - LastClickTime < DoubleClickTime;
	LastClickTime = Now;
	LastClickCell = Cell;
	return bDouble;
}

void AEvoPlayerController::LetGo()
{
	UEvoHUDWidget* Hud = Screens->GetHUD();
	if (Selection->GetSelectedCreature() != INDEX_NONE)
	{
		Selection->SelectCreature(INDEX_NONE);
	}
	else if (Hud && !Hud->IsObserving())
	{
		Hud->ChooseSpecies(INDEX_NONE);
	}
}

void AEvoPlayerController::HandlePress(const FInputActionValue& Value)
{
	ReadMouse();
	UEvoHUDWidget* Hud = Screens->GetHUD();
	const int32 Cell = Selection->GetHoveredCell();
	const bool bEmptyHand = !Tools->GetTool();
	// The mark of a herd answers first: it stands over the world, or over the sky beside it.
	if (bEmptyHand && Hud && Hud->PressMark())
	{
		return;
	}
	if (Cell == INDEX_NONE)
	{
		if (bEmptyHand && Hud && !Hud->BlocksPlanetInput())
		{
			LetGo();
		}
		return;
	}
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}
	const bool bDouble = IsDoubleClick(Cell);
	if (!bEmptyHand)
	{
		Tools->Press(Cell, IsEitherDown(EKeys::LeftAlt, EKeys::RightAlt));
		return;
	}
	// The first click of two opened its card; the animal may have walked on since. Otherwise the one under the mouse, as it is drawn.
	int32 Animal = bDouble ? Selection->GetSelectedCreature() : INDEX_NONE;
	if (Animal == INDEX_NONE && Hud)
	{
		Animal = Hud->GetLayer()->FindAnimal(Cell);
	}
	if (Animal == INDEX_NONE)
	{
		LetGo();
	}
	else if (bDouble)
	{
		Selection->FollowCreature(Animal);
	}
	else
	{
		Selection->SelectCreature(Animal);
	}
}

void AEvoPlayerController::HandleRelease(const FInputActionValue& Value)
{
	Tools->Release();
}

// ------------------------------------------------------------------------------------------------ Keys and pad

void AEvoPlayerController::HandleCancel(const FInputActionValue& Value)
{
	const UEvoJourneySubsystem* Journeys = UEvoJourneySubsystem::Get(this);
	if (Journeys && Journeys->IsCovering())
	{
		// On the way to another world: there is nothing to close any more.
		return;
	}
	UEvoHUDWidget* Hud = Screens->GetHUD();
	if (Screens->IsPaused())
	{
		Screens->GoBackInPause();
	}
	else if ((Hud && Hud->CloseDialog()) || Tools->GiveUp())
	{
		return;
	}
	else if (Selection->GetSelectedCreature() != INDEX_NONE)
	{
		Selection->SelectCreature(INDEX_NONE);
	}
	else if (Hud && Hud->CloseShelf())
	{
		return;
	}
	else if (Selection->GetFollowedCreature() != INDEX_NONE)
	{
		Selection->StopFollowing();
	}
	else
	{
		Screens->TogglePause();
	}
}

void AEvoPlayerController::HandleTogglePause(const FInputActionValue& Value)
{
	if (UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this))
	{
		Clock->TogglePause();
	}
}

void AEvoPlayerController::HandleSpeedUp(const FInputActionValue& Value)
{
	if (UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this))
	{
		Clock->IncreaseSpeed();
	}
}

void AEvoPlayerController::HandleSpeedDown(const FInputActionValue& Value)
{
	if (UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this))
	{
		Clock->DecreaseSpeed();
	}
}

void AEvoPlayerController::HandleUndo(const FInputActionValue& Value)
{
	if (!IsEitherDown(EKeys::LeftControl, EKeys::RightControl))
	{
		return;
	}
	if (IsEitherDown(EKeys::LeftShift, EKeys::RightShift))
	{
		Tools->Redo();
	}
	else
	{
		Tools->Undo();
	}
}

void AEvoPlayerController::HandleWalk(const FInputActionValue& Value)
{
	// An arrow while a page is open: the planet is behind it, the arrow is for the page.
	const UEvoHUDWidget* Hud = Screens->IsPaused() ? nullptr : Screens->GetHUD();
	if (UEvoPageWidget* Page = Hud ? Hud->GetPages()->GetOpen() : nullptr)
	{
		Page->TakeFocus(true);
	}
}

void AEvoPlayerController::HandleCycleHeatmap(const FInputActionValue& Value)
{
	// Asked for while one watches: the interface comes back with it.
	if (UEvoHUDWidget* Hud = Screens->GetHUD())
	{
		Hud->LeaveObservation();
	}
	Selection->ShowNextMap();
}

void AEvoPlayerController::HandleObserve(const FInputActionValue& Value)
{
	if (UEvoHUDWidget* Hud = Screens->GetHUD())
	{
		Hud->ToggleObservation();
	}
}

void AEvoPlayerController::HandleShutter()
{
	const UEvoHUDWidget* Hud = Screens->GetHUD();
	if (Hud && Hud->IsObserving())
	{
		Hud->GetObserve()->Shoot();
	}
}

void AEvoPlayerController::HandleNextHerd(const FInputActionValue& Value)
{
	if (UEvoHUDWidget* Hud = Screens->GetHUD())
	{
		Hud->NextHerd();
	}
}

void AEvoPlayerController::HandleFollow(const FInputActionValue& Value)
{
	if (Selection->GetFollowedCreature() != INDEX_NONE)
	{
		Selection->StopFollowing();
	}
	else if (Selection->GetSelectedCreature() != INDEX_NONE)
	{
		Selection->FollowCreature(Selection->GetSelectedCreature());
	}
}

void AEvoPlayerController::HandleBook(const FInputActionValue& Value)
{
	if (UEvoHUDWidget* Hud = Screens->GetHUD())
	{
		Hud->ToggleBook();
	}
}

void AEvoPlayerController::HandlePowerSlot(const FInputActionValue& Value, int32 Slot)
{
	if (UEvoHUDWidget* Hud = Screens->GetHUD())
	{
		Hud->PressDigit(Slot);
	}
}

// ------------------------------------------------------------------------------------------------ For Blueprints

void AEvoPlayerController::SelectPower(int32 Index) { Tools->Select(Index); }
void AEvoPlayerController::ClearPower() { Tools->PutDown(); }
int32 AEvoPlayerController::GetSelectedPowerIndex() const { return Tools->GetIndex(); }
UEvoPowerDefinition* AEvoPlayerController::GetSelectedPower() const { return Tools->GetTool(); }
bool AEvoPlayerController::IsAwaitingConfirmation() const { return Tools->IsAwaitingConfirmation(); }
void AEvoPlayerController::SetHeatmap(int32 LayerIndex) { Selection->ShowMap(LayerIndex); }
void AEvoPlayerController::CycleHeatmap() { Selection->ShowNextMap(); }
int32 AEvoPlayerController::GetHeatmap() const { return Selection->GetMap(); }
void AEvoPlayerController::FocusCell(int32 Cell) { Selection->FocusCell(Cell); }
void AEvoPlayerController::FollowCreature(int32 CreatureId) { Selection->FollowCreature(CreatureId); }
void AEvoPlayerController::StopFollowing() { Selection->StopFollowing(); }
int32 AEvoPlayerController::GetFollowedCreature() const { return Selection->GetFollowedCreature(); }
int32 AEvoPlayerController::GetSelectedCreature() const { return Selection->GetSelectedCreature(); }
void AEvoPlayerController::SelectCreature(int32 CreatureId) { Selection->SelectCreature(CreatureId); }
int32 AEvoPlayerController::GetHoveredCell() const { return Selection->GetHoveredCell(); }
int32 AEvoPlayerController::GetFocusCell() const { return Selection->GetFocusCell(); }
int32 AEvoPlayerController::GetInspectedSpecies() const { return Selection->GetInspectedSpecies(); }
void AEvoPlayerController::SetInspectedSpecies(int32 SpeciesId) { Selection->SetInspectedSpecies(SpeciesId); }
void AEvoPlayerController::TogglePauseMenu() { Screens->TogglePause(); }
void AEvoPlayerController::ShowStatus(const FText& Message, float Duration) { Screens->Say(Message, Duration); }
FText AEvoPlayerController::GetStatusMessage() const { return Screens->GetSaid(); }
UEvoHUDWidget* AEvoPlayerController::GetHUDWidget() const { return Screens->GetHUD(); }
