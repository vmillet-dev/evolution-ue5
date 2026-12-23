// Evolution — how it ended, in words: the last fall of the living, from its first cause to the last animal.

#pragma once

#include "CoreMinimal.h"

class UEvoSimulationSubsystem;
class UTexture2D;
struct FEvoMomentCard;

/** What was measured of the last fall. Read from the history and from the registry of lives, which are saved: a planet found again tells the same. */
struct FEvoFall
{
	/** The last animal, its species, and when it died. */
	int32 Animal = INDEX_NONE;
	int32 SpeciesId = INDEX_NONE;
	float End = 0.f;
	/** Where the last one died: its seasons are those of the story. */
	int32 Cell = INDEX_NONE;
	/** The last day they were still numerous, and how many. */
	float Start = 0.f;
	int32 High = 0;
	/** Since then. */
	int32 Deaths = 0;
	int32 Births = 0;
	TArray<int32> DeathsByCause;
	/** What took the most of them, age aside (INDEX_NONE: age, and too few young). */
	int32 Worst = INDEX_NONE;
	/** Event the simulation holds for the origin of it (INDEX_NONE: none), and when. */
	int32 Cause = INDEX_NONE;
	float CauseTime = -1.f;
	/** The last ones: how many, since when there were no more of them, and the young born among them. */
	int32 Last = 0;
	float LastSince = 0.f;
	int32 LastBirths = 0;
	bool IsValid() const { return SpeciesId != INDEX_NONE; }
};

/** One of the three images of it. */
struct FEvoFallStep
{
	FText Title;
	FText Line;
	/** Pictogram; none: the portrait of the species. */
	UTexture2D* Sign = nullptr;
	int32 SpeciesId = INDEX_NONE;
};

namespace EvoEndTell
{
	/** Nothing lives on this planet any more, and something did. */
	bool IsSilent(const UEvoSimulationSubsystem& Simulation);
	FEvoFall Read(const UEvoSimulationSubsystem& Simulation);

	/** "The last Solaebu was called Mira. Their story lasted 4 years." */
	FText Farewell(const UEvoSimulationSubsystem& Simulation, const FEvoFall& Fall);
	/** The first cause, what it did, the last ones. */
	TArray<FEvoFallStep> Steps(const UEvoSimulationSubsystem& Simulation, const FEvoFall& Fall);
	/** The last moment kept in this very game before it all began (null: none). */
	const FEvoMomentCard* FindBefore(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation, const FEvoFall& Fall);
	/** "Back to the autumn", in the seasons of a place. */
	FText BackTo(const UEvoSimulationSubsystem& Simulation, float Time, int32 Cell);
	/** Every pictogram these words may ask for: the style keeps them (EvoStyleBuilder). */
	EVOLUTION_API TArray<FName> GetSigns();
	/** "4 years", "3 seasons", "6 minutes". */
	FText Duration(const UEvoSimulationSubsystem& Simulation, float Seconds);
}
