// Evolution — how animals go from one place to another, and choose where.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

bool UEvoSimulation::HasCanopy(int32 Cell) const
{
	return TreeCover.IsValidIndex(Cell) && IsWalkable(Cell) && TreeCover[Cell] >= RawConfig->MinCanopyCover;
}

bool UEvoSimulation::CanClimb(const FEvoPhenotype& Phenotype) const
{
	return Phenotype.Climbing >= Config->MinClimbAbility;
}

bool UEvoSimulation::CanLaunchGlide(const FEvoCreature& C, FEvoGlidingPotential* Counts) const
{
	const UEvoInnovationDefinition* Def = Config ? Config->Gliding.Get() : nullptr;
	if (!Def || !GenomeConfig || !C.bAlive)
	{
		return false;
	}
	const int32 ModuleLevel = C.Genome.GetModule(GetGlideModule(Def->RequiredModule));
	// The module, or wings of the body graph worth as many levels (phase 7D).
	const bool bStructure = ModuleLevel >= FMath::Max(1, Def->MinLevel) || (Def->MinLift > 0.f && C.Phenotype.Body.Lift >= Def->MinLift);
	const int32 Trait = GenomeConfig->FindTrait(Def->RequiredTrait);
	const bool bAbility = Trait != INDEX_NONE && C.Phenotype.GetTrait(Trait) >= Def->MinTrait && CanClimb(C.Phenotype);
	const bool bHabitat = C.Layer == EvoCanopyLayer && HasCanopy(C.Cell) && TreeCover[C.Cell] >= Def->MinTreeCover;
	const bool bReady = bStructure && bAbility && bHabitat;
	if (Counts)
	{
		Counts->BestLevel = FMath::Max(Counts->BestLevel, ModuleLevel);
		Counts->WithModule += bStructure;
		Counts->WithTrait += bAbility;
		Counts->InHabitat += bHabitat;
		Counts->Ready += bReady;
	}
	return bReady;
}

FEvoGlidingPotential UEvoSimulation::GetGlidingPotential(int32 SpeciesId) const
{
	FEvoGlidingPotential Counts;
	for (const FEvoCreature& C : Creatures)
	{
		if (C.SpeciesId == SpeciesId)
		{
			CanLaunchGlide(C, &Counts);
		}
	}
	return Counts;
}

bool UEvoSimulation::CanLandGlide(const FEvoCreature& C, int32 Target, uint8 TargetLayer) const
{
	// No powered flight. Landing in another crown requires level or downhill terrain.
	// The wind behind a glide carries it a little uphill, against it the landing must be lower (phase 7E-2).
	const float Height = (TargetLayer == EvoGroundLayer ? Config->GlideHeight : 0.f) + Config->Fields.Wind.GlideWindHeight * GetWindAlong(C.Cell, Target);
	return Target != C.Cell && IsLayerOpen(Target, TargetLayer) && Altitude[Target] <= Altitude[C.Cell] + Height;
}

int32 UEvoSimulation::GetGlideModule(FName Module) const
{
	return GenomeConfig->Modules.IsValidIndex(GlideModule) && GenomeConfig->Modules[GlideModule].Id == Module ? GlideModule : GenomeConfig->FindModule(Module);
}

float UEvoSimulation::GetCreatureMoveRate(const FEvoCreature& C) const
{
	// A body slowed by the cold (phase 7E-2) moves at its activity; a glide is carried by the air alone.
	const float Rate = GetBodyMoveRate(C);
	return C.State == EEvoCreatureState::Gliding ? Rate : Rate * C.Activity;
}

float UEvoSimulation::GetBodyMoveRate(const FEvoCreature& C) const
{
	// Membrane beyond what gliding needs: wider surfaces, faster glides and flights.
	float MembraneBonus = 1.f;
	if (const UEvoInnovationDefinition* Glide = Config->Gliding.Get())
	{
		// Wings of the body graph count in levels of the module (phase 7D): the wider of the two surfaces.
		const float Surface = FMath::Max(static_cast<float>(C.Genome.GetModule(GetGlideModule(Glide->RequiredModule))), C.Phenotype.Body.Lift);
		MembraneBonus += Config->MembraneSpeedBonus * FMath::Max(0.f, Surface - static_cast<float>(Glide->MinLevel));
	}
	// Wind along the path helps or hinders glides and flights (phase 7E-2).
	auto WithWind = [this, &C](float Speed)
	{
		if (C.TargetCell == INDEX_NONE || C.TargetCell == C.Cell) { return Speed; }
		const FEvoWindSettings& W = Config->Fields.Wind;
		const float Along = GetWindAlong(C.Cell, C.TargetCell);
		return Along == 0.f ? Speed : Speed * FMath::Clamp(1.f + W.GlideWind * Along / FMath::Max(0.1f, Config->GlideSpeed), W.GlideWindRange.X, W.GlideWindRange.Y);
	};
	if (C.State == EEvoCreatureState::Gliding)
	{
		return WithWind(FMath::Max(0.1f, Config->GlideSpeed) * MembraneBonus);
	}
	const uint8 TravelLayer = FMath::Max(C.Layer, C.TargetLayer);
	// Fins help in the water and the shallows of the coast, and hinder everywhere else.
	const float FinsOnLand = 1.f - Config->FinLandSpeedPenalty * C.Phenotype.Fins;
	if (TravelLayer > EvoCanopyLayer)
	{
		const FEvoHabitat* H = Habitat(TravelLayer);
		const bool bWater = TravelLayer == static_cast<uint8>(EEvoHabitatLayer::Water) || TravelLayer == static_cast<uint8>(EEvoHabitatLayer::Seabed);
		const bool bAir = TravelLayer == static_cast<uint8>(EEvoHabitatLayer::Air);
		// The body plan moves in its own way in each medium: undulating in water, slipping through burrows.
		const bool bBurrow = TravelLayer == static_cast<uint8>(EEvoHabitatLayer::Burrow);
		float Gait = bWater ? C.Phenotype.Body.SwimGait : bBurrow ? C.Phenotype.Body.BurrowGait * GetDigEase(C.Cell) : bAir ? 1.f : C.Phenotype.Body.GroundGait;
		// Limbs that touch the ground without bearing push the body through the stems (nothing for bodies without them).
		if (TravelLayer == static_cast<uint8>(EEvoHabitatLayer::Understory) && C.Phenotype.Body.Traction > 0.f)
		{
			Gait *= 1.f + GenomeConfig->BodyGraph.TractionUnderstory * C.Phenotype.Body.Traction;
		}
		const float Speed = C.Phenotype.BaseSpeed * Gait * (H ? H->SpeedScale : 1.f) * (bWater ? 1.f + Config->FinWaterSpeedBonus * C.Phenotype.Fins : (bAir ? MembraneBonus : FinsOnLand));
		return bAir ? WithWind(Speed) : Speed;
	}
	if (C.TargetCell == C.Cell && C.TargetLayer != C.Layer)
	{
		// Climbing up or down the trunk.
		return Config->ClimbRate * FMath::Max(C.Phenotype.Climbing, 0.05f);
	}
	if (C.Layer == EvoCanopyLayer)
	{
		// Branch to branch: good climbers are almost as fast as on the ground.
		// Climbing (grip of the body plan included) decides the pace, not the gait on the ground.
		return C.Phenotype.BaseSpeed * FMath::Lerp(Config->CanopySpeedScale.X, Config->CanopySpeedScale.Y, FMath::Clamp(C.Phenotype.Climbing, 0.f, 1.f)) * FinsOnLand;
	}
	const bool bCoast = Biome.IsValidIndex(C.Cell) && Biome[C.Cell] == static_cast<uint8>(EEvoBiome::Coast);
	float Slope = 1.f;
	// Limbs that touch the ground without bearing grip the rock up and down a slope (nothing for bodies without them).
	if (C.Phenotype.Body.Traction > 0.f && C.TargetCell != C.Cell && Altitude.IsValidIndex(C.TargetCell) && Altitude.IsValidIndex(C.Cell))
	{
		const FEvoBodyGraphTuning& G = GenomeConfig->BodyGraph;
		const float Steepness = FMath::Clamp((FMath::Abs(Altitude[C.TargetCell] - Altitude[C.Cell]) - G.SlopeFrom) / FMath::Max(0.001f, G.SlopeReference - G.SlopeFrom), 0.f, 1.f);
		Slope = 1.f + G.TractionSlope * C.Phenotype.Body.Traction * Steepness;
	}
	// Soft ground (phase 7E-2): sand, dunes, mud and snow slow a walk; limbs that touch the ground without bearing win part back.
	float Footing = GetWalkSpeed(C.Cell);
	if (Footing < 1.f && C.Phenotype.Body.Traction > 0.f)
	{
		Footing = 1.f - (1.f - Footing) * (1.f - FMath::Clamp(Config->Fields.Substrate.TractionGrip * C.Phenotype.Body.Traction, 0.f, 1.f));
	}
	return C.Phenotype.Speed * Slope * Footing * (bCoast ? 1.f + Config->FinCoastSpeedBonus * C.Phenotype.Fins : FinsOnLand);
}

int32 UEvoSimulation::GetViewRings(const FEvoCreature& C) const
{
	// The night shortens the view by a ring, thick fog by another one (phase 7E-2).
	const int32 Penalty = (IsNight(C.Cell) && !HasAbility(C, EEvoAdaptation::NightVision) ? 1 : 0)
		+ (WorldFields.Fog.IsValidIndex(C.Cell) && WorldFields.Fog[C.Cell] >= Config->Fields.Weather.FogBlind ? 1 : 0);
	return FMath::Max(1, C.Phenotype.VisionRings - Penalty);
}

void UEvoSimulation::StartMove(FEvoCreature& C, int32 Target, uint8 TargetLayer)
{
	// No glide with a young in the arms (phase 7D-2).
	if (C.Layer == EvoCanopyLayer && TargetLayer <= EvoCanopyLayer && Target != C.Cell && C.Action.Kind != EEvoActionKind::Young && CanLaunchGlide(C) && CanLandGlide(C, Target, TargetLayer))
	{
		C.State = EEvoCreatureState::Gliding;
	}
	C.TargetCell = Target;
	C.TargetLayer = TargetLayer;
	if (Target != C.Cell)
	{
		C.FacingCell = Target;
	}
	C.MoveProgress = 0.f;
}

void UEvoSimulation::ChooseDestination(FEvoCreature& C)
{
	const FEvoCreatureTuning& T = GetTuning(C.Archetype);
	const UEvoSpeciesArchetype* Archetype = GetArchetype(C.Archetype);
	const bool bEatsMeat = C.Diet != EEvoDiet::Herbivore;
	const bool bHunting = bEatsMeat && Archetype && C.Energy < C.Phenotype.MaxEnergy * FMath::Min(1.f, Archetype->HungerThreshold + 0.25f * (C.Phenotype.Aggression - 0.5f));
	// What a unit of each food is worth to this body (0: not eaten).
	const FEvoMeal* Meals = GetMeals(C);
	float FoodWeight[EvoMaxFoods] = {};
	// Foods its limbs pull out of another layer (tubers from the ground): weighed from that layer, where the soil allows.
	float ExtractWeight[EvoMaxFoods] = {};
	for (int32 Food = 0; Food < Foods.Num(); ++Food)
	{
		if (Meals[Food].bEaten) { FoodWeight[Food] = Meals[Food].Worth; }
		FEvoFoodAccess Access;
		if (Foods[Food]->bLimbExtraction && EvaluateFoodAccess(C.Phenotype, C.Archetype, Food, INDEX_NONE, static_cast<uint8>(Foods[Food]->ExtractLayer), Access))
		{
			ExtractWeight[Food] = Access.Worth;
		}
	}
	const float Fear = (C.Diet == EEvoDiet::Herbivore && Archetype) ? Archetype->PredatorFear * (0.75f + C.Phenotype.Caution - 0.5f * C.Phenotype.Aggression) : 0.f;
	TArray<uint8, TInlineAllocator<EvoLayerCount>> Options;
	for (uint8 I = 0; I < EvoLayerCount; ++I)
	{
		const FEvoHabitat* H = Habitat(I);
		if (I == EvoCanopyLayer && !CanClimb(C.Phenotype)) { continue; }
		if (H ? (HasAbility(C, H->Requires) && C.Phenotype.BodyMass <= H->MaxMass) : I <= EvoCanopyLayer) { Options.Add(I); }
	}
	const uint8 Layer = C.Layer;

	// Occasional exploration keeps populations spreading (in its own layer).
	if (Rng.FRand() < T.WanderChance * (1.5f - C.Phenotype.Caution) && !(Fear > 0.f && GetLayerPredators(C.Cell, Layer) > 0))
	{
		const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(C.Cell);
		const int32 Candidate = Neighbors[Rng.RandRange(0, Neighbors.Num() - 1)];
		C.Intention = EEvoIntention::Explore;
		if (IsLayerOpen(Candidate, Layer) && GetLayerCount(Candidate, Layer) < T.MaxCreaturesPerCell)
		{
			StartMove(C, Candidate, Layer);
		}
		return;
	}

	// Look around (vision gene) and score each visible cell and layer: food, prey, predators, crowding,
	// comfort, distance. The canopy is an option only for climbers, where the trees are dense.
	const TConstArrayView<FEvoHexGrid::FSeenCell> Seen = Grid->GetRings(C.Cell, GetViewRings(C));

	const float LayerChangePenalty = T.DistancePenalty * Config->LayerChangeRings;
	const float Hunger = 1.f - C.Energy / C.Phenotype.MaxEnergy;
	const bool bSeeking = C.Age >= C.Phenotype.MaturityAge && C.ReproCooldown <= 0.f && Hunger < 0.45f;
	float BestScore = -MAX_flt;
	int32 BestIndex = 0;
	uint8 BestLayer = Layer;
	bool bJoining = false;
	// What the chosen place offers compared with this one: the reason told by the life sheet (observation only).
	float HereFood = 0.f, HereAvoidance = 0.f, BestFood = 0.f, BestAvoidance = 0.f;
	bool bBestMate = false, bBestPrey = false;
	for (int32 K = 0; K < Seen.Num(); ++K)
	{
		const int32 Cell = Seen[K].Cell;
		const float Avoidance = ComputeAvoidance(C.Phenotype, Cell);

		for (uint8 Option : Options)
		{
			if (!IsLayerOpen(Cell, Option))
			{
				continue;
			}
			const int32 Self = (Cell == C.Cell && Layer == Option) ? 1 : 0;
			const int32 Predators = GetLayerPredators(Cell, Option) - (bEatsMeat ? Self : 0);
			const int32 Others = GetLayerCount(Cell, Option) - Self;
			float Food = 0.f;
			for (const int32 Resource : GetLayerFoods(Option))
			{
				Food += GetFoodStock(Resource)[Cell] * FoodWeight[Resource];
			}
			for (const int32 Resource : GetExtractFoods(Option))
			{
				if (ExtractWeight[Resource] > 0.f && IsLayerOpen(Cell, static_cast<uint8>(Foods[Resource]->Layer)))
				{
					Food += GetFoodStock(Resource)[Cell] * ExtractWeight[Resource];
				}
			}
			float Social = 0.f;
			bool bMate = false;
			if (K == 0 && Option == Layer) { HereFood = Food; HereAvoidance = Avoidance; }
			if (Others > 0)
			{
				for (int32 J = CellListStart[Cell]; J < CellListStart[Cell + 1]; ++J)
				{
					const FEvoCreature& Peer = Creatures[CellListItems[J]];
					if (Peer.Id == C.Id || Peer.SpeciesId != C.SpeciesId || Peer.Cell != Cell || !Peer.IsInHuntingReach(Option)) { continue; }
					Social = Config->HerdAttraction * C.Phenotype.Sociability * T.CrowdPenalty;
					if (bSeeking && Peer.Age >= Peer.Phenotype.MaturityAge && Compatible(C, Peer))
					{
						Social += 2.f * T.CrowdPenalty;
						bMate = true;
						break;
					}
					// One companion is enough for the attraction of the herd: only a mate is still worth looking for.
					if (!bSeeking) { break; }
				}
			}
			float Score = Food * (0.8f + 0.5f * Hunger) + Social
				- Avoidance
				- T.DistancePenalty * Seen[K].Ring
				- Fear * Predators
				+ Rng.FRand() * 2.f;
			if (bEatsMeat)
			{
				const int32 Prey = FMath::Max(0, GetLayerCount(Cell, Option) - GetLayerPredators(Cell, Option));
				Score += bHunting ? Archetype->PreyAttraction * FMath::Min(Prey, 3) : 0.f;
				Score -= T.CrowdPenalty * Predators * ZoneCompetition[Cell];
			}
			else
			{
				Score -= T.CrowdPenalty * Others * ZoneCompetition[Cell];
			}
			Score -= Option != Layer ? LayerChangePenalty : 0.f;
			if (Score > BestScore)
			{
				BestScore = Score;
				BestIndex = K;
				BestLayer = Option;
				bJoining = Social > 0.f && K != 0;
				BestFood = Food;
				BestAvoidance = Avoidance;
				bBestMate = bMate;
				bBestPrey = bHunting && GetLayerCount(Cell, Option) > GetLayerPredators(Cell, Option);
			}
		}
	}

	const int32 BestCell = Seen[BestIndex].Cell;
	const float FoodGain = BestFood - HereFood, ComfortGain = HereAvoidance - BestAvoidance;
	C.Intention = bBestPrey ? EEvoIntention::Hunt
		: BestCell == C.Cell && BestLayer == Layer ? (HereFood > 0.f ? EEvoIntention::Food : EEvoIntention::Stay)
		: Fear > 0.f && GetLayerPredators(C.Cell, Layer) > 0 ? EEvoIntention::Safety
		: bBestMate ? EEvoIntention::Mate
		: ComfortGain > FMath::Max(FoodGain, 1.f) ? EEvoIntention::Comfort
		: bJoining && FoodGain < T.CrowdPenalty ? EEvoIntention::Company : EEvoIntention::Food;
	if (bJoining && IsLayerOpen(Seen[BestIndex].FirstStep, BestLayer)) { ++Species[C.SpeciesId].Ecology.HerdMoves; }
	if (BestCell == C.Cell)
	{
		if (BestLayer != Layer)
		{
			StartMove(C, C.Cell, BestLayer);
		}
		return;
	}
	const int32 Step = Seen[BestIndex].FirstStep;
	if (BestLayer > EvoCanopyLayer || Layer > EvoCanopyLayer)
	{
		// Adjacent shore, take-off, landing or a change of stratum. Never skip an impassable cell.
		if (IsLayerOpen(Step, BestLayer)) { StartMove(C, Step, BestLayer); }
		else if (IsLayerOpen(Step, Layer)) { StartMove(C, Step, Layer); }
		else
		{
			for (uint8 Option : Options)
			{
				if (IsLayerOpen(Step, Option)) { StartMove(C, Step, Option); break; }
			}
		}
		return;
	}
	if (!IsWalkable(Step))
	{
		for (uint8 Option : Options)
		{
			if (IsLayerOpen(Step, Option)) { StartMove(C, Step, Option); break; }
		}
		return;
	}
	if (Layer == EvoCanopyLayer)
	{
		if (BestLayer == EvoCanopyLayer && HasCanopy(Step))
		{
			StartMove(C, Step, EvoCanopyLayer);
		}
		else if (CanLaunchGlide(C) && CanLandGlide(C, Step, EvoGroundLayer))
		{
			StartMove(C, Step, EvoGroundLayer);
		}
		else
		{
			StartMove(C, C.Cell, EvoGroundLayer);
		}
	}
	else
	{
		StartMove(C, Step, EvoGroundLayer);
	}
}
