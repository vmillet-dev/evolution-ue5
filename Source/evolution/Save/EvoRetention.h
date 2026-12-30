// Evolution — which moments of a planet stay, and which leave to make room.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoPlanets.h"

/**
 * Rules on cards alone: no file is read nor removed here. The most recent moment never leaves, nor the last world of before a great change. Those that keep themselves
 * follow one another, the lightest go first.
 */
namespace EvoRetention
{
	/** Moments kept by themselves in turn, and in all, per planet. */
	inline constexpr int32 MaxTurning = 3;
	inline constexpr int32 MaxMoments = 8;
	/** Days a planet taken away can still be put back. */
	inline constexpr int32 TrashDays = 30;

	/** What a moment is worth when room must be made. */
	EVOLUTION_API int32 GetWeight(EEvoMomentKind Kind);
	/** Kept without anybody asking: the first to leave. */
	inline bool KeepsItself(const FEvoMomentCard& Moment) { return Moment.Weight <= 1; }

	/** Numbers of the moments that leave this planet now that its last one is written, in that order. */
	EVOLUTION_API TArray<int32> ChooseLeaving(const FEvoPlanetEntry& Planet);

	struct FPlace
	{
		uint32 Planet = 0;
		int32 Number = 0;
	};
	/**
	 * The oldest moments kept by themselves, of any planet, as long as another one remains there: as many as it takes, one at least. IsEnough: is there room once that many
	 * bytes are given back? Empty: all of them would not be enough, and nothing is lost for a moment that would be refused all the same.
	 */
	EVOLUTION_API TArray<FPlace> ChooseForRoom(TConstArrayView<FEvoPlanetEntry> Planets, TFunctionRef<bool(int64 FreedBytes)> IsEnough);
}
