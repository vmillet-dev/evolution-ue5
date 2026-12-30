// Evolution — objective types.

#include "Objectives/EvoObjective.h"
#include "Core/EvoDataCheck.h"
#include "Core/EvoSettings.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"

#define LOCTEXT_NAMESPACE "EvoObjectives"

FText UEvoObjective::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	return FText::AsPercent(FMath::Clamp(EvaluateProgress(Simulation), 0.f, 1.f));
}

void UEvoObjective::Activate(const UEvoSimulation* Simulation)
{
	StartTime = Simulation ? Simulation->GetSimTime() : 0.f;
}

// ------------------------------------------------------------------------------------------------

UEvoObjective_Population::UEvoObjective_Population()
{
	Description = LOCTEXT("PopulationDesc", "Reach 300 creatures in one species");
}

static int32 GetLargestSpeciesPopulation(const UEvoSimulation* Simulation)
{
	// Counted on the living themselves: the statistics of the species can be a second old, the census shown beside the goal is not.
	int32 Best = 0;
	if (Simulation)
	{
		TArray<int32, TInlineAllocator<64>> Counts;
		Counts.SetNumZeroed(Simulation->GetAllSpecies().Num());
		for (const FEvoCreature& C : Simulation->GetCreatures())
		{
			if (C.bAlive && Counts.IsValidIndex(C.SpeciesId)) { Best = FMath::Max(Best, ++Counts[C.SpeciesId]); }
		}
	}
	return Best;
}

float UEvoObjective_Population::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	return FMath::Clamp(float(GetLargestSpeciesPopulation(Simulation)) / FMath::Max(1, TargetPopulation), 0.f, 1.f);
}

FText UEvoObjective_Population::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	return FText::Format(LOCTEXT("PopulationProgress", "{0} / {1}"), FText::AsNumber(GetLargestSpeciesPopulation(Simulation)), FText::AsNumber(TargetPopulation));
}

FText UEvoObjective_Population::GetProgressValue_Implementation(const UEvoSimulation* Simulation) const { return FText::AsNumber(GetLargestSpeciesPopulation(Simulation)); }

// ------------------------------------------------------------------------------------------------

UEvoObjective_TemperatureTolerance::UEvoObjective_TemperatureTolerance()
{
	Description = LOCTEXT("ColdDesc", "Evolve a species that survives -10 \u00B0C");
}

void UEvoObjective_TemperatureTolerance::Count(const UEvoSimulation* Simulation, int32& OutIndividuals, int32& OutNatives) const
{
	OutIndividuals = OutNatives = 0;
	if (!Simulation)
	{
		return;
	}
	if (!bRequireExposure)
	{
		int32 SpeciesId = INDEX_NONE;
		OutIndividuals = Simulation->CountTolerantIndividuals(TargetTemperature, bCold, SpeciesId);
		return;
	}
	// Exposure: living where it is that cold (or hot); natives: born there after the start, now adults, still there.
	const TArray<float>& Temperatures = Simulation->GetTemperatures();
	auto Reached = [this](float T) { return bCold ? T <= TargetTemperature : T >= TargetTemperature; };
	TMap<int32, FIntPoint> PerSpecies;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (!C.bAlive || !Temperatures.IsValidIndex(C.Cell) || !Reached(Temperatures[C.Cell])) { continue; }
		FIntPoint& Counts = PerSpecies.FindOrAdd(C.SpeciesId);
		++Counts.X;
		const bool bBornHere = C.ParentId != INDEX_NONE && C.Ecology.BirthTemperature > -999.f && Reached(C.Ecology.BirthTemperature);
		const bool bGrewUpHere = C.Ecology.MaturityTemperature > -999.f && Reached(C.Ecology.MaturityTemperature);
		Counts.Y += bBornHere && bGrewUpHere && C.Ecology.BornAt >= StartTime ? 1 : 0;
	}
	for (const TPair<int32, FIntPoint>& Pair : PerSpecies)
	{
		// Both conditions must hold for the same species.
		auto Score = [this](int32 X, int32 Y)
		{
			return RequiredNatives > 0 ? FMath::Min(float(X) / FMath::Max(1, RequiredIndividuals), float(Y) / RequiredNatives) : float(X);
		};
		const float Candidate = Score(Pair.Value.X, Pair.Value.Y);
		const float Best = Score(OutIndividuals, OutNatives);
		if (Candidate > Best || (Candidate == Best && Pair.Value.X > OutIndividuals))
		{
			OutIndividuals = Pair.Value.X;
			OutNatives = Pair.Value.Y;
		}
	}
}

float UEvoObjective_TemperatureTolerance::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	int32 Individuals = 0, Natives = 0;
	Count(Simulation, Individuals, Natives);
	const float Exposed = FMath::Clamp(float(Individuals) / FMath::Max(1, RequiredIndividuals), 0.f, 1.f);
	return RequiredNatives > 0 ? FMath::Min(Exposed, FMath::Clamp(float(Natives) / RequiredNatives, 0.f, 1.f)) : Exposed;
}

FText UEvoObjective_TemperatureTolerance::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	int32 Individuals = 0, Natives = 0;
	Count(Simulation, Individuals, Natives);
	if (RequiredNatives > 0)
	{
		return FText::Format(LOCTEXT("ColdExposedProgress", "{0} / {1} living there · {2} / {3} born there, grown up"),
			FText::AsNumber(Individuals), FText::AsNumber(RequiredIndividuals), FText::AsNumber(Natives), FText::AsNumber(RequiredNatives));
	}
	return FText::Format(LOCTEXT("ColdProgress", "{0} / {1} adapted individuals"), FText::AsNumber(Individuals), FText::AsNumber(RequiredIndividuals));
}

FText UEvoObjective_TemperatureTolerance::GetProgressValue_Implementation(const UEvoSimulation* Simulation) const
{
	int32 Individuals = 0, Natives = 0;
	Count(Simulation, Individuals, Natives);
	return RequiredNatives > 0 ? FText::GetEmpty() : FText::AsNumber(Individuals);
}

// ------------------------------------------------------------------------------------------------
// Secondary challenges

int32 UEvoObjective_LayerResidents::Best(const UEvoSimulation* Simulation) const
{
	TMap<int32, int32> Counts;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (C.bAlive && C.Layer == static_cast<uint8>(Layer)) { ++Counts.FindOrAdd(C.SpeciesId); }
	}
	int32 Result = 0;
	for (const TPair<int32, int32>& Pair : Counts) { Result = FMath::Max(Result, Pair.Value); }
	return Result;
}

float UEvoObjective_LayerResidents::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	return Simulation ? FMath::Clamp(float(Best(Simulation)) / FMath::Max(1, RequiredIndividuals), 0.f, 1.f) : 0.f;
}

FText UEvoObjective_LayerResidents::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	return FText::Format(LOCTEXT("LayerProgress", "{0} / {1}"), FText::AsNumber(Simulation ? Best(Simulation) : 0), FText::AsNumber(RequiredIndividuals));
}

bool UEvoObjective_LayerResidents::IsRelevant_Implementation(const UEvoSimulation* Simulation) const
{
	// Only where the layer exists somewhere on the planet.
	if (!Simulation) { return false; }
	int32 Open = 0;
	for (int32 Cell = 0; Cell < Simulation->GetNumCells() && Open < 5; ++Cell)
	{
		Open += Simulation->IsCellLayerOpen(Cell, static_cast<uint8>(Layer)) ? 1 : 0;
	}
	return Open >= 5;
}

float UEvoObjective_Generations::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	int32 Best = 0;
	if (!Simulation) { return 0; }
	for (const FEvoSpecies& S : Simulation->GetAllSpecies()) { if (!S.bExtinct) { Best = FMath::Max(Best, S.MaxGeneration); } }
	return FMath::Clamp(float(Best) / FMath::Max(1, Generations), 0.f, 1.f);
}

FText UEvoObjective_Generations::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	return FText::Format(LOCTEXT("GenerationsProgress", "generation {0} / {1}"), FText::AsNumber(FMath::RoundToInt(EvaluateProgress(Simulation) * Generations)), FText::AsNumber(Generations));
}

int32 UEvoObjective_Predators::Count(const UEvoSimulation* Simulation) const
{
	int32 Result = 0;
	if (!Simulation) { return 0; }
	for (const FEvoSpecies& S : Simulation->GetAllSpecies()) { Result += !S.bExtinct && S.Diet != EEvoDiet::Herbivore && S.Population >= MinPopulation ? 1 : 0; }
	return Result;
}

float UEvoObjective_Predators::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	return FMath::Clamp(float(Count(Simulation)) / FMath::Max(1, RequiredSpecies), 0.f, 1.f);
}

FText UEvoObjective_Predators::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	return FText::Format(LOCTEXT("PredatorsProgress", "{0} / {1} hunting species"), FText::AsNumber(Count(Simulation)), FText::AsNumber(RequiredSpecies));
}

bool UEvoObjective_Predators::IsRelevant_Implementation(const UEvoSimulation* Simulation) const
{
	return Count(Simulation) >= 1;
}

int32 UEvoObjective_Biomes::Best(const UEvoSimulation* Simulation) const
{
	int32 Result = 0;
	if (!Simulation) { return 0; }
	for (const FEvoSpecies& S : Simulation->GetAllSpecies()) { if (!S.bExtinct) { Result = FMath::Max(Result, FMath::CountBits(static_cast<uint32>(FMath::Max(S.ColonizedBiomes, 0)))); } }
	return Result;
}

float UEvoObjective_Biomes::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	return FMath::Clamp(float(Best(Simulation)) / FMath::Max(1, RequiredBiomes), 0.f, 1.f);
}

FText UEvoObjective_Biomes::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	return FText::Format(LOCTEXT("BiomesProgress", "{0} / {1} biomes"), FText::AsNumber(Best(Simulation)), FText::AsNumber(RequiredBiomes));
}

void UEvoObjective_NaturalSpeciation::Activate(const UEvoSimulation* Simulation)
{
	Super::Activate(Simulation);
	SpeciesAtStart = Simulation ? Simulation->GetAllSpecies().Num() : 0;
	BlessingsAtStart = Simulation ? Simulation->GetBlessingsGranted() : 0;
}

float UEvoObjective_NaturalSpeciation::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	if (!Simulation || Simulation->GetBlessingsGranted() != BlessingsAtStart) { return 0.f; }
	for (int32 Id = SpeciesAtStart; Id < Simulation->GetAllSpecies().Num(); ++Id)
	{
		if (Simulation->GetAllSpecies()[Id].ParentSpeciesId != INDEX_NONE) { return 1.f; }
	}
	return 0.f;
}

FText UEvoObjective_NaturalSpeciation::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	return Simulation && Simulation->GetBlessingsGranted() != BlessingsAtStart ? LOCTEXT("NaturalSpeciationBlessed", "a blessing was used") : LOCTEXT("NaturalSpeciationWaiting", "no new species yet");
}

int32 UEvoObjective_SurviveCold::Survivors(const UEvoSimulation* Simulation, bool& bLongEnough) const
{
	bLongEnough = false;
	int32 Result = 0;
	if (!Simulation) { return 0; }
	for (const FEvoExperimentZone& Zone : Simulation->GetExperimentZones())
	{
		if (Zone.TemperatureOffset > ZoneTemperatureOffset) { continue; }
		const bool bReady = Simulation->GetSimTime() - Zone.StartTime >= MinZoneSeconds;
		if (bLongEnough && !bReady) { continue; }
		if (bReady && !bLongEnough) { Result = 0; }
		bLongEnough |= bReady;
		int32 Local = 0;
		for (const FEvoCreature& C : Simulation->GetCreatures())
		{
			Local += C.bAlive && Zone.Cells.Contains(C.Cell) ? 1 : 0;
		}
		Result = FMath::Max(Result, Local);
	}
	return Result;
}

float UEvoObjective_SurviveCold::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	bool bLongEnough = false;
	const int32 Count = Survivors(Simulation, bLongEnough);
	return bLongEnough ? FMath::Clamp(float(Count) / FMath::Max(1, RequiredIndividuals), 0.f, 1.f) : FMath::Min(0.5f, float(Count) / FMath::Max(1, RequiredIndividuals) * 0.5f);
}

FText UEvoObjective_SurviveCold::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	bool bLongEnough = false;
	return FText::Format(LOCTEXT("SurviveColdProgress", "{0} / {1} in the cold zone"), FText::AsNumber(Survivors(Simulation, bLongEnough)), FText::AsNumber(RequiredIndividuals));
}

bool UEvoObjective_SurviveCold::IsRelevant_Implementation(const UEvoSimulation* Simulation) const
{
	return Simulation && Simulation->GetExperimentZones().ContainsByPredicate([this](const FEvoExperimentZone& Z) { return Z.TemperatureOffset <= ZoneTemperatureOffset; });
}

// ------------------------------------------------------------------------------------------------

UEvoObjective_Diversity::UEvoObjective_Diversity()
{
	Description = LOCTEXT("DiversityDesc", "Keep 3 species alive together");
}

float UEvoObjective_Diversity::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	const int32 Count = Simulation ? Simulation->GetLivingSpeciesCount(MinPopulationPerSpecies) : 0;
	return FMath::Clamp(float(Count) / FMath::Max(1, RequiredSpecies), 0.f, 1.f);
}

FText UEvoObjective_Diversity::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	const int32 Count = Simulation ? Simulation->GetLivingSpeciesCount(MinPopulationPerSpecies) : 0;
	return FText::Format(LOCTEXT("DiversityProgress", "{0} / {1} species"), FText::AsNumber(Count), FText::AsNumber(RequiredSpecies));
}

FText UEvoObjective_Diversity::GetProgressValue_Implementation(const UEvoSimulation* Simulation) const { return FText::AsNumber(Simulation ? Simulation->GetLivingSpeciesCount(MinPopulationPerSpecies) : 0); }

// ------------------------------------------------------------------------------------------------

UEvoObjective_Stability::UEvoObjective_Stability()
{
	Description = LOCTEXT("StabilityDesc", "Keep a stable population for 5 minutes");
}

float UEvoObjective_Stability::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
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

// ------------------------------------------------------------------------------------------------
// Goals of the challenges

int32 UEvoObjective_BornSpecies::Count(const UEvoSimulation* Simulation) const
{
	int32 Found = 0;
	if (Simulation) { for (const FEvoSpecies& S : Simulation->GetAllSpecies()) { Found += S.ParentSpeciesId != INDEX_NONE && S.Population >= MinMembers; } }
	return Found;
}

float UEvoObjective_BornSpecies::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	return FMath::Clamp(float(Count(Simulation)) / FMath::Max(1, RequiredSpecies), 0.f, 1.f);
}

FText UEvoObjective_BornSpecies::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	return FText::Format(LOCTEXT("BornSpeciesProgress", "{0} / {1} species born here, of {2} members or more"), Count(Simulation), RequiredSpecies, MinMembers);
}

FText UEvoObjective_BornSpecies::GetProgressValue_Implementation(const UEvoSimulation* Simulation) const { return FText::AsNumber(Count(Simulation)); }

int32 UEvoObjective_Lands::Count(const UEvoSimulation* Simulation) const
{
	TMap<int32, int32> Animals;
	if (Simulation)
	{
		for (const FEvoCreature& C : Simulation->GetCreatures())
		{
			if (C.bAlive)
			{
				++Animals.FindOrAdd(Simulation->GetLands().Of(C.Cell));
			}
		}
	}
	int32 Found = 0;
	for (const TPair<int32, int32>& Land : Animals) { Found += Land.Key != INDEX_NONE && Land.Value >= MinAnimals; }
	return Found;
}

float UEvoObjective_Lands::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	return FMath::Clamp(float(Count(Simulation)) / FMath::Max(1, RequiredLands), 0.f, 1.f);
}

FText UEvoObjective_Lands::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	return FText::Format(LOCTEXT("LandsProgress", "{0} / {1} separate lands with {2} animals or more"), Count(Simulation), RequiredLands, MinAnimals);
}

FText UEvoObjective_Lands::GetProgressValue_Implementation(const UEvoSimulation* Simulation) const { return FText::AsNumber(Count(Simulation)); }

FText UEvoObjective_BornSpecies::GetBrief() const { return FText::Format(LOCTEXT("BornBrief", "{0} {0}|plural(one=species,other=species) born here"), RequiredSpecies); }

FText UEvoObjective_Lands::GetBrief() const { return FText::Format(LOCTEXT("LandsBrief", "{0} {0}|plural(one=land,other=lands), {1} animals on each"), RequiredLands, MinAnimals); }

FText UEvoObjective::GetMissing(int32 Number) const { return Number == 1 ? LOCTEXT("MissingOne", "One was missing") : FText::Format(LOCTEXT("MissingSome", "{0} were missing"), FText::AsNumber(Number)); }

bool UEvoObjective_BornSpecies::Measure(const UEvoSimulation* Simulation, int32& OutHave, int32& OutNeed) const { OutHave = Count(Simulation); OutNeed = RequiredSpecies; return true; }
FText UEvoObjective_BornSpecies::GetCounted(int32 Number) const { return FText::Format(LOCTEXT("BornCounted", "{0}|plural(one=species was born here.,other=species were born here.)"), Number); }
FText UEvoObjective_BornSpecies::GetMissing(int32 Number) const { return FText::Format(LOCTEXT("BornMissing", "{0}|plural(one=One species was missing,other={0} species were missing)"), Number); }

bool UEvoObjective_Lands::Measure(const UEvoSimulation* Simulation, int32& OutHave, int32& OutNeed) const { OutHave = Count(Simulation); OutNeed = RequiredLands; return true; }
FText UEvoObjective_Lands::GetCounted(int32 Number) const { return FText::Format(LOCTEXT("LandsCounted", "{0}|plural(one=land is inhabited.,other=lands are inhabited.)"), Number); }
FText UEvoObjective_Lands::GetMissing(int32 Number) const { return FText::Format(LOCTEXT("LandsMissing", "{0}|plural(one=One land was missing,other={0} lands were missing)"), Number); }

bool UEvoObjective_Endure::Measure(const UEvoSimulation* Simulation, int32& OutHave, int32& OutNeed) const
{
	OutHave = !Simulation ? 0 : bFirstLineage ? Simulation->CountFirstLineage() : Simulation->GetTotalPopulation();
	OutNeed = MinAnimals;
	return true;
}

FText UEvoObjective_Endure::GetCounted(int32 Number) const
{
	return FText::Format(bFirstLineage ? LOCTEXT("LineageCounted", "{0}|plural(one=descendant of the first herd was alive.,other=descendants of the first herd were alive.)") : LOCTEXT("AliveCounted", "{0}|plural(one=animal was alive.,other=animals were alive.)"), Number);
}

FText UEvoObjective_Endure::GetBrief() const
{
	return FText::Format(bFirstLineage ? LOCTEXT("EndureLineageBrief", "{0} descendants at the end") : LOCTEXT("EndureBrief", "{0} animals alive at the end"), MinAnimals);
}

float UEvoObjective_Endure::EvaluateProgress_Implementation(const UEvoSimulation* Simulation) const
{
	if (!Simulation) { return 0.f; }
	const float Share = FMath::Clamp(Simulation->GetSimTime() / (60.f * FMath::Max(Minutes, 0.01f)), 0.f, 1.f);
	const int32 Animals = bFirstLineage ? Simulation->CountFirstLineage() : Simulation->GetTotalPopulation();
	// The time alone is not enough: the last step needs the animals.
	return Share < 1.f || Animals < MinAnimals ? FMath::Min(Share, 0.99f) : 1.f;
}

FText UEvoObjective_Endure::GetProgressText_Implementation(const UEvoSimulation* Simulation) const
{
	if (!Simulation) { return FText::GetEmpty(); }
	return FText::Format(bFirstLineage ? LOCTEXT("EndureLineage", "minute {0} / {1} · {2} / {3} animals of the lineage") : LOCTEXT("EndureProgress", "minute {0} / {1} · {2} / {3} animals"),
		FMath::FloorToInt(Simulation->GetSimTime() / 60.f), FMath::RoundToInt(Minutes), bFirstLineage ? Simulation->CountFirstLineage() : Simulation->GetTotalPopulation(), MinAnimals);
}

#if WITH_EDITOR
EDataValidationResult UEvoObjective::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Filled(Description, TEXT("Description"));
	Check.Must(EnergyReward >= 0.f, TEXT("EnergyReward"), EnergyReward, TEXT("0 or more"));
	return Check.GetResult(Super::IsDataValid(Context));
}

EDataValidationResult UEvoObjective_Population::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	const int32 Most = UEvoProjectSettings::LoadRequired(UEvoProjectSettings::Get().SimulationConfig)->MaxCreatures;
	Check.Must(TargetPopulation > 0 && TargetPopulation <= Most, TEXT("TargetPopulation"), TargetPopulation, FString::Printf(TEXT("1 to %d, the most animals a planet holds"), Most));
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif

#undef LOCTEXT_NAMESPACE
