// Evolution — the tool in the hand of the player.

#include "Powers/EvoToolComponent.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSelectionComponent.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Core/EvoInputSettings.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "EvoTool"

namespace EvoToolPrivate
{
	/** Life moves while the cursor rests: the stakes are looked at again after that long. */
	constexpr float StakesInterval = 0.5f;
	/** Longest line drawn between two passes, in half cells: further, the camera has turned and it is not a line. */
	constexpr int32 LongestLine = 60;
}

UEvoToolComponent* UEvoToolComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	return Player ? Player->FindComponentByClass<UEvoToolComponent>() : nullptr;
}

UEvoPowerSubsystem* UEvoToolComponent::GetPowers() const
{
	return UEvoPowerSubsystem::Get(this);
}

UEvoSelectionComponent* UEvoToolComponent::GetSelection() const
{
	return GetOwner()->FindComponentByClass<UEvoSelectionComponent>();
}

AEvoPlanet* UEvoToolComponent::GetPlanet() const
{
	const UEvoSelectionComponent* Selection = GetSelection();
	return Selection ? Selection->GetPlanet() : nullptr;
}

// ------------------------------------------------------------------------------------------------ In hand

UEvoPowerDefinition* UEvoToolComponent::GetTool() const
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	return Powers && Powers->GetAvailablePowers().IsValidIndex(Index) ? Powers->GetAvailablePowers()[Index] : nullptr;
}

void UEvoToolComponent::Select(int32 NewIndex)
{
	UEvoPowerSubsystem* Powers = GetPowers();
	if (NewIndex == Index || !Powers || !Powers->GetAvailablePowers().IsValidIndex(NewIndex))
	{
		NewIndex = INDEX_NONE;
	}
	if (NewIndex == Index)
	{
		return;
	}
	if (FText Node; NewIndex != INDEX_NONE && Powers->IsToolLocked(Powers->GetAvailablePowers()[NewIndex], &Node))
	{
		Say(FText::Format(LOCTEXT("ToolClosed", "{0} opens with \"{1}\" in the research."), Powers->GetAvailablePowers()[NewIndex]->DisplayName, Node), 4.f);
		return;
	}
	if (const UEvoPowerDefinition* Before = GetTool(); Before && Before->IsGlobalTool())
	{
		// Put down, a tool on the whole planet forgets what it was preparing: it always opens on the world as it is.
		for (UEvoPowerAction* Action : Before->Actions)
		{
			if (Action)
			{
				Action->CancelSettings(Powers);
			}
		}
	}
	Index = NewIndex;
	if (Powers)
	{
		Powers->FirstSite = INDEX_NONE;
		Powers->TouchSettings();
	}
	ConfirmCell = PlacedCell = RestCell = INDEX_NONE;
	bDrawing = false;
	LightMap();
	OnTaken.Broadcast(Index);
}

bool UEvoToolComponent::GiveUp()
{
	if (IsAwaitingConfirmation())
	{
		ConfirmCell = INDEX_NONE;
		Say(FText::GetEmpty());
		return true;
	}
	if (PlacedCell != INDEX_NONE)
	{
		PlacedCell = INDEX_NONE;
		return true;
	}
	if (Index != INDEX_NONE)
	{
		PutDown();
		return true;
	}
	return false;
}

void UEvoToolComponent::StartOver()
{
	bDrawing = false;
	PutDown();
	ConfirmCell = PlacedCell = HoveredCell = RestCell = LastDrawnCell = INDEX_NONE;
}

// ------------------------------------------------------------------------------------------------ Aim

int32 UEvoToolComponent::GetAimCell() const
{
	for (const int32 Cell : { PlacedCell, ConfirmCell, HoveredCell })
	{
		if (Cell != INDEX_NONE)
		{
			return Cell;
		}
	}
	return RestCell;
}

void UEvoToolComponent::Follow(int32 Cell, bool bOnWorld, float DeltaTime)
{
	if (IsAwaitingConfirmation() && GetWorld()->GetTimeSeconds() - ConfirmTime > ConfirmationTimeout)
	{
		ConfirmCell = INDEX_NONE;
	}

	if (bOnWorld)
	{
		HoveredCell = Cell;
		RestCell = INDEX_NONE;
	}
	else
	{
		RestCell = HoveredCell != INDEX_NONE ? HoveredCell : RestCell;
		HoveredCell = INDEX_NONE;
		if (bDrawing)
		{
			// A stroke that started on the planet ends on the panel it crosses.
			Release();
		}
	}

	LightMap();
	ReadStakes();
	ShowZone();

	if (bDrawing)
	{
		ContinueStroke(HoveredCell);
		RepeatTimer -= DeltaTime;
		if (RepeatTimer <= 0.f)
		{
			const UEvoPowerDefinition* Tool = GetTool();
			RepeatTimer = Tool ? Tool->RepeatInterval : 0.2f;
			Apply(HoveredCell);
		}
	}
}

void UEvoToolComponent::ReadStakes()
{
	UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const UEvoPowerDefinition* Tool = GetTool();
	const bool bGlobal = Tool && Tool->IsGlobalTool();
	int32 Cell = GetAimCell();
	if (bGlobal && Cell == INDEX_NONE)
	{
		Cell = 0;
	}
	bHasStakes = Tool && Powers && Simulation && Simulation->HasWorld() && Cell != INDEX_NONE;
	if (!bHasStakes)
	{
		StakesSerial += StakesKey != 0 ? 1 : 0;
		Stakes = FEvoStakes();
		StakesKey = 0;
		return;
	}
	StakesAge += GetWorld()->GetDeltaSeconds();
	uint32 Key = HashCombine(GetTypeHash(bGlobal ? 0 : Cell), GetTypeHash(Index + 1));
	Key = HashCombine(Key, GetTypeHash(Powers->GetSettingsVersion()));
	Key = HashCombine(Key, GetTypeHash(Simulation->GetTerrainVersion()));
	Key = HashCombine(Key, GetTypeHash(Simulation->GetWorldGeneration()));
	if (Key != StakesKey || StakesAge > EvoToolPrivate::StakesInterval)
	{
		StakesKey = Key;
		StakesAge = 0.f;
		++StakesSerial;
		Stakes = Powers->DescribeStakes(Tool, Cell);
	}
}

void UEvoToolComponent::ShowZone() const
{
	AEvoPlanet* Planet = GetPlanet();
	if (!Planet)
	{
		return;
	}
	const UEvoPowerDefinition* Tool = GetTool();
	// The sky touches every cell alike: nothing to show on the ground.
	const bool bSeen = Tool && bHasStakes && (Tool->IsGlobalTool() ? Stakes.Submerged.Num() + Stakes.Emerged.Num() > 0 : GetAimCell() != INDEX_NONE);
	if (!bSeen)
	{
		Planet->HideBrush();
		return;
	}
	TMap<int32, FLinearColor> Marks;
	auto Mark = [&Marks, this](const TArray<int32>& Cells, FLinearColor Tint)
	{
		Tint.A = MarkOpacity;
		for (const int32 Cell : Cells)
		{
			Marks.Add(Cell, Tint);
		}
	};
	Mark(Stakes.Submerged, SubmergedColor);
	Mark(Stakes.Emerged, EmergedColor);
	Mark(Stakes.Closed, RidgeColor);
	Mark(Stakes.Opened, RidgeColor);
	TArray<float> Tints = Stakes.Weights;
	for (float& Tint : Tints)
	{
		Tint *= FootprintOpacity;
	}
	Planet->ShowFootprint(Stakes.Cells, Tints, IsAwaitingConfirmation() ? ConfirmBrushColor : Tool->Color, Marks);
}

void UEvoToolComponent::LightMap()
{
	const UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	UEvoSelectionComponent* Selection = GetSelection();
	if (!Powers || !Simulation || !Simulation->HasWorld() || !Selection || (MapTool == Index && MapSettings == Powers->GetSettingsVersion()))
	{
		return;
	}
	const bool bOtherTool = MapTool != Index;
	MapTool = Index;
	MapSettings = Powers->GetSettingsVersion();
	const UEvoPowerDefinition* Tool = GetTool();
	const FName Wanted = Tool ? Tool->GetLens() : NAME_None;
	if (Wanted == ToolMap && !bOtherTool)
	{
		return;
	}
	const TArray<FEvoHeatmapLayer> Maps = Simulation->GetHeatmapLayers();
	auto Find = [&Maps](FName Id)
	{
		return Id.IsNone() ? INDEX_NONE : Maps.IndexOfByPredicate([Id](const FEvoHeatmapLayer& Map) { return Map.Id == Id; });
	};
	const int32 Shown = Selection->GetMap();
	const bool bStillMine = !ToolMap.IsNone() && Shown == Find(ToolMap);
	if (!bStillMine)
	{
		// The player's own map, or another one chosen while the tool was in hand: it stays theirs.
		if (!ToolMap.IsNone() && !bOtherTool)
		{
			return;
		}
		MapBefore = Maps.IsValidIndex(Shown) ? Maps[Shown].Id : NAME_None;
	}
	const int32 Lit = Find(Wanted);
	if (Lit != INDEX_NONE)
	{
		Selection->ShowMap(Lit);
	}
	else if (bStillMine)
	{
		Selection->ShowMap(FMath::Max(0, Find(MapBefore)));
	}
	ToolMap = Lit != INDEX_NONE ? Wanted : NAME_None;
}

// ------------------------------------------------------------------------------------------------ Gestures

void UEvoToolComponent::Press(int32 Cell, bool bSample)
{
	UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoPowerDefinition* Tool = GetTool();
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	if (!Powers || !Tool || !Simulation || !Simulation->HasWorld() || Cell == INDEX_NONE)
	{
		return;
	}
	HoveredCell = Cell;
	if (Tool->FindAction<UEvoAction_PairedRelease>())
	{
		PressRelease(Cell);
		return;
	}
	if (Tool->IsGlobalTool())
	{
		// The whole planet is concerned: the tray holds the settings and the buttons that apply them.
		Say(LOCTEXT("GlobalHelp", "This tool works on the whole planet: set it below, then apply it there."), 4.f);
		return;
	}
	if (const UEvoAction_ExperimentZone* Zone = Tool->FindAction<UEvoAction_ExperimentZone>(); Zone && Zone->bAdjustable)
	{
		// The place first, then the question, on the card beside it.
		PlacedCell = Cell;
		ReadStakes();
		return;
	}
	if (bSample && Tool->UsesSharedBrush() && Tool->GetFamily() == EEvoToolFamily::Terrain)
	{
		Powers->PickAltitude(Cell);
		Say(FText::Format(LOCTEXT("AltitudePicked", "Altitude picked: {0} m. Flatten extends this plateau."),
			FText::AsNumber(FMath::RoundToInt(Powers->GetPickedAltitude() * Simulation->GetMetersPerAltitude()))));
		return;
	}

	ReadStakes();
	if (Powers->NeedsConfirmation(Tool, Stakes))
	{
		if (!Confirm(Cell))
		{
			return;
		}
		// The gesture is made where it was announced.
		Cell = ConfirmCell;
		ConfirmCell = INDEX_NONE;
		Say(FText::GetEmpty());
		if (Tool->bRequiresConfirmation)
		{
			Powers->BeginStroke();
			Apply(Cell);
			Powers->EndStroke();
			return;
		}
		// A confirmed submersion goes on as an ordinary stroke for as long as the button is held.
	}
	Powers->BeginStroke();
	Apply(Cell);
	if (Tool->bContinuous)
	{
		bDrawing = true;
		RepeatTimer = Tool->RepeatInterval;
	}
}

bool UEvoToolComponent::Confirm(int32 Cell)
{
	const FEvoHexGrid& Grid = UEvoSimulation::Get(this)->GetGrid();
	if (IsAwaitingConfirmation() && (ConfirmCell == Cell || Grid.GetNeighbors(ConfirmCell).Contains(Cell)))
	{
		return true;
	}
	// Said on the card of the stakes, beside the zone.
	ConfirmCell = Cell;
	ConfirmTime = GetWorld()->GetTimeSeconds();
	Warning = GetTool()->bRequiresConfirmation ? LOCTEXT("ConfirmPower", "Click again to confirm, Esc to give up")
		: FText::Format(LOCTEXT("ConfirmFlood", "{0} cells go under water. Click again to confirm, Esc to give up"), Stakes.Submerged.Num());
	return false;
}

void UEvoToolComponent::PressRelease(int32 Cell)
{
	UEvoPowerSubsystem* Powers = GetPowers();
	UEvoSelectionComponent* Selection = GetSelection();
	if (Powers->FirstSite == INDEX_NONE)
	{
		if (!UEvoSimulation::Get(this)->IsCellLayerOpen(Cell, 0))
		{
			Say(LOCTEXT("PairLand", "Choose a land cell."));
			return;
		}
		Powers->FirstSite = Cell;
		Powers->ReleaseSpecies = Selection->GetInspectedSpecies();
		Say(LOCTEXT("PairNext", "Site A marked. Choose site B to release both groups."));
		return;
	}
	Apply(Cell);
	if (Powers->FirstSite == INDEX_NONE)
	{
		Selection->SetInspectedSpecies(Powers->ReleaseSpecies);
		Say(LOCTEXT("PairDone", "Both colonies are in place. Compare them on the page of their species."));
		PutDown();
	}
}

void UEvoToolComponent::Release()
{
	bDrawing = false;
	if (UEvoPowerSubsystem* Powers = GetPowers())
	{
		Powers->EndStroke();
	}
}

void UEvoToolComponent::Apply(int32 Cell)
{
	UEvoPowerSubsystem* Powers = GetPowers();
	UEvoPowerDefinition* Tool = GetTool();
	if (!Powers || !Tool || Cell == INDEX_NONE)
	{
		return;
	}
	LastDrawnCell = Cell;
	FText Reason;
	if (!Powers->ExecutePower(Tool, Cell, Reason))
	{
		Say(Reason);
		bDrawing = false;
	}
}

void UEvoToolComponent::ContinueStroke(int32 To)
{
	const UEvoSimulation* Simulation = UEvoSimulation::Get(this);
	const UEvoPowerDefinition* Tool = GetTool();
	if (!Tool || !Tool->UsesSharedBrush() || To == INDEX_NONE || To == LastDrawnCell || LastDrawnCell == INDEX_NONE || !Simulation)
	{
		return;
	}
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const FVector3f Start = Grid.GetCellCenter(LastDrawnCell), End = Grid.GetCellCenter(To);
	const float Angle = FMath::Acos(FMath::Clamp(Start | End, -1.f, 1.f));
	// Half a cell per step along the great circle.
	const int32 Steps = FMath::CeilToInt(Angle / FMath::Max(Grid.GetMeanCellAngle() * 0.5f, KINDA_SMALL_NUMBER));
	if (Steps <= EvoToolPrivate::LongestLine)
	{
		int32 Cell = LastDrawnCell;
		for (int32 Step = 1; Step < Steps && bDrawing; ++Step)
		{
			const int32 Next = Grid.FindNearestCell(FMath::Lerp(Start, End, float(Step) / Steps).GetSafeNormal(), Cell);
			if (Next != Cell && Next != To)
			{
				Cell = Next;
				Apply(Cell);
			}
		}
	}
	if (bDrawing)
	{
		Apply(To);
	}
	RepeatTimer = Tool->RepeatInterval;
}

void UEvoToolComponent::RunPlaced()
{
	UEvoPowerSubsystem* Powers = GetPowers();
	UEvoPowerDefinition* Tool = GetTool();
	if (!Powers || !Tool || PlacedCell == INDEX_NONE)
	{
		return;
	}
	FText Reason;
	Powers->BeginStroke();
	const bool bDone = Powers->ExecutePower(Tool, PlacedCell, Reason);
	Powers->EndStroke();
	if (!bDone)
	{
		Say(Reason);
		return;
	}
	const UEvoAction_ExperimentZone* Zone = Tool->FindAction<UEvoAction_ExperimentZone>();
	const int32 Minutes = FMath::RoundToInt((Zone ? Zone->Duration : 60.f) / 60.f);
	Say(FText::Format(LOCTEXT("ExperimentRuns", "The experiment runs for {0} min. Compare the animals inside and outside from the page of their species."), FText::AsNumber(Minutes)), 6.f);
	PutDown();
}

void UEvoToolComponent::ApplyToPlanet(bool bKept)
{
	UEvoPowerSubsystem* Powers = GetPowers();
	UEvoPowerDefinition* Tool = GetTool();
	if (!Powers || !Tool || !Tool->IsGlobalTool())
	{
		return;
	}
	ConfirmCell = INDEX_NONE;
	FText Reason;
	Powers->BeginStroke();
	const bool bDone = Powers->ExecutePower(Tool, 0, Reason);
	Powers->EndStroke();
	if (!bDone)
	{
		Say(Reason, 5.f);
		return;
	}
	if (!Tool->FindAction<UEvoAction_SeaLevel>())
	{
		// Sky and seasons: no undo, the world before is kept only when asked.
		Say(bKept ? LOCTEXT("SkyDoneSaved", "The sky has changed. The world from before is kept: pause menu, My planets.")
			: LOCTEXT("SkyDone", "The sky has changed for the whole planet."), 5.f);
	}
	else
	{
		Say(bKept ? LOCTEXT("SeaDoneSaved", "The sea has moved. The living world from before is kept: pause menu, My planets.")
			: FText::Format(LOCTEXT("SeaDone", "The sea has moved. Ctrl+{0} gives back the shores, not the animals lost."), UEvoInputSettings::Word(this, TEXT("Undo"))), 5.f);
	}
	PutDown();
}

void UEvoToolComponent::Undo()
{
	UEvoPowerSubsystem* Powers = GetPowers();
	const bool bDone = Powers && Powers->UndoLastTerraform();
	if (Powers && Powers->HasFreeEditing())
	{
		Say(bDone ? LOCTEXT("UndoStroke", "Relief restored. Time goes on: the plants and animals of before do not come back with it.")
			: LOCTEXT("UndoEmpty", "No terrain stroke to undo."), 4.f);
		return;
	}
	Say(bDone ? LOCTEXT("UndoDone", "Terraforming undone, energy refunded.") : LOCTEXT("UndoNothing", "Nothing to undo (terraforming can be undone for 10 seconds)."));
}

void UEvoToolComponent::Redo()
{
	UEvoPowerSubsystem* Powers = GetPowers();
	Say(Powers && Powers->RedoTerraform() ? LOCTEXT("RedoDone", "Stroke redone.") : LOCTEXT("RedoNothing", "Nothing to redo."));
}

#undef LOCTEXT_NAMESPACE
