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
};

/** A value on a spring. */
struct FEvoSpring
{
	float Value = 0.f;
	float Rate = 0.f;

	void Set(float To) { Value = To; Rate = 0.f; }
};

/** The springs of one animal, kept by the renderer. Every animal has them: small, and at rest most of the time. */
struct FEvoMotionState
{
	FEvoSpring Walk, Eat, Swim, Alert, Reach, Hold, Wrestle;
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
	/** On the path of a move between layers, which already eases its steps and its float: taken as they come. */
	bool bOnPath = false;
	/** Seen again after a jump, or out of sight: everything at its place at once. */
	bool bSnap = false;
};

namespace EvoMotion
{
	/**
	 * Turns a heading towards the one the animal wants, around Up, with the weight of a body: it sets off and arrives gently, never faster than MaxRate
	 * (0: no limit). Rate: its speed, kept from frame to frame (radians per second). Returns the angle turned, OutToTurn what is left (radians, + to the right).
	 */
	EVOLUTION_API float Turn(FVector& Forward, const FVector& Wanted, const FVector& Up, float Seconds, float MaxRate, float DeltaTime, float& Rate, float& OutToTurn);

	/** Advances the springs of an animal by one frame: what its pose shows of each thing it does, and what the body keeps of its motion. */
	EVOLUTION_API void Advance(const FEvoMotionLook& Look, const FEvoMotionInput& In, FEvoMotionState& State, FEvoPoseAmounts& OutAmounts, FEvoBodySway& OutSway);
}
