// Evolution — the hunt, and the flight.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

float UEvoSimulation::GetHuntSight(const FEvoCreature& Animal) const
{
	// Fog and rain veil the hunt, as the night does.
	const FEvoWeatherSettings& Weather = Config->Fields.Weather;
	const float Veil = WorldFields.Fog.IsValidIndex(Animal.Cell)
		? FMath::Max(Weather.MinSight, 1.f - Weather.FogSight * WorldFields.Fog[Animal.Cell] - Weather.RainSight * WorldFields.Rain[Animal.Cell]) : 1.f;
	return Animal.Phenotype.Perception * Veil * (IsNight(Animal.Cell) && !HasAbility(Animal, EEvoAdaptation::NightVision) ? 0.55f : 1.f);
}

void UEvoSimulation::TryHunt(int32 HunterIndex)
{
	const UEvoSpeciesArchetype* Archetype = GetArchetype(Creatures[HunterIndex].Archetype);
	if (!Archetype || !CellListStart.IsValidIndex(Creatures[HunterIndex].Cell + 1))
	{
		return;
	}
	Creatures[HunterIndex].HuntTimer = Archetype->HuntInterval * Rng.FRandRange(0.8f, 1.2f);
	Creatures[HunterIndex].Intention = EEvoIntention::Hunt;
	bool bPounce = false;
	const int32 PreyIndex = FindPrey(HunterIndex, *Archetype, bPounce);
	if (PreyIndex == INDEX_NONE)
	{
		return;
	}

	FHunt Hunt = { *Archetype, Creatures[HunterIndex], Creatures[PreyIndex] };
	Hunt.bPounce = bPounce;
	Hunt.Helper = Hunt.Hunter.Phenotype.Sociability >= 0.4f ? FindCompanion(Hunt.Hunter) : nullptr;
	Hunt.Guard = FindCompanion(Hunt.Prey);
	RecordAttack(Hunt);
	const float Wrestling = Wrestle(Hunt.Hunter, Hunt.Prey);
	const float Chance = GetHuntChance(Hunt, Wrestling);
	if (Species.IsValidIndex(Hunt.Hunter.SpeciesId))
	{
		++Species[Hunt.Hunter.SpeciesId].SelectionTally.Hunts;
	}
	if (Species.IsValidIndex(Hunt.Prey.SpeciesId))
	{
		++Species[Hunt.Prey.SpeciesId].SelectionTally.AttacksSuffered;
	}
	if (Rng.FRand() < FMath::Clamp(Chance, 0.f, 0.95f))
	{
		CatchPrey(Hunt);
	}
	else
	{
		MissPrey(Hunt);
	}
}

// ------------------------------------------------------------------------------------------------ Who is there

int32 UEvoSimulation::FindPrey(int32 HunterIndex, const UEvoSpeciesArchetype& Archetype, bool& bOutPounce)
{
	const FEvoCreature& Hunter = Creatures[HunterIndex];
	// One of the suitable ones, at random, all with the same chance (reservoir sampling): in the cell, or a pounce away.
	int32 Chosen = INDEX_NONE, Seen = 0;
	auto Consider = [&](int32 Cell, bool bNeighbor)
	{
		for (int32 K = CellListStart[Cell]; K < CellListStart[Cell + 1]; ++K)
		{
			const int32 Candidate = CellListItems[K];
			if (Candidate == HunterIndex || !Creatures.IsValidIndex(Candidate))
			{
				continue;
			}
			const FEvoCreature& Prey = Creatures[Candidate];
			// Prey up in the trees are out of reach of hunters on the ground, and the other way round.
			const bool bWithinReach = Prey.IsInHuntingReach(Hunter.Layer) && Prey.Cell == Cell;
			const bool bEdible = Prey.Diet != EEvoDiet::Carnivore && Prey.SpeciesId != Hunter.SpeciesId && Prey.Phenotype.BodyMass <= Hunter.Phenotype.BodyMass * Archetype.MaxPreyMassRatio;
			if (!bWithinReach || !bEdible)
			{
				continue;
			}
			++Seen;
			if (Rng.RandRange(1, Seen) == 1)
			{
				Chosen = Candidate;
				bOutPounce = bNeighbor;
			}
		}
	};
	Consider(Hunter.Cell, false);
	if (Chosen == INDEX_NONE)
	{
		for (const int32 Neighbor : Grid->GetNeighbors(Hunter.Cell))
		{
			Consider(Neighbor, true);
		}
	}
	return Chosen;
}

FEvoCreature* UEvoSimulation::FindCompanion(const FEvoCreature& Lead)
{
	for (int32 K = CellListStart[Lead.Cell]; K < CellListStart[Lead.Cell + 1]; ++K)
	{
		FEvoCreature& Peer = Creatures[CellListItems[K]];
		const bool bBeside = Peer.Id != Lead.Id && Peer.Cell == Lead.Cell && Peer.SpeciesId == Lead.SpeciesId && Peer.IsInHuntingReach(Lead.Layer);
		if (bBeside && Peer.Age >= Peer.Phenotype.MaturityAge && Peer.TargetCell == INDEX_NONE && Peer.FeedTimer <= 0.f && Peer.Phenotype.Sociability >= 0.4f)
		{
			return &Peer;
		}
	}
	return nullptr;
}

void UEvoSimulation::RecordAttack(const FHunt& Hunt)
{
	if (Hunt.Helper)
	{
		++Species[Hunt.Hunter.SpeciesId].Ecology.PackHunts;
		Hunt.Helper->HuntTimer = Hunt.Hunter.HuntTimer;
	}
	if (Hunt.Guard)
	{
		++Species[Hunt.Prey.SpeciesId].Ecology.Watches;
	}
	RecordAction(Hunt.Hunter, EEvoCreatureAction::Hunt, Hunt.Prey.Id);
	if (Hunt.Helper)
	{
		RecordAction(*Hunt.Helper, EEvoCreatureAction::PackHunt, Hunt.Prey.Id);
	}
	if (Hunt.Guard)
	{
		RecordAction(*Hunt.Guard, EEvoCreatureAction::Watch, Hunt.Hunter.Id);
	}
}

// ------------------------------------------------------------------------------------------------ How it is likely to end

float UEvoSimulation::Wrestle(FEvoCreature& Hunter, FEvoCreature& Prey)
{
	// Free limbs on either side hold on or push off, weighed by the body behind them, against defense and mass that count apart. Both pay for it, won or lost; the
	// gain is capped. Nothing between bodies without them.
	const float HunterHold = Hunter.Phenotype.Body.CarryGrasp >= Config->MinCarryGrasp ? Hunter.Phenotype.Body.CarryGrasp : 0.f;
	const float PreyHold = Prey.Phenotype.Body.CarryGrasp >= Config->MinCarryGrasp ? Prey.Phenotype.Body.CarryGrasp : 0.f;
	if (HunterHold <= 0.f && PreyHold <= 0.f)
	{
		return 1.f;
	}
	const float Edge = Config->WrestleWeight * FEvoPhenotype::RelativeAdvantage(HunterHold * Hunter.Phenotype.BodyMass, PreyHold * Prey.Phenotype.BodyMass);
	auto Pay = [this](FEvoCreature& Animal)
	{
		const float Cost = Config->WrestleBurn * Animal.Phenotype.MoveBurn;
		Animal.Energy -= Cost;
		if (Species.IsValidIndex(Animal.SpeciesId))
		{
			Species[Animal.SpeciesId].SelectionTally.MoveBurn += Cost;
		}
	};
	Pay(Hunter);
	Pay(Prey);
	++CarryLedger.Wrestles;
	RecordAction(Hunter, EEvoCreatureAction::Wrestle, Prey.Id);
	RecordAction(Prey, EEvoCreatureAction::Wrestle, Hunter.Id);
	return 1.f + FMath::Clamp(Edge, -Config->WrestleCap, Config->WrestleCap);
}

float UEvoSimulation::GetHuntChance(const FHunt& Hunt, float Wrestling) const
{
	const FEvoCreature& Hunter = Hunt.Hunter;
	const FEvoCreature& Prey = Hunt.Prey;
	// Saturating advantages. The fastest hunters still pay for speed and perception.
	const auto Advantage = &FEvoPhenotype::RelativeAdvantage;
	// Body plan: low bodies vanish in the grass (prey hide, hunters ambush), tall ones are seen from afar.
	auto Hidden = [this](const FEvoCreature& Animal)
	{
		if (Animal.Layer != EvoGroundLayer || !Biomass.IsValidIndex(Animal.Cell))
		{
			return 0.f;
		}
		const float Cover = FMath::Clamp(Biomass[Animal.Cell] / FMath::Max(1.f, Config->MaxBiomass * Config->ConcealmentGrass), 0.f, 1.f);
		return Cover * FMath::Clamp(1.f - Animal.Phenotype.Body.Stature, 0.f, 0.85f);
	};
	const float Visibility = (1.f - Config->Concealment * Hidden(Prey)) * (1.f + Config->Ambush * Hidden(Hunter))
		* (1.f + Config->Exposure * FMath::Clamp(Prey.Phenotype.Body.Stature - 1.f, 0.f, 1.5f));
	return Wrestling * Hunt.Archetype.HuntSuccess
		// A body slowed by the cold runs slower too (Activity is 1 for both outside the cold).
		* (1.f + Advantage(Hunter.Phenotype.Speed * Hunter.Activity, Prey.Phenotype.Speed * Prey.Activity))
		* (1.f + 0.65f * Advantage(Hunter.Phenotype.BodyMass, Prey.Phenotype.BodyMass))
		* (1.f + 0.5f * Advantage(GetHuntSight(Hunter), GetHuntSight(Prey)))
		* (1.f - 0.8f * Prey.Phenotype.Defense / (0.65f + Prey.Phenotype.Defense))
		* (Hunt.Helper ? 1.f + Config->PackBonus * Hunt.Helper->Phenotype.Sociability : 1.f)
		* (Hunt.Guard ? 1.f - Config->Vigilance * Hunt.Guard->Phenotype.Caution : 1.f)
		* (Prey.TargetCell != INDEX_NONE ? 0.85f : (Prey.State == EEvoCreatureState::Eating ? 1.25f : 1.f))
		* (Hunt.bPounce ? 0.85f : 1.f)
		* Visibility
		* HuntingAt(Prey.Cell);
}

// ------------------------------------------------------------------------------------------------ How it ends

void UEvoSimulation::CatchPrey(FHunt& Hunt)
{
	FEvoCreature& Hunter = Hunt.Hunter;
	FEvoCreature& Prey = Hunt.Prey;
	const float PreyGrowth = FMath::Clamp(Prey.Age / FMath::Max(Prey.Phenotype.MaturityAge, 0.1f), 0.35f, 1.f);
	const float EnergyBefore = Hunter.Energy;
	const float Meat = Prey.Phenotype.BodyMass * PreyGrowth * Hunt.Archetype.MeatEnergyPerMass;
	float Shared = 0.f;
	if (Hunt.Helper)
	{
		Shared = FMath::Clamp(Hunt.Helper->Phenotype.MaxEnergy - Hunt.Helper->Energy, 0.f, 0.35f * Meat);
		Hunt.Helper->Energy += Shared;
		if (Colonies.IsValidIndex(Hunt.Helper->Ecology.Colony))
		{
			Colonies[Hunt.Helper->Ecology.Colony].Meals.FindOrAdd(TEXT("Hunting")) += Shared;
		}
		Hunt.Helper->FeedTimer = Hunt.Archetype.FeedingTime;
	}
	Hunter.Energy = FMath::Min(Hunter.Phenotype.MaxEnergy, Hunter.Energy + Meat - Shared);
	if (Colonies.IsValidIndex(Hunter.Ecology.Colony))
	{
		Colonies[Hunter.Ecology.Colony].Meals.FindOrAdd(TEXT("Hunting")) += Hunter.Energy - EnergyBefore;
	}
	// What a full hunter cannot eat stays on the spot for scavengers (commensalism).
	const float Leftover = Meat > 0.f ? FMath::Clamp(1.f - (Hunter.Energy - EnergyBefore + Shared) / Meat, 0.f, 1.f) : 0.f;
	if (Species.IsValidIndex(Hunter.SpeciesId))
	{
		FEvoSelectionTally& Tally = Species[Hunter.SpeciesId].SelectionTally;
		++Tally.Kills;
		Tally.LastMealCell[EvoMaxFoods] = Prey.Cell;
		Tally.MeatEnergy += Hunter.Energy - EnergyBefore + Shared;
		HabitatMeasures.LayerMealEnergy[Hunter.Layer] += Hunter.Energy - EnergyBefore + Shared;
		HabitatMeasures.BiomeEnergy[Biome[Prey.Cell]] += Hunter.Energy - EnergyBefore + Shared;
		Tally.Diet(Biome[Prey.Cell], EvoMaxFoods) += Hunter.Energy - EnergyBefore + Shared;
	}
	if (Species.IsValidIndex(Prey.SpeciesId) && Hunter.SpeciesId >= 0)
	{
		TArray<int32>& KilledBy = Species[Prey.SpeciesId].SelectionTally.KilledBy;
		if (!KilledBy.IsValidIndex(Hunter.SpeciesId))
		{
			KilledBy.SetNumZeroed(Hunter.SpeciesId + 1);
		}
		++KilledBy[Hunter.SpeciesId];
	}
	Hunter.FeedTimer = Hunt.Archetype.FeedingTime;
	Hunter.State = EEvoCreatureState::Eating;
	Hunter.TargetCell = INDEX_NONE;
	// Horns hurt: well-defended prey wound their hunter.
	Hunter.Health -= 0.3f * Prey.Phenotype.Defense * Rng.FRand();
	RecordAction(Prey, EEvoCreatureAction::Capture, Hunter.Id);
	if (Hunt.Helper && Shared > 0.f)
	{
		RecordAction(*Hunt.Helper, EEvoCreatureAction::Share, Prey.Id);
	}
	if (Prey.Phenotype.Defense >= 0.2f)
	{
		RecordAction(Prey, EEvoCreatureAction::Defend, Hunter.Id);
	}
	if (Hunt.bPounce && CanOccupy(Hunter, Prey.Cell, Hunter.Layer) && CreatureCount.IsValidIndex(Prey.Cell))
	{
		// The hunter lands where the prey stood (in the same layer).
		Hunter.FacingCell = Prey.Cell;
		RelocateCreature(Hunter, Prey.Cell, Hunter.Layer);
	}
	KillCreature(Prey, EEvoDeathCause::Predation, Leftover);
}

void UEvoSimulation::MissPrey(FHunt& Hunt)
{
	const float Cost = Hunt.Hunter.Phenotype.MoveBurn * 0.5f;
	Hunt.Hunter.Energy -= Cost;
	if (Species.IsValidIndex(Hunt.Hunter.SpeciesId))
	{
		Species[Hunt.Hunter.SpeciesId].SelectionTally.MoveBurn += Cost;
	}
	if (Species.IsValidIndex(Hunt.Prey.SpeciesId))
	{
		++Species[Hunt.Prey.SpeciesId].SelectionTally.Escapes;
	}
	RecordAction(Hunt.Prey, Hunt.Prey.Phenotype.Defense >= 0.2f ? EEvoCreatureAction::Defend : EEvoCreatureAction::Flee, Hunt.Hunter.Id);
	Flee(Hunt.Prey, Hunt.Hunter.Cell);
}

// ------------------------------------------------------------------------------------------------ The flight

void UEvoSimulation::Flee(FEvoCreature& Prey, int32 FromCell)
{
	Prey.Intention = EEvoIntention::Flee;
	// Food in the hand is dropped to run (a young held is kept); a grasp under way is given up.
	if (Prey.Action.Kind == EEvoActionKind::Food || Prey.Action.IsReaching()) { DropLoad(Prey); }
	if (Prey.TargetCell != INDEX_NONE)
	{
		return;
	}
	// Up a tree: hunters that cannot climb lose it.
	if (Prey.Layer == EvoGroundLayer && CanClimb(Prey.Phenotype) && HasCanopy(Prey.Cell))
	{
		StartMove(Prey, Prey.Cell, EvoCanopyLayer);
		return;
	}
	// Take off immediately after a failed attack if there is a safe landing.
	if (Prey.Layer == EvoCanopyLayer && CanLaunchGlide(Prey))
	{
		for (uint8 Layer : { EvoCanopyLayer, EvoGroundLayer })
		{
			for (const int32 Neighbor : Grid->GetNeighbors(Prey.Cell))
			{
				if (Neighbor != FromCell && CanLandGlide(Prey, Neighbor, Layer) && GetLayerPredators(Neighbor, Layer) == 0)
				{
					StartMove(Prey, Neighbor, Layer);
					return;
				}
			}
		}
	}
	int32 Best = INDEX_NONE;
	float BestScore = -MAX_flt;
	for (const int32 Neighbor : Grid->GetNeighbors(Prey.Cell))
	{
		if (!IsLayerOpen(Neighbor, Prey.Layer) || Neighbor == FromCell)
		{
			continue;
		}
		const float Score = -10.f * GetLayerPredators(Neighbor, Prey.Layer) - GetLayerCount(Neighbor, Prey.Layer) + Rng.FRand();
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Neighbor;
		}
	}
	if (Best != INDEX_NONE)
	{
		StartMove(Prey, Best, Prey.Layer);
	}
}
