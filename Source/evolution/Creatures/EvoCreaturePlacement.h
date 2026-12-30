// Evolution — where an animal stands on the planet that is drawn.

#pragma once

#include "CoreMinimal.h"

class AEvoPlanet;
struct FEvoCreature;
struct FEvoDeathRecord;
struct FEvoLayerMoveLook;
struct FEvoLayerMovePose;

/** The way an animal is making from one cell or layer to another, and how far it has got (0..1). */
struct FEvoCreatureWay
{
	int32 CreatureId = INDEX_NONE;
	int32 Cell = INDEX_NONE;
	int32 TargetCell = INDEX_NONE;
	/** Where it looks when it goes nowhere. */
	int32 FacingCell = INDEX_NONE;
	uint8 Layer = 0;
	uint8 TargetLayer = 0;
	bool bGliding = false;
	float Progress = 0.f;

	static FEvoCreatureWay Of(const FEvoCreature& Creature, float Progress);
	static FEvoCreatureWay Of(const FEvoDeathRecord& Record);
};

/** In the space of the planet. */
struct FEvoStance
{
	FVector Ground = FVector::ZeroVector;
	FVector Forward = FVector::ForwardVector;
	FVector Up = FVector::UpVector;
};

namespace EvoPlacement
{
	/** Two directions along the ground. */
	void MakeTangentBasis(const FVector& Up, FVector& OutFirst, FVector& OutSecond);
}

/** Where the cells and the layers of the simulation are on the relief, in the trees and in the water that are drawn. Only reads the planet (any thread). */
struct FEvoCreaturePlacement
{
	const AEvoPlanet* Planet = nullptr;
	/** Between the centres of two neighbouring cells (world units). */
	float Spacing = 100.f;
	/** Distance from the centre of a cell where animals stand, height of the crowns (both relative to the spacing), radius of the trunks (relative to the tree). */
	float Scatter = 0.36f;
	float CanopyHeight = 0.26f;
	float TrunkRadiusRatio = 0.045f;

	/** Its own place in a cell: always the same one, so that groups do not overlap. */
	FVector FindPlace(int32 Cell, uint8 Layer, int32 CreatureId) const;
	FEvoStance FindStance(const FEvoCreatureWay& Way) const;

	/** Where a body changing layer is drawn (up a trunk, into a burrow, the air or the sea); false for a plain walk. Size: FEvoCreatureLook::MeasureForMoves. */
	bool SolveLayerMove(const FEvoCreature& Creature, float Progress, const FVector& Heading, const FVector& Size, const FEvoLayerMoveLook* Look, FEvoLayerMovePose& Out) const;
};
