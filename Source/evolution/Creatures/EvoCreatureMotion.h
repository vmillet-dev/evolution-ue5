// Evolution — what a body keeps of its motion from one frame to the next: it eases into what it does, its head turns first and its tail last.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoCreatureSkeleton.h"
#include "Creatures/EvoCreatureVisualSet.h"

/** How much an animal is doing each thing (0..1). */
struct FEvoPoseAmounts
{
	float Walk = 0.f;
	float Eat = 0.f;
	float Swim = 0.f;
	float Alert = 0.f;
	float Reach = 0.f;
	float Hold = 0.f;
	float Wrestle = 0.f;
	/** Holding on to a trunk. */
	float Climb = 0.f;
};

/** Where a body is drawn: behind the place the simulation gives it, as something heavy follows. */
struct FEvoCarriage
{
	/** The place it followed last frame, and the speed it is drawn at (world units per second of its own time). */
	FVector Followed = FVector::ZeroVector;
	FVector Rate = FVector::ZeroVector;
};

/** The way a body is drawn to stand on a path between layers, and until it stands again by itself. */
struct FEvoBearing
{
	/** Its heading and its up, and the ones it had to take, last frame. */
	FVector Forward = FVector::ForwardVector;
	FVector Up = FVector::UpVector;
	FVector WantedForward = FVector::ForwardVector;
	FVector WantedUp = FVector::UpVector;
	/** How fast it turns (rotation vector, radians per second). */
	FVector Rate = FVector::ZeroVector;
	bool bFollows = false;
};

/** The springs of one animal, kept by the renderer. Every animal has them: small, and at rest most of the time. */
struct FEvoMotionState
{
	FEvoSpring Walk, Eat, Swim, Alert, Reach, Hold, Wrestle, Climb;
	/** Yaw of the head ahead of the body and of the tail behind it (radians, + to the right). */
	FEvoSpring Head, Tail;
	/** Set once the animal has been seen: a body just met is already doing what it does. */
	bool bSeen = false;
};

struct FEvoMotionInput
{
	/** What the animal is doing now, as the simulation says it: nothing in between. */
	FEvoPoseAmounts Now;
	/** Turn of the body since the last frame, and how far it still has to turn (radians, + to the right). */
	float Turned = 0.f;
	float ToTurn = 0.f;
	/** Turn per step cycle (FEvoSkeletonInput::TurnPerCycle). */
	float TurnPerCycle = 0.f;
	/** Seconds of animation since the last frame. */
	float DeltaTime = 0.f;
	/** On the path of a move between layers, which already eases how it floats: taken as it comes. */
	bool bOnPath = false;
	/** Seen again after a jump, or out of sight: everything at its place at once. */
	bool bSnap = false;
};

namespace EvoMotion
{
	/**
	 * Takes a body from where it was drawn last frame towards the place the simulation gives it now: it sets off, rounds a corner and stops with its weight.
	 * bOnPath: the way is imposed (up a trunk, in the air) and followed closely, only what the body was behind is made up for. DeltaTime: of its own time.
	 */
	EVOLUTION_API FVector Carry(const FVector& Drawn, const FVector& Place, bool bOnPath, float Seconds, float DeltaTime, FEvoCarriage& Carriage);

	/**
	 * Forward and Up: the way a path between layers has a body stand, then the way it is drawn. It takes it as it goes when it stood another way, never faster than
	 * MaxRate (radians per second, 0: no limit), and keeps up with the path: it rears up, goes over the top and levels off with its weight. Nothing for a body
	 * that stands by itself, once it has done so.
	 */
	EVOLUTION_API void Stand(FVector& Forward, FVector& Up, bool bOnPath, float Seconds, float MaxRate, float DeltaTime, FEvoBearing& Bearing);

	/**
	 * Turns a heading towards the one the animal wants, around Up, with the weight of a body: it sets off and arrives gently, never faster than MaxRate
	 * (0: no limit), which it reaches gently too. Rate: its speed, kept from frame to frame (radians per second). Returns the angle turned, OutToTurn what is left
	 * (radians, + to the right).
	 */
	EVOLUTION_API float Turn(FVector& Forward, const FVector& Wanted, const FVector& Up, float Seconds, float MaxRate, float DeltaTime, float& Rate, float& OutToTurn);

	/** Advances the springs of an animal by one frame: what its pose shows of each thing it does, and what the body keeps of its motion. */
	EVOLUTION_API void Advance(const FEvoMotionLook& Look, const FEvoMotionInput& In, FEvoMotionState& State, FEvoPoseAmounts& OutAmounts, FEvoBodySway& OutSway);
}
