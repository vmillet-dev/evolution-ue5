// Evolution — the pose of an animal, from what the simulation says it is doing.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoCreatureMotion.h"
#include "Creatures/EvoCreaturePlacement.h"
#include "Creatures/EvoCreatureSkeleton.h"
#include "Creatures/EvoLayerMoves.h"

class UEvoSimulation;
struct FEvoCreature;
struct FEvoCreatureLook;
struct FEvoDeathRecord;

/** Where a body stands this frame, what it does and how much of it (0..1). Read by the assembly of its pieces (EvoAssembly). */
struct FEvoCreaturePose
{
	FVector Ground = FVector::ZeroVector;
	FVector Up = FVector::UpVector;
	FVector Forward = FVector::ForwardVector;
	float WalkPhase = 0.f;
	float WalkAmount = 0.f;
	float GlideAmount = 0.f;
	/** Powered flight: wings of the body graph beat. */
	float FlyAmount = 0.f;
	float EatAmount = 0.f;
	/** Head raised by a sentinel after an attack. */
	float AlertAmount = 0.f;
	/** Floating at the water surface. */
	float SwimAmount = 0.f;
	/** Legs stretched in a leap between crowns, half width of the feet on a trunk, how much they hold on to it. */
	float LeapAmount = 0.f;
	float Grip = 0.f;
	float ClimbAmount = 1.f;
	/** Ground at the foot of a tree and its trunk, under a body changing layer; unset elsewhere. */
	FEvoLayerSupport Support;
	/** Wading or settling on the sea floor: the relief is the bottom, not the water surface. */
	bool bUnderWater = false;
	float Time = 0.f;
	float Growth = 1.f;
	float Fade = 1.f;
	int32 Id = 0;
	/** Cell the creature stands in (ground height of the skeleton's feet). */
	int32 Cell = INDEX_NONE;
	/** Near the camera: close beads, knees, feet and spine set on the relief. */
	bool bDetail = false;
	/** Contacts of this animal kept between frames, near the camera (null: its feet follow the step cycle only). */
	FEvoFootAnchors* Anchors = nullptr;
	float TurnPerCycle = 0.f;
	/** What the body keeps of its motion, and the seconds of animation since the last frame (0: paused, a still). */
	FEvoBodySway Sway;
	float DeltaTime = 0.f;
	/** Standing on the rendered ground (ground or seabed layer): feet follow its height. */
	bool bOnGround = false;
	/** Free limbs: reaching for a stock (up in the crowns or down to the ground), closing on it, holding a load (its size relative to the body, 0 for a young drawn by
	 *  itself), arms locked in a wrestle. */
	float ReachAmount = 0.f;
	float ReachHigh = 0.f;
	float GraspClose = 0.f;
	float HoldAmount = 0.f;
	float HeldSize = 0.f;
	float WrestleAmount = 0.f;
	/** Thermal response of the step (FEvoRegulationLook): regulation, cold and heat felt; unset for the dead. */
	bool bThermal = false;
	float Regulation = 0.5f;
	float Cold = 0.f;
	float Heat = 0.f;
};

/** Where the pieces of an animal are in the chunk of a frame (FEvoDrawChunk::Ranges, Stands), to find where each of them was (FEvoDrawChunks::Append). */
struct FEvoPieceTrace
{
	int32 Chunk = INDEX_NONE;
	int32 FirstRange = 0;
	int32 Stand = 0;
	uint32 Frame = 0;
};

/** What is remembered of an animal from one frame to the next, so that it is drawn without a jump. */
struct FEvoCreatureMemory
{
	FVector Forward = FVector::ForwardVector;
	/** The way it last had a reason to face: one that has arrived keeps to it. */
	FVector Facing = FVector::ForwardVector;
	/** Speed of its turn (radians per second), what it is drawn behind of, and the springs of its body. */
	float TurnRate = 0.f;
	FEvoCarriage Carriage;
	FEvoBearing Bearing;
	FEvoMotionState Motion;
	/** Half width of the last trunk it held on to, while it lets go. */
	float Grip = 0.f;
	FEvoPieceTrace Pieces;
	float WalkPhase = 0.f;
	/** Where the body was drawn last frame: step cycles follow the distance really shown. */
	FVector LastGround = FVector::ZeroVector;
	bool bHasLastGround = false;
	/** Has contacts kept (drawn in detail). */
	bool bAnchors = false;
	/** Heading change per step cycle, smoothed (feet land ahead in a turn). */
	float TurnPerCycle = 0.f;
	/** The move between layers under way (cells and layers; 0: none) and the heading it began with. */
	uint64 MoveKey = 0;
	FVector MoveHeading = FVector::ForwardVector;
	/** Length, height and front reach of the body (world units) for the path between layers. */
	FVector MoveBody = FVector(1.f, 0.5f, 0.5f);
	/** Last watch and last wrestle. */
	float AlertTime = -1000.f;
	float WrestleTime = -1000.f;
	/** Where its holding hand was drawn, and in which frame (a young held is drawn there). */
	FVector Held = FVector::ZeroVector;
	uint32 HeldFrame = 0;
	/** Last frame it was posed in (0: never). */
	uint32 Frame = 0;
};

/** What every pose of the frame reads. */
struct FEvoPoseFrame
{
	const UEvoSimulation* Simulation = nullptr;
	FEvoCreaturePlacement Placement;
	/** From 1 on. */
	uint32 Number = 0;
	float DeltaTime = 0.f;
	/** Share of the next step already gone, its length, and how many times faster than real time the animals move. */
	float Alpha = 0.f;
	float StepDt = 0.f;
	float AnimScale = 1.f;
	float RealTime = 0.f;
	/** Share of a turn made this frame. */
	float TurnAlpha = 1.f;
	/** Camera in the space of the planet; what stands beyond its horizon is not drawn. */
	FVector Camera = FVector::ZeroVector;
	FVector CameraDir = FVector::UpVector;
	float HorizonCos = -2.f;
	int32 FollowedId = INDEX_NONE;
	bool bRegulation = true;
	/** Springs between what the animals do (evo.EasedPoses), and the seconds they advance by: a paused game lets them come to rest. */
	bool bEased = true;
	float EaseDt = 0.f;
	/** Seconds of the planet gone by since the last frame: where a body is drawn follows its own time, whatever the speed of the game. */
	float PlanetDt = 0.f;

	bool IsAboveHorizon(const FVector& Ground) const { return (Ground.GetSafeNormal() | CameraDir) >= HorizonCos; }
};

/** What the game thread still has to do for an animal once it is posed. */
struct FEvoPoseNeeds
{
	bool bVisible = false;
	/** Near the camera, or followed: behaviour particles. */
	bool bNear = false;
	/** Contacts to forget, to keep. */
	bool bDropAnchors = false;
	bool bWantAnchors = false;
};

namespace EvoPoses
{
	/** How far the move of an animal has got, between two steps of the simulation. */
	float GetProgress(const UEvoSimulation& Simulation, const FEvoCreature& Creature, float StepDt, float Alpha);

	/** A living animal. Writes only its own memory, pose and needs (any thread). Carrier: the memory of who holds it (null: nobody), drawn before it this frame. */
	void Make(const FEvoPoseFrame& Frame, const FEvoCreature& Creature, const FEvoCreatureLook& Look, const FEvoCreatureMemory* Carrier, FEvoCreatureMemory& Memory,
		FEvoCreaturePose& Out, FEvoPoseNeeds& OutNeeds);

	/** One that has just died: it comes to rest where it stood, leaves what it was doing, shrinks and sinks. Gone: from 0 to 1. Memory: how it was drawn, which it goes on from. */
	void MakeGhost(const FEvoPoseFrame& Frame, const FEvoDeathRecord& Record, const FEvoCreatureLook& Look, float Gone, FEvoCreatureMemory& Memory, FEvoCreaturePose& Out);
}
