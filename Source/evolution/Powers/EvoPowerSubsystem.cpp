// Evolution — divine energy and power execution.

#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerEffect.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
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
	AvailablePowersStorage.Reset();
	AvailablePowers.Reset();
	if (Level)
	{
		for (UEvoPowerDefinition* Power : Level->Powers)
		{
			if (Power)
			{
				AvailablePowersStorage.Add(Power);
				AvailablePowers.Add(Power);
			}
		}
	}
	Energy = EnergyOverride >= 0.f ? EnergyOverride : (Level ? Level->StartingEnergy : 0.f);
	Undo = FTerraformUndo();
	PendingImpacts.Reset();
	BiodiversityTimer = 0.f;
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
	return Power && (!UsesDivineEnergy() || Energy >= Power->Cost);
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

void UEvoPowerSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation || !Simulation->IsRunning())
	{
		return;
	}

	// Slow constant regeneration so the player is never stuck, plus a biodiversity reward.
	if (UsesDivineEnergy() && !Simulation->IsPaused())
	{
		AddEnergy(Level->EnergyRegenPerSecond * DeltaTime);
		BiodiversityTimer += DeltaTime;
		if (BiodiversityTimer >= 10.f)
		{
			const int32 LivingSpecies = Simulation->GetLivingSpeciesCount(10);
			AddEnergy(LivingSpecies * Level->EnergyPerSpeciesPerMinute * BiodiversityTimer / 60.f);
			BiodiversityTimer = 0.f;
		}
	}

	// Delayed impacts (meteor falling) run in real time so they stay in sync with their effect.
	for (int32 Index = PendingImpacts.Num() - 1; Index >= 0; --Index)
	{
		FPendingImpact& Pending = PendingImpacts[Index];
		Pending.Remaining -= DeltaTime;
		if (Pending.Remaining <= 0.f)
		{
			const FPendingImpact Done = Pending;
			PendingImpacts.RemoveAt(Index);
			if (const UEvoPowerDefinition* Power = Done.Power.Get())
			{
				ApplyImpact(Power, Done.Cell);
			}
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
	if (!CanAfford(Power))
	{
		OutFailReason = LOCTEXT("NoEnergy", "Not enough divine energy.");
		return false;
	}

	const FEvoHexGrid& Grid = Simulation->GetGrid();
	TArray<int32> Cells;
	TArray<float> Weights;
	Grid.GatherCellsInRadius(Cell, Power->RadiusCells, Cells, Weights);

	switch (Power->Effect)
	{
	case EEvoPowerEffect::RaiseTerrain:
	case EEvoPowerEffect::LowerTerrain:
	{
		const float Delta = Power->Effect == EEvoPowerEffect::RaiseTerrain ? Power->Strength : -Power->Strength;
		TArray<float> Previous;
		Simulation->ApplyAltitudeDelta(Cells, Weights, Delta, &Previous);
		if (Power->bUndoable)
		{
			const double Now = GetWorld()->GetRealTimeSeconds();
			if (!bInStroke || !Undo.bValid || Now - Undo.Time > UndoWindow)
			{
				Undo = FTerraformUndo();
				Undo.bValid = true;
			}
			for (int32 Index = 0; Index < Cells.Num(); ++Index)
			{
				Undo.PreviousAltitudes.FindOrAdd(Cells[Index], Previous[Index]);
			}
			Undo.RefundableCost += UsesDivineEnergy() ? Power->Cost : 0.f;
			Undo.Time = Now;
		}
		break;
	}
	case EEvoPowerEffect::ChangeTemperature:
		Simulation->AddTemperatureOffset(Cells, Weights, Power->Strength, false);
		break;
	case EEvoPowerEffect::ChangeHumidity:
		Simulation->AddHumidityOffset(Cells, Weights, Power->Strength);
		break;
	case EEvoPowerEffect::SeedPlants:
		Simulation->AddBiomass(Cells, Weights, Power->Strength);
		break;
	case EEvoPowerEffect::IntroduceSpecies:
	{
		if (!Simulation->GetCellInfo(Cell).bIsWater)
		{
			FEvoGenome Founder = Power->SpawnGenome;
			Founder.Hue = FMath::FRand();
			const int32 SpeciesId = Simulation->CreateSpecies(FText::GetEmpty(), Founder);
			Simulation->SpawnCreatures(SpeciesId, Founder, Cell, Power->SpawnCount, FMath::Max(Power->RadiusCells, 1.f));
		}
		else
		{
			OutFailReason = LOCTEXT("NeedLand", "Creatures need dry land.");
			return false;
		}
		break;
	}
	case EEvoPowerEffect::Meteor:
	{
		FPendingImpact& Pending = PendingImpacts.AddDefaulted_GetRef();
		Pending.Power = Power;
		Pending.Cell = Cell;
		Pending.Remaining = Power->ImpactDelay;
		break;
	}
	}

	if (UsesDivineEnergy())
	{
		Energy = FMath::Max(0.f, Energy - Power->Cost);
	}

	SpawnEffect(Power, Cell);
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

void UEvoPowerSubsystem::ApplyImpact(const UEvoPowerDefinition* Power, int32 Cell)
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!Simulation)
	{
		return;
	}
	const int32 Victims = Simulation->ApplyImpact(Cell, Power->RadiusCells, Power->Strength);
	if (UEvoJournalSubsystem* Journal = UEvoJournalSubsystem::Get(this))
	{
		const FText Message = Victims > 0
			? FText::Format(LOCTEXT("MeteorVictims", "A meteor strikes the planet: {0} creatures perish, the ashes will feed new plants."), FText::AsNumber(Victims))
			: LOCTEXT("MeteorNoVictims", "A meteor strikes the planet and digs a new crater.");
		Journal->AddEntry(Message, EEvoJournalCategory::Power, Cell, INDEX_NONE, false);
	}
}

void UEvoPowerSubsystem::SpawnEffect(const UEvoPowerDefinition* Power, int32 Cell) const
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
		Effect->Setup(Power->Color, RadiusWorld, Power->ImpactDelay);
		Effect->FinishSpawning(Transform);
	}
}

void UEvoPowerSubsystem::BeginStroke()
{
	bInStroke = true;
	if (Undo.bValid)
	{
		// A new stroke starts a new undo step.
		Undo = FTerraformUndo();
	}
}

void UEvoPowerSubsystem::EndStroke()
{
	bInStroke = false;
}

bool UEvoPowerSubsystem::CanUndo() const
{
	return Undo.bValid && GetUndoTimeRemaining() > 0.f;
}

float UEvoPowerSubsystem::GetUndoTimeRemaining() const
{
	if (!Undo.bValid || !GetWorld())
	{
		return 0.f;
	}
	return FMath::Max(0.f, UndoWindow - float(GetWorld()->GetRealTimeSeconds() - Undo.Time));
}

bool UEvoPowerSubsystem::UndoLastTerraform()
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	if (!CanUndo() || !Simulation)
	{
		return false;
	}
	TArray<int32> Cells;
	TArray<float> Altitudes;
	for (const TPair<int32, float>& Pair : Undo.PreviousAltitudes)
	{
		Cells.Add(Pair.Key);
		Altitudes.Add(Pair.Value);
	}
	Simulation->SetAltitudes(Cells, Altitudes);
	AddEnergy(Undo.RefundableCost);
	Undo = FTerraformUndo();
	return true;
}

#undef LOCTEXT_NAMESPACE
