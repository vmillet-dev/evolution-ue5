// Evolution — an animal framed for a scene of the interface: a birth, the end of a challenge.

#pragma once

#include "CoreMinimal.h"

class AEvoPlayerController;

/**
 * The camera comes close and turns around the animal until it is seen whole, from its front, at the place kept for it on the screen, and from the side where no other hides it.
 * Trees step aside (UEvoVegetationComponent) and the light can be held (UEvoPhotoSubsystem). The simulation never knows.
 */
struct EVOLUTION_API FEvoScene
{
	enum class ELight : uint8
	{
		/** The hour it is there; in the dark, a little daylight for it. */
		Hour,
		Day,
		/** Low, from its side. */
		Evening
	};

	/** Part of the screen it takes from nose to tail, and from its feet to the top of its head. */
	float Width = 0.5f;
	float Height = 0.58f;
	/** Where the middle of it stands on the screen (0 to 1, right and down). */
	FVector2D Stand = FVector2D(0.57, 0.4);
	ELight Light = ELight::Hour;

	/** Asks the camera to be there; again while it is on its way, since the animal may turn. bFirst: chooses the side, sets the light. False: nobody to look at. */
	bool Look(const AEvoPlayerController& Player, int32 Creature, bool bFirst = false);
	/** The camera is free again, the light goes back to its course. */
	static void End(const AEvoPlayerController& Player);

private:
	/** It looks to the right of the screen (1) or to the left (-1), and how much towards us (0: from the side). */
	double Flank = 1.;
	double Facing = 0.5;
};
