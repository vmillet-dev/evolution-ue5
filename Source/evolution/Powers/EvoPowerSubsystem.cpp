// Evolution — divine energy and power execution.

#include "Powers/EvoPowerSubsystem.h"
#include "Core/EvoOptions.h"
#include "Powers/EvoPowerDefinition.h"
#include "Research/EvoResearchTree.h"
#include "Powers/EvoPowerEffect.h"
#include "Powers/EvoPowerWords.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Save/EvoSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "EvoPowers"

UEvoPowerSubsystem* UEvoPowerSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UEvoPowerSubsystem>() : nullptr;
}

bool UEvoPowerSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UEvoPowerSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoPowerSubsystem, STATGROUP_Tickables);
}

void UEvoPowerSubsystem::InitializeForLevel(UEvoLevelDefinition* InLevel, float EnergyOverride)
{
	Level = InLevel;
	FirstSite = ReleaseSpecies = INDEX_NONE;
	AvailablePowersStorage.Reset();
	AvailablePowers.Reset();
	ToolKeys.Reset();
	if (Level)
	{
		// The powers of the level keep their slots (shortcuts, scripts); the tools of the palette follow.
		TArray<UEvoPowerDefinition*> Tools;
		for (UEvoPowerDefinition* Power : Level->Powers) { Tools.Add(Power); }
		for (UEvoPowerDefinition* Power : Level->Palette) { Tools.AddUnique(Power); }
		for (UEvoPowerDefinition* Power : Tools)
		{
			if (Power)
			{
				ToolKeys.Add(Power->GetPathName());
				TArray<FEvoToolSetting> Settings;
				for (const UEvoPowerAction* Action : Power->Actions)
				{
					if (Action) { Action->GetSettings(this, Settings); }
				}
				if (!Settings.IsEmpty())
				{
					// The controls edit only this world's copy of the tool, never the asset.
					Power = DuplicateObject<UEvoPowerDefinition>(Power, this);
				}
				AvailablePowersStorage.Add(Power);
				AvailablePowers.Add(Power);
			}
		}
	}
	Energy = EnergyOverride >= 0.f ? EnergyOverride : (Level ? Level->StartingEnergy : 0.f);
	UndoStack.Reset();
	RedoStack.Reset();
	bInStroke = bStrokeOpen = bStrokeReference = bGestureOpen = false;
	SharedBrush.Reset();
	PickedAltitude.Reset();
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	SeaTarget = Simulation ? Simulation->GetSeaLevel() : 0.f;
	LastEnergyTime = Simulation ? Simulation->GetSimTime() : 0.f;
	LastSpeciesSeconds = Simulation ? Simulation->GetEstablishedSpeciesSeconds() : 0.0;
	++SettingsVersion;
	PendingImpacts.Reset();
}

UEvoPowerDefinition* UEvoPowerSubsystem::FindTool(const FString& Key) const
{
	const int32 Index = ToolKeys.IndexOfByKey(Key);
	return AvailablePowers.IsValidIndex(Index) ? AvailablePowers[Index] : nullptr;
}

void UEvoPowerSubsystem::Capture(UEvoSaveGame& Out)
{
	// Up to the last step: what the planet has already earned is in the balance.
	if (Level && Level->bEnergyFollowsPlanetTime) { RestoreEnergy(0.f); }
	Out.DivineEnergy = Energy;
	Out.UndoStack = UndoStack;
	Out.RedoStack = RedoStack;
	if (!Out.UndoStack.IsEmpty()) { Out.UndoStack.Last().UndoLeft = GetUndoTimeRemaining(); }
	Out.PendingImpacts = PendingImpacts;
}

void UEvoPowerSubsystem::Restore(const UEvoSaveGame& Save)
{
	UndoStack = Save.UndoStack;
	RedoStack = Save.RedoStack;
	// The clock of this world is not the one it was saved with.
	if (!UndoStack.IsEmpty()) { UndoStack.Last().Time = GetWorld()->GetTimeSeconds() - UndoWindow + FMath::Clamp(UndoStack.Last().UndoLeft, 0.f, UndoWindow); }
	PendingImpacts = Save.PendingImpacts;
	const int32 Lost = PendingImpacts.RemoveAll([this](const FEvoPendingImpact& Impact) { return !FindTool(Impact.Tool); });
	if (Lost > 0) { UE_LOG(LogEvolution, Warning, TEXT("%d impacts on their way belong to tools that no longer exist"), Lost); }
}

bool UEvoPowerSubsystem::UsesDivineEnergy() const
{
	return Level && Level->bUseDivineEnergy;
}

float UEvoPowerSubsystem::GetMaxEnergy() const
{
	return Level ? Level->MaxEnergy : 100.f;
}

bool UEvoPowerSubsystem::CanAfford(const UEvoPowerDefinition* Power) const
{
	return Power && (!UsesDivineEnergy() || Energy >= GetCost(Power));
}

bool UEvoPowerSubsystem::HasFreeEditing() const
{
	return Level && Level->bFreeEditing;
}

float UEvoPowerSubsystem::GetCost(const UEvoPowerDefinition* Power) const
{
	return !Power || (HasFreeEditing() && Power->IsEditingTool()) ? 0.f : Power->Cost;
}

bool UEvoPowerSubsystem::IsToolLocked(const UEvoPowerDefinition* Power, FText* OutNode) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const UEvoResearchTree* Tree = Simulation && Simulation->IsResearchActive() ? Simulation->GetResearchTree() : nullptr;
	const int32 Index = AvailablePowers.IndexOfByKey(Power);
	if (!Tree || Index == INDEX_NONE) { return false; }
	const FString Key = GetToolKey(Index);
	const FEvoResearchNode* Closed = Tree->Nodes.FindByPredicate([&](const FEvoResearchNode& Node)
	{
		return !Simulation->GetResearch().Nodes.Contains(Node.Id) && Node.Tools.ContainsByPredicate([&Key](const UEvoPowerDefinition* Tool) { return Tool && Tool->GetPathName() == Key; });
	});
	if (Closed && OutNode) { *OutNode = Closed->DisplayName; }
	return Closed != nullptr;
}

// ------------------------------------------------------------------------------------------------
// Shared brush, picked altitude, sea level in preparation

FEvoBrush UEvoPowerSubsystem::GetBrush(const UEvoPowerDefinition* Power) const
{
	FEvoBrush Brush;
	Brush.Radius = Power ? Power->RadiusCells : 0.f;
	if (!Power || !Power->UsesSharedBrush() || !SharedBrush.IsSet()) { return Brush; }
	// What the tray does not show does not act: a tool without strength nor edge to set only takes the size.
	if (Power->HasBrushForce()) { return SharedBrush.GetValue(); }
	Brush.Radius = SharedBrush->Radius;
	return Brush;
}

void UEvoPowerSubsystem::SetBrush(const FEvoBrush& NewBrush)
{
	FEvoBrush Brush = NewBrush;
	Brush.Radius = FMath::Clamp(Brush.Radius, 0.f, 12.f);
	Brush.Strength = FMath::Clamp(Brush.Strength, 0.1f, 3.f);
	Brush.Softness = FMath::Clamp(Brush.Softness, 0.f, 1.f);
	SharedBrush = Brush;
	++SettingsVersion;
}

void UEvoPowerSubsystem::PickAltitude(int32 Cell)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (Simulation && Simulation->GetAltitudes().IsValidIndex(Cell))
	{
		PickedAltitude = Simulation->GetAltitudes()[Cell];
		++SettingsVersion;
	}
}

void UEvoPowerSubsystem::SetSeaTarget(float Target)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const float Limit = Simulation && Simulation->GetConfig() ? Simulation->GetConfig()->MaxSeaLevelChange : 0.5f;
	SeaTarget = FMath::Clamp(Target, -Limit, Limit);
	++SettingsVersion;
}

// ------------------------------------------------------------------------------------------------
// Stakes

FEvoStakes UEvoPowerSubsystem::DescribeStakes(const UEvoPowerDefinition* Power, int32 Cell)
{
	FEvoStakes Stakes;
	FEvoPowerContext Context;
	if (!Power || !BuildContext(Power, Cell, Context) || !Context.Simulation->GetGrid().IsValidCell(Cell)) { return Stakes; }
	Stakes.Cells = Context.Cells;
	Stakes.Weights = Context.Weights;
	for (const UEvoPowerAction* Action : Power->Actions)
	{
		if (Action) { Action->DescribeStakes(Context, Stakes); }
	}
	if (Stakes.bRelief)
	{
		// The ground first: everything else follows from it.
		const float Meters = Context.Simulation->GetMetersPerAltitude();
		auto Height = [Meters](float Altitude) { return FText::Format(LOCTEXT("SeaReading", "{0} m"), EvoPowerWords::Number(FMath::RoundToFloat(Altitude * Meters / 10.f) * 10.f)); };
		FEvoStakesChange Ground = EvoPowerWords::Change(LOCTEXT("AltitudeName", "Altitude"), Height(Stakes.CentreBefore), Height(Stakes.CentreAfter));
		Ground.Scale = EEvoReadingScale::Relief;
		Ground.From = FMath::Clamp(Stakes.CentreBefore * 0.5f + 0.5f, 0.f, 1.f);
		Ground.To = FMath::Clamp(Stakes.CentreAfter * 0.5f + 0.5f, 0.f, 1.f);
		Stakes.Changes.Insert(Ground, 0);
	}
	Context.Simulation->DescribeResidents(Stakes);
	return Stakes;
}

TArray<FText> UEvoPowerSubsystem::DescribeShores(const FEvoStakes& Stakes)
{
	TArray<FText> Out;
	if (!Stakes.Submerged.IsEmpty()) { Out.Add(FText::Format(LOCTEXT("StakesDrown", "{0} {0}|plural(one=cell goes,other=cells go) under water"), Stakes.Submerged.Num())); }
	if (!Stakes.Emerged.IsEmpty()) { Out.Add(FText::Format(LOCTEXT("StakesEmerge", "{0} {0}|plural(one=cell comes,other=cells come) out of the sea"), Stakes.Emerged.Num())); }
	if (!Stakes.Closed.IsEmpty()) { Out.Add(FText::Format(LOCTEXT("StakesClosed", "{0} impassable {0}|plural(one=ridge,other=ridges)"), Stakes.Closed.Num())); }
	if (!Stakes.Opened.IsEmpty()) { Out.Add(FText::Format(LOCTEXT("StakesOpened", "{0} {0}|plural(one=ridge opens,other=ridges open)"), Stakes.Opened.Num())); }
	if (Stakes.LandsAfter != Stakes.LandsBefore)
	{
		Out.Add(FText::Format(Stakes.LandsAfter > Stakes.LandsBefore ? LOCTEXT("StakesSplit", "Separate lands {0} → {1}") : LOCTEXT("StakesJoin", "Joined lands {0} → {1}"),
			Stakes.LandsBefore, Stakes.LandsAfter));
	}
	return Out;
}

FText UEvoPowerSubsystem::DescribeGroup(const FEvoStakesGroup& Group, const FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const FEvoSpecies* Species = Simulation ? Simulation->FindSpecies(Group.SpeciesId) : nullptr;
	if (!Species) { return FText::GetEmpty(); }
	if (Group.Strained >= Group.Count) { return FText::Format(LOCTEXT("GroupStrained", "{0} {1}: {2}"), Group.Count, Species->Name, Group.Strain); }
	if (Group.Strained > 0) { return FText::Format(LOCTEXT("GroupPartly", "{0} of {1} {2}: {3}"), Group.Strained, Group.Count, Species->Name, Group.Strain); }
	// Nobody is said to be at ease beside a catastrophe.
	return FText::Format(Stakes.Aims.IsEmpty() || !Stakes.Dangers.IsEmpty() ? LOCTEXT("GroupHere", "{0} {1} here") : LOCTEXT("GroupBears", "{0} {1} at ease"), Group.Count, Species->Name);
}

FText UEvoPowerSubsystem::DescribeStakesText(const FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !Simulation->HasWorld()) { return FText::GetEmpty(); }
	const FText Dot = LOCTEXT("FactSeparator", " · ");
	TArray<FText> Facts, Lines;
	if (!Stakes.Title.IsEmpty()) { Facts.Add(Stakes.Title); }
	Facts.Add(FText::Format(LOCTEXT("StakesCells", "{0} {0}|plural(one=cell,other=cells)"), Stakes.Cells.Num()));
	for (const FEvoStakesChange& One : Stakes.Changes) { Facts.Add(FText::Format(LOCTEXT("StakesChange", "{0} {1} → {2}"), One.Name, One.Before, One.After)); }
	Facts.Append(DescribeShores(Stakes));
	Facts.Append(Stakes.Facts);
	Lines.Add(FText::Join(Dot, Facts));

	TArray<FText> Here;
	for (int32 Index = 0; Index < FMath::Min(3, Stakes.Groups.Num()); ++Index) { Here.Add(DescribeGroup(Stakes.Groups[Index], Stakes)); }
	if (Stakes.Animals == 0) { Here.Add(LOCTEXT("StakesEmpty", "No animal here")); }
	// The three largest food stocks of the zone.
	TArray<TPair<int32, float>> Stocks;
	for (int32 Food = 0; Food < Simulation->GetNumFoods(); ++Food)
	{
		float Sum = 0.f;
		for (const int32 Cell : Stakes.Cells) { Sum += Simulation->GetFoodAmount(Food, Cell); }
		if (Sum >= 1.f) { Stocks.Emplace(Food, Sum); }
	}
	Stocks.Sort([](const auto& A, const auto& B) { return A.Value > B.Value; });
	for (int32 Index = 0; Index < FMath::Min(3, Stocks.Num()); ++Index)
	{
		Here.Add(FText::Format(LOCTEXT("StakesStock", "{0} {1}"), Simulation->GetFood(Stocks[Index].Key)->DisplayName, FText::AsNumber(FMath::RoundToInt(Stocks[Index].Value))));
	}
	Lines.Add(FText::Join(Dot, Here));
	if (!Stakes.Possible.IsEmpty())
	{
		Lines.Add(FText::Format(LOCTEXT("StakesPossible", "May follow: {0}"), FText::Join(LOCTEXT("SentenceSeparator", " "), Stakes.Possible)));
	}
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

bool UEvoPowerSubsystem::NeedsConfirmation(const UEvoPowerDefinition* Power, const FEvoStakes& Stakes) const
{
	if (!Power) { return false; }
	// The sea and the sky always ask: they touch everything.
	if ((Power->bRequiresConfirmation && UEvoOptions::Values().bConfirm) || Power->IsGlobalTool()) { return true; }
	return Level && (Stakes.Submerged.Num() >= Level->LargeSubmersionCells || Stakes.Exposed >= Level->LargeSubmersionAnimals);
}

void UEvoPowerSubsystem::AddEnergy(float Amount)
{
	Energy = FMath::Clamp(Energy + Amount, 0.f, GetMaxEnergy());
}

AEvoPlanet* UEvoPowerSubsystem::FindPlanet() const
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

void UEvoPowerSubsystem::RestoreEnergy(float Seconds)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !UsesDivineEnergy()) { return; }
	double SpeciesSeconds = 0.0;
	if (Level->bEnergyFollowsPlanetTime)
	{
		// The planet counts the time its species live at each of its steps: a species is paid from the moment it is established to its fall, whoever looks.
		Seconds = FMath::Max(0.f, Simulation->GetSimTime() - LastEnergyTime);
		SpeciesSeconds = FMath::Max(0.0, Simulation->GetEstablishedSpeciesSeconds() - LastSpeciesSeconds);
	}
	else { SpeciesSeconds = Simulation->GetLivingSpeciesCount(Simulation->GetConfig()->EstablishedPopulation) * static_cast<double>(Seconds); }
	LastEnergyTime = Simulation->GetSimTime();
	LastSpeciesSeconds = Simulation->GetEstablishedSpeciesSeconds();
	AddEnergy(Level->EnergyRegenPerSecond * Seconds + static_cast<float>(Level->EnergyPerSpeciesPerMinute * SpeciesSeconds / 60.0));
}

void UEvoPowerSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !Simulation->IsRunning())
	{
		return;
	}

	// Slow constant regeneration so the player is never stuck, plus a biodiversity reward.
	if (UsesDivineEnergy() && (!Simulation->IsPaused() || Level->bEnergyFollowsPlanetTime)) { RestoreEnergy(DeltaTime); }

	// Delayed impacts (meteor falling) run in real time so they stay in sync with their effect.
	for (int32 Index = PendingImpacts.Num() - 1; Index >= 0; --Index)
	{
		FEvoPendingImpact& Pending = PendingImpacts[Index];
		const UEvoPowerDefinition* Power = FindTool(Pending.Tool);
		if (!Pending.bShown && Power)
		{
			// Of a world just put back: it goes on falling from where it was.
			SpawnEffect(Power, Pending.Cell, Pending.Remaining);
			Pending.bShown = true;
		}
		Pending.Remaining -= DeltaTime;
		if (Pending.Remaining <= 0.f)
		{
			const int32 Cell = Pending.Cell;
			PendingImpacts.RemoveAt(Index);
			if (Power) { ApplyActions(Power, Cell); }
		}
	}
}

bool UEvoPowerSubsystem::ExecutePower(UEvoPowerDefinition* Power, int32 Cell, FText& OutFailReason)
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Power || !Simulation || !Simulation->HasWorld() || !Simulation->GetGrid().IsValidCell(Cell))
	{
		OutFailReason = LOCTEXT("NoTarget", "No valid target.");
		return false;
	}
	if (FText Node; IsToolLocked(Power, &Node))
	{
		OutFailReason = FText::Format(LOCTEXT("ToolLocked", "{0} opens with the research node \"{1}\"."), Power->DisplayName, Node);
		return false;
	}
	if (!CanAfford(Power))
	{
		OutFailReason = LOCTEXT("NoEnergy", "Not enough divine energy.");
		return false;
	}

	FEvoPowerContext Context;
	BuildContext(Power, Cell, Context);
	for (const UEvoPowerAction* Action : Power->Actions)
	{
		if (Action && !Action->CanApply(Context, OutFailReason))
		{
			return false;
		}
	}

	if (!bStrokeReference)
	{
		// Without a picked altitude, a plateau extends the cell where the stroke began.
		StrokeReference = Simulation->GetAltitudes()[Cell];
		bStrokeReference = bInStroke;
	}
	if (Power->bUndoable)
	{
		FEvoTerrainStroke& Stroke = OpenStroke(Power);
		Stroke.Cost += UsesDivineEnergy() ? GetCost(Power) : 0.f;
		Stroke.Time = GetWorld()->GetTimeSeconds();
	}

	if (Power->ImpactDelay > 0.f)
	{
		FEvoPendingImpact& Pending = PendingImpacts.AddDefaulted_GetRef();
		Pending.Tool = GetToolKey(AvailablePowers.IndexOfByKey(Power));
		Pending.Cell = Cell;
		Pending.Remaining = Power->ImpactDelay;
		Pending.bShown = true;
	}
	else
	{
		ApplyActions(Power, Cell);
	}

	if (UsesDivineEnergy())
	{
		Energy = FMath::Max(0.f, Energy - GetCost(Power));
	}

	SpawnEffect(Power, Cell, Power->ImpactDelay);
	if (Power->Sound)
	{
		if (const AEvoPlanet* Planet = FindPlanet())
		{
			UGameplayStatics::PlaySoundAtLocation(this, Power->Sound, Planet->GetCellWorldPosition(Cell));
		}
	}
	OnPowerUsed.Broadcast(Power, Cell);
	return true;
}

bool UEvoPowerSubsystem::BuildContext(const UEvoPowerDefinition* Power, int32 Cell, FEvoPowerContext& OutContext)
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !Simulation->HasWorld())
	{
		return false;
	}
	OutContext.Simulation = Simulation;
	OutContext.Powers = this;
	OutContext.Power = Power;
	OutContext.CenterCell = Cell;
	const FEvoBrush Brush = GetBrush(Power);
	OutContext.Strength = Power->UsesSharedBrush() ? Brush.Strength : 1.f;
	OutContext.ReferenceAltitude = PickedAltitude.IsSet() ? PickedAltitude.GetValue()
		: bStrokeReference || !Simulation->GetAltitudes().IsValidIndex(Cell) ? StrokeReference : Simulation->GetAltitudes()[Cell];
	Simulation->GetGrid().GatherCellsInRadius(Cell, Brush.Radius, OutContext.Cells, OutContext.Weights, Brush.Softness);
	return true;
}

void UEvoPowerSubsystem::ApplyActions(const UEvoPowerDefinition* Power, int32 Cell)
{
	FEvoPowerContext Context;
	if (!BuildContext(Power, Cell, Context))
	{
		return;
	}
	CurrentVictims = 0;
	const bool bSea = Power->IsGlobalTool();
	OpenGesture(Power->DisplayName, Cell, bSea ? DescribeStakes(Power, Cell).Cells : Context.Cells);
	const int32 EventsBefore = Context.Simulation->GetEvents().IsEmpty() ? INDEX_NONE : Context.Simulation->GetEvents().Last().Id;
	// What the actions cause (victims, introduced species) is recorded as the work of this power.
	Context.Simulation->BeginEventCause(EEvoEventCauseKind::DivinePower, Power->GetFName(), Power->DisplayName, Cell);
	for (const UEvoPowerAction* Action : Power->Actions)
	{
		if (Action)
		{
			Action->Apply(Context);
		}
	}
	Gesture.Victims += CurrentVictims;
	if (Power->UsesSharedBrush())
	{
		// A stroke is many passes: its victims are told once, with the gesture.
		TArray<int32> Victims;
		Context.Simulation->TakeEventCause(Victims);
	}
	else { Context.Simulation->EndEventCause(); }
	if (!bInStroke)
	{
		// A release or a catastrophe already has its event: the gesture is that event.
		const auto& Events = Context.Simulation->GetEvents();
		CloseGesture(!Events.IsEmpty() && Events.Last().Id > EventsBefore ? Events.Last().Id : INDEX_NONE);
	}
}

void UEvoPowerSubsystem::OpenGesture(const FText& Label, int32 Cell, TConstArrayView<int32> Cells)
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!bGestureOpen)
	{
		Gesture = FEvoIntervention();
		Gesture.Label = Label;
		Gesture.Cell = Cell;
		Gesture.LandsBefore = Simulation->GetLandCount();
		GestureCells.Reset();
		bGestureOpen = true;
	}
	// The zone grows with the stroke: each cell is sampled before the first pass that touches it.
	TArray<int32> Fresh;
	for (const int32 Touched : Cells) { if (!GestureCells.Contains(Touched) && Gesture.Cells.Num() + Fresh.Num() < 800) { Fresh.Add(Touched); GestureCells.Add(Touched); } }
	if (Fresh.IsEmpty()) { return; }
	const FEvoZoneSample Sample = Simulation->SampleZone(Fresh);
	FEvoZoneSample& B = Gesture.Before;
	if (B.Cells == 0) { B = Sample; }
	else
	{
		B.Cells += Sample.Cells; B.Grass += Sample.Grass; B.GrassRoom += Sample.GrassRoom; B.Trees += Sample.Trees; B.Temperature += Sample.Temperature;
		B.Humidity += Sample.Humidity; B.Fertility += Sample.Fertility; B.Water += Sample.Water; B.Grazers += Sample.Grazers; B.Hunters += Sample.Hunters;
	}
	Gesture.Cells.Append(Fresh);
}

void UEvoPowerSubsystem::CloseGesture(int32 EventId)
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!bGestureOpen || !Simulation) { return; }
	bGestureOpen = false;
	Gesture.LandsAfter = Simulation->GetLandCount();
	Gesture.EventId = EventId;
	Simulation->RecordIntervention(MoveTemp(Gesture));
	Gesture = FEvoIntervention();
}

FEvoTerrainStroke& UEvoPowerSubsystem::OpenStroke(const UEvoPowerDefinition* Power)
{
	if (!bStrokeOpen || UndoStack.IsEmpty())
	{
		// A new gesture forgets what had been undone.
		RedoStack.Reset();
		const int32 Limit = Level ? FMath::Max(1, Level->MaxUndoStrokes) : 50;
		if (UndoStack.Num() >= Limit) { UndoStack.RemoveAt(0, UndoStack.Num() - Limit + 1); }
		FEvoTerrainStroke& Stroke = UndoStack.AddDefaulted_GetRef();
		Stroke.Label = Power ? Power->DisplayName : FText::GetEmpty();
		const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
		Stroke.SeaBefore = Stroke.SeaAfter = Simulation ? Simulation->GetSeaLevel() : 0.f;
		bStrokeOpen = bInStroke;
	}
	return UndoStack.Last();
}

void UEvoPowerSubsystem::RecordTerraformUndo(TConstArrayView<int32> Cells, TConstArrayView<float> PreviousAltitudes)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (UndoStack.IsEmpty() || !Simulation)
	{
		return;
	}
	FEvoTerrainStroke& Stroke = UndoStack.Last();
	for (int32 Index = 0; Index < Cells.Num() && Index < PreviousAltitudes.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		int32* Known = Stroke.Index.Find(Cell);
		if (!Known)
		{
			Known = &Stroke.Index.Add(Cell, Stroke.Cells.Add(Cell));
			Stroke.Before.Add(PreviousAltitudes[Index]);
			Stroke.After.AddZeroed();
		}
		Stroke.After[*Known] = Simulation->GetAltitudes()[Cell];
	}
}

void UEvoPowerSubsystem::RecordSeaLevel(float Before, float After)
{
	if (!UndoStack.IsEmpty())
	{
		UndoStack.Last().SeaBefore = Before;
		UndoStack.Last().SeaAfter = After;
	}
	SeaTarget = After;
	++SettingsVersion;
}

void UEvoPowerSubsystem::SpawnEffect(const UEvoPowerDefinition* Power, int32 Cell, float Delay) const
{
	AEvoPlanet* Planet = FindPlanet();
	if (!Power->EffectClass || !Planet)
	{
		return;
	}

	const FVector Location = Planet->GetCellWorldPosition(Cell);
	const FVector Up = Planet->GetCellNormal(Cell);
	const FTransform Transform(FRotationMatrix::MakeFromZ(Up).ToQuat(), Location);
	if (AEvoPowerEffect* Effect = GetWorld()->SpawnActorDeferred<AEvoPowerEffect>(Power->EffectClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		const float RadiusWorld = FMath::Max(Power->RadiusCells, 0.6f) * Planet->GetCellSpacing();
		Effect->Setup(Power->Color, RadiusWorld, Delay);
		Effect->FinishSpawning(Transform);
	}
}

void UEvoPowerSubsystem::BeginStroke()
{
	bInStroke = true;
	bStrokeOpen = bStrokeReference = false;
}

void UEvoPowerSubsystem::EndStroke()
{
	CloseGesture();
	bInStroke = bStrokeOpen = bStrokeReference = false;
}

bool UEvoPowerSubsystem::CanUndo() const
{
	return !UndoStack.IsEmpty() && (HasFreeEditing() || GetUndoTimeRemaining() > 0.f);
}

float UEvoPowerSubsystem::GetUndoTimeRemaining() const
{
	if (UndoStack.IsEmpty() || !GetWorld())
	{
		return 0.f;
	}
	return FMath::Max(0.f, UndoWindow - float(GetWorld()->GetTimeSeconds() - UndoStack.Last().Time));
}

bool UEvoPowerSubsystem::ApplyStroke(const FEvoTerrainStroke& Stroke, bool bForward)
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !Simulation->HasWorld()) { return false; }
	// Victims of the water (an island taken back under the herd living on it) belong to this gesture.
	Simulation->BeginEventCause(EEvoEventCauseKind::DivinePower, TEXT("TerrainHistory"),
		FText::Format(bForward ? LOCTEXT("RedoCause", "{0} (redone)") : LOCTEXT("UndoCause", "{0} (undone)"), Stroke.Label), Stroke.Cells.IsEmpty() ? INDEX_NONE : Stroke.Cells[0]);
	TArray<int32> Moved = Stroke.Cells;
	if (Stroke.IsSeaLevel())
	{
		TArray<float> Heights;
		Simulation->ComputeSeaLevel(bForward ? Stroke.SeaAfter : Stroke.SeaBefore, Heights);
		for (int32 Cell = 0; Cell < Heights.Num(); ++Cell) { if ((Heights[Cell] >= 0.f) != (Simulation->GetAltitudes()[Cell] >= 0.f)) { Moved.Add(Cell); } }
	}
	OpenGesture(FText::Format(bForward ? LOCTEXT("RedoCause", "{0} (redone)") : LOCTEXT("UndoCause", "{0} (undone)"), Stroke.Label), Moved.IsEmpty() ? INDEX_NONE : Moved[0], Moved);
	Gesture.Victims += Stroke.IsSeaLevel() ? Simulation->SetSeaLevel(bForward ? Stroke.SeaAfter : Stroke.SeaBefore)
		: Simulation->ApplyAltitudes(Stroke.Cells, bForward ? Stroke.After : Stroke.Before);
	TArray<int32> Victims;
	Simulation->TakeEventCause(Victims);
	CloseGesture();
	SeaTarget = Simulation->GetSeaLevel();
	++SettingsVersion;
	return true;
}

bool UEvoPowerSubsystem::UndoLastTerraform()
{
	if (!CanUndo() || !ApplyStroke(UndoStack.Last(), false))
	{
		return false;
	}
	AddEnergy(UndoStack.Last().Cost);
	if (HasFreeEditing()) { RedoStack.Add(UndoStack.Last()); }
	UndoStack.Pop();
	// The old ten-second window only ever kept the last stroke.
	if (!HasFreeEditing()) { UndoStack.Reset(); }
	return true;
}

bool UEvoPowerSubsystem::RedoTerraform()
{
	if (RedoStack.IsEmpty() || !ApplyStroke(RedoStack.Last(), true))
	{
		return false;
	}
	UndoStack.Add(RedoStack.Pop());
	UndoStack.Last().Time = GetWorld()->GetTimeSeconds();
	return true;
}

#undef LOCTEXT_NAMESPACE
