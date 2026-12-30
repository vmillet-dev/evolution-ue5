// Evolution — the moments of a history that are worth keeping without being asked.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoPlanets.h"

class UEvoSimulation;
struct FEvoEvent;

/**
 * A species born, a first, an era, the last mild day: noted while the planet lives its step, handed out once the step is over. It only reads the game; whoever asks keeps
 * the moment.
 */
class FEvoLandmarks
{
public:
	struct FMark
	{
		EEvoMomentKind Kind = EEvoMomentKind::Auto;
		/** What had just happened ("The Brioumis"), and its pictogram. */
		FText Word;
		FName Sign;
	};

	/** Another planet, or the same one again. */
	void Reset();
	/** In the middle of a step: only written down. Of two landmarks that wait, the heavier stays, the later one if they are worth the same. */
	void Note(const UEvoSimulation& Simulation, const FEvoEvent& Event);
	/** Is the goal of now one that cools the planet? The last mild day comes just before it starts. */
	void NoteCold(const UEvoSimulation& Simulation);
	/** The one that waits, once; not more often than that many real seconds. */
	TOptional<FMark> Take(double Now, double SecondsBetween);

private:
	TOptional<FMark> Waiting;
	double TakenAt = -1000.;
	/** The cold was there already when this planet was opened. */
	bool bCold = true;
};
