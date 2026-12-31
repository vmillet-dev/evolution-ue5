// Evolution — an animal decides: it looks around, weighs what it sees (EvoDecision), then goes. The three parts never mix, and only the second one draws.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

void UEvoSimulation::ChooseDestination(FEvoCreature& C)
{
	const FEvoChooser Who = ReadChooser(C);
	const FEvoDecision Choice = ChoosePlace(C, Who);
	C.Intention = Choice.Intention;
	if (C.Id == WatchedCreature)
	{
		WatchedDecision = Choice;
	}
	if (Choice.Intention == EEvoIntention::Explore)
	{
		if (Choice.Place.FirstStep != INDEX_NONE)
		{
			StartMove(C, Choice.Place.FirstStep, Who.Layer);
		}
		return;
	}
	if (Choice.Joins() && IsLayerOpen(Choice.Place.FirstStep, Choice.Place.Layer))
	{
		++Species[C.SpeciesId].Ecology.HerdMoves;
	}
	GoTowards(C, Who, Choice.Place);
}

void UEvoSimulation::WatchDecisions(int32 CreatureId)
{
	if (CreatureId != WatchedCreature)
	{
		WatchedCreature = CreatureId;
		WatchedDecision = FEvoDecision();
	}
}

// ------------------------------------------------------------------------------------------------ What it perceives

FEvoChooser UEvoSimulation::ReadChooser(FEvoCreature& C) const
{
	const FEvoCreatureTuning& T = GetTuning(C.Archetype);
	const UEvoSpeciesArchetype* Archetype = GetArchetype(C.Archetype);
	FEvoChooser Out;
	Out.Layer = C.Layer;
	Out.bEatsMeat = C.Diet != EEvoDiet::Herbivore;
	Out.bHunting = Out.bEatsMeat && Archetype && C.Energy < GetHungerLevel(C, *Archetype);
	Out.PreyAttraction = Archetype ? Archetype->PreyAttraction : 0.f;

	const FEvoMeal* Meals = GetMeals(C);
	for (int32 Food = 0; Food < Foods.Num(); ++Food)
	{
		if (Meals[Food].bEaten)
		{
			Out.FoodWeight[Food] = Meals[Food].Worth;
		}
		// Foods its limbs pull out of another layer (tubers from the ground): weighed from that layer, where the soil allows.
		FEvoFoodAccess Access;
		if (Foods[Food]->bLimbExtraction && EvaluateFoodAccess(C.Phenotype, C.Archetype, Food, INDEX_NONE, static_cast<uint8>(Foods[Food]->ExtractLayer), Access))
		{
			Out.ExtractWeight[Food] = Access.Worth;
		}
	}
	for (uint8 Layer = 0; Layer < EvoLayerCount; ++Layer)
	{
		const FEvoHabitat* Home = Habitat(Layer);
		const bool bBodyFits = Home ? HasAbility(C, Home->Requires) && C.Phenotype.BodyMass <= Home->MaxMass : Layer <= EvoCanopyLayer;
		if (bBodyFits && (Layer != EvoCanopyLayer || CanClimb(C.Phenotype)))
		{
			Out.Layers.Add(Layer);
		}
	}

	Out.Fear = C.Diet == EEvoDiet::Herbivore && Archetype ? Archetype->PredatorFear * (0.75f + C.Phenotype.Caution - 0.5f * C.Phenotype.Aggression) : 0.f;
	Out.bThreatened = Out.Fear > 0.f && GetLayerPredators(C.Cell, C.Layer) > 0;
	Out.Hunger = 1.f - C.Energy / C.Phenotype.MaxEnergy;
	Out.bSeeking = C.Age >= C.Phenotype.MaturityAge && C.ReproCooldown <= 0.f && Out.Hunger < 0.45f;
	Out.HerdAttraction = Config->HerdAttraction * C.Phenotype.Sociability * T.CrowdPenalty;
	Out.CrowdPenalty = T.CrowdPenalty;
	Out.DistancePenalty = T.DistancePenalty;
	Out.LayerChangePenalty = T.DistancePenalty * Config->LayerChangeRings;
	return Out;
}

FORCEINLINE FEvoPlace UEvoSimulation::PerceivePlace(const FEvoCreature& C, const FEvoChooser& Who, int32 Cell, uint8 Layer, float Hardship) const
{
	FEvoPlace Out;
	Out.Cell = Cell;
	Out.Layer = Layer;
	Out.Hardship = Hardship;
	Out.Rivalry = ZoneLayers.Competition[Cell];
	const int32 Self = Cell == C.Cell && Layer == C.Layer ? 1 : 0;
	const int32 Everybody = GetLayerCount(Cell, Layer), Hunters = GetLayerPredators(Cell, Layer);
	Out.Hunters = Hunters - (Who.bEatsMeat ? Self : 0);
	Out.Others = Everybody - Self;
	Out.Prey = FMath::Max(0, Everybody - Hunters);
	for (const int32 Food : GetLayerFoods(Layer))
	{
		Out.Food += GetFoodStock(Food)[Cell] * Who.FoodWeight[Food];
	}
	for (const int32 Food : GetExtractFoods(Layer))
	{
		if (Who.ExtractWeight[Food] > 0.f && IsLayerOpen(Cell, static_cast<uint8>(Foods[Food]->Layer)))
		{
			Out.Food += GetFoodStock(Food)[Cell] * Who.ExtractWeight[Food];
		}
	}
	if (Out.Others > 0)
	{
		PerceiveKin(C, Who, Out);
	}
	return Out;
}

void UEvoSimulation::PerceiveKin(const FEvoCreature& C, const FEvoChooser& Who, FEvoPlace& Place) const
{
	for (int32 K = CellListStart[Place.Cell]; K < CellListStart[Place.Cell + 1]; ++K)
	{
		const FEvoCreature& Peer = Creatures[CellListItems[K]];
		if (Peer.Id == C.Id || Peer.SpeciesId != C.SpeciesId || Peer.Cell != Place.Cell || !Peer.IsInHuntingReach(Place.Layer))
		{
			continue;
		}
		Place.bCompany = true;
		Place.bMate = Who.bSeeking && Peer.Age >= Peer.Phenotype.MaturityAge && Compatible(C, Peer);
		// One companion is enough for the attraction of the herd: only a mate is still worth looking for.
		if (Place.bMate || !Who.bSeeking)
		{
			return;
		}
	}
}

// ------------------------------------------------------------------------------------------------ What it chooses

FEvoDecision UEvoSimulation::ChoosePlace(const FEvoCreature& C, const FEvoChooser& Who)
{
	FEvoDecision Out;
	Out.Time = SimTime;
	Out.Here.Cell = Out.Place.Cell = C.Cell;
	Out.Here.Layer = Out.Place.Layer = C.Layer;
	// Draw even under threat, as before. An inaccessible neighbour is still the target of an attempt.
	const FEvoCreatureTuning& T = GetTuning(C.Archetype);
	const bool bTempted = Rng.FRand() < T.WanderChance * (1.5f - C.Phenotype.Caution);
	if (bTempted && !Who.bThreatened)
	{
		const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(C.Cell);
		const int32 Candidate = Neighbors[Rng.RandRange(0, Neighbors.Num() - 1)];
		Out.Intention = EEvoIntention::Explore;
		Out.Place.Cell = Candidate;
		Out.Place.Ring = 1;
		if (IsLayerOpen(Candidate, Who.Layer) && GetLayerCount(Candidate, Who.Layer) < T.MaxCreaturesPerCell)
		{
			Out.Place.FirstStep = Candidate;
		}
		return Out;
	}
	Out.Worth.Total = -MAX_flt;
	for (const FEvoHexGrid::FSeenCell& Seen : Grid->GetRings(C.Cell, GetViewRings(C)))
	{
		const float Hardship = ComputeAvoidance(C.Phenotype, Seen.Cell);
		for (const uint8 Layer : Who.Layers)
		{
			if (!IsLayerOpen(Seen.Cell, Layer))
			{
				continue;
			}
			FEvoPlace Place = PerceivePlace(C, Who, Seen.Cell, Layer, Hardship);
			Place.Ring = Seen.Ring;
			Place.FirstStep = Seen.FirstStep;
			// One draw per place, good or bad: how many there are never depends on what they are worth.
			const FEvoWorth Worth = EvoDecision::Weigh(Who, Place, Rng.FRand() * 2.f);
			++Out.Compared;
			if (Seen.Cell == C.Cell && Layer == C.Layer)
			{
				Out.Here = Place;
				Out.HereWorth = Worth;
			}
			if (Worth.Total > Out.Worth.Total)
			{
				Out.Place = Place;
				Out.Worth = Worth;
			}
		}
	}
	Out.Intention = EvoDecision::Explain(Who, Out);
	return Out;
}

// ------------------------------------------------------------------------------------------------ What it does

void UEvoSimulation::GoTowards(FEvoCreature& C, const FEvoChooser& Who, const FEvoPlace& Place)
{
	if (Place.Cell == C.Cell)
	{
		if (Place.Layer != C.Layer)
		{
			StartMove(C, C.Cell, Place.Layer);
		}
		return;
	}
	const int32 Step = Place.FirstStep;
	// Adjacent shore, take-off, landing or a change of stratum: by the first layer of its body open there. Never through an impassable cell.
	auto StepAsPossible = [this, &C, &Who, Step]()
	{
		for (const uint8 Layer : Who.Layers)
		{
			if (IsLayerOpen(Step, Layer))
			{
				StartMove(C, Step, Layer);
				return;
			}
		}
	};
	if (Place.Layer > EvoCanopyLayer || C.Layer > EvoCanopyLayer)
	{
		if (IsLayerOpen(Step, Place.Layer))
		{
			StartMove(C, Step, Place.Layer);
		}
		else if (IsLayerOpen(Step, C.Layer))
		{
			StartMove(C, Step, C.Layer);
		}
		else
		{
			StepAsPossible();
		}
	}
	else if (!IsWalkable(Step))
	{
		StepAsPossible();
	}
	else if (C.Layer != EvoCanopyLayer)
	{
		StartMove(C, Step, EvoGroundLayer);
	}
	else if (Place.Layer == EvoCanopyLayer && HasCanopy(Step))
	{
		StartMove(C, Step, EvoCanopyLayer);
	}
	else if (CanLaunchGlide(C) && CanLandGlide(C, Step, EvoGroundLayer))
	{
		StartMove(C, Step, EvoGroundLayer);
	}
	else
	{
		// Down the trunk first.
		StartMove(C, C.Cell, EvoGroundLayer);
	}
}
