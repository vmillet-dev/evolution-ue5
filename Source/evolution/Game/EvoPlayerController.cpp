// Evolution — player controller.

#include "Game/EvoPlayerController.h"
#include "Core/EvoInputConfig.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoGameInstance.h"
#include "Core/EvoOptions.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Game/EvoGameMode.h"
#include "Core/EvoSettings.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoLensSet.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoPagesWidget.h"
#include "UI/EvoWorldLayerWidget.h"
#include "UI/EvoObserveWidget.h"
#include "UI/EvoPauseMenuWidget.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "Game/EvoPhotoSubsystem.h"
#include "Core/EvoInputSettings.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Save/EvoPlanetSubsystem.h"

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

	ApplyOptions();
	UEvoOptions::Get().OnChanged.AddUObject(this, &ThisClass::ApplyOptions);

	if (HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UEvoHUDWidget>(this, HUDWidgetClass);
		if (HUDWidget)
		{
			HUDWidget->AddToViewport(0);
		}
	}

	// Coming from another world: its screen stays until this one is dressed.
	if (UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>()) { Game->Arrive(this); }

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
	{
		Journal->OnEntryAdded.AddDynamic(this, &ThisClass::HandleJournalEntry);
	}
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

void AEvoPlayerController::TurnAtEdges(float DeltaTime)
{
	const UGameViewportClient* View = GetWorld()->GetGameViewport();
	AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn();
	FVector2D Mouse;
	int32 Width = 0, Height = 0;
	if (!UEvoOptions::Values().bEdges || !CameraPawn || !View || !View->Viewport || !View->Viewport->HasFocus() || IsPauseMenuOpen() || (HUDWidget && HUDWidget->IsPageOpen()) || !GetMousePosition(Mouse.X, Mouse.Y)) { return; }
	GetViewportSize(Width, Height);
	const FVector2D Way(Mouse.X <= 2. ? -1. : Mouse.X >= Width - 3. ? 1. : 0., Mouse.Y <= 2. ? 1. : Mouse.Y >= Height - 3. ? -1. : 0.);
	if (!Way.IsNearlyZero()) { CameraPawn->OrbitBy(Way, DeltaTime); }
}

void AEvoPlayerController::HandleFollow(const FInputActionValue& Value)
{
	if (GetFollowedCreature() != INDEX_NONE) { StopFollowing(); }
	else if (SelectedCreature != INDEX_NONE) { FollowCreature(SelectedCreature); }
}

void AEvoPlayerController::HandleBook(const FInputActionValue& Value)
{
	if (HUDWidget) { HUDWidget->ToggleBook(); }
}

void AEvoPlayerController::HandleSimulationStarted()
{
	// Species, animals and cells of the previous world have other numbers here, or none.
	bApplyingPower = false;
	ClearPower();
	StopFollowing();
	SelectedCreature = INDEX_NONE;
	PendingConfirmCell = PlacedCell = HoveredCell = LastClickCell = LastStrokeCell = INDEX_NONE;
	StatusMessage = FText::GetEmpty();
	int32 Shown = 0, Most = 0;
	if (const UEvoSimulation* Simulation = UEvoSimulation::Get(this))
	{
		for (const FEvoSpecies& S : Simulation->GetAllSpecies())
		{
			if (!S.bExtinct && S.Population > Most) { Most = S.Population; Shown = S.Id; }
		}
	}
	SetInspectedSpecies(Shown);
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
	if (InputConfig->Observe)
	{
		Input->BindAction(InputConfig->Observe, ETriggerEvent::Started, this, &ThisClass::HandleObserve);
	}
	if (InputConfig->NextHerd)
	{
		Input->BindAction(InputConfig->NextHerd, ETriggerEvent::Started, this, &ThisClass::HandleNextHerd);
	}
	if (InputConfig->KeyboardOrbit) { Input->BindAction(InputConfig->KeyboardOrbit, ETriggerEvent::Started, this, &ThisClass::HandleWalk); }
	if (InputConfig->Follow) { Input->BindAction(InputConfig->Follow, ETriggerEvent::Started, this, &ThisClass::HandleFollow); }
	if (InputConfig->Book) { Input->BindAction(InputConfig->Book, ETriggerEvent::Started, this, &ThisClass::HandleBook); }
	// Return is nobody's key in the game (UEvoInputSettings::IsFree): while watching, it takes the picture.
	static_cast<UInputComponent*>(Input)->BindKey(EKeys::Enter, IE_Pressed, this, &ThisClass::HandleShutter);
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

	if (PendingConfirmCell != INDEX_NONE && GetWorld()->GetTimeSeconds() - PendingConfirmTime > ConfirmationTimeout)
	{
		PendingConfirmCell = INDEX_NONE;
	}

	TurnAtEdges(DeltaTime);
	UpdateHover();
	UpdateLens();
	RefreshStakes();
	UpdateBrush();

	if (bApplyingPower)
	{
		ContinueStroke();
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
	if (HoveredCell != INDEX_NONE) { RestCell = HoveredCell; }
	HoveredCell = TestCell;
	if (TestCell != INDEX_NONE) { return; }
	// Also guard a held stroke that started on the planet and crossed a panel.
	if (IsPauseMenuOpen() || (HUDWidget && HUDWidget->BlocksPlanetInput()))
	{
		if (bApplyingPower) { HandleUsePowerCompleted(FInputActionValue()); }
		return;
	}
	RestCell = INDEX_NONE;
	const AEvoPlanet* Planet = GetPlanet();
	FVector WorldLocation, WorldDirection;
	FVector2D Test = FVector2D::ZeroVector;
	const bool bTest = HUDWidget && HUDWidget->GetTestPixel(Test);
	// A game driven by a script runs without a window: where the mouse of the desktop is means nothing there.
	if (!bTest && UEvoProjectSettings::IsScriptedRun()) { return; }
	if (Planet && (bTest ? DeprojectScreenPositionToWorld(Test.X, Test.Y, WorldLocation, WorldDirection) : DeprojectMousePositionToWorld(WorldLocation, WorldDirection)))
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
		// The sky touches every cell alike: nothing to show on the ground.
		if (bHasStakes && (Power->IsGlobalTool() ? Stakes.Submerged.Num() + Stakes.Emerged.Num() > 0 : GetAimCell() != INDEX_NONE))
		{
			const FLinearColor Color = PendingConfirmCell != INDEX_NONE ? ConfirmBrushColor : Power->Color;
			TMap<int32, FLinearColor> Marks;
			auto Mark = [&](const TArray<int32>& Cells, FLinearColor Tint) { Tint.A = MarkOpacity; for (const int32 Cell : Cells) { Marks.Add(Cell, Tint); } };
			Mark(Stakes.Submerged, SubmergedColor);
			Mark(Stakes.Emerged, EmergedColor);
			Mark(Stakes.Closed, RidgeColor);
			Mark(Stakes.Opened, RidgeColor);
			TArray<float> Tints = Stakes.Weights;
			for (float& Tint : Tints) { Tint *= FootprintOpacity; }
			Planet->ShowFootprint(Stakes.Cells, Tints, Color, Marks);
			return;
		}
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
	if (FText Node; Index != INDEX_NONE && Powers->IsToolLocked(Powers->GetAvailablePowers()[Index], &Node))
	{
		ShowStatus(FText::Format(LOCTEXT("ToolClosed", "{0} opens with \"{1}\" in the research."), Powers->GetAvailablePowers()[Index]->DisplayName, Node), 4.f);
		return;
	}
	if (UEvoPowerDefinition* Before = GetSelectedPower(); Before && Before->IsGlobalTool())
	{
		// Put down, a tool on the whole planet forgets what it was preparing: it always opens on the world as it is.
		for (UEvoPowerAction* Action : Before->Actions) { if (Action) { Action->CancelSettings(UEvoPowerSubsystem::Get(this)); } }
	}
	SelectedPowerIndex = Index;
	if (auto* Tool = UEvoPowerSubsystem::Get(this)) { Tool->FirstSite = INDEX_NONE; Tool->TouchSettings(); }
	PendingConfirmCell = PlacedCell = RestCell = INDEX_NONE;
	bApplyingPower = false;
	UpdateLens();
	OnSelectedPowerChanged.Broadcast(SelectedPowerIndex);
}

void AEvoPlayerController::UpdateLens()
{
	const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	if (!Powers || !Simulation || !Simulation->HasWorld() || (LensTool == SelectedPowerIndex && LensSettings == Powers->GetSettingsVersion())) { return; }
	const bool bOtherTool = LensTool != SelectedPowerIndex;
	LensTool = SelectedPowerIndex;
	LensSettings = Powers->GetSettingsVersion();
	const UEvoPowerDefinition* Tool = GetSelectedPower();
	const FName Wanted = Tool ? Tool->GetLens() : NAME_None;
	if (Wanted == ToolLens && !bOtherTool) { return; }
	const TArray<FEvoHeatmapLayer> Maps = Simulation->GetHeatmapLayers();
	auto Find = [&Maps](FName Id) { return Id.IsNone() ? INDEX_NONE : Maps.IndexOfByPredicate([Id](const FEvoHeatmapLayer& Map) { return Map.Id == Id; }); };
	const int32 Shown = GetHeatmap();
	const bool bStillMine = !ToolLens.IsNone() && Shown == Find(ToolLens);
	if (!bStillMine)
	{
		// The player's own map, or another one chosen while the tool was in hand: it stays theirs.
		if (!ToolLens.IsNone() && !bOtherTool) { return; }
		MapBefore = Maps.IsValidIndex(Shown) ? Maps[Shown].Id : NAME_None;
	}
	const int32 Lit = Find(Wanted);
	if (Lit != INDEX_NONE) { SetHeatmap(Lit); }
	else if (bStillMine) { SetHeatmap(FMath::Max(0, Find(MapBefore))); }
	ToolLens = Lit != INDEX_NONE ? Wanted : NAME_None;
}

void AEvoPlayerController::RunPlacedTool()
{
	UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	UEvoPowerDefinition* Power = GetSelectedPower();
	if (!Powers || !Power || PlacedCell == INDEX_NONE) { return; }
	FText Reason;
	Powers->BeginStroke();
	const bool bDone = Powers->ExecutePower(Power, PlacedCell, Reason);
	Powers->EndStroke();
	if (!bDone) { ShowStatus(Reason); return; }
	const auto* Zone = Power->FindAction<UEvoAction_ExperimentZone>();
	ShowStatus(FText::Format(LOCTEXT("ExperimentRuns", "The experiment runs for {0} min. Compare the animals inside and outside from the page of their species."), FText::AsNumber(FMath::RoundToInt((Zone ? Zone->Duration : 60.f) / 60.f))), 6.f);
	ClearPower();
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
	LastStrokeCell = HoveredCell;
	if (!Powers->ExecutePower(Power, HoveredCell, Reason))
	{
		ShowStatus(Reason);
		bApplyingPower = false;
	}
}

void AEvoPlayerController::ContinueStroke()
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const UEvoPowerDefinition* Power = GetSelectedPower();
	if (!Power || !Power->UsesSharedBrush() || HoveredCell == INDEX_NONE || HoveredCell == LastStrokeCell || LastStrokeCell == INDEX_NONE || !Simulation)
	{
		return;
	}
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const FVector3f From = Grid.GetCellCenter(LastStrokeCell), To = Grid.GetCellCenter(HoveredCell);
	const float Angle = FMath::Acos(FMath::Clamp(From | To, -1.f, 1.f));
	// Half a cell per step along the great circle; a jump across the planet (camera turned) is not a line.
	const int32 Steps = FMath::CeilToInt(Angle / FMath::Max(Grid.GetMeanCellAngle() * 0.5f, KINDA_SMALL_NUMBER));
	const int32 End = HoveredCell;
	if (Steps <= 60)
	{
		int32 Cell = LastStrokeCell;
		for (int32 Step = 1; Step < Steps && bApplyingPower; ++Step)
		{
			const int32 Next = Grid.FindNearestCell(FMath::Lerp(From, To, float(Step) / Steps).GetSafeNormal(), Cell);
			if (Next != Cell && Next != End)
			{
				Cell = HoveredCell = Next;
				ApplySelectedPower();
			}
		}
	}
	HoveredCell = End;
	if (bApplyingPower) { ApplySelectedPower(); }
	RepeatTimer = Power->RepeatInterval;
}

void AEvoPlayerController::RefreshStakes()
{
	UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const UEvoPowerDefinition* Power = GetSelectedPower();
	int32 Cell = GetAimCell();
	const bool bGlobal = Power && Power->IsGlobalTool();
	if (bGlobal && Cell == INDEX_NONE) { Cell = 0; }
	bHasStakes = Power && Powers && Simulation && Simulation->HasWorld() && Cell != INDEX_NONE;
	if (!bHasStakes)
	{
		if (StakesKey != 0) { ++StakesSerial; }
		Stakes = FEvoStakes();
		StakesKey = 0;
		return;
	}
	// Life moves while the cursor rests: looked at again twice a second.
	StakesAge += GetWorld()->GetDeltaSeconds();
	uint32 Key = HashCombine(GetTypeHash(bGlobal ? 0 : Cell), GetTypeHash(SelectedPowerIndex + 1));
	Key = HashCombine(Key, GetTypeHash(Powers->GetSettingsVersion()));
	Key = HashCombine(Key, GetTypeHash(Simulation->GetTerrainVersion()));
	Key = HashCombine(Key, GetTypeHash(Simulation->GetWorldGeneration()));
	if (Key != StakesKey || StakesAge > 0.5f)
	{
		StakesKey = Key;
		StakesAge = 0.f;
		++StakesSerial;
		Stakes = Powers->DescribeStakes(Power, Cell);
	}
}

void AEvoPlayerController::ApplyGlobalTool(bool bSaveFirst)
{
	UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	UEvoPowerDefinition* Power = GetSelectedPower();
	if (!Powers || !Power || !Power->IsGlobalTool()) { return; }
	if (bSaveFirst)
	{
		UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
		if (!Planets || !Planets->KeepNow(this, EEvoMomentKind::BeforeChange))
		{
			ShowStatus(LOCTEXT("SaveBeforeFailed", "The world could not be saved: nothing was changed."));
			return;
		}
	}
	PendingConfirmCell = INDEX_NONE;
	Powers->BeginStroke();
	FText Reason;
	const bool bDone = Powers->ExecutePower(Power, 0, Reason);
	Powers->EndStroke();
	if (!bDone) { ShowStatus(Reason, 5.f); return; }
	if (!Power->FindAction<UEvoAction_SeaLevel>())
	{
		// Sky and seasons: no undo, the world before is kept only when asked.
		ShowStatus(bSaveFirst ? LOCTEXT("SkyDoneSaved", "The sky has changed. The world from before is kept: pause menu, My planets.")
			: LOCTEXT("SkyDone", "The sky has changed for the whole planet."), 5.f);
	}
	else
	{
		ShowStatus(bSaveFirst ? LOCTEXT("SeaDoneSaved", "The sea has moved. The living world from before is kept: pause menu, My planets.")
			: FText::Format(LOCTEXT("SeaDone", "The sea has moved. Ctrl+{0} gives back the shores, not the animals lost."), UEvoInputSettings::Word(this, TEXT("Undo"))), 5.f);
	}
	ClearPower();
}

void AEvoPlayerController::TestStroke(const TArray<int32>& Path)
{
	for (int32 Index = 0; Index < Path.Num(); ++Index)
	{
		SetTestCell(Path[Index]);
		if (Index == 0) { HandleUsePowerStarted(FInputActionValue()); continue; }
		UpdateHover();
		ContinueStroke();
	}
	HandleUsePowerCompleted(FInputActionValue());
	SetTestCell(INDEX_NONE);
}

void AEvoPlayerController::HandleUsePowerStarted(const FInputActionValue& Value)
{
	UpdateHover();
	// The mark of a herd answers first: it stands over the world, or over the sky beside it.
	if (!GetSelectedPower() && HUDWidget && HUDWidget->PressMark())
	{
		return;
	}
	// The ground, or the sky beside the planet: closes the card of an animal, then what is open above the line.
	auto Leave = [this]()
	{
		if (SelectedCreature != INDEX_NONE) { SelectCreature(INDEX_NONE); }
		else if (HUDWidget && !HUDWidget->IsObserving()) { HUDWidget->ChooseSpecies(INDEX_NONE); }
	};
	if (HoveredCell == INDEX_NONE)
	{
		if (!GetSelectedPower() && HUDWidget && !HUDWidget->BlocksPlanetInput()) { Leave(); }
		return;
	}
	UEvoSimulation* Simulation = UEvoSimulation::Get(this);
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
	// The animal under the mouse, as it is drawn. A check aims at a cell, without a mouse: the closest one then.
	auto Pick = [&]() { return TestCell != INDEX_NONE ? Simulation->FindCreatureNearCell(HoveredCell, 1) : HUDWidget ? HUDWidget->GetLayer()->FindAnimal(HoveredCell) : INDEX_NONE; };
	if (bDoubleClick && !GetSelectedPower())
	{
		// The first click opened its card; the animal may have walked on since.
		const int32 Creature = SelectedCreature != INDEX_NONE ? SelectedCreature : Pick();
		if (Creature != INDEX_NONE)
		{
			FollowCreature(Creature);
			return;
		}
	}

	UEvoPowerDefinition* Power = GetSelectedPower();
	if (!Power)
	{
		// Empty hand: an animal opens its card.
		const int32 Creature = Pick();
		if (Creature != INDEX_NONE) { SelectCreature(Creature); }
		else { Leave(); }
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
			ShowStatus(LOCTEXT("PairDone", "Both colonies are in place. Compare them on the page of their species."));
			ClearPower();
		}
		return;
	}

	if (Power->IsGlobalTool())
	{
		// The whole planet is concerned: the tray holds the settings and the buttons that apply them.
		ShowStatus(LOCTEXT("GlobalHelp", "This tool works on the whole planet: set it below, then apply it there."), 4.f);
		return;
	}
	if (const auto* Zone = Power->FindAction<UEvoAction_ExperimentZone>(); Zone && Zone->bAdjustable)
	{
		// The place first, then the question, on the card beside it.
		PlacedCell = HoveredCell;
		RefreshStakes();
		return;
	}
	if (Power->UsesSharedBrush() && Power->GetFamily() == EEvoToolFamily::Terrain && (IsInputKeyDown(EKeys::LeftAlt) || IsInputKeyDown(EKeys::RightAlt)))
	{
		Powers->PickAltitude(HoveredCell);
		ShowStatus(FText::Format(LOCTEXT("AltitudePicked", "Altitude picked: {0} m. Flatten extends this plateau."),
			FText::AsNumber(FMath::RoundToInt(Powers->GetPickedAltitude() * Simulation->GetMetersPerAltitude()))));
		return;
	}

	RefreshStakes();
	if (Powers->NeedsConfirmation(Power, Stakes))
	{
		const bool bConfirming = PendingConfirmCell != INDEX_NONE
			&& (PendingConfirmCell == HoveredCell || Simulation->GetGrid().GetNeighbors(PendingConfirmCell).Contains(HoveredCell));
		if (!bConfirming)
		{
			// Said on the card of the stakes, beside the zone.
			PendingConfirmCell = HoveredCell;
			PendingConfirmTime = GetWorld()->GetTimeSeconds();
			Warning = Power->bRequiresConfirmation ? LOCTEXT("ConfirmPower", "Click again to confirm, Esc to give up")
				: FText::Format(LOCTEXT("ConfirmFlood", "{0} cells go under water. Click again to confirm, Esc to give up"), Stakes.Submerged.Num());
			return;
		}
		HoveredCell = PendingConfirmCell;
		PendingConfirmCell = INDEX_NONE;
		StatusMessage = FText::GetEmpty();
		if (Power->bRequiresConfirmation)
		{
			Powers->BeginStroke();
			ApplySelectedPower();
			Powers->EndStroke();
			return;
		}
		// A confirmed submersion goes on as an ordinary stroke for as long as the button is held.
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
	// On the way to another world: there is nothing to close any more.
	if (const UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>(); Game && Game->IsTravelling() && Game->GetJourneyScreen()->IsCovering()) { return; }
	if (IsPauseMenuOpen())
	{
		if (!PauseMenu->GoBack()) { ClosePauseMenu(); }
		return;
	}
	if (HUDWidget && HUDWidget->CloseDialog()) { return; }
	if (PendingConfirmCell != INDEX_NONE)
	{
		PendingConfirmCell = INDEX_NONE;
		StatusMessage = FText::GetEmpty();
	}
	else if (PlacedCell != INDEX_NONE)
	{
		PlacedCell = INDEX_NONE;
	}
	else if (SelectedPowerIndex != INDEX_NONE)
	{
		ClearPower();
	}
	else if (SelectedCreature != INDEX_NONE)
	{
		SelectCreature(INDEX_NONE);
	}
	else if (HUDWidget && HUDWidget->CloseShelf())
	{
		return;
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

void AEvoPlayerController::HandleTogglePause(const FInputActionValue& Value) { ToggleTime(); }

void AEvoPlayerController::ToggleTime()
{
	if (UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this)) { Clock->TogglePause(); }
}

void AEvoPlayerController::HandleWalk(const FInputActionValue& Value)
{
	// An arrow while a page is open: the planet is behind it, the arrow is for the page.
	if (UEvoPageWidget* Page = HUDWidget && !IsPauseMenuOpen() ? HUDWidget->GetPages()->GetOpen() : nullptr) { Page->TakeFocus(true); }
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

bool AEvoPlayerController::IsCtrlDown() const
{
	return IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl);
}

void AEvoPlayerController::HandleUndo(const FInputActionValue& Value)
{
	if (!IsCtrlDown()) { return; }
	if (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) { RedoTerraform(); }
	else { UndoTerraform(); }
}

void AEvoPlayerController::RedoTerraform()
{
	UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	ShowStatus(Powers && Powers->RedoTerraform() ? LOCTEXT("RedoDone", "Stroke redone.") : LOCTEXT("RedoNothing", "Nothing to redo."));
}

void AEvoPlayerController::UndoTerraform()
{
	UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(this);
	if (Powers && Powers->HasFreeEditing())
	{
		ShowStatus(Powers->UndoLastTerraform() ? LOCTEXT("UndoStroke", "Relief restored. Time goes on: the plants and animals of before do not come back with it.")
			: LOCTEXT("UndoEmpty", "No terrain stroke to undo."), 4.f);
		return;
	}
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
	// Asked for while one watches: the interface comes back with it.
	if (HUDWidget) { HUDWidget->LeaveObservation(); }
	CycleHeatmap();
}

void AEvoPlayerController::HandleObserve(const FInputActionValue& Value)
{
	if (HUDWidget) { HUDWidget->ToggleObservation(); }
}

void AEvoPlayerController::HandleShutter() { if (HUDWidget && HUDWidget->IsObserving()) { HUDWidget->GetObserve()->Shoot(); } }

void AEvoPlayerController::HandleNextHerd(const FInputActionValue& Value)
{
	if (HUDWidget) { HUDWidget->NextHerd(); }
}

void AEvoPlayerController::HandlePowerSlot(int32 Slot)
{
	if (HUDWidget) { HUDWidget->PressDigit(Slot); }
}

void AEvoPlayerController::HandleJournalEntry(const FEvoJournalEntry& Entry)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const bool bBackground = Simulation && Simulation->GetLevel() && Simulation->GetLevel()->bIsBackgroundLevel;
	const bool bAutoPause = UEvoOptions::Values().bStopTime;
	FEvoEvent Event;
	if (!bBackground && Simulation && Entry.bMajor && Simulation->GetEvent(Entry.EventId, Event) && Event.Type == EEvoEventType::Speciation)
	{
		// The scene, then the meeting: the page takes the camera there, slows time down and stops it if it must.
		SetInspectedSpecies(Entry.SpeciesId);
		if (HUDWidget) { HUDWidget->ShowBirth(Entry.SpeciesId, Entry.Cell); }
		return;
	}
	if (Entry.bMajor && bAutoPause && !bBackground)
	{
		if (UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this)) { Clock->SetTimeSpeed(EEvoTimeSpeed::Paused); }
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
	// In the order of the tray of the lenses.
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	if (Simulation && Simulation->HasWorld()) { SetHeatmap(UEvoLensSet::Get().GetNext(Simulation->GetHeatmapLayers(), GetHeatmap())); }
}

int32 AEvoPlayerController::GetHeatmap() const
{
	const AEvoPlanet* Planet = GetPlanet();
	return Planet ? Planet->GetHeatmapLayer() : 0;
}

int32 AEvoPlayerController::GetFocusCell() const
{
	const AEvoPlanet* Planet = GetPlanet();
	const AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn();
	if (!Planet || !CameraPawn || !Planet->GetGrid()) { return INDEX_NONE; }
	return Planet->GetGrid()->FindNearestCell(FVector3f(Planet->GetActorTransform().InverseTransformVectorNoScale(CameraPawn->GetFocusDirection())));
}

void AEvoPlayerController::FocusCell(int32 Cell)
{
	AEvoPlanet* Planet = GetPlanet();
	AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn();
	if (Planet && CameraPawn && Planet->GetGrid() && Planet->GetGrid()->IsValidCell(Cell))
	{
		// Going elsewhere is leaving the animal met here.
		SelectCreature(INDEX_NONE);
		CameraPawn->FocusOnLocation(Planet->GetCellWorldPosition(Cell), 0.3f);
	}
}

void AEvoPlayerController::FollowCreature(int32 CreatureId)
{
	if (AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->FollowCreature(CreatureId);
	}
	SelectCreature(CreatureId);
}

void AEvoPlayerController::SelectCreature(int32 CreatureId)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const FEvoCreature* Creature = Simulation ? Simulation->FindCreature(CreatureId) : nullptr;
	SelectedCreature = Creature ? CreatureId : INDEX_NONE;
	// The camera never stays tied to an animal whose card is closed.
	if (GetFollowedCreature() != SelectedCreature || !Creature) { StopFollowing(); }
	if (Creature) { SetInspectedSpecies(Creature->SpeciesId); }
}

void AEvoPlayerController::VisitCreature(int32 CreatureId)
{
	FVector Location;
	const AEvoPlanet* Planet = GetPlanet();
	if (!Planet || !Planet->GetCreatureLocation(CreatureId, Location)) { return; }
	// The card first: opening it lets go of the animal of before.
	SelectCreature(CreatureId);
	if (AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn()) { CameraPawn->VisitCreature(CreatureId, 0.14f); }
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
	if (IsPauseMenuOpen()) { ClosePauseMenu(); }
	else { OpenPauseMenu(EEvoPauseQuestion::None); }
}

void AEvoPlayerController::OpenPauseMenu(EEvoPauseQuestion Question)
{
	if (!PauseMenu && PauseMenuClass)
	{
		PauseMenu = CreateWidget<UEvoPauseMenuWidget>(this, PauseMenuClass);
	}
	if (!PauseMenu)
	{
		return;
	}
	// A stroke in progress ends here. Then the pause of the engine stops everything at once: simulation, animals, water, clouds, particles,
	// camera and sound. Only the Cancel action still answers (UInputAction::bTriggerWhenPaused). The speed of the planet is left as it is.
	HandleUsePowerCompleted(FInputActionValue());
	if (!PauseMenu->IsInViewport()) { PauseMenu->AddToViewport(10); }
	PauseMenu->Open(Question);
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::Hidden); }
	UGameplayStatics::SetGamePaused(this, true);
	auto Freeze = [this]()
	{
		if (AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn(); CameraPawn && IsPauseMenuOpen()) { CameraPawn->SetFrozenLook(true); }
		// The camera is no longer read once the engine is paused: once more, for its colours.
		if (PlayerCameraManager) { PlayerCameraManager->UpdateCamera(0.f); }
	};
	// The world as it is seen now, before it loses its colours: whoever comes back to this moment finds it again on the way.
	UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this);
	TWeakObjectPtr<AEvoPlayerController> Self = this;
	if (!Photos || !Photos->TakeNow([Self, Freeze](int32 Width, int32 Height, const TArray<FColor>& Pixels)
	{
		if (!Self.IsValid()) { return; }
		if (UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(Self.Get())) { Planets->SetPicture(Self.Get(), Width, Height, Pixels); }
		Freeze();
	})) { Freeze(); }
}

void AEvoPlayerController::OpenPlanets(uint32 Planet)
{
	OpenPauseMenu(EEvoPauseQuestion::None);
	if (PauseMenu) { PauseMenu->ShowPlanets(Planet); }
}

void AEvoPlayerController::ShowColoursBehindPause(bool bShown)
{
	if (!IsPauseMenuOpen()) { return; }
	if (AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn()) { CameraPawn->SetFrozenLook(!bShown); }
	if (PlayerCameraManager) { PlayerCameraManager->UpdateCamera(0.f); }
}

void AEvoPlayerController::ClosePauseMenu()
{
	if (PauseMenu)
	{
		PauseMenu->RemoveFromParent();
		UEvoScreenWidget::FreeFocus();
	}
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible); }
	if (AEvoOrbitCameraPawn* CameraPawn = GetCameraPawn()) { CameraPawn->SetFrozenLook(false); }
	UGameplayStatics::SetGamePaused(this, false);
}

bool AEvoPlayerController::LeaveToMainMenu()
{
	UEvoGameInstance* GameInstance = GetGameInstance<UEvoGameInstance>();
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	if (!GameInstance || !Planets || !Planets->KeepNow(this, EEvoMomentKind::Left))
	{
		return false;
	}
	ClosePauseMenu();
	GameInstance->ReturnToMainMenu();
	return true;
}

bool AEvoPlayerController::RestartPlanet()
{
	UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	AEvoGameMode* GameMode = GetWorld()->GetAuthGameMode<AEvoGameMode>();
	if (!GameMode || !Planets || !Planets->KeepNow(this, EEvoMomentKind::BeforeRestart))
	{
		return false;
	}
	ClosePauseMenu();
	GameMode->RestartLevel();
	return true;
}

void AEvoPlayerController::GoTo(const FEvoWayBack& Way, TFunction<void(const FText&)> Failed)
{
	UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	if (!Game || !Planets) { return; }
	if (Way.Moment == FEvoWayBack::Now) { ClosePauseMenu(); return; }
	const bool bHere = Planets->GetCurrent() && Planets->GetCurrent()->Id == Way.Planet;
	if (Way.Moment == FEvoWayBack::FirstDay && bHere) { if (!RestartPlanet()) { Failed(Planets->GetRefusal()); } return; }
	const EEvoMomentKind Keep = bHere ? EEvoMomentKind::BeforeReturn : EEvoMomentKind::Left;
	if (Way.Moment == FEvoWayBack::FirstDay) { Game->TravelToFirstDay(Way.Planet, Keep, MoveTemp(Failed)); }
	else { Game->TravelTo(Way.Planet, Way.Moment, Keep, MoveTemp(Failed)); }
}

#undef LOCTEXT_NAMESPACE
