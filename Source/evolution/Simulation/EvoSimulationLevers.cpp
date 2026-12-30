// Evolution — levers of the world (Docs/MONDE.md): the sky and the calendar, and per cell a lasting wind,
// a weather tendency and a painted ground. The player changes the milieu the living read, never a lineage. Untouched levers
// leave a game exactly as before them (checksum, witness games, print of the models of planets).

#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoHexGrid.h"

// ------------------------------------------------------------------------------------------------ Sky and calendar

void UEvoSimulation::SetSky(float SeasonTilt, float DaySeconds, float YearSeconds)
{
	if (!Config)
	{
		return;
	}
	Calendar.SetLevers(SeasonTilt, DaySeconds, YearSeconds, StepCount, GetSimTime());
	++ExperimentVersion;
	if (!WorldFields.IsReady())
	{
		return;
	}
	// At their own step, like a gesture on the relief: the sun of this step, the wind of its last update, the light.
	UpdateSun(StepCount);
	const int64 WindStep = WorldFields.LastStep[static_cast<int32>(EEvoWorldField::Wind)];
	ComputeWindField(WindStep >= 0 ? WindStep : StepCount);
	ComputeDaylight();
	ComputeAmbientNoise();
}

// ------------------------------------------------------------------------------------------------ Brushes

TConstArrayView<FEvoSubstrateKind> UEvoSimulation::GetGroundKinds() const
{
	return Config ? MakeArrayView(Config->Fields.Substrate.Kinds).Left(FEvoWorldFields::MaxSubstrates) : TConstArrayView<FEvoSubstrateKind>();
}

int32 UEvoSimulation::FindSubstrateKind(FName Id) const
{
	return Id.IsNone() ? INDEX_NONE : GetGroundKinds().IndexOfByPredicate([Id](const FEvoSubstrateKind& Kind) { return Kind.Id == Id; });
}

void UEvoSimulation::SetWindTowards(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share)
{
	if (!Grid.IsValid())
	{
		return;
	}
	CellLevers.MoveWind(Grid->Num(), Cells, Weights, Target, Share);
	++ExperimentVersion;
	if (!WorldFields.IsReady())
	{
		return;
	}
	// The wind of its last update, through the new setting (nothing advances, even paused).
	const int64 WindStep = WorldFields.LastStep[static_cast<int32>(EEvoWorldField::Wind)];
	ComputeWindField(WindStep >= 0 ? WindStep : StepCount);
	ComputeAmbientNoise();
}

void UEvoSimulation::SetWeatherTowards(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share)
{
	if (!Grid.IsValid())
	{
		return;
	}
	CellLevers.MoveWeather(Grid->Num(), Cells, Weights, Target, Share);
	++ExperimentVersion;
	if (!WorldFields.IsReady())
	{
		return;
	}
	// The weather of this step with its new tendency (the fronts are a pure function of the time).
	ComputeWeatherField();
	ComputeAmbientNoise();
}

void UEvoSimulation::PaintGround(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, int32 Kind, float Amount, float Share)
{
	const int32 NumKinds = WorldFields.Substrate.Num();
	if (!Grid.IsValid() || NumKinds == 0 || Kind >= NumKinds)
	{
		return;
	}
	CellLevers.PaintGround(Grid->Num(), NumKinds, Cells, Weights, Kind, Amount, Share);
	++ExperimentVersion;
	// The substrate and its effects at once (it also follows every change of relief at once).
	if (WorldFields.IsReady())
	{
		ComputeSubstrate();
	}
}
