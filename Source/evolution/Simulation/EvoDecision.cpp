// Evolution — how an animal chooses a place.

#include "Simulation/EvoDecision.h"

EEvoIntention EvoDecision::Explain(const FEvoChooser& Who, const FEvoDecision& Choice)
{
	if (Who.bHunting && Choice.Place.Prey > 0)
	{
		return EEvoIntention::Hunt;
	}
	if (!Choice.Leaves())
	{
		return Choice.Here.Food > 0.f ? EEvoIntention::Food : EEvoIntention::Stay;
	}
	if (Who.bThreatened)
	{
		return EEvoIntention::Safety;
	}
	if (Choice.Place.bMate)
	{
		return EEvoIntention::Mate;
	}
	const float FoodGain = Choice.Place.Food - Choice.Here.Food, ComfortGain = Choice.Here.Hardship - Choice.Place.Hardship;
	if (ComfortGain > FMath::Max(FoodGain, 1.f))
	{
		return EEvoIntention::Comfort;
	}
	return Choice.Joins() && FoodGain < Who.CrowdPenalty ? EEvoIntention::Company : EEvoIntention::Food;
}
