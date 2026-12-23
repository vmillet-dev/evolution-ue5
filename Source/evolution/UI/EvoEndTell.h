// Evolution — how it ended, in words: the last fall of the living, from its first cause to the last animal; and how a challenge was decided.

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

/** One of the moments of a challenge, along its line. */
struct FEvoVerdictPoint
{
	enum class EKind : uint8 { Start, Worst, Peak, Turning, End };
	EKind Kind = EKind::Start;
	float Time = 0.f;
	int32 Alive = 0;
	FText Title;
	FText Line;
	UTexture2D* Sign = nullptr;
};

/** How a challenge was decided: one number, one sentence, and the moment when it turned. */
struct FEvoVerdict
{
	bool bValid = false;
	bool bWon = false;
	FText Kicker;
	FText Title;
	/** The number that decided it, out of how many (Need 0: there is none), and what it counts. */
	int32 Have = 0;
	int32 Need = 0;
	FText Counted;
	FText Needed;
	/** What happened, when it is lost. */
	FText Story;
	/** What to beat. */
	FText Record;
	/** In the order of time. */
	TArray<FEvoVerdictPoint> Points;
	/** Moment of the chronicle where it turned (INDEX_NONE: nothing happened then). */
	int32 Turning = INDEX_NONE;
};

namespace EvoEndTell
{
	/** Read on the day it is decided. */
	FEvoVerdict ReadVerdict(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation);
	/** Somebody of the main species, grown up, in its largest herd: who the end of a challenge is told with (INDEX_NONE: nobody lives). */
	int32 FindWitness(const UEvoSimulationSubsystem& Simulation);
	/** Every change of the number of the living until then: when, and how many afterwards (bLineage: the descendants of the first species only). */
	TArray<FVector2f> CountAlong(const UEvoSimulationSubsystem& Simulation, bool bLineage, float Until);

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
