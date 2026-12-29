// Evolution — the hunt, and the flight.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

float UEvoSimulation::GetHuntSight(const FEvoCreature& Animal) const
{
	// Fog and rain veil the hunt (phase 7E-2), as the night does.
	const FEvoWeatherSettings& Weather = Config->Fields.Weather;
	const float Veil = WorldFields.Fog.IsValidIndex(Animal.Cell)
		? FMath::Max(Weather.MinSight, 1.f - Weather.FogSight * WorldFields.Fog[Animal.Cell] - Weather.RainSight * WorldFields.Rain[Animal.Cell]) : 1.f;
	return Animal.Phenotype.Perception * Veil * (IsNight(Animal.Cell) && !HasAbility(Animal, EEvoAdaptation::NightVision) ? 0.55f : 1.f);
}

void UEvoSimulation::TryHunt(int32 HunterIndex)
{
	FEvoCreature& Hunter = Creatures[HunterIndex];
	const UEvoSpeciesArchetype* Archetype = GetArchetype(Hunter.Archetype);
	if (!Archetype || !CellListStart.IsValidIndex(Hunter.Cell + 1))
	{
		return;
	}
	Hunter.HuntTimer = Archetype->HuntInterval * Rng.FRandRange(0.8f, 1.2f);
	Hunter.Intention = EEvoIntention::Hunt;

	// Pick a random suitable prey in the cell or pounce on one next to it (reservoir sampling).
	int32 PreyIndex = INDEX_NONE;
	int32 Seen = 0;
	bool bPounce = false;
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
			if (!Prey.IsInHuntingReach(Hunter.Layer) || Prey.Cell != Cell
				|| Prey.Diet == EEvoDiet::Carnivore || Prey.SpeciesId == Hunter.SpeciesId)
			{
				continue;
			}
			if (Prey.Phenotype.BodyMass > Hunter.Phenotype.BodyMass * Archetype->MaxPreyMassRatio)
			{
				continue;
			}
			++Seen;
			if (Rng.RandRange(1, Seen) == 1)
			{
				PreyIndex = Candidate;
				bPounce = bNeighbor;
			}
		}
	};
	Consider(Hunter.Cell, false);
	if (PreyIndex == INDEX_NONE)
	{
		for (const int32 Neighbor : Grid->GetNeighbors(Hunter.Cell))
		{
			Consider(Neighbor, true);
		}
	}
	if (PreyIndex == INDEX_NONE)
	{
		return;
	}

	FEvoCreature& Prey = Creatures[PreyIndex];
	// Saturating advantages. The fastest hunters still pay for speed and perception.
	const auto Advantage = &FEvoPhenotype::RelativeAdvantage;
	auto Companion = [&](const FEvoCreature& Lead) -> FEvoCreature*
	{
		for (int32 K = CellListStart[Lead.Cell]; K < CellListStart[Lead.Cell + 1]; ++K)
		{
			FEvoCreature& Peer = Creatures[CellListItems[K]];
			if (Peer.Id != Lead.Id && Peer.Cell == Lead.Cell && Peer.SpeciesId == Lead.SpeciesId
				&& Peer.IsInHuntingReach(Lead.Layer) && Peer.Age >= Peer.Phenotype.MaturityAge
				&& Peer.TargetCell == INDEX_NONE && Peer.FeedTimer <= 0.f && Peer.Phenotype.Sociability >= 0.4f)
			{
				return &Peer;
			}
		}
		return nullptr;
	};
	FEvoCreature* Helper = Hunter.Phenotype.Sociability >= 0.4f ? Companion(Hunter) : nullptr;
	const FEvoCreature* Guard = Companion(Prey);
	if (Helper) { ++Species[Hunter.SpeciesId].Ecology.PackHunts; Helper->HuntTimer = Hunter.HuntTimer; }
	if (Guard) { ++Species[Prey.SpeciesId].Ecology.Watches; }
	RecordAction(Hunter, EEvoCreatureAction::Hunt, Prey.Id);
	if (Helper) { RecordAction(*Helper, EEvoCreatureAction::PackHunt, Prey.Id); }
	if (Guard) { RecordAction(*Guard, EEvoCreatureAction::Watch, Hunter.Id); }
	// Body plan: low bodies vanish in the grass (prey hide, hunters ambush), tall ones are seen from afar.
	auto Hidden = [this](const FEvoCreature& Animal)
	{
		if (Animal.Layer != EvoGroundLayer || !Biomass.IsValidIndex(Animal.Cell)) { return 0.f; }
		const float Cover = FMath::Clamp(Biomass[Animal.Cell] / FMath::Max(1.f, Config->MaxBiomass * Config->ConcealmentGrass), 0.f, 1.f);
		return Cover * FMath::Clamp(1.f - Animal.Phenotype.Body.Stature, 0.f, 0.85f);
	};
	const float Visibility = (1.f - Config->Concealment * Hidden(Prey)) * (1.f + Config->Ambush * Hidden(Hunter))
		* (1.f + Config->Exposure * FMath::Clamp(Prey.Phenotype.Body.Stature - 1.f, 0.f, 1.5f));
	// Wrestling (phase 7D-2): free limbs on either side hold on or push off, weighed by the body behind them, against defense
	// and mass already counted below. Both pay for it, won or lost; the gain is capped. Nothing between bodies without them.
	float Wrestle = 1.f;
	const float HunterHold = Hunter.Phenotype.Body.CarryGrasp >= Config->MinCarryGrasp ? Hunter.Phenotype.Body.CarryGrasp : 0.f;
	const float PreyHold = Prey.Phenotype.Body.CarryGrasp >= Config->MinCarryGrasp ? Prey.Phenotype.Body.CarryGrasp : 0.f;
	if (HunterHold > 0.f || PreyHold > 0.f)
	{
		const float Edge = Config->WrestleWeight * Advantage(HunterHold * Hunter.Phenotype.BodyMass, PreyHold * Prey.Phenotype.BodyMass);
		Wrestle = 1.f + FMath::Clamp(Edge, -Config->WrestleCap, Config->WrestleCap);
		const float HunterCost = Config->WrestleBurn * Hunter.Phenotype.MoveBurn;
		const float PreyCost = Config->WrestleBurn * Prey.Phenotype.MoveBurn;
		Hunter.Energy -= HunterCost;
		Prey.Energy -= PreyCost;
		if (Species.IsValidIndex(Hunter.SpeciesId)) { Species[Hunter.SpeciesId].SelectionTally.MoveBurn += HunterCost; }
		if (Species.IsValidIndex(Prey.SpeciesId)) { Species[Prey.SpeciesId].SelectionTally.MoveBurn += PreyCost; }
		++CarryLedger.Wrestles;
		RecordAction(Hunter, EEvoCreatureAction::Wrestle, Prey.Id);
		RecordAction(Prey, EEvoCreatureAction::Wrestle, Hunter.Id);
	}
	const float Chance = Wrestle * Archetype->HuntSuccess
		// A body slowed by the cold runs slower too (phase 7E-2: Activity is 1 for both outside the cold).
		* (1.f + Advantage(Hunter.Phenotype.Speed * Hunter.Activity, Prey.Phenotype.Speed * Prey.Activity))
		* (1.f + 0.65f * Advantage(Hunter.Phenotype.BodyMass, Prey.Phenotype.BodyMass))
		* (1.f + 0.5f * Advantage(GetHuntSight(Hunter), GetHuntSight(Prey)))
		* (1.f - 0.8f * Prey.Phenotype.Defense / (0.65f + Prey.Phenotype.Defense))
		* (Helper ? 1.f + Config->PackBonus * Helper->Phenotype.Sociability : 1.f)
		* (Guard ? 1.f - Config->Vigilance * Guard->Phenotype.Caution : 1.f)
		* (Prey.TargetCell != INDEX_NONE ? 0.85f : (Prey.State == EEvoCreatureState::Eating ? 1.25f : 1.f))
		* (bPounce ? 0.85f : 1.f)
		* Visibility
		* HuntingAt(Prey.Cell);

	FEvoSelectionTally* HunterTally = Species.IsValidIndex(Hunter.SpeciesId) ? &Species[Hunter.SpeciesId].SelectionTally : nullptr;
	FEvoSelectionTally* PreyTally = Species.IsValidIndex(Prey.SpeciesId) ? &Species[Prey.SpeciesId].SelectionTally : nullptr;
	if (HunterTally) { ++HunterTally->Hunts; }
	if (PreyTally) { ++PreyTally->AttacksSuffered; }

	if (Rng.FRand() < FMath::Clamp(Chance, 0.f, 0.95f))
	{
		const float PreyGrowth = FMath::Clamp(Prey.Age / FMath::Max(Prey.Phenotype.MaturityAge, 0.1f), 0.35f, 1.f);
		const float EnergyBefore = Hunter.Energy;
		const float Meat = Prey.Phenotype.BodyMass * PreyGrowth * Archetype->MeatEnergyPerMass;
		float Shared = 0.f;
		if (Helper)
		{
			Shared = FMath::Clamp(Helper->Phenotype.MaxEnergy - Helper->Energy, 0.f, 0.35f * Meat);
			Helper->Energy += Shared;
			if (Colonies.IsValidIndex(Helper->Ecology.Colony)) { Colonies[Helper->Ecology.Colony].Meals.FindOrAdd(TEXT("Hunting")) += Shared; }
			Helper->FeedTimer = Archetype->FeedingTime;
		}
		Hunter.Energy = FMath::Min(Hunter.Phenotype.MaxEnergy, Hunter.Energy + Meat - Shared);
		if (Colonies.IsValidIndex(Hunter.Ecology.Colony)) { Colonies[Hunter.Ecology.Colony].Meals.FindOrAdd(TEXT("Hunting")) += Hunter.Energy - EnergyBefore; }
		// What a full hunter cannot eat stays on the spot for scavengers (commensalism).
		const float Leftover = Meat > 0.f ? FMath::Clamp(1.f - (Hunter.Energy - EnergyBefore + Shared) / Meat, 0.f, 1.f) : 0.f;
		if (HunterTally)
		{
			++HunterTally->Kills;
			HunterTally->LastMealCell[EvoMaxFoods] = Prey.Cell;
			HunterTally->MeatEnergy += Hunter.Energy - EnergyBefore + Shared;
			HabitatMeasures.LayerMealEnergy[Hunter.Layer] += Hunter.Energy - EnergyBefore + Shared;
			HabitatMeasures.BiomeEnergy[Biome[Prey.Cell]] += Hunter.Energy - EnergyBefore + Shared;
			HunterTally->Diet(Biome[Prey.Cell], EvoMaxFoods) += Hunter.Energy - EnergyBefore + Shared;
		}
		if (PreyTally && Hunter.SpeciesId >= 0)
		{
			if (!PreyTally->KilledBy.IsValidIndex(Hunter.SpeciesId))
			{
				PreyTally->KilledBy.SetNumZeroed(Hunter.SpeciesId + 1);
			}
			++PreyTally->KilledBy[Hunter.SpeciesId];
		}
		Hunter.FeedTimer = Archetype->FeedingTime;
		Hunter.State = EEvoCreatureState::Eating;
		Hunter.TargetCell = INDEX_NONE;
		// Horns hurt: well-defended prey wound their hunter.
		Hunter.Health -= 0.3f * Prey.Phenotype.Defense * Rng.FRand();
		RecordAction(Prey, EEvoCreatureAction::Capture, Hunter.Id);
		if (Helper && Shared > 0.f) { RecordAction(*Helper, EEvoCreatureAction::Share, Prey.Id); }
		if (Prey.Phenotype.Defense >= 0.2f) { RecordAction(Prey, EEvoCreatureAction::Defend, Hunter.Id); }
		if (bPounce && CanOccupy(Hunter, Prey.Cell, Hunter.Layer) && CreatureCount.IsValidIndex(Prey.Cell))
		{
			// The hunter lands where the prey stood (in the same layer).
			Hunter.FacingCell = Prey.Cell;
			RelocateCreature(Hunter, Prey.Cell, Hunter.Layer);
		}
		KillCreature(Prey, EEvoDeathCause::Predation, Leftover);
	}
	else
	{
		Hunter.Energy -= Hunter.Phenotype.MoveBurn * 0.5f;
		if (HunterTally) { HunterTally->MoveBurn += Hunter.Phenotype.MoveBurn * 0.5f; }
		if (PreyTally) { ++PreyTally->Escapes; }
		RecordAction(Prey, Prey.Phenotype.Defense >= 0.2f ? EEvoCreatureAction::Defend : EEvoCreatureAction::Flee, Hunter.Id);
		Flee(Prey, Hunter.Cell);
	}
}

void UEvoSimulation::Flee(FEvoCreature& Prey, int32 FromCell)
{
	Prey.Intention = EEvoIntention::Flee;
	// Food in the hand is dropped to run (a young held is kept); a grasp under way is given up (phase 7D-2).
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
