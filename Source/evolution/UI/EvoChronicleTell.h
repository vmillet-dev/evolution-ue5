// Evolution — the history of a planet in words: its moments, what followed from each, and the hills of its populations.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/EvoChronicleTypes.h"

class UEvoSimulationSubsystem;
class UTexture2D;

enum class EEvoStoryFilter : uint8 { All, Gestures, History, Life };

/**
 * A moment of the chronicle. Its Id is that of its event; the birth and the end of a species keep one of their own (EvoChronicleTell::BirthOf, EndOf), because the
 * records of a species last longer than its events.
 */
struct FEvoStoryMoment
{
	int32 Id = INDEX_NONE;
	float Time = 0.f;
	FText Title;
	FText Line;
	/** Pictogram; none: the portrait of the species. */
	UTexture2D* Sign = nullptr;
	int32 SpeciesId = INDEX_NONE;
	int32 Weight = 0;
	bool bDanger = false;
	/** An end. */
	bool bGone = false;
	bool bGesture = false;
};

/** Something that followed: a card. */
struct FEvoStoryCard
{
	FText Title;
	FText Line;
	/** Under the mouse: the rest of the planet, how sure it is. */
	FText Tip;
	UTexture2D* Sign = nullptr;
	int32 SpeciesId = INDEX_NONE;
	EEvoLinkCertainty Certainty = EEvoLinkCertainty::Established;
	/** The moment it opens (INDEX_NONE: it is only a measure), and where it is. */
	int32 Moment = INDEX_NONE;
	int32 Cell = INDEX_NONE;
	/** Card it comes from (INDEX_NONE: from what is told), and its column. */
	int32 From = INDEX_NONE;
	int32 Column = 0;
};

struct FEvoStory
{
	int32 Id = INDEX_NONE;
	float Time = 0.f;
	/** "Your gesture", "Warm", "Minute 12, plain in the north, 19 cells. 138 animals lived there." */
	FText Kicker;
	FText Title;
	FText Facts;
	int32 Cell = INDEX_NONE;
	int32 SpeciesId = INDEX_NONE;
	/** What it follows from. */
	int32 Cause = INDEX_NONE;
	FText CauseTitle;
	TArray<FEvoStoryCard> Cards;
	/** "Nothing to notice yet", when the place is looked at again. */
	FText Note;
	bool bGesture = false;
	bool IsValid() const { return Id != INDEX_NONE; }
};

/** One species in the hills. */
struct FEvoHill
{
	/** INDEX_NONE: the others together. */
	int32 SpeciesId = INDEX_NONE;
	FText Name;
	/** Its number at each step of time. */
	TArray<float> Numbers;
	float Most = 0.f;
};

namespace EvoChronicleTell
{
	/** Moments of the records of a species, whatever became of their events. */
	inline int32 BirthOf(int32 SpeciesId) { return -10 - 2 * SpeciesId; }
	inline int32 EndOf(int32 SpeciesId) { return -11 - 2 * SpeciesId; }

	/** "minute 17", "year 2, minute 34". */
	FText When(const UEvoSimulationSubsystem& Simulation, float Time);

	/** In the order of time. */
	TArray<FEvoStoryMoment> GetMoments(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation, EEvoStoryFilter Filter);
	/** What a moment tells. Id: a moment, or any event the history still holds, however small. False: nobody remembers it. */
	bool Read(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation, int32 Id, FEvoStory& Out);
	/** The moment that stands for an event: itself, or the birth or the end it speaks of. */
	int32 FindMoment(const UEvoSimulationSubsystem& Simulation, int32 EventId);

	/** Numbers of each species along time, the oldest first; the Most largest by name, the others together at the end. */
	TArray<FEvoHill> GetHills(const UEvoSimulationSubsystem& Simulation, float From, float To, int32 Steps, int32 Most = 6);
}
