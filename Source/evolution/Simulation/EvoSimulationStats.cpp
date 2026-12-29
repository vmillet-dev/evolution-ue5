// Evolution — statistics of the species, their history curves and the selection reports.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationConfig.h"

void UEvoSimulation::UpdateStatistics(bool bRecordHistory)
{
	struct FAccumulator
	{
		int32 Count = 0;
		double Sum[EvoMaxGenes] = {};
		double SumSq[EvoMaxGenes] = {};
		float Min[EvoMaxGenes];
		float Max[EvoMaxGenes];
		double ModuleSum[EvoMaxModules] = {};
		double TraitSum[EvoMaxTraits] = {};
		double HueX = 0.0;
		double HueY = 0.0;
		double Cold = 0.0;
		double Heat = 0.0;
		float BestCold = MAX_flt;
		float BestHeat = -MAX_flt;
		double Litter = 0.0;
		double Low[EvoMaxFactors] = {};
		double High[EvoMaxFactors] = {};
		int32 Canopy = 0;

		FAccumulator()
		{
			for (int32 G = 0; G < EvoMaxGenes; ++G) { Min[G] = 1.f; Max[G] = 0.f; }
		}
	};

	const int32 NumGenes = GenomeConfig->NumGenes();
	const int32 NumModules = GenomeConfig->NumModules();
	const int32 LegsModule = GenomeConfig->GetLegsModuleIndex();
	const int32 NumTraits = GenomeConfig->NumTraits();
	TArray<FAccumulator> Acc;
	Acc.SetNum(Species.Num());
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive || !Acc.IsValidIndex(C.SpeciesId))
		{
			continue;
		}
		FAccumulator& A = Acc[C.SpeciesId];
		++A.Count;
		A.Canopy += C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy) ? 1 : 0;
		for (int32 G = 0; G < NumGenes; ++G)
		{
			const float V = C.Genome.Genes[G];
			A.Sum[G] += V;
			A.SumSq[G] += V * V;
			A.Min[G] = FMath::Min(A.Min[G], V);
			A.Max[G] = FMath::Max(A.Max[G], V);
		}
		for (int32 M = 0; M < NumModules; ++M)
		{
			A.ModuleSum[M] += C.Genome.GetModule(M);
		}
		for (int32 T = 0; T < NumTraits; ++T)
		{
			A.TraitSum[T] += C.Phenotype.Traits[T];
		}
		A.HueX += FMath::Cos(C.Genome.Hue * 2.f * PI);
		A.HueY += FMath::Sin(C.Genome.Hue * 2.f * PI);
		A.Litter += C.Phenotype.LitterSize;
		for (int32 F = 0; F < Factors.Num(); ++F)
		{
			A.Low[F] += C.Phenotype.Tolerance[F].Low;
			A.High[F] += C.Phenotype.Tolerance[F].High;
		}
		if (TemperatureFactor != INDEX_NONE)
		{
			const FEvoToleranceWindow& Range = C.Phenotype.Tolerance[TemperatureFactor];
			A.Cold += Range.Low;
			A.Heat += Range.High;
			A.BestCold = FMath::Min(A.BestCold, Range.Low);
			A.BestHeat = FMath::Max(A.BestHeat, Range.High);
		}
	}

	TArray<int32> NewlyExtinct;
	for (int32 Id = 0; Id < Species.Num(); ++Id)
	{
		FEvoSpecies& S = Species[Id];
		const FAccumulator& A = Acc[Id];
		S.Population = A.Count;
		S.PeakPopulation = FMath::Max(S.PeakPopulation, A.Count);
		S.CanopyPopulation = A.Canopy;

		if (A.Count > 0)
		{
			const double InvCount = 1.0 / A.Count;
			for (int32 G = 0; G < NumGenes; ++G)
			{
				const double Mean = A.Sum[G] * InvCount;
				S.GeneMean.Values[G] = static_cast<float>(Mean);
				S.GeneStdDev.Values[G] = static_cast<float>(FMath::Sqrt(FMath::Max(0.0, A.SumSq[G] * InvCount - Mean * Mean)));
				S.GeneMin.Values[G] = A.Min[G];
				S.GeneMax.Values[G] = A.Max[G];
			}
			S.ModuleMean.SetNum(NumModules);
			for (int32 M = 0; M < NumModules; ++M)
			{
				S.ModuleMean[M] = static_cast<float>(A.ModuleSum[M] * InvCount);
			}
			S.MeanLegPairs = S.ModuleMean.IsValidIndex(LegsModule) ? S.ModuleMean[LegsModule] : 2.f;
			S.TraitMean.SetNum(NumTraits);
			for (int32 T = 0; T < NumTraits; ++T)
			{
				S.TraitMean[T] = static_cast<float>(A.TraitSum[T] * InvCount);
			}
			S.MeanHue = FMath::Frac(static_cast<float>(FMath::Atan2(A.HueY, A.HueX) / (2.0 * PI)) + 1.f);
			S.MeanColdLimit = static_cast<float>(A.Cold * InvCount);
			S.MeanHeatLimit = static_cast<float>(A.Heat * InvCount);
			S.BestColdLimit = A.BestCold;
			S.BestHeatLimit = A.BestHeat;
			S.MeanLitterSize = static_cast<float>(A.Litter * InvCount);
			S.MeanToleranceLow.SetNum(Factors.Num());
			S.MeanToleranceHigh.SetNum(Factors.Num());
			for (int32 F = 0; F < Factors.Num(); ++F)
			{
				S.MeanToleranceLow[F] = static_cast<float>(A.Low[F] * InvCount);
				S.MeanToleranceHigh[F] = static_cast<float>(A.High[F] * InvCount);
			}

			// Lineage records: first time at each population milestone, average form every so often.
			const TArray<int32>& Milestones = Config->PopulationMilestones;
			while (Milestones.IsValidIndex(S.PopulationMilestonesReached) && A.Count >= Milestones[S.PopulationMilestonesReached])
			{
				AddLineageEvent(S, EEvoLineageEventType::PopulationMilestone, INDEX_NONE, INDEX_NONE, Milestones[S.PopulationMilestonesReached]);
				// A daughter species born with its members is not a milestone (FoundedTime is a float).
				if (static_cast<float>(SimTime) > S.FoundedTime)
				{
					RecordMilestoneEvent(S, EEvoEventType::PopulationMilestone, Milestones[S.PopulationMilestonesReached]);
				}
				++S.PopulationMilestonesReached;
			}
			// Event detection starts with the first individuals (a collapse is measured from them).
			InitializeEventWatch(S);
			DetectMilestoneEvents(S);
			if (S.AncestorForms.Num() == 0 || SimTime - S.AncestorForms.Last().Time >= FMath::Max(S.AncestorFormInterval, 1.f))
			{
				RecordAncestorForm(S);
			}
		}
		else if (!S.bExtinct && S.TotalBirths > 0)
		{
			S.bExtinct = true;
			S.ExtinctTime = static_cast<float>(SimTime);
			NewlyExtinct.Add(Id);
			// The means still describe the last living individuals: keep that last form.
			AddLineageEvent(S, EEvoLineageEventType::Extinct);
			RecordAncestorForm(S);
		}
	}

	if (bRecordHistory)
	{
				bool bNeedsCompaction = false;
		for (FEvoSpecies& S : Species)
		{
			if (S.bExtinct && S.PopulationHistory.Num() > 0 && S.PopulationHistory.Last() == 0.f)
			{
				continue;
			}
			S.PopulationHistory.Add(static_cast<float>(S.Population));
			S.GeneHistory.Add(S.GeneMean);
			bNeedsCompaction |= S.PopulationHistory.Num() > Config->MaxHistorySamples;
		}

		// Keep curves bounded: halve the resolution of every species at once so they stay aligned.
		if (bNeedsCompaction)
		{
			for (FEvoSpecies& S : Species)
			{
				const int32 Half = S.PopulationHistory.Num() / 2;
				for (int32 I = 0; I < Half; ++I)
				{
					S.PopulationHistory[I] = 0.5f * (S.PopulationHistory[2 * I] + S.PopulationHistory[2 * I + 1]);
					for (int32 G = 0; G < NumGenes; ++G)
					{
						S.GeneHistory[I].Values[G] = 0.5f * (S.GeneHistory[2 * I].Values[G] + S.GeneHistory[2 * I + 1].Values[G]);
					}
				}
				S.PopulationHistory.SetNum(Half);
				S.GeneHistory.SetNum(Half);
				S.HistorySampleInterval *= 2.f;
			}
			CurrentHistoryInterval *= 2.f;
		}
		NextHistoryTime = SimTime + CurrentHistoryInterval;
	}

	for (const int32 Id : NewlyExtinct)
	{
		UE_LOG(LogEvolution, Log, TEXT("Species %s is extinct"), *Species[Id].Name.ToString());
		RecordExtinctionEvent(Species[Id]);
		OnSpeciesExtinct.Broadcast(Id);
	}
	OnStatisticsUpdated.Broadcast();
}

void UEvoSimulation::ResetSelectionTally(FEvoSpecies& S) const
{
	S.SelectionTally = FEvoSelectionTally();
	S.SelectionTally.StartTime = SimTime;
	S.SelectionTally.Deaths.Init(0, EvoDeath::NumCauses());
}

void UEvoSimulation::UpdateSelectionReports()
{
	// Individuals per species and biome (colonisations).
	TArray<int32> BiomeCounts;
	BiomeCounts.SetNumZeroed(Species.Num() * EvoBiomeCount);
	for (const FEvoCreature& C : Creatures)
	{
		if (C.bAlive && Species.IsValidIndex(C.SpeciesId) && Biome.IsValidIndex(C.Cell) && Biome[C.Cell] < EvoBiomeCount)
		{
			++BiomeCounts[C.SpeciesId * EvoBiomeCount + Biome[C.Cell]];
		}
	}
	for (FEvoSpecies& S : Species)
	{
		// Extinct species keep their last report.
		if (S.SelectionTally.CreatureSeconds > 0.0)
		{
			const FEvoSelectionReport Previous = MoveTemp(S.SelectionReport);
			S.SelectionReport = BuildSelectionReport(S);
			// Before the tally is reset: the events read the window's kills.
			DetectReportEvents(S, Previous, BiomeCounts);
		}
		ResetSelectionTally(S);
	}
}

FEvoSelectionReport UEvoSimulation::BuildSelectionReport(const FEvoSpecies& S) const
{
	const FEvoSelectionTally& T = S.SelectionTally;
	FEvoSelectionReport R;
	const double Lived = FMath::Max(T.CreatureSeconds, 1e-6);
	auto DeathsOf = [&T](int32 Cause) { return T.Deaths.IsValidIndex(Cause) ? T.Deaths[Cause] : 0; };
	// Deaths of those born only: a conception that did not develop changes no population (its own pressure below).
	for (int32 Cause = 0; Cause < T.Deaths.Num(); ++Cause)
	{
		R.Deaths += Cause == EvoDeath::Development() ? 0 : T.Deaths[Cause];
	}
	R.StartTime = static_cast<float>(T.StartTime);
	R.WindowSeconds = static_cast<float>(SimTime - T.StartTime);
	R.MeanPopulation = static_cast<float>(Lived / FMath::Max(SimTime - T.StartTime, 1e-6));
	R.Births = T.Births;
	R.SampleEvents = R.Births + R.Deaths;
	R.GrowthPerMinute = static_cast<float>((R.Births - R.Deaths) / FMath::Max(R.MeanPopulation, 1.f) / FMath::Max(R.WindowSeconds, 1e-3f) * 60.0);
	R.MeanLifespan = static_cast<float>(T.LifespanSeconds / Lived);
	// Lifetime risk: death rate per individual and per second, over a natural lifespan.
	auto Risk = [&R, Lived](int32 Deaths) { return static_cast<float>(Deaths / Lived * R.MeanLifespan); };
	R.OldAgeRisk = Risk(DeathsOf(EvoDeath::Fixed(EEvoDeathCause::OldAge)));

	R.FoodEnergy = static_cast<float>(T.FoodEnergy / Lived);
	static_assert(sizeof(R.LocalDiet) == sizeof(T.LocalDiet));
	FMemory::Memcpy(R.LocalDiet, T.LocalDiet, sizeof(R.LocalDiet));
	R.FruitEnergy = static_cast<float>(T.FruitEnergy / Lived);
	R.MeatEnergy = static_cast<float>(T.MeatEnergy / Lived);
	R.Hunts = T.Hunts;
	R.Kills = T.Kills;
	R.AttacksSuffered = T.AttacksSuffered;
	R.Escapes = T.Escapes;
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		R.FoodSources.Add(static_cast<float>(T.FoodSources[F] / Lived));
	}
	R.BasalBurn = static_cast<float>(T.BasalBurn / Lived);
	R.MoveBurn = static_cast<float>(T.MoveBurn / Lived);
	R.ReproductionCost = static_cast<float>(T.ReproductionCost / Lived);
	double EnvironmentBurn = 0.0;
	for (const double Burn : T.FactorBurn)
	{
		EnvironmentBurn += Burn;
	}
	R.EnvironmentBurn = static_cast<float>(EnvironmentBurn / Lived);

	auto Classify = [this](FEvoSelectionPressure& P, bool bCanBeFavorable)
	{
		P.Impact = P.Severity >= Config->VeryUnfavorableSeverity ? EEvoPressureImpact::VeryUnfavorable
			: P.Severity >= Config->UnfavorableSeverity ? EEvoPressureImpact::Unfavorable
			: (bCanBeFavorable && P.Severity <= Config->FavorableSeverity) ? EEvoPressureImpact::Favorable
			: EEvoPressureImpact::Neutral;
	};
	auto Add = [&R](EEvoSelectionPressure Kind, const FText& Name) -> FEvoSelectionPressure&
	{
		FEvoSelectionPressure& P = R.Pressures.AddDefaulted_GetRef();
		P.Kind = Kind;
		P.DisplayName = Name;
		return P;
	};

	// Environment factors: deaths from stress on both sides, plus the energy burnt away from comfort.
	for (int32 F = 0; F < FMath::Min(Factors.Num(), EvoMaxFactors); ++F)
	{
		FEvoSelectionPressure& P = Add(EEvoSelectionPressure::Environment, Factors[F] ? Factors[F]->DisplayName : FText::GetEmpty());
		P.FactorIndex = F;
		P.Deaths = DeathsOf(EvoDeath::Environment(F, false)) + DeathsOf(EvoDeath::Environment(F, true));
		P.LifetimeRisk = Risk(P.Deaths);
		P.EnergyCost = static_cast<float>(T.FactorBurn[F] / FMath::Max(T.BasalBurn, 1e-6));
		P.Severity = P.LifetimeRisk + P.EnergyCost;
		Classify(P, true);
	}

	FEvoSelectionPressure& Food = Add(EEvoSelectionPressure::Food, NSLOCTEXT("EvoSelection", "Food", "Food"));
	Food.Deaths = DeathsOf(EvoDeath::Fixed(EEvoDeathCause::Starvation));
	Food.LifetimeRisk = Risk(Food.Deaths);
	Food.Severity = Food.LifetimeRisk;
	Classify(Food, true);

	// Predation: favourable only when the species is attacked and escapes most attacks.
	FEvoSelectionPressure& Predation = Add(EEvoSelectionPressure::Predation, NSLOCTEXT("EvoSelection", "Predation", "Predation"));
	Predation.Deaths = DeathsOf(EvoDeath::Fixed(EEvoDeathCause::Predation));
	Predation.LifetimeRisk = Risk(Predation.Deaths);
	Predation.EscapeRate = T.AttacksSuffered > 0 ? static_cast<float>(T.Escapes) / T.AttacksSuffered : -1.f;
	Predation.Severity = Predation.LifetimeRisk;
	Classify(Predation, Predation.EscapeRate >= 0.5f);

	// Competition: food lost to bigger grazers, births prevented by crowded cells; favourable for the dominant.
	FEvoSelectionPressure& Competition = Add(EEvoSelectionPressure::Competition, NSLOCTEXT("EvoSelection", "Competition", "Competition"));
	Competition.EnergyCost = T.FoodEnergy > 0.0 ? static_cast<float>(-T.CompetitionEnergy / T.FoodEnergy) : 0.f;
	Competition.BlockedBirthShare = static_cast<float>(T.BlockedReproductions) / FMath::Max(1, T.Reproductions + T.BlockedReproductions);
	Competition.Severity = FMath::Max(0.f, Competition.EnergyCost) + Competition.BlockedBirthShare;
	Classify(Competition, false);
	if (Competition.Impact == EEvoPressureImpact::Neutral && Competition.EnergyCost <= -Config->FavorableSeverity && Competition.BlockedBirthShare <= Config->FavorableSeverity)
	{
		Competition.Impact = EEvoPressureImpact::Favorable;
	}

	// Reproduction: below one offspring per lifetime a population cannot replace itself.
	FEvoSelectionPressure& Reproduction = Add(EEvoSelectionPressure::Reproduction, NSLOCTEXT("EvoSelection", "Reproduction", "Reproduction"));
	Reproduction.LifetimeOffspring = static_cast<float>(T.Births / Lived * R.MeanLifespan);
	Reproduction.Severity = FMath::Max(0.f, 1.f - Reproduction.LifetimeOffspring);
	Classify(Reproduction, false);
	if (Reproduction.Impact == EEvoPressureImpact::Neutral && Reproduction.LifetimeOffspring >= Config->FavorableOffspring)
	{
		Reproduction.Impact = EEvoPressureImpact::Favorable;
	}

	FEvoSelectionPressure& Disease = Add(EEvoSelectionPressure::Disease, NSLOCTEXT("EvoSelection", "Disease", "Disease"));
	Disease.Deaths = DeathsOf(EvoDeath::Fixed(EEvoDeathCause::Disease));
	Disease.LifetimeRisk = Risk(Disease.Deaths);
	Disease.Severity = Disease.LifetimeRisk;
	Classify(Disease, false);

	FEvoSelectionPressure& Catastrophe = Add(EEvoSelectionPressure::Catastrophe, NSLOCTEXT("EvoSelection", "Catastrophes", "Catastrophes"));
	Catastrophe.Deaths = DeathsOf(EvoDeath::Fixed(EEvoDeathCause::Catastrophe));
	Catastrophe.LifetimeRisk = Risk(Catastrophe.Deaths);
	Catastrophe.Severity = Catastrophe.LifetimeRisk;
	Classify(Catastrophe, false);

	// Development: young paid for whose body did not develop (phase 7B). Only shown once it has happened.
	if (DeathsOf(EvoDeath::Development()) > 0)
	{
		FEvoSelectionPressure& Development = Add(EEvoSelectionPressure::Development, NSLOCTEXT("EvoSelection", "Development", "Development"));
		Development.Deaths = DeathsOf(EvoDeath::Development());
		Development.FailedConceptionShare = static_cast<float>(Development.Deaths) / FMath::Max(1, T.Conceptions);
		Development.Severity = Development.FailedConceptionShare;
		Classify(Development, false);
	}

	for (int32 Index = 0; Index < R.Pressures.Num(); ++Index)
	{
		const FEvoSelectionPressure& P = R.Pressures[Index];
		const bool bHarmful = P.Impact == EEvoPressureImpact::Unfavorable || P.Impact == EEvoPressureImpact::VeryUnfavorable;
		if (bHarmful && (R.MainPressure == INDEX_NONE || P.Severity > R.Pressures[R.MainPressure].Severity))
		{
			R.MainPressure = Index;
		}
	}
	return R;
}
