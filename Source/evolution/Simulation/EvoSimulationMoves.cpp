// Evolution — how animals go from one place to another. Where to is decided in EvoSimulationDecisions.cpp.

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
	// The module, or wings of the body graph worth as many levels.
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
	// The wind behind a glide carries it a little uphill, against it the landing must be lower.
	const float Height = (TargetLayer == EvoGroundLayer ? Config->GlideHeight : 0.f) + Config->Fields.Wind.GlideWindHeight * GetWindAlong(C.Cell, Target);
	return Target != C.Cell && IsLayerOpen(Target, TargetLayer) && Altitude[Target] <= Altitude[C.Cell] + Height;
}

int32 UEvoSimulation::GetGlideModule(FName Module) const
{
	return GenomeConfig->Modules.IsValidIndex(GlideModule) && GenomeConfig->Modules[GlideModule].Id == Module ? GlideModule : GenomeConfig->FindModule(Module);
}

float UEvoSimulation::GetCreatureMoveRate(const FEvoCreature& C) const
{
	// A body slowed by the cold moves at its activity; a glide is carried by the air alone.
	const float Rate = GetBodyMoveRate(C);
	return C.State == EEvoCreatureState::Gliding ? Rate : Rate * C.Activity;
}

float UEvoSimulation::GetBodyMoveRate(const FEvoCreature& C) const
{
	// Membrane beyond what gliding needs: wider surfaces, faster glides and flights.
	float MembraneBonus = 1.f;
	if (const UEvoInnovationDefinition* Glide = Config->Gliding.Get())
	{
		// Wings of the body graph count in levels of the module: the wider of the two surfaces.
		const float Surface = FMath::Max(static_cast<float>(C.Genome.GetModule(GetGlideModule(Glide->RequiredModule))), C.Phenotype.Body.Lift);
		MembraneBonus += Config->MembraneSpeedBonus * FMath::Max(0.f, Surface - static_cast<float>(Glide->MinLevel));
	}
	// Wind along the path helps or hinders glides and flights.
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
	// Soft ground: sand, dunes, mud and snow slow a walk; limbs that touch the ground without bearing win part back.
	float Footing = GetWalkSpeed(C.Cell);
	if (Footing < 1.f && C.Phenotype.Body.Traction > 0.f)
	{
		Footing = 1.f - (1.f - Footing) * (1.f - FMath::Clamp(Config->Fields.Substrate.TractionGrip * C.Phenotype.Body.Traction, 0.f, 1.f));
	}
	return C.Phenotype.Speed * Slope * Footing * (bCoast ? 1.f + Config->FinCoastSpeedBonus * C.Phenotype.Fins : FinsOnLand);
}

int32 UEvoSimulation::GetViewRings(const FEvoCreature& C) const
{
	// The night shortens the view by a ring, thick fog by another one.
	const int32 Penalty = (IsNight(C.Cell) && !HasAbility(C, EEvoAdaptation::NightVision) ? 1 : 0)
		+ (WorldFields.Fog.IsValidIndex(C.Cell) && WorldFields.Fog[C.Cell] >= Config->Fields.Weather.FogBlind ? 1 : 0);
	return FMath::Max(1, C.Phenotype.VisionRings - Penalty);
}

void UEvoSimulation::StartMove(FEvoCreature& C, int32 Target, uint8 TargetLayer)
{
	// No glide with a young in the arms.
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
