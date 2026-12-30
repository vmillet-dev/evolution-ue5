// Evolution — the moments of a history that are worth keeping without being asked.

#include "Save/EvoLandmarks.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Save/EvoRetention.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoSimulation.h"

#define LOCTEXT_NAMESPACE "EvoPlanets"

void FEvoLandmarks::Reset()
{
	*this = FEvoLandmarks();
}

void FEvoLandmarks::Note(const UEvoSimulation& Simulation, const FEvoEvent& Event)
{
	if (Event.Importance == EEvoEventImportance::Minor)
	{
		return;
	}
	FMark New;
	switch (Event.Type)
	{
	case EEvoEventType::Speciation:
		if (const FEvoSpecies* Born = Simulation.FindSpecies(Event.GetSpecies(EEvoEventRole::Subject)))
		{
			New = { EEvoMomentKind::Born, FText::Format(LOCTEXT("TheSpecies", "The {0}"), Born->Name), TEXT("Research") };
			break;
		}
		return;
	case EEvoEventType::HistoricFirst:
	{
		const UEvoChronicleDefinition* Definition = Simulation.GetChronicleDefinition();
		const FEvoFirstDefinition* First = Definition ? Definition->FindFirst(Event.Cause.Source) : nullptr;
		New = { EEvoMomentKind::First, Event.Cause.SourceName, First && !First->Sign.IsNone() ? First->Sign : FName(TEXT("Star")) };
		break;
	}
	case EEvoEventType::Era:
		New = { EEvoMomentKind::Era, Event.Cause.SourceName, TEXT("Sun") };
		break;
	default:
		return;
	}
	if (!Waiting || EvoRetention::GetWeight(New.Kind) >= EvoRetention::GetWeight(Waiting->Kind))
	{
		Waiting = New;
	}
}

void FEvoLandmarks::NoteCold(const UEvoSimulation& Simulation)
{
	const UEvoObjectiveSubsystem* Goals = UEvoObjectiveSubsystem::Get(&Simulation);
	const UEvoObjective* Goal = Goals ? Goals->GetCurrentObjective() : nullptr;
	const bool bColdNow = Goal && Goal->ClimateDriftPerMinute != 0.f;
	// Not in the first minute: a planet that starts in the cold has no mild day to remember.
	if (bColdNow && !bCold && Simulation.GetSimTime() > 60.f)
	{
		Waiting = FMark{ EEvoMomentKind::BeforeCold, LOCTEXT("BeforeCold", "Before the great cold"), TEXT("Night") };
	}
	bCold = bColdNow;
}

TOptional<FEvoLandmarks::FMark> FEvoLandmarks::Take(double Now, double SecondsBetween)
{
	if (!Waiting || Now - TakenAt <= SecondsBetween)
	{
		return {};
	}
	const TOptional<FMark> Out = MoveTemp(Waiting);
	Waiting.Reset();
	TakenAt = Now;
	return Out;
}

#undef LOCTEXT_NAMESPACE
