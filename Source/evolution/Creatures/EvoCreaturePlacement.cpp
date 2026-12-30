// Evolution — where an animal stands on the planet that is drawn.

#include "Creatures/EvoCreaturePlacement.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Creatures/EvoLayerMoves.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoVegetationComponent.h"
#include "Simulation/EvoCreatureTypes.h"
#include "Simulation/EvoHexGrid.h"

namespace EvoCreaturePlacementPrivate
{
	float Hash01(uint32 X)
	{
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return float(X & 0xFFFFFF) / float(0xFFFFFF);
	}
}

void EvoPlacement::MakeTangentBasis(const FVector& Up, FVector& OutFirst, FVector& OutSecond)
{
	const FVector Reference = FMath::Abs(Up.Z) < 0.99 ? FVector::UpVector : FVector::ForwardVector;
	OutFirst = FVector::CrossProduct(Reference, Up).GetSafeNormal();
	OutSecond = FVector::CrossProduct(Up, OutFirst);
}

FEvoCreatureWay FEvoCreatureWay::Of(const FEvoCreature& Creature, float Progress)
{
	return { Creature.Id, Creature.Cell, Creature.TargetCell, Creature.FacingCell, Creature.Layer, Creature.TargetLayer, Creature.State == EEvoCreatureState::Gliding, Progress };
}

FEvoCreatureWay FEvoCreatureWay::Of(const FEvoDeathRecord& Record)
{
	return { Record.CreatureId, Record.Cell, Record.TargetCell, Record.FacingCell, Record.Layer, Record.TargetLayer, Record.bGliding, Record.MoveProgress };
}

FVector FEvoCreaturePlacement::FindPlace(int32 Cell, uint8 Layer, int32 CreatureId) const
{
	using namespace EvoCreaturePlacementPrivate;
	const FVector Dir = FVector(Planet->GetGrid()->GetCellCenter(Cell));
	const bool bLandCell = Planet->GetAltitudes()[Cell] >= 0.f;
	const float WaterRadius = Planet->GetWaterRadius();

	FVector First, Second;
	EvoPlacement::MakeTangentBasis(Dir, First, Second);
	const float Angle = Hash01(uint32(CreatureId) * 2654435761u) * 2.f * PI;
	const float Distance = Scatter * Spacing * (0.25f + 0.75f * Hash01(uint32(CreatureId) * 40503u + 17u));
	FVector Offset = (First * FMath::Cos(Angle) + Second * FMath::Sin(Angle)) * Distance;
	// Stand on the rendered ground; on a land cell, step back towards the centre rather than into the sea.
	FVector GroundDir = (Dir * Planet->PlanetRadius + Offset).GetSafeNormal();
	float Radius = Planet->GetSurfaceRadius(GroundDir, Cell);
	for (int32 Try = 0; Try < 2 && bLandCell && Radius < WaterRadius; ++Try)
	{
		Offset *= 0.45f;
		GroundDir = (Dir * Planet->PlanetRadius + Offset).GetSafeNormal();
		Radius = Planet->GetSurfaceRadius(GroundDir, Cell);
	}
	if (bLandCell)
	{
		Radius = FMath::Max(Radius, WaterRadius);
	}
	const FVector Ground = GroundDir * Radius;
	switch (static_cast<EEvoHabitatLayer>(Layer))
	{
	case EEvoHabitatLayer::Canopy:
	{
		FVector Crown;
		const bool bCrown = Planet->GetVegetation() && Planet->GetVegetation()->FindNearestCrown(Cell, Ground, Crown);
		return bCrown ? Crown + Offset * 0.18f : Ground + Dir * (CanopyHeight * Spacing);
	}
	case EEvoHabitatLayer::Air: return Ground + Dir * (1.45f * CanopyHeight * Spacing);
	case EEvoHabitatLayer::Understory: return Ground + Dir * (0.08f * Spacing);
	case EEvoHabitatLayer::Burrow: return Ground - Dir * (0.04f * Spacing);
	case EEvoHabitatLayer::Seabed: return GroundDir * Planet->GetSurfaceRadius(GroundDir, Cell);
	case EEvoHabitatLayer::Water: return Ground.GetSafeNormal() * Planet->GetWaterRadius();
	default: return Ground;
	}
}

FEvoStance FEvoCreaturePlacement::FindStance(const FEvoCreatureWay& Way) const
{
	const FEvoHexGrid& Grid = *Planet->GetGrid();
	const FVector Start = FindPlace(Way.Cell, Way.Layer, Way.CreatureId);
	FEvoStance Out;
	FVector Forward;
	if (Grid.IsValidCell(Way.TargetCell) && Way.TargetCell != Way.Cell)
	{
		const FVector End = FindPlace(Way.TargetCell, Way.TargetLayer, Way.CreatureId);
		const FVector Middle = FMath::Lerp(Start, End, Way.Progress);
		const float Arc = Way.bGliding ? Spacing * 0.32f * Way.Progress * (1.f - Way.Progress) : 0.f;
		Out.Ground = Middle.GetSafeNormal() * (FMath::Lerp(Start.Size(), End.Size(), Way.Progress) + Arc);
		Forward = End - Start;
	}
	else
	{
		Out.Ground = Way.TargetCell == Way.Cell ? FMath::Lerp(Start, FindPlace(Way.Cell, Way.TargetLayer, Way.CreatureId), Way.Progress) : Start;
		const int32 Facing = Grid.IsValidCell(Way.FacingCell) ? Way.FacingCell : Grid.GetNeighbors(Way.Cell)[0];
		Forward = FVector(Grid.GetCellCenter(Facing)) - FVector(Grid.GetCellCenter(Way.Cell));
	}
	Out.Up = Out.Ground.GetSafeNormal();
	Out.Forward = (Forward - Out.Up * (Forward | Out.Up)).GetSafeNormal();
	if (Out.Forward.IsNearlyZero())
	{
		FVector Other;
		EvoPlacement::MakeTangentBasis(Out.Up, Out.Forward, Other);
	}
	return Out;
}

bool FEvoCreaturePlacement::SolveLayerMove(const FEvoCreature& Creature, float Progress, const FVector& Heading, const FVector& Size, const FEvoLayerMoveLook* Look, FEvoLayerMovePose& Out) const
{
	if (Creature.TargetCell == INDEX_NONE || !Planet->GetGrid()->IsValidCell(Creature.TargetCell) || !Planet->GetGrid()->IsValidCell(Creature.Cell))
	{
		return false;
	}
	FEvoLayerMoveInput Move;
	Move.Kind = EvoLayerMoves::Classify(Creature.Layer, Creature.TargetLayer, Creature.TargetCell == Creature.Cell, Creature.State == EEvoCreatureState::Gliding, Move.bReverse);
	if (Move.Kind == EEvoLayerMove::None)
	{
		return false;
	}
	Move.Progress = Progress;
	Move.Start = FindPlace(Creature.Cell, Creature.Layer, Creature.Id);
	Move.End = FindPlace(Creature.TargetCell, Creature.TargetLayer, Creature.Id);
	Move.Heading = Heading;
	Move.BodyLength = Size.X;
	Move.BodyHeight = Size.Y;
	Move.FrontReach = Size.Z;
	if (Look)
	{
		Move.Look = *Look;
	}
	if (Move.Kind == EEvoLayerMove::Climb)
	{
		// The tree drawn under the crown the animal sits in (or would sit in); without one, a trunk straight under it.
		const int32 TreeCell = Move.bReverse ? Creature.Cell : Creature.TargetCell;
		const FVector Crown = Move.bReverse ? Move.Start : Move.End;
		FVector Top = Crown, Base = Crown;
		if (!Planet->GetVegetation() || !Planet->GetVegetation()->FindNearestTree(TreeCell, Crown, Top, Base))
		{
			Top = Base = Crown;
		}
		const FVector BaseDir = Base.GetSafeNormal();
		Move.TreeBase = BaseDir * Planet->GetGroundOrWaterRadius(BaseDir, TreeCell);
		Move.TreeTop = Top;
		Move.TrunkRadius = TrunkRadiusRatio * FVector::Dist(Move.TreeTop, Move.TreeBase) / 0.89f;
	}
	EvoLayerMoves::Solve(Move, Out);
	return true;
}
