// Evolution — objective types.

#include "Objectives/EvoObjective.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoObjectives"

FText UEvoObjective::GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const
{
	return FText::AsPercent(FMath::Clamp(EvaluateProgress(Simulation), 0.f, 1.f));
}

// ------------------------------------------------------------------------------------------------

UEvoObjective_Population::UEvoObjective_Population()
{
	Description = LOCTEXT("PopulationDesc", "Reach 300 creatures in one species");
}

static int32 GetLargestSpeciesPopulation(const UEvoSimulationSubsystem* Simulation)
{
	int32 Best = 0;
	if (Simulation)
	{
		for (const FEvoSpecies& S : Simulation->GetAllSpecies())
		{
			Best = FMath::Max(Best, S.Population);
		}
	}
	return Best;
}

float UEvoObjective_Population::EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const
{
	return FMath::Clamp(float(GetLargestSpeciesPopulation(Simulation)) / FMath::Max(1, TargetPopulation), 0.f, 1.f);
}

FText UEvoObjective_Population::GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const
{
	return FText::Format(LOCTEXT("PopulationProgress", "{0} / {1}"), FText::AsNumber(GetLargestSpeciesPopulation(Simulation)), FText::AsNumber(TargetPopulation));
}

// ------------------------------------------------------------------------------------------------

UEvoObjective_TemperatureTolerance::UEvoObjective_TemperatureTolerance()
{
	Description = LOCTEXT("ColdDesc", "Evolve a species that survives -10 \u00B0C");
}

float UEvoObjective_TemperatureTolerance::EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const
{
	if (!Simulation)
	{
		return 0.f;
	}
	int32 SpeciesId = INDEX_NONE;
	const int32 Count = Simulation->CountTolerantIndividuals(TargetTemperature, bCold, SpeciesId);
	return FMath::Clamp(float(Count) / FMath::Max(1, RequiredIndividuals), 0.f, 1.f);
}

FText UEvoObjective_TemperatureTolerance::GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const
{
	int32 SpeciesId = INDEX_NONE;
	const int32 Count = Simulation ? Simulation->CountTolerantIndividuals(TargetTemperature, bCold, SpeciesId) : 0;
	return FText::Format(LOCTEXT("ColdProgress", "{0} / {1} adapted individuals"), FText::AsNumber(Count), FText::AsNumber(RequiredIndividuals));
}

// ------------------------------------------------------------------------------------------------

UEvoObjective_Diversity::UEvoObjective_Diversity()
{
	Description = LOCTEXT("DiversityDesc", "Keep 3 species alive together");
}

float UEvoObjective_Diversity::EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const
{
	const int32 Count = Simulation ? Simulation->GetLivingSpeciesCount(MinPopulationPerSpecies) : 0;
	return FMath::Clamp(float(Count) / FMath::Max(1, RequiredSpecies), 0.f, 1.f);
}

FText UEvoObjective_Diversity::GetProgressText_Implementation(const UEvoSimulationSubsystem* Simulation) const
{
	const int32 Count = Simulation ? Simulation->GetLivingSpeciesCount(MinPopulationPerSpecies) : 0;
	return FText::Format(LOCTEXT("DiversityProgress", "{0} / {1} species"), FText::AsNumber(Count), FText::AsNumber(RequiredSpecies));
}

// ------------------------------------------------------------------------------------------------

UEvoObjective_Stability::UEvoObjective_Stability()
{
	Description = LOCTEXT("StabilityDesc", "Keep a stable population for 5 minutes");
}

float UEvoObjective_Stability::EvaluateProgress_Implementation(const UEvoSimulationSubsystem* Simulation) const
{
	if (!Simulation)
	{
		return 0.f;
	}

	// Sum the species curves and walk back from the latest sample while the total stays in the band.
	const TArray<FEvoSpecies>& AllSpecies = Simulation->GetAllSpecies();
	if (AllSpecies.Num() == 0)
	{
		return 0.f;
	}
	int32 Length = 0;
	float Interval = 2.f;
	for (const FEvoSpecies& S : AllSpecies)
	{
		Length = FMath::Max(Length, S.PopulationHistory.Num());
		Interval = S.HistorySampleInterval;
	}
	TArray<float> Total;
	Total.Init(0.f, Length);
	for (const FEvoSpecies& S : AllSpecies)
	{
		const int32 Shift = Length - S.PopulationHistory.Num();
		for (int32 I = 0; I < S.PopulationHistory.Num(); ++I)
		{
			Total[I + Shift] += S.PopulationHistory[I];
		}
	}
	if (Length == 0 || Total.Last() < MinPopulation)
	{
		return 0.f;
	}

	const float Reference = Total.Last();
	int32 StableSamples = 0;
	for (int32 I = Length - 1; I >= 0; --I)
	{
		if (Total[I] < MinPopulation || FMath::Abs(Total[I] - Reference) > Reference * MaxVariation)
		{
			break;
		}
		++StableSamples;
	}
	return FMath::Clamp(StableSamples * Interval / DurationSeconds, 0.f, 1.f);
}

#undef LOCTEXT_NAMESPACE
