// Evolution — creature life: metabolism, environmental stress, grazing, hunting, movement, reproduction, death.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Simulation/EvoHexGrid.h"

const FEvoCreatureTuning& UEvoSimulationSubsystem::GetTuning(int32 ArchetypeIndex) const
{
	static const FEvoCreatureTuning Default;
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	return Archetype ? Archetype->Tuning : Default;
}

namespace EvoCreaturesPrivate
{
	static constexpr uint8 GroundLayer = static_cast<uint8>(EEvoHabitatLayer::Ground);
	static constexpr uint8 CanopyLayer = static_cast<uint8>(EEvoHabitatLayer::Canopy);

	/** Cycles of a part of the creature system, counted only while a profile runs (FPlatformTime costs too much per animal). */
	struct FPartCycles
	{
		FEvoStepProfile* Profile;
		int32 Part;
		uint64 Start;
		FPartCycles(FEvoStepProfile* InProfile, EEvoCreaturePart InPart) : Profile(InProfile && InProfile->bParts ? InProfile : nullptr), Part(static_cast<int32>(InPart)), Start(Profile ? __rdtsc() : 0) {}
		~FPartCycles() { if (Profile) { Profile->PartCycles[Part] += __rdtsc() - Start; ++Profile->PartRuns[Part]; } }
	};
}

bool UEvoSimulationSubsystem::HasCanopy(int32 Cell) const
{
	return TreeCover.IsValidIndex(Cell) && IsWalkable(Cell) && TreeCover[Cell] >= RawConfig->MinCanopyCover;
}

bool UEvoSimulationSubsystem::CanClimb(const FEvoPhenotype& Phenotype) const
{
	return Phenotype.Climbing >= Config->MinClimbAbility;
}

bool UEvoSimulationSubsystem::CanLaunchGlide(const FEvoCreature& C, FEvoGlidingPotential* Counts) const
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
	const bool bHabitat = C.Layer == EvoCreaturesPrivate::CanopyLayer && HasCanopy(C.Cell) && TreeCover[C.Cell] >= Def->MinTreeCover;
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

FEvoGlidingPotential UEvoSimulationSubsystem::GetGlidingPotential(int32 SpeciesId) const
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

bool UEvoSimulationSubsystem::CanLandGlide(const FEvoCreature& C, int32 Target, uint8 TargetLayer) const
{
	// No powered flight. Landing in another crown requires level or downhill terrain.
	// The wind behind a glide carries it a little uphill, against it the landing must be lower (phase 7E-2).
	const float Height = (TargetLayer == EvoCreaturesPrivate::GroundLayer ? Config->GlideHeight : 0.f) + Config->Fields.Wind.GlideWindHeight * GetWindAlong(C.Cell, Target);
	return Target != C.Cell && IsLayerOpen(Target, TargetLayer) && Altitude[Target] <= Altitude[C.Cell] + Height;
}

int32 UEvoSimulationSubsystem::GetLayerCount(int32 Cell, uint8 Layer) const
{
	return LayerCount[Layer][Cell];
}

int32 UEvoSimulationSubsystem::GetGlideModule(FName Module) const
{
	return GenomeConfig->Modules.IsValidIndex(GlideModule) && GenomeConfig->Modules[GlideModule].Id == Module ? GlideModule : GenomeConfig->FindModule(Module);
}

float UEvoSimulationSubsystem::GetCreatureMoveRate(const FEvoCreature& C) const
{
	// A body slowed by the cold (phase 7E-2) moves at its activity; a glide is carried by the air alone.
	const float Rate = GetBodyMoveRate(C);
	return C.State == EEvoCreatureState::Gliding ? Rate : Rate * C.Activity;
}

float UEvoSimulationSubsystem::GetBodyMoveRate(const FEvoCreature& C) const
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
	if (TravelLayer > EvoCreaturesPrivate::CanopyLayer)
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
	if (C.Layer == EvoCreaturesPrivate::CanopyLayer)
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

float UEvoSimulationSubsystem::GetHuntSight(const FEvoCreature& Animal) const
{
	// Fog and rain veil the hunt (phase 7E-2), as the night does.
	const FEvoWeatherSettings& Weather = Config->Fields.Weather;
	const float Veil = WorldFields.Fog.IsValidIndex(Animal.Cell)
		? FMath::Max(Weather.MinSight, 1.f - Weather.FogSight * WorldFields.Fog[Animal.Cell] - Weather.RainSight * WorldFields.Rain[Animal.Cell]) : 1.f;
	return Animal.Phenotype.Perception * Veil * (IsNight(Animal.Cell) && !HasAbility(Animal, EEvoAdaptation::NightVision) ? 0.55f : 1.f);
}

int32 UEvoSimulationSubsystem::GetViewRings(const FEvoCreature& C) const
{
	// The night shortens the view by a ring, thick fog by another one (phase 7E-2).
	const int32 Penalty = (IsNight(C.Cell) && !HasAbility(C, EEvoAdaptation::NightVision) ? 1 : 0)
		+ (WorldFields.Fog.IsValidIndex(C.Cell) && WorldFields.Fog[C.Cell] >= Config->Fields.Weather.FogBlind ? 1 : 0);
	return FMath::Max(1, C.Phenotype.VisionRings - Penalty);
}

void UEvoSimulationSubsystem::AdjustLayer(const FEvoCreature& C, int32 Delta)
{
	LayerCount[C.Layer][C.Cell] += Delta;
	if (C.Diet != EEvoDiet::Herbivore) { LayerPredators[C.Layer][C.Cell] += Delta; }
}

void UEvoSimulationSubsystem::SetCreatureLayer(FEvoCreature& C, uint8 NewLayer)
{
	if (C.Layer != NewLayer)
	{
		// A young held goes up or down with its carrier (phase 7D-2): the same path as a move between cells.
		if (C.Action.Kind == EEvoActionKind::Young)
		{
			RelocateCreature(C, C.Cell, NewLayer);
			return;
		}
		AdjustLayer(C, -1);
		C.Layer = NewLayer;
		AdjustLayer(C, 1);
	}
	C.TargetLayer = NewLayer;
}

void UEvoSimulationSubsystem::StartMove(FEvoCreature& C, int32 Target, uint8 TargetLayer)
{
	// No glide with a young in the arms (phase 7D-2).
	if (C.Layer == EvoCreaturesPrivate::CanopyLayer && TargetLayer <= EvoCreaturesPrivate::CanopyLayer && Target != C.Cell && C.Action.Kind != EEvoActionKind::Young && CanLaunchGlide(C) && CanLandGlide(C, Target, TargetLayer))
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

FEvoPhenotype UEvoSimulationSubsystem::ComputePhenotype(const FEvoGenome& Genome, int32 ArchetypeIndex) const
{
	return GenomeConfig->ComputePhenotype(Genome, GetTuning(ArchetypeIndex), Factors);
}

FORCEINLINE void UEvoSimulationSubsystem::EvaluateFactor(const FEvoPhenotype& P, int32 F, int32 Cell, float Shelter, float& Stress, float& Comfort, bool& bAbove) const
{
	const UEvoEnvironmentFactor* Factor = Factors[F];
	const FEvoToleranceWindow& Range = P.Tolerance[F];
	float Value = FactorValues[F][Cell];
	// A source of heat (or cold) of the player warms the body it is felt by: its health too, not only its activity.
	if (F == TemperatureFactor && !ZoneHeat.IsEmpty()) { Value += ZoneHeat[Cell]; }
	Stress = Factor->ComputeStress(Range, Value, bAbove) * Shelter;
	// Regulation of the body's heat (phase 7E-2): eases the cold, weighs in the heat (1 for the founders' regulation).
	if (F == TemperatureFactor && RegulationTrait != INDEX_NONE && Stress > 0.f)
	{
		const FEvoThermalSettings& Th = Config->Thermal;
		const float Shift = P.GetTrait(RegulationTrait, Th.MissingRegulation) - Th.Neutral;
		Stress *= FMath::Max(0.f, bAbove ? 1.f + Th.HeatLoad * Shift : 1.f - Th.ColdRelief * Shift);
	}
	Comfort = Factor->ComputeComfortOffset(Range, Value) * Shelter;
}

float UEvoSimulationSubsystem::ComputeAvoidance(const FEvoPhenotype& P, int32 Cell) const
{
	const float Shelter = FeatureStress.IsValidIndex(Cell) ? FeatureStress[Cell] : 1.f;
	const int32 NumFactors = FMath::Min(Factors.Num(), EvoMaxFactors);
	float Avoidance = 0.f;
	for (int32 F = 0; F < NumFactors; ++F)
	{
		if (!Factors[F]) { continue; }
		bool bAbove = false;
		float Stress = 0.f, Comfort = 0.f;
		EvaluateFactor(P, F, Cell, Shelter, Stress, Comfort, bAbove);
		Avoidance += Factors[F]->AvoidanceWeight * (Stress + 3.f * Comfort);
	}
	return Avoidance;
}

void UEvoSimulationSubsystem::EvaluateEnvironment(const FEvoPhenotype& P, int32 Cell, FEvoPerformance& Out) const
{
	Out = FEvoPerformance();
	float WorstDamage = 0.f;

	// Shelter planted in the cell (thickets...) softens what is felt of the cold, the heat and the drought.
	const float Shelter = FeatureStress.IsValidIndex(Cell) ? FeatureStress[Cell] : 1.f;
	const int32 NumFactors = FMath::Min(Factors.Num(), EvoMaxFactors);
	for (int32 F = 0; F < NumFactors; ++F)
	{
		const UEvoEnvironmentFactor* Factor = Factors[F];
		if (!Factor)
		{
			continue;
		}
		bool bAbove = false;
		float Stress = 0.f, Comfort = 0.f;
		EvaluateFactor(P, F, Cell, Shelter, Stress, Comfort, bAbove);
		const float Burn = P.BaseBurn * Factor->ComfortCurvature * Comfort + Stress * Factor->StressBurnPerUnit;
		const float Damage = Stress * Factor->StressDamagePerUnit;

		Out.Avoidance += Factor->AvoidanceWeight * (Stress + 3.f * Comfort);
		Out.EnvironmentBurn += Burn;
		Out.Damage += Damage;
		Out.FactorStress[F] = Stress;
		Out.FactorBurn[F] = Burn;
		Out.FactorDamage[F] = Damage;
		if (Damage > WorstDamage)
		{
			WorstDamage = Damage;
			Out.WorstCause = EvoDeath::Environment(F, bAbove);
		}
	}
}

FEvoHabitatPerformance UEvoSimulationSubsystem::EvaluatePerformance(const FEvoPhenotype& P, int32 ArchetypeIndex, int32 Cell, uint8 Layer) const
{
	FEvoHabitatPerformance Out;
	if (!Grid.IsValid() || !Grid->IsValidCell(Cell))
	{
		return Out;
	}
	FEvoPerformance Environment;
	EvaluateEnvironment(P, Cell, Environment);

	// Same terms as a step of an animal alone and at rest: the meal it would choose in that layer, at the pace its heat allows, then its basal burn there, the burn
	// of the place and the upkeep of its heat (metabolism scale included).
	const FEvoCreatureTuning& T = GetTuning(ArchetypeIndex);
	const FEvoThermalResponse Heat = EvaluateThermal(P, Cell, Layer);
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	const bool bEatsPlants = !Archetype || Archetype->Diet != EEvoDiet::Carnivore;
	Out.Cell = Cell;
	Out.Biome = static_cast<EEvoBiome>(Biome[Cell]);
	Out.bWalkable = IsWalkable(Cell);
	float Worth = 0.f;
	auto Consider = [&](int32 Food)
	{
		const FEvoMeal Meal = EvaluateMeal(P, ArchetypeIndex, Food, Cell, Layer);
		if (!Meal.bEaten || !(GetFoodStock(Food)[Cell] > Meal.Floor) || Meal.Worth <= Worth) { return; }
		Worth = Meal.Worth;
		const float Value = T.PlantEnergyValue * Meal.DietScale * Foods[Food]->EnergyValue * Meal.Digestion;
		Out.FoodIntake = P.EatRate * Meal.RateScale * Heat.Activity * Value - Meal.Handling * P.BaseBurn * EvoCVars::MetabolismScale.GetValueOnGameThread();
	};
	for (const int32 Food : GetLayerFoods(Layer)) { Consider(Food); }
	for (const int32 Food : GetExtractFoods(Layer)) { Consider(Food); }
	const FEvoHabitat* Home = Habitat(Layer);
	Out.EnergyBurn = (P.BaseBurn * (Home ? Home->BurnScale : 1.f) + Environment.EnvironmentBurn + Heat.Upkeep) * EvoCVars::MetabolismScale.GetValueOnGameThread();
	Out.EnergyBalance = Out.FoodIntake - Out.EnergyBurn;
	Out.HealthDamage = Environment.Damage;
	Out.WorstCause = Environment.WorstCause;
	Out.bViable = (Layer == EvoCreaturesPrivate::GroundLayer ? Out.bWalkable : IsLayerOpen(Cell, Layer)) && Environment.Damage <= 0.f && (!bEatsPlants || Out.EnergyBalance > 0.f);
	const int32 NumFactors = FMath::Min(Factors.Num(), EvoMaxFactors);
	Out.FactorStress.Append(Environment.FactorStress, NumFactors);
	Out.FactorBurn.Append(Environment.FactorBurn, NumFactors);
	Out.FactorDamage.Append(Environment.FactorDamage, NumFactors);
	return Out;
}

FEvoCreature UEvoSimulationSubsystem::MakeSample(const FEvoGenome& Genome, int32 ArchetypeIndex) const
{
	FEvoCreature Out;
	const UEvoSpeciesArchetype* Archetype = GetArchetype(ArchetypeIndex);
	Out.Archetype = static_cast<uint8>(ArchetypeIndex);
	Out.Diet = Archetype ? Archetype->Diet : EEvoDiet::Herbivore;
	Out.Genome = Genome;
	Out.Phenotype = ComputePhenotype(Genome, ArchetypeIndex);
	Out.Abilities = AbilitiesOf(Out);
	return Out;
}

bool UEvoSimulationSubsystem::CouldLive(const FEvoCreature& Animal, int32 Cell) const
{
	const bool bHunts = Animal.Diet != EEvoDiet::Herbivore;
	for (uint8 L = 0; L < EvoLayerCount; ++L)
	{
		if (!CanOccupy(Animal, Cell, L)) { continue; }
		const FEvoHabitatPerformance There = EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell, L);
		if (There.HealthDamage > 0.f) { continue; }
		if (There.EnergyBalance > 0.f || (bHunts && HuntingOpportunity(Cell) >= 0.3f)) { return true; }
	}
	return false;
}

FEvoHabitatPerformance UEvoSimulationSubsystem::EvaluateCreaturePerformance(int32 CreatureId, int32 Cell) const
{
	const FEvoCreature* C = FindCreature(CreatureId);
	return C ? EvaluatePerformance(C->Phenotype, C->Archetype, Cell) : FEvoHabitatPerformance();
}

void UEvoSimulationSubsystem::RebuildOccupancy()
{
	for (uint16& Count : CreatureCount) { Count = 0; }
	for (uint16& Count : PredatorCount) { Count = 0; }
	for (int32 I = 0; I < EvoLayerCount; ++I)
	{
		LayerCount[I].Init(0, Grid->Num());
		LayerPredators[I].Init(0, Grid->Num());
	}
	for (const FEvoCreature& C : Creatures)
	{
		if (C.bAlive && CreatureCount.IsValidIndex(C.Cell))
		{
			const bool bPredator = C.Diet != EEvoDiet::Herbivore;
			++CreatureCount[C.Cell];
			PredatorCount[C.Cell] += bPredator ? 1 : 0;
			AdjustLayer(C, 1);
		}
	}
}

void UEvoSimulationSubsystem::RebuildCellLists()
{
	const int32 N = Grid->Num();
	CellListStart.Reset();
	CellListStart.SetNumZeroed(N + 1);
	for (auto& Mass : LayerMasses) { FMemory::Memzero(Mass.GetData(), N * sizeof(float)); }

	for (const FEvoCreature& C : Creatures)
	{
		if (C.bAlive)
		{
			++CellListStart[C.Cell + 1];
			if (C.Diet != EEvoDiet::Carnivore)
			{
				// Body mass of the plant eaters present in each layer: big bodies push small ones away from the food.
				LayerMasses[C.Layer][C.Cell] += C.Phenotype.BodyMass;
			}
		}
	}
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		CellListStart[Cell + 1] += CellListStart[Cell];
	}
	CellListItems.SetNumUninitialized(CellListStart[N]);
	TArray<int32> Cursor(CellListStart.GetData(), N);
	for (int32 Index = 0; Index < Creatures.Num(); ++Index)
	{
		const FEvoCreature& C = Creatures[Index];
		if (C.bAlive)
		{
			CellListItems[Cursor[C.Cell]++] = Index;
		}
	}
}

int32 UEvoSimulationSubsystem::AddCreature(int32 SpeciesId, const FEvoGenome& Genome, int32 Cell, int32 Generation, float EnergyFraction, int32 ParentId, float MutationDistance, uint8 Layer, const FEvoPhenotype* Developed)
{
	const int32 ArchetypeIndex = Species.IsValidIndex(SpeciesId) ? Species[SpeciesId].Archetype : 0;
	const FEvoCreatureTuning& Tuning = GetTuning(ArchetypeIndex);

	FEvoCreature& C = Creatures.AddDefaulted_GetRef();
	C.Id = NextCreatureId++;
	C.SpeciesId = SpeciesId;
	C.Generation = Generation;
	C.ParentId = ParentId;
	C.MutationDistance = MutationDistance;
	C.Archetype = static_cast<uint8>(ArchetypeIndex);
	C.Diet = Species.IsValidIndex(SpeciesId) ? Species[SpeciesId].Diet : EEvoDiet::Herbivore;
	C.Genome = Genome;
	// Pairs changed by the mutation of this birth get their carrier: where a bud or an atavism starts.
	if (C.Genome.BodyGraph.IsPresent()) { EvoBodyGraph::StampCarrier(C.Genome.BodyGraph, C.Id); }
	// A birth has developed the body already (viability): the same phenotype, not a second development.
	C.Phenotype = Developed ? *Developed : ComputePhenotype(Genome, ArchetypeIndex);
	C.Abilities = AbilitiesOf(C);
	if (C.Genome.BodyGraph.IsPresent())
	{
		FEvoMilestoneMeasure Measures[EvoMilestones::Count];
		C.Milestones = EvaluateMilestones(C.Genome, C.Phenotype, Measures);
	}
	C.LifespanScale = 1.f + Rng.FRandRange(-Tuning.LifespanJitter, Tuning.LifespanJitter);
	C.Phenotype.Lifespan *= C.LifespanScale;
	C.Cell = Cell;
	C.FacingCell = Grid->GetNeighbors(Cell)[Rng.RandRange(0, Grid->GetNeighbors(Cell).Num() - 1)];
	C.Energy = C.Phenotype.MaxEnergy * EnergyFraction;
	C.ThinkTimer = Rng.FRandRange(0.f, Tuning.ThinkInterval);
	C.ReproCooldown = C.Phenotype.ReproCooldown;
	if (bLandsDirty) { RefreshLands(); }
	C.Ecology.BirthLand = C.Ecology.HomeLand = GetLandId(Cell);
	C.Ecology.BornAt = ParentId != INDEX_NONE ? GetSimTime() : -1.f;
	C.Ecology.BirthTemperature = Temperature.IsValidIndex(Cell) ? Temperature[Cell] : -1000.f;
	C.HuntTimer = Rng.FRandRange(0.f, 1.f);

	if (CreatureCount.IsValidIndex(Cell))
	{
		++CreatureCount[Cell];
		if (C.Diet != EEvoDiet::Herbivore)
		{
			++PredatorCount[Cell];
		}
		C.Layer = C.TargetLayer = Layer;
		AdjustLayer(C, 1);
	}
	if (Species.IsValidIndex(SpeciesId))
	{
		FEvoSpecies& S = Species[SpeciesId];
		++S.TotalBirths;
		S.MaxGeneration = FMath::Max(S.MaxGeneration, Generation);
		S.bExtinct = false;
	}
	if (ParentId != INDEX_NONE)
	{
		RecordAction(C, EEvoCreatureAction::Birth, ParentId);
		if (Biome.IsValidIndex(Cell)) { ++HabitatMeasures.BiomeBirths[Biome[Cell]]; }
	}
	return Creatures.Num() - 1;
}

void UEvoSimulationSubsystem::KillCreature(FEvoCreature& C, int32 Cause, float CarcassFraction)
{
	if (!C.bAlive)
	{
		return;
	}
	C.bAlive = false;
	bDeadToRemove = true;
	if (Colonies.IsValidIndex(C.Ecology.Colony))
	{
		auto& Group = Colonies[C.Ecology.Colony];
		++Group.Deaths;
		++Group.DeathsByCause.FindOrAdd(Cause);
	}
	C.DeathCause = static_cast<uint8>(FMath::Clamp(Cause, 0, 255));
	RememberDeath(C);
	// Free limbs (phase 7D-2): what it held falls on the spot, a young it held is put down; a young held is let go of.
	if (C.Action.IsBusy()) { DropLoad(C); }
	if (C.CarrierId != INDEX_NONE)
	{
		const int32 CarrierIndex = FindCreatureIndex(C.CarrierId);
		if (CarrierIndex != INDEX_NONE && Creatures[CarrierIndex].Action.Kind == EEvoActionKind::Young && Creatures[CarrierIndex].Action.Target == C.Id)
		{
			Creatures[CarrierIndex].Action = FEvoAction();
		}
		C.CarrierId = INDEX_NONE;
	}

	if (CreatureCount.IsValidIndex(C.Cell) && CreatureCount[C.Cell] > 0)
	{
		AdjustLayer(C, -1);
		--CreatureCount[C.Cell];
		if (C.Diet != EEvoDiet::Herbivore && PredatorCount[C.Cell] > 0)
		{
			--PredatorCount[C.Cell];
		}
	}
	if (CarcassFood != INDEX_NONE)
	{
		// The remains feed scavengers, then decomposers return them to the soil (UpdateFoods).
		DepositCarcass(C, CarcassFraction);
	}
	else if (Fertility.IsValidIndex(C.Cell))
	{
		// Without carcasses, corpses feed the soil at once.
		Fertility[C.Cell] = FMath::Min(1.f, Fertility[C.Cell] + Config->CorpseFertility);
	}
	if (Species.IsValidIndex(C.SpeciesId) && Species[C.SpeciesId].DeathsByCause.IsValidIndex(Cause))
	{
		++Species[C.SpeciesId].DeathsByCause[Cause];
	}
	if (Species.IsValidIndex(C.SpeciesId) && Species[C.SpeciesId].SelectionTally.Deaths.IsValidIndex(Cause))
	{
		++Species[C.SpeciesId].SelectionTally.Deaths[Cause];
	}
	if (Species.IsValidIndex(C.SpeciesId))
	{
		Species[C.SpeciesId].LastDeathCell = C.Cell;
		// Victims of a power being applied (one event for all of them).
		if (EventCause.bActive)
		{
			if (!EventCause.Victims.IsValidIndex(C.SpeciesId))
			{
				EventCause.Victims.SetNumZeroed(C.SpeciesId + 1);
			}
			++EventCause.Victims[C.SpeciesId];
		}
	}

	FEvoDeathRecord& Record = PendingDeaths.AddDefaulted_GetRef();
	Record.CreatureId = C.Id;
	Record.SpeciesId = C.SpeciesId;
	Record.Archetype = C.Archetype;
	Record.Cell = C.Cell;
	Record.TargetCell = C.TargetCell;
	Record.FacingCell = C.FacingCell;
	Record.MoveProgress = C.MoveProgress;
	Record.GrowthRatio = FMath::Clamp(C.Age / FMath::Max(C.Phenotype.MaturityAge, 0.1f), 0.f, 1.f);
	Record.Genome = C.Genome;
	Record.Cause = C.DeathCause;
	Record.bGliding = C.State == EEvoCreatureState::Gliding;
	Record.Layer = C.Layer;
	Record.TargetLayer = C.TargetLayer;

	// The renderer may not be listening (background level): keep the queue bounded.
	if (PendingDeaths.Num() > 512)
	{
		PendingDeaths.RemoveAt(0, PendingDeaths.Num() - 512);
	}
}

void UEvoSimulationSubsystem::RemoveDeadCreatures()
{
	const EvoCreaturesPrivate::FPartCycles Part(StepProfile, EEvoCreaturePart::Removal);
	// Closing the gaps moves every animal born after the first dead one: only when there is a gap.
	if (!bDeadToRemove) { return; }
	bDeadToRemove = false;
	Creatures.RemoveAll([](const FEvoCreature& C) { return !C.bAlive; });
}

// The parts of an animal's step, then the loop that chains them. Each has one caller, in this file: they are inlined there,
// because a call per part and per animal costs a few percent of the step.

FORCEINLINE void UEvoSimulationSubsystem::AgeCreature(FEvoCreature& C, float Dt)
{
	if (Colonies.IsValidIndex(C.Ecology.Colony))
	{
		auto& Group = Colonies[C.Ecology.Colony];
		Group.Lived += Dt;
		Group.TemperatureSeconds += Dt * Temperature[C.Cell];
		Group.HumiditySeconds += Dt * Humidity[C.Cell];
	}
	const bool bJuvenile = C.Age < C.Phenotype.MaturityAge;
	C.Age += Dt;
	if (bJuvenile && C.Age >= C.Phenotype.MaturityAge) { C.Ecology.MaturityTemperature = Temperature[C.Cell]; }
	C.ReproCooldown -= Dt;
	C.HuntTimer -= Dt;
	C.FeedTimer -= Dt;
	C.MealFood = -1;
}

FORCEINLINE bool UEvoSimulationSubsystem::KeepInHabitat(FEvoCreature& C)
{
	// A young held by its parent (phase 7D-2): let go of if the parent no longer holds it.
	if (C.CarrierId != INDEX_NONE)
	{
		const int32 CarrierIndex = FindCreatureIndex(C.CarrierId);
		const bool bHeld = CarrierIndex != INDEX_NONE && Creatures[CarrierIndex].bAlive && Creatures[CarrierIndex].Action.Kind == EEvoActionKind::Young
			&& Creatures[CarrierIndex].Action.Target == C.Id && Creatures[CarrierIndex].Cell == C.Cell;
		if (!bHeld) { C.CarrierId = INDEX_NONE; }
	}
	// Habitat lost to a power, depleted cover, or an offspring lacking the parental adaptation (a young held up a tree
	// stays in its parent's arms).
	if (C.CarrierId != INDEX_NONE || CanOccupy(C, C.Cell, C.Layer) || C.State == EEvoCreatureState::Gliding) { return true; }
	if (IsWalkable(C.Cell)) { SetCreatureLayer(C, EvoCreaturesPrivate::GroundLayer); }
	else if (CanOccupy(C, C.Cell, static_cast<uint8>(EEvoHabitatLayer::Water)))
	{
		SetCreatureLayer(C, static_cast<uint8>(EEvoHabitatLayer::Water));
	}
	else
	{
		int32 Escape = INDEX_NONE;
		for (int32 Neighbor : Grid->GetNeighbors(C.Cell))
		{
			if (IsWalkable(Neighbor)) { Escape = Neighbor; break; }
		}
		if (Escape == INDEX_NONE)
		{
			KillCreature(C, EEvoDeathCause::Catastrophe);
			return false;
		}
		RelocateCreature(C, Escape, EvoCreaturesPrivate::GroundLayer);
	}
	C.TargetCell = INDEX_NONE;
	C.MoveProgress = 0.f;
	return true;
}

FORCEINLINE bool UEvoSimulationSubsystem::FeelEnvironment(FEvoCreature& C, FLivingStep& Step)
{
	const FEvoHabitat* Home = Habitat(C.Layer);
	if (Home) { ObserveAbility(C, Home->Requires); }
	if (IsNight(C.Cell)) { ObserveAbility(C, EEvoAdaptation::NightVision); }
	ObserveAbility(C, EEvoAdaptation::Shell);

	const float Drain = C.Ecology.Parasite > 0.f && C.Ecology.ParasiteHost == C.SpeciesId
		? Config->Health.ParasiteDrain * (1.f - C.Phenotype.Resistance) : 0.f;
	Species[C.SpeciesId].Ecology.Drained += Drain * Step.Dt * Step.BurnScale;
	Step.Basal = C.Phenotype.BaseBurn * (Home ? Home->BurnScale : 1.f) + Drain;
	// Upkeep of the regulation of the body's heat (phase 7E-2, set before the first decision of the step).
	Step.Burn = Step.Basal + Step.Here->EnvironmentBurn + C.ThermalUpkeep;

	if (C.Ecology.Fever > 0.f)
	{
		C.Health -= Config->Health.Severity * (1.f - C.Phenotype.Resistance) * Step.Dt;
		if (C.Health <= 0.f)
		{
			KillCreature(C, EEvoDeathCause::Disease);
			return false;
		}
	}
	if (Step.Here->Damage > 0.f || C.Ecology.Fever > 0.f)
	{
		C.Health -= Step.Here->Damage * Step.Dt;
	}
	else
	{
		C.Health = FMath::Min(1.f, C.Health + Step.Tuning.HealthRegenPerSecond * Step.Dt);
	}
	return true;
}

FORCEINLINE void UEvoSimulationSubsystem::UseLimbs(FEvoCreature& C, FLivingStep& Step)
{
	// Free limbs (phase 7D-2): the limb reaching or closing, what it holds, and its weight (nothing for an empty hand).
	if (!C.Action.IsBusy()) { return; }
	UpdateAction(C, Step.Dt);
	Step.Load = GetLoadShare(C);
	if (Step.Load > 0.f)
	{
		const float Effort = Config->CarryBurn * Step.Load * C.Phenotype.BaseBurn;
		Step.MovementBurn += Effort;
		Step.Burn += Effort;
	}
}

FORCEINLINE void UEvoSimulationSubsystem::AdvanceMove(FEvoCreature& C, FLivingStep& Step)
{
	const EvoCreaturesPrivate::FPartCycles Part(StepProfile, EEvoCreaturePart::Moves);
	const bool bGliding = C.State == EEvoCreatureState::Gliding;
	C.State = bGliding ? EEvoCreatureState::Gliding : EEvoCreatureState::Walking;
	// Soft ground costs more to walk on; a body slowed by the cold spends less (phase 7E-2).
	const float Footing = !bGliding && C.Layer == EvoCreaturesPrivate::GroundLayer && C.TargetLayer == EvoCreaturesPrivate::GroundLayer && C.TargetCell != C.Cell ? GetWalkBurn(C.Cell) : 1.f;
	const float MoveBurn = C.Phenotype.MoveBurn * (bGliding ? Config->GlideBurnScale : Footing * C.Activity);
	Step.MovementBurn += MoveBurn;
	Step.Burn += MoveBurn;
	C.MoveProgress += Step.Load > 0.f ? GetCreatureMoveRate(C) * (1.f - Config->CarrySlow * Step.Load) * Step.Dt : GetCreatureMoveRate(C) * Step.Dt;
	if (C.MoveProgress < 1.f) { return; }

	const int32 Departure = C.Cell;
	if (C.TargetCell == C.Cell)
	{
		// Up or down the trunk (the trees may have gone meanwhile).
		if (CanOccupy(C, C.Cell, C.TargetLayer)) { SetCreatureLayer(C, C.TargetLayer); }
	}
	else if (CanOccupy(C, C.TargetCell, C.TargetLayer))
	{
		// SetCreatureLayer resets TargetLayer: the landing layer goes by value. One path for every move, the young held
		// included (phase 7D-2).
		RelocateCreature(C, C.TargetCell, C.TargetLayer);
		// A walk on the ground is the first use of legs found again, or of an upright gait (observation only).
		if (C.Milestones && C.Layer == EvoCreaturesPrivate::GroundLayer) { ObserveMilestoneUse(C, EvoMilestones::RegainedLegs | EvoMilestones::Upright); }
	}
	C.TargetLayer = C.Layer;
	C.TargetCell = INDEX_NONE;
	C.MoveProgress = 0.f;
	C.ThinkTimer = 0.f;
	C.State = EEvoCreatureState::Idle;
	if (bGliding && C.Cell != Departure)
	{
		RecordGlide(C, Departure);
	}
}

FORCEINLINE int32 UEvoSimulationSubsystem::ChooseMeal(FEvoCreature& C, FEvoMeal& OutMeal) const
{
	int32 Food = INDEX_NONE;
	auto Consider = [&](int32 Candidate, const FEvoMeal& Meal)
	{
		if (!Meal.bEaten || !(GetFoodStock(Candidate)[C.Cell] > Meal.Floor) || (Food != INDEX_NONE && !(Meal.Worth > OutMeal.Worth))) { return; }
		Food = Candidate;
		OutMeal = Meal;
	};
	// The foods of its layer, where the body alone decides whatever the cell, then those its limbs pull out of another one
	// (tubers from the ground): one access rule for all of them, the same the choice of destination uses.
	const FEvoMeal* Meals = GetMeals(C);
	for (const int32 Candidate : GetLayerFoods(C.Layer)) { Consider(Candidate, Meals[Candidate]); }
	for (const int32 Candidate : GetExtractFoods(C.Layer))
	{
		// An empty stock is never above the floor: no need to know what the body would make of it.
		if (GetFoodStock(Candidate)[C.Cell] <= 0.f) { continue; }
		Consider(Candidate, EvaluateMeal(C.Phenotype, C.Archetype, Candidate, C.Cell, C.Layer));
	}
	return Food;
}

FORCEINLINE void UEvoSimulationSubsystem::EatInCell(FEvoCreature& C, FLivingStep& Step)
{
	// Each layer has its own foods (grass on the ground, fruit in the canopy, carcasses...) and its own competitors: the
	// creature eats the food its body digests best among those left in its cell. Food held in the hand is eaten first,
	// wherever it stands (phase 7D-2): no other meal this step.
	const EvoCreaturesPrivate::FPartCycles Part(StepProfile, EEvoCreaturePart::Meals);
	if (C.Action.Kind == EEvoActionKind::Food && EatFromHand(C, Step.Dt)) { return; }
	if (!(C.Energy < C.Phenotype.MaxEnergy * 0.98f)) { return; }
	FEvoMeal Meal;
	const int32 Food = ChooseMeal(C, Meal);
	Step.Food = Food;
	if (Food == INDEX_NONE) { return; }

	const float Dt = Step.Dt;
	const UEvoFoodResource* Resource = Foods[Food];
	float& CellFood = GetFoodLayer(Food)[C.Cell];
	float Dominance = 1.f;
	if (Resource->bPlantFood)
	{
		// Plant eaters of the layer share the food: big bodies push small ones away.
		const int32 Present = FMath::Max<int32>(1, GetLayerCount(C.Cell, C.Layer) - (C.Diet != EEvoDiet::Herbivore ? 0 : GetLayerPredators(C.Cell, C.Layer)));
		const float LayerMass = LayerMasses[C.Layer][C.Cell];
		const float MeanMass = LayerMass > 0.f ? LayerMass / Present : C.Phenotype.BodyMass;
		Dominance = Present > 1 ? FMath::Clamp(C.Phenotype.BodyMass / MeanMass, 0.35f, 1.6f) : 1.f;
		if (ZoneCompetition[C.Cell] != 1.f)
		{
			Dominance = FMath::Clamp(FMath::Lerp(1.f, Dominance, ZoneCompetition[C.Cell]), 0.35f, 1.6f);
		}
	}
	// Hands pick faster (or pull out slower) than the mouth alone; a body without them eats at its own rate.
	// A body slowed by the cold also eats slower (phase 7E-2).
	const float EatRate = (Meal.RateScale != 1.f ? C.Phenotype.EatRate * Meal.RateScale : C.Phenotype.EatRate) * C.Activity;
	const float Eaten = FMath::Min(CellFood - Meal.Floor * 0.5f, EatRate * Dominance * Dt);
	// Selection report: food eaten, and what body size won or lost compared with an even share.
	const float EvenShare = FMath::Min(CellFood - Meal.Floor * 0.5f, EatRate * Dt);
	if (Meal.Handling > 0.f)
	{
		// Grasping or pulling out costs effort while the meal lasts (counted with the activity of the body).
		const float Effort = Meal.Handling * C.Phenotype.BaseBurn;
		Step.MovementBurn += Effort;
		Step.Burn += Effort;
	}
	const double FoodValue = Step.Tuning.PlantEnergyValue * Meal.DietScale * (Resource->EnergyValue * Meal.Digestion);
	FEvoEcologyRecord& Record = Species[C.SpeciesId].Ecology;
	if (Resource->Source == EEvoFoodSource::Fruit)
	{
		C.Ecology.SeedOrigin = C.Cell;
		C.Ecology.SeedLife = 18.f;
	}
	if (Food == CarcassFood)
	{
		const float Share = HuntRemains[C.Cell] * Eaten / CellFood;
		HuntRemains[C.Cell] -= Share;
		Record.SharedRemains += Share * FoodValue;
	}
	if (Dominance < 1.f)
	{
		for (int32 K = CellListStart[C.Cell]; K < CellListStart[C.Cell + 1]; ++K)
		{
			const FEvoCreature& Rival = Creatures[CellListItems[K]];
			if (Rival.SpeciesId != C.SpeciesId && Rival.Cell == C.Cell && Rival.IsInHuntingReach(C.Layer)
				&& GetFoodValue(Rival.Phenotype, Rival.Archetype, Food) > 0.f)
			{
				Record.ContestedEnergy += (EvenShare - Eaten) * FoodValue;
				break;
			}
		}
	}
	CellFood -= Eaten;
	CarryLedger.StockEaten[Food] += Eaten;
	C.Energy += static_cast<float>(Eaten * FoodValue);
	// Picking with the hands is the first use of prehensile hands (observation only).
	if ((C.Milestones & EvoMilestones::PrehensileHands) && Meal.RateScale != 1.f) { ObserveMilestoneUse(C, EvoMilestones::PrehensileHands); }
	if (Species.IsValidIndex(C.SpeciesId))
	{
		FEvoSelectionTally& Tally = Species[C.SpeciesId].SelectionTally;
		Tally.FoodEnergy += Eaten * FoodValue;
		Tally.FruitEnergy += Resource->Source == EEvoFoodSource::Fruit ? Eaten * FoodValue : 0.0;
		Tally.FoodSources[Food] += Eaten * FoodValue;
		Tally.LastMealCell[Food] = C.Cell;
		Tally.Diet(Biome[C.Cell], Food) += static_cast<float>(Eaten * FoodValue);
		Tally.CompetitionEnergy += (Eaten - EvenShare) * FoodValue;
	}
	C.State = EEvoCreatureState::Eating;
	C.MealFood = static_cast<int8>(Food);
	if (Colonies.IsValidIndex(C.Ecology.Colony)) { Colonies[C.Ecology.Colony].Meals.FindOrAdd(Resource->Id) += Eaten * FoodValue; }
	HabitatMeasures.LayerMealSeconds[C.Layer] += Dt;
	HabitatMeasures.LayerMealEnergy[C.Layer] += Eaten * FoodValue;
	HabitatMeasures.BiomeEnergy[Biome[C.Cell]] += Eaten * FoodValue;
}

FORCEINLINE float UEvoSimulationSubsystem::GetHungerLevel(const FEvoCreature& C, const UEvoSpeciesArchetype& Archetype)
{
	return C.Phenotype.MaxEnergy * FMath::Min(1.f, Archetype.HungerThreshold + 0.25f * (C.Phenotype.Aggression - 0.5f));
}

FORCEINLINE void UEvoSimulationSubsystem::HuntIfHungry(const FLivingStep& Step)
{
	FEvoCreature& C = Creatures[Step.Index];
	if (C.Diet == EEvoDiet::Herbivore || !Step.Archetype) { return; }
	// A meal keeps the hunter busy for a while.
	if (C.FeedTimer > 0.f)
	{
		C.State = EEvoCreatureState::Eating;
		C.MealFood = -2;
	}
	else if (C.HuntTimer <= 0.f && C.Energy < GetHungerLevel(C, *Step.Archetype))
	{
		const EvoCreaturesPrivate::FPartCycles Part(StepProfile, EEvoCreaturePart::Hunting);
		TryHunt(Step.Index);
	}
}

FORCEINLINE void UEvoSimulationSubsystem::BreedIfReady(const FLivingStep& Step)
{
	const FEvoCreature& C = Creatures[Step.Index];
	// Winter asks for more reserve before breeding (phase 7E-2: 1 without seasons and in summer).
	const float Winter = 1.f + Config->Fields.Calendar.WinterBreeding * FMath::Max(0.f, -GetSeason(C.Cell));
	if (C.Age >= C.Phenotype.MaturityAge && C.ReproCooldown <= 0.f && C.Energy >= C.Phenotype.MaxEnergy * FMath::Min(0.99f, Step.Tuning.ReproEnergyThreshold * Winter) * GetBlessingFactor(C) * CapacityFactor && C.FeedTimer <= 0.f)
	{
		const EvoCreaturesPrivate::FPartCycles Part(StepProfile, EEvoCreaturePart::Breeding);
		TryReproduce(Step.Index);
	}
}

FORCEINLINE void UEvoSimulationSubsystem::ThinkIfDue(const FLivingStep& Step)
{
	FEvoCreature& C = Creatures[Step.Index];
	C.ThinkTimer -= Step.Dt;
	// A young held by its parent makes no move of its own (phase 7D-2).
	if (C.ThinkTimer > 0.f || C.FeedTimer > 0.f || C.CarrierId != INDEX_NONE) { return; }
	C.ThinkTimer = Step.Tuning.ThinkInterval * Rng.FRandRange(0.6f, 1.4f);
	const bool bUnharmed = Step.Here->Damage <= 0.f;
	const bool bThreatened = C.Diet == EEvoDiet::Herbivore && GetLayerPredators(C.Cell, C.Layer) > 0;
	const bool bSatisfied = C.State == EEvoCreatureState::Eating && C.Energy < C.Phenotype.MaxEnergy * 0.9f && bUnharmed && !bThreatened;
	// Fed hunters rest instead of roaming (big predators spend most of their time idle).
	const bool bResting = C.Diet == EEvoDiet::Carnivore && Step.Archetype && bUnharmed && C.Energy >= GetHungerLevel(C, *Step.Archetype) && Rng.FRand() < 0.85f;
	if (bSatisfied || bResting) { return; }
	const EvoCreaturesPrivate::FPartCycles Part(StepProfile, EEvoCreaturePart::Thinking);
	ChooseDestination(C);
	// Leaving with free limbs: one of its young, or a handful of what it was eating (nothing for other bodies).
	if (C.Phenotype.Body.CarryGrasp > 0.f) { ConsiderTaking(C, Step.Food); }
}

FORCEINLINE void UEvoSimulationSubsystem::SettleStep(const FLivingStep& Step)
{
	FEvoCreature& C = Creatures[Step.Index];
	if (!C.bAlive) { return; }
	const float Dt = Step.Dt;
	const float BurnScale = Step.BurnScale;
	C.Energy = FMath::Min(C.Energy - Step.Burn * BurnScale * Dt, C.Phenotype.MaxEnergy);
	HabitatMeasures.LayerSeconds[C.Layer] += Dt;
	HabitatMeasures.LayerBurn[C.Layer] += Step.Burn * BurnScale * Dt;
	HabitatMeasures.BiomeSeconds[Biome[C.Cell]] += Dt;

	// Selection report: time lived and where the energy and the health went (same terms as just applied).
	if (Species.IsValidIndex(C.SpeciesId))
	{
		const EvoCreaturesPrivate::FPartCycles Part(StepProfile, EEvoCreaturePart::Tallies);
		FEvoSelectionTally& Tally = Species[C.SpeciesId].SelectionTally;
		const double Scaled = static_cast<double>(BurnScale) * Dt;
		Tally.CreatureSeconds += Dt;
		Tally.LifespanSeconds += static_cast<double>(C.Phenotype.Lifespan) * Dt;
		Tally.BasalBurn += Step.Basal * Scaled;
		Tally.MoveBurn += Step.MovementBurn * Scaled;
		Tally.ThermalBurn += C.ThermalUpkeep * Scaled;
		if (TemperatureFactor != INDEX_NONE) { Tally.FactorBurn[TemperatureFactor] += C.ThermalUpkeep * Scaled; }
		const int32 NumFactors = FMath::Min(Factors.Num(), EvoMaxFactors);
		for (int32 F = 0; F < NumFactors; ++F)
		{
			Tally.FactorBurn[F] += Step.Here->FactorBurn[F] * Scaled;
			Tally.FactorDamage[F] += Step.Here->Damage > 0.f ? Step.Here->FactorDamage[F] * Dt : 0.0;
		}
	}

	if (C.Energy <= 0.f)
	{
		KillCreature(C, EEvoDeathCause::Starvation);
	}
	else if (C.Age >= C.Phenotype.Lifespan)
	{
		KillCreature(C, EEvoDeathCause::OldAge);
	}
	else if (C.Health <= 0.f)
	{
		KillCreature(C, Step.Here->WorstCause != INDEX_NONE ? Step.Here->WorstCause : EvoDeath::Fixed(EEvoDeathCause::Predation));
	}
}

void UEvoSimulationSubsystem::UpdateCreatures(float Dt)
{
	const float BurnScale = EvoCVars::MetabolismScale.GetValueOnGameThread();
	const int32 NumAtStart = Creatures.Num();
	const bool bPrepared = PreparedStep == StepCount && Prepared.Num() >= NumAtStart;
	MealRules = ComputeMealRules();

	{
		const EvoCreaturesPrivate::FPartCycles Part(StepProfile, EEvoCreaturePart::Lists);
		RebuildCellLists();
	}
	if (bLandsDirty) { RefreshLands(); }
	// The sun of the step is set by UpdateFieldsBeforeDecisions (UpdateSun), the same function at the start and at loading.
	const int32 Second = FMath::Max(1, Config->StepsPerSecond);
	if (StepCount % Second == 0)
	{
		const EvoCreaturesPrivate::FPartCycles Part(StepProfile, EEvoCreaturePart::Ecology);
		UpdateEcology(Dt * Second);
		if (StepCount % (Second * FMath::Max(1, Config->MigrationSeconds)) == 0) { DetectMigrations(); }
	}

	// Newborns are appended during the loop: reserve so references stay valid within an iteration.
	Creatures.Reserve(NumAtStart * 3 + 16);

	// What the loop reads of the next animals is asked for while this one lives its step.
	auto LoadAhead = [this, NumAtStart](int32 Index)
	{
		if (Index >= NumAtStart) { return; }
		for (int32 Offset = 0; Offset < static_cast<int32>(sizeof(FEvoCreature)); Offset += PLATFORM_CACHE_LINE_SIZE) { FPlatformMisc::Prefetch(&Creatures[Index], Offset); }
	};
	for (int32 Index = 0; Index < NumAtStart; ++Index)
	{
		LoadAhead(Index + 2);
		FEvoCreature& C = Creatures[Index];
		if (!C.bAlive) { continue; }
		FLivingStep Step{ Index, Dt, GetTuning(C.Archetype), GetArchetype(C.Archetype), BurnScale };
		// Worked out ahead for the cell it stood in (PrepareCreatures).
		if (bPrepared) { Step.Here = &Prepared[Index].Here; }

		AgeCreature(C, Dt);
		if (!KeepInHabitat(C)) { continue; }
		if (!Step.Here || Prepared[Index].Cell != C.Cell)
		{
			EvaluateEnvironment(C.Phenotype, C.Cell, Step.Moved);
			Step.Here = &Step.Moved;
		}
		if (!FeelEnvironment(C, Step)) { continue; }
		UseLimbs(C, Step);
		if (C.TargetCell != INDEX_NONE && C.Action.IsReaching())
		{
			// The move waits for the hand to close.
			C.State = EEvoCreatureState::Idle;
		}
		else if (C.TargetCell != INDEX_NONE)
		{
			AdvanceMove(C, Step);
		}
		else
		{
			C.State = EEvoCreatureState::Idle;
			EatInCell(C, Step);
			HuntIfHungry(Step);
			BreedIfReady(Step);
			ThinkIfDue(Step);
		}
		SettleStep(Step);
	}
}

void UEvoSimulationSubsystem::TryHunt(int32 HunterIndex)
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
		if (Animal.Layer != EvoCreaturesPrivate::GroundLayer || !Biomass.IsValidIndex(Animal.Cell)) { return 0.f; }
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

void UEvoSimulationSubsystem::Flee(FEvoCreature& Prey, int32 FromCell)
{
	Prey.Intention = EEvoIntention::Flee;
	// Food in the hand is dropped to run (a young held is kept); a grasp under way is given up (phase 7D-2).
	if (Prey.Action.Kind == EEvoActionKind::Food || Prey.Action.IsReaching()) { DropLoad(Prey); }
	if (Prey.TargetCell != INDEX_NONE)
	{
		return;
	}
	// Up a tree: hunters that cannot climb lose it.
	if (Prey.Layer == EvoCreaturesPrivate::GroundLayer && CanClimb(Prey.Phenotype) && HasCanopy(Prey.Cell))
	{
		StartMove(Prey, Prey.Cell, EvoCreaturesPrivate::CanopyLayer);
		return;
	}
	// Take off immediately after a failed attack if there is a safe landing.
	if (Prey.Layer == EvoCreaturesPrivate::CanopyLayer && CanLaunchGlide(Prey))
	{
		for (uint8 Layer : { EvoCreaturesPrivate::CanopyLayer, EvoCreaturesPrivate::GroundLayer })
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

void UEvoSimulationSubsystem::ChooseDestination(FEvoCreature& C)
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
		if (I == EvoCreaturesPrivate::CanopyLayer && !CanClimb(C.Phenotype)) { continue; }
		if (H ? (HasAbility(C, H->Requires) && C.Phenotype.BodyMass <= H->MaxMass) : I <= EvoCreaturesPrivate::CanopyLayer) { Options.Add(I); }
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
	if (BestLayer > EvoCreaturesPrivate::CanopyLayer || Layer > EvoCreaturesPrivate::CanopyLayer)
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
	if (Layer == EvoCreaturesPrivate::CanopyLayer)
	{
		if (BestLayer == EvoCreaturesPrivate::CanopyLayer && HasCanopy(Step))
		{
			StartMove(C, Step, EvoCreaturesPrivate::CanopyLayer);
		}
		else if (CanLaunchGlide(C) && CanLandGlide(C, Step, EvoCreaturesPrivate::GroundLayer))
		{
			StartMove(C, Step, EvoCreaturesPrivate::GroundLayer);
		}
		else
		{
			StartMove(C, C.Cell, EvoCreaturesPrivate::GroundLayer);
		}
	}
	else
	{
		StartMove(C, Step, EvoCreaturesPrivate::GroundLayer);
	}
}

bool UEvoSimulationSubsystem::Compatible(const FEvoCreature& A, const FEvoCreature& B) const
{
	return A.Id != B.Id && A.SpeciesId == B.SpeciesId
		&& FMath::Abs(A.Phenotype.Sociability - B.Phenotype.Sociability) <= Config->MateTemperamentGap
		&& GenomeDistance(A.Genome, B.Genome) <= Config->MateDistance;
}

const FEvoCreature* UEvoSimulationSubsystem::FindMate(const FEvoCreature& Parent) const
{
	// Both adults can carry litters. Only the gestating parent pays for and times this litter.
	const FEvoCreature* Mate = nullptr;
	float Best = MAX_flt;
	auto Consider = [&](int32 Cell)
	{
		for (int32 K = CellListStart[Cell]; K < CellListStart[Cell + 1]; ++K)
		{
			const FEvoCreature& Peer = Creatures[CellListItems[K]];
			if (Peer.Cell != Cell || !Peer.IsInHuntingReach(Parent.Layer) || Peer.Age < Peer.Phenotype.MaturityAge
				|| !Compatible(Parent, Peer)) { continue; }
			const float Gap = FMath::Abs(Peer.Phenotype.Sociability - Parent.Phenotype.Sociability);
			if (Gap < Best)
			{
				Best = Gap;
				Mate = &Peer;
			}
		}
	};
	Consider(Parent.Cell);
	if (!Mate)
	{
		for (int32 Cell : Grid->GetNeighbors(Parent.Cell)) { Consider(Cell); }
	}
	return Mate;
}

void UEvoSimulationSubsystem::TryReproduce(int32 ParentIndex)
{
	if (Creatures.Num() >= Config->MaxCreatures)
	{
		return;
	}

	FEvoCreature& Parent = Creatures[ParentIndex];
	const int32 ArchetypeIndex = Parent.Archetype;
	const FEvoCreatureTuning& T = GetTuning(ArchetypeIndex);

	// Carrying capacity (per layer: the canopy adds room): a crowded cell pushes the birth to a quieter
	// neighbour, or prevents it. Young are born in their parent's layer.
	const uint8 BirthLayer = Parent.Layer;
	int32 BirthCell = Parent.Cell;
	if (GetLayerCount(BirthCell, BirthLayer) >= T.MaxCreaturesPerCell)
	{
		BirthCell = INDEX_NONE;
		for (const int32 Neighbor : Grid->GetNeighbors(Parent.Cell))
		{
			if (IsLayerOpen(Neighbor, BirthLayer) && GetLayerCount(Neighbor, BirthLayer) < T.MaxCreaturesPerCell)
			{
				BirthCell = Neighbor;
				break;
			}
		}
		if (BirthCell == INDEX_NONE)
		{
			Parent.ReproCooldown = Parent.Phenotype.ReproCooldown * 0.5f;
			if (Species.IsValidIndex(Parent.SpeciesId))
			{
				++Species[Parent.SpeciesId].SelectionTally.BlockedReproductions;
			}
			return;
		}
	}

	// Facultative parthenogenesis keeps a lone colonist fertile.
	const FEvoCreature* Mate = FindMate(Parent);
	const int32 OtherId = Mate ? Mate->Id : INDEX_NONE;
	// Islands: parents born on different land masses (one crossed the sea or a new land bridge).
	const bool bIslandMating = Mate && Parent.Ecology.BirthLand != INDEX_NONE && Mate->Ecology.BirthLand != INDEX_NONE && Parent.Ecology.BirthLand != Mate->Ecology.BirthLand;
	TArray<float, TInlineAllocator<4>> MutationDistances;
	const float MutationScale = EvoCVars::MutationScale.GetValueOnGameThread() * (1.f + (MutationBoost.IsValidIndex(Parent.Cell) ? MutationBoost[Parent.Cell] : 0.f));

	// Litter: more offspring share a slightly bigger budget, each starts weaker (r / K trade-off). Birth cost grows slower than body mass: small species do
	// not get offspring for free.
	auto MassOf = [&](const FEvoGenome& Genome) { return FMath::Lerp(T.MinBodyMass, T.MaxBodyMass, GenomeConfig->GetBodySize(Genome)); };
	auto BudgetOf = [&T](float MeanMass, int32 Count) { return T.EnergyPerMass * FMath::Sqrt(MeanMass) * T.BirthEnergyFraction * (1.f + 0.35f * (Count - 1)); };
	const float Efficiency = FMath::Max(T.ReproEfficiency, 0.1f);
	// How many it can afford is judged on what such parents give birth to, before anything is drawn. A litter drawn, found too heavy and drawn again until it is
	// light enough would choose the mutations before they are born.
	const float ExpectedMass = 0.5f * (MassOf(Parent.Genome) + MassOf(Mate ? Mate->Genome : Parent.Genome));
	int32 Litter = Parent.Phenotype.LitterSize;
	while (Litter > 0 && Parent.Energy - BudgetOf(ExpectedMass, Litter) / Efficiency < Parent.Phenotype.MaxEnergy * 0.15f) { --Litter; }
	if (Litter <= 0)
	{
		return;
	}
	TArray<FEvoGenome, TInlineAllocator<4>> Children;
	TArray<FEvoGeneOrigins, TInlineAllocator<4>> ChildOrigins;
	float MeanMass = 0.f;
	for (int32 K = 0; K < Litter; ++K)
	{
		FEvoGeneOrigins& Origins = ChildOrigins.AddDefaulted_GetRef();
		Origins.bKnown = true;
		const FEvoGenome Inherited = Mate ? GenomeConfig->Recombine(Parent.Genome, Mate->Genome, Rng, &Origins) : Parent.Genome;
		Children.Add(GenomeConfig->Mutate(Inherited, Rng, MutationScale, GeneLocks, ModuleLocks, BodyLocks));
		GenomeConfig->MarkMutations(Inherited, Children.Last(), Origins);
		MutationDistances.Add(GenomeDistance(Children.Last(), Inherited));
		MeanMass += MassOf(Children.Last()) / Litter;
	}
	// The young as they are: heavier than expected, they take more of the reserve that was left to their parent.
	const float Budget = BudgetOf(MeanMass, Litter);
	const float ChildEnergy = Budget / Litter;
	const float TotalCost = FMath::Min(Budget / Efficiency, Parent.Energy);
	ConceptionDiagnostics.Conceived += Litter;
	if (DevOnConception) { DevOnConception(Parent.Genome, Mate ? &Mate->Genome : nullptr, Children); }

	// Traits opened by research: did a parent already carry them (handed down), or do they appear now?
	TBitArray<> ParentCarries(false, Research.Traits.Num());
	for (int32 Index = 0; Index < Research.Traits.Num(); ++Index)
	{
		ParentCarries[Index] = CarriesTrait(Parent.Genome, Research.Traits[Index].Trait) || (Mate && CarriesTrait(Mate->Genome, Research.Traits[Index].Trait));
	}
	Parent.Energy -= TotalCost;
	if (Species.IsValidIndex(Parent.SpeciesId))
	{
		FEvoSelectionTally& Tally = Species[Parent.SpeciesId].SelectionTally;
		++Tally.Reproductions;
		Tally.ReproductionCost += TotalCost;
	}
	Parent.ReproCooldown = Parent.Phenotype.ReproCooldown;
	// Offspring are counted once inserted (some may not develop, or find no room): indices survive the array growing.
	const int32 MateIndex = Mate ? static_cast<int32>(Mate - Creatures.GetData()) : INDEX_NONE;
	if (bIslandMating && Species.IsValidIndex(Parent.SpeciesId))
	{
		++Species[Parent.SpeciesId].Ecology.IslandMatings;
	}
	const int32 ParentId = Parent.Id;
	const int32 Colony = Parent.Ecology.Colony;
	const int32 SpeciesId = Parent.SpeciesId;
	const int32 Generation = (Mate ? FMath::Max(Mate->Generation, Parent.Generation) : Parent.Generation) + 1;
	const int32 ParentCell = Parent.Cell;
	uint8 ParentModules[EvoMaxModules];
	FMemory::Memcpy(ParentModules, Parent.Genome.Modules, sizeof(ParentModules));
	// Body forms the parents show: a young showing one too may have got it from them (milestones, observation only).
	const uint8 ParentForms = Parent.Milestones | (Mate ? Mate->Milestones : 0);

	// Parent reference is invalid after AddCreature (array growth).
	int32 Inserted = 0;
	if (Species.IsValidIndex(SpeciesId)) { Species[SpeciesId].SelectionTally.Conceptions += Children.Num(); }
	for (int32 K = 0; K < Children.Num(); ++K)
	{
		if (Creatures.Num() >= Config->MaxCreatures)
		{
			ConceptionDiagnostics.OverCeiling += Children.Num() - K;
			break;
		}
		// Development first, whatever the room: a body that cannot live is not born. The parent has paid already; no
		// carcass, no occupant, the failure counts under its own cause (decision 3 of phase 7).
		const FEvoPhenotype ChildPhenotype = ComputePhenotype(Children[K], ArchetypeIndex);
		if (!GenomeConfig->IsViable(ChildPhenotype))
		{
			++ConceptionDiagnostics.NotViable;
			if (Species.IsValidIndex(SpeciesId))
			{
				FEvoSpecies& S = Species[SpeciesId];
				if (S.DeathsByCause.IsValidIndex(EvoDeath::Development())) { ++S.DeathsByCause[EvoDeath::Development()]; }
				if (S.SelectionTally.Deaths.IsValidIndex(EvoDeath::Development())) { ++S.SelectionTally.Deaths[EvoDeath::Development()]; }
			}
			continue;
		}
		int32 Cell = BirthCell;
		if (K > 0 && GetLayerCount(Cell, BirthLayer) >= T.MaxCreaturesPerCell)
		{
			const TConstArrayView<int32> Neighbors = Grid->GetNeighbors(ParentCell);
			const int32 Candidate = Neighbors[Rng.RandRange(0, Neighbors.Num() - 1)];
			if (!IsLayerOpen(Candidate, BirthLayer) || GetLayerCount(Candidate, BirthLayer) >= T.MaxCreaturesPerCell)
			{
				++ConceptionDiagnostics.NoRoom;
				continue;
			}
			Cell = Candidate;
		}
		const int32 ChildIndex = AddCreature(SpeciesId, Children[K], Cell, Generation, FMath::Min(1.f, ChildEnergy / FMath::Max(ChildPhenotype.MaxEnergy, 1.f)), ParentId, MutationDistances[K], BirthLayer, &ChildPhenotype);
		++Inserted;
		Creatures[ChildIndex].OtherParentId = OtherId;
		Creatures[ChildIndex].Origins = ChildOrigins[K];
		RememberBirth(Creatures[ChildIndex]);
		if (Creatures[ChildIndex].Milestones) { ObserveBirthMilestones(Creatures[ChildIndex], ParentForms); }
		Creatures[ChildIndex].Ecology.Colony = Colony;
		if (Colonies.IsValidIndex(Colony)) { ++Colonies[Colony].Births; }
		if (!Research.Traits.IsEmpty()) { TrackBirth(Creatures[ChildIndex], ParentCarries); }
		if (Species.IsValidIndex(SpeciesId))
		{
			++Species[SpeciesId].SelectionTally.Births;
		}

		// First individual of the lineage with a new module level: a key moment of the species.
		if (Species.IsValidIndex(SpeciesId))
		{
			FEvoSpecies& S = Species[SpeciesId];
			for (int32 Module = 0; Module < S.SeenModuleLevels.Num(); ++Module)
			{
				const int32 ModuleLevel = Children[K].GetModule(Module);
				const int32 Bit = 1 << FMath::Clamp(ModuleLevel, 0, 30);
				if ((S.SeenModuleLevels[Module] & Bit) == 0)
				{
					S.SeenModuleLevels[Module] |= Bit;
					AddLineageEvent(S, EEvoLineageEventType::NewTrait, INDEX_NONE, Creatures[ChildIndex].Id, ModuleLevel, GenomeConfig->Modules[Module].Id);
					RecordNewTraitEvent(S, Module, ParentModules[Module], ModuleLevel, Cell);
				}
			}
		}
	}
	ConceptionDiagnostics.Born += Inserted;
	Creatures[ParentIndex].Offspring += Inserted;
	if (Creatures.IsValidIndex(MateIndex)) { Creatures[MateIndex].Offspring += Inserted; }
	if (bIslandMating && Species.IsValidIndex(SpeciesId)) { Species[SpeciesId].Ecology.IslandOffspring += Inserted; }
}
