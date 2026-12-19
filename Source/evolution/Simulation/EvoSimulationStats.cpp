// Evolution — species statistics, history curves, names and save snapshots.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Planet/EvoHexGrid.h"

void UEvoSimulationSubsystem::UpdateStatistics(bool bRecordHistory)
{
	struct FAccumulator
	{
		int32 Count = 0;
		double Sum[EvoGeneCount] = {};
		double SumSq[EvoGeneCount] = {};
		float Min[EvoGeneCount];
		float Max[EvoGeneCount];
		double Legs = 0.0;
		double HueX = 0.0;
		double HueY = 0.0;
		double Cold = 0.0;
		double Heat = 0.0;
		float BestCold = MAX_flt;
		float BestHeat = -MAX_flt;

		FAccumulator()
		{
			for (int32 G = 0; G < EvoGeneCount; ++G) { Min[G] = 1.f; Max[G] = 0.f; }
		}
	};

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
		for (int32 G = 0; G < EvoGeneCount; ++G)
		{
			const float V = C.Genome.Genes[G];
			A.Sum[G] += V;
			A.SumSq[G] += V * V;
			A.Min[G] = FMath::Min(A.Min[G], V);
			A.Max[G] = FMath::Max(A.Max[G], V);
		}
		A.Legs += C.Genome.LegPairs;
		A.HueX += FMath::Cos(C.Genome.Hue * 2.f * PI);
		A.HueY += FMath::Sin(C.Genome.Hue * 2.f * PI);
		A.Cold += C.Stats.ColdLimit;
		A.Heat += C.Stats.HeatLimit;
		A.BestCold = FMath::Min(A.BestCold, C.Stats.ColdLimit);
		A.BestHeat = FMath::Max(A.BestHeat, C.Stats.HeatLimit);
	}

	TArray<int32> NewlyExtinct;
	for (int32 Id = 0; Id < Species.Num(); ++Id)
	{
		FEvoSpecies& S = Species[Id];
		const FAccumulator& A = Acc[Id];
		S.Population = A.Count;
		S.PeakPopulation = FMath::Max(S.PeakPopulation, A.Count);

		if (A.Count > 0)
		{
			const double InvCount = 1.0 / A.Count;
			for (int32 G = 0; G < EvoGeneCount; ++G)
			{
				const double Mean = A.Sum[G] * InvCount;
				S.GeneMean.Values[G] = static_cast<float>(Mean);
				S.GeneStdDev.Values[G] = static_cast<float>(FMath::Sqrt(FMath::Max(0.0, A.SumSq[G] * InvCount - Mean * Mean)));
				S.GeneMin.Values[G] = A.Min[G];
				S.GeneMax.Values[G] = A.Max[G];
			}
			S.MeanLegPairs = static_cast<float>(A.Legs * InvCount);
			S.MeanHue = FMath::Frac(static_cast<float>(FMath::Atan2(A.HueY, A.HueX) / (2.0 * PI)) + 1.f);
			S.MeanColdLimit = static_cast<float>(A.Cold * InvCount);
			S.MeanHeatLimit = static_cast<float>(A.Heat * InvCount);
			S.BestColdLimit = A.BestCold;
			S.BestHeatLimit = A.BestHeat;
		}
		else if (!S.bExtinct && S.TotalBirths > 0)
		{
			S.bExtinct = true;
			S.ExtinctTime = static_cast<float>(SimTime);
			NewlyExtinct.Add(Id);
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
					for (int32 G = 0; G < EvoGeneCount; ++G)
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
		OnSpeciesExtinct.Broadcast(Id);
	}
	OnStatisticsUpdated.Broadcast();
}

FText UEvoSimulationSubsystem::GenerateSpeciesName()
{
	static const TCHAR* Starts[] = { TEXT("Vel"), TEXT("Mor"), TEXT("Tal"), TEXT("Quen"), TEXT("Bri"), TEXT("Lum"), TEXT("Ost"), TEXT("Fen"), TEXT("Kar"), TEXT("Ny"), TEXT("Sol"), TEXT("Pim") };
	static const TCHAR* Middles[] = { TEXT("a"), TEXT("u"), TEXT("i"), TEXT("o"), TEXT("ae"), TEXT("ou"), TEXT("e") };
	static const TCHAR* Ends[] = { TEXT("pi"), TEXT("nok"), TEXT("lis"), TEXT("ran"), TEXT("bu"), TEXT("tel"), TEXT("mi"), TEXT("dor"), TEXT("ssa"), TEXT("ko") };

	const FString Name = FString(Starts[Rng.RandRange(0, UE_ARRAY_COUNT(Starts) - 1)])
		+ Middles[Rng.RandRange(0, UE_ARRAY_COUNT(Middles) - 1)]
		+ Ends[Rng.RandRange(0, UE_ARRAY_COUNT(Ends) - 1)];
	return FText::AsCultureInvariant(Name);
}

void UEvoSimulationSubsystem::CaptureSnapshot(FEvoSimulationSnapshot& Out) const
{
	Out = FEvoSimulationSnapshot();
	if (!Grid.IsValid())
	{
		return;
	}

	Out.Seed = Seed;
	Out.RandomState = Rng.GetCurrentSeed();
	Out.GridSubdivisions = Grid->GetSubdivisions();
	Out.SimTime = SimTime;
	Out.StepCount = StepCount;
	Out.NextCreatureId = NextCreatureId;
	Out.GlobalTemperatureDrift = GlobalTemperatureDrift;
	Out.Altitude = Altitude;
	Out.Temperature = Temperature;
	Out.TemperatureOffset = TemperatureOffset;
	Out.TransientTemperature = TransientTemperature;
	Out.Humidity = Humidity;
	Out.HumidityOffset = HumidityOffset;
	Out.Fertility = Fertility;
	Out.Biomass = Biomass;
	Out.Species = Species;

	Out.Creatures.Reserve(Creatures.Num());
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive)
		{
			continue;
		}
		FEvoCreatureSave& Save = Out.Creatures.AddDefaulted_GetRef();
		Save.Id = C.Id;
		Save.SpeciesId = C.SpeciesId;
		Save.Generation = C.Generation;
		Save.Genome = C.Genome;
		Save.Cell = C.Cell;
		Save.Energy = C.Energy;
		Save.Health = C.Health;
		Save.Age = C.Age;
		Save.ReproCooldown = C.ReproCooldown;
		Save.LifespanScale = C.LifespanScale;
	}
}

bool UEvoSimulationSubsystem::RestoreSnapshot(UEvoLevelDefinition* InLevel, const FEvoSimulationSnapshot& Snapshot)
{
	if (Snapshot.Version > FEvoSimulationSnapshot::CurrentVersion)
	{
		UE_LOG(LogEvolution, Warning, TEXT("Save version %d is newer than supported %d"), Snapshot.Version, FEvoSimulationSnapshot::CurrentVersion);
		return false;
	}

	LoadConfigs(InLevel);
	InitializeLayers(Snapshot.GridSubdivisions);
	const int32 N = Grid->Num();
	auto CopyLayer = [N](TArray<float>& Dest, const TArray<float>& Source)
	{
		if (Source.Num() == N) { Dest = Source; }
	};
	if (Snapshot.Altitude.Num() != N)
	{
		UE_LOG(LogEvolution, Warning, TEXT("Save grid does not match (%d cells, expected %d)"), Snapshot.Altitude.Num(), N);
		return false;
	}

	Seed = Snapshot.Seed;
	Rng.Initialize(Snapshot.RandomState);
	SimTime = Snapshot.SimTime;
	StepCount = Snapshot.StepCount;
	NextCreatureId = Snapshot.NextCreatureId;
	GlobalTemperatureDrift = Snapshot.GlobalTemperatureDrift;
	Accumulator = 0.f;
	NextStatsTime = SimTime;
	NextHistoryTime = SimTime;
	CurrentHistoryInterval = Snapshot.Species.Num() > 0 ? Snapshot.Species[0].HistorySampleInterval : Config->HistoryInterval;

	CopyLayer(Altitude, Snapshot.Altitude);
	CopyLayer(Temperature, Snapshot.Temperature);
	CopyLayer(TemperatureOffset, Snapshot.TemperatureOffset);
	CopyLayer(TransientTemperature, Snapshot.TransientTemperature);
	CopyLayer(Humidity, Snapshot.Humidity);
	CopyLayer(HumidityOffset, Snapshot.HumidityOffset);
	CopyLayer(Fertility, Snapshot.Fertility);
	CopyLayer(Biomass, Snapshot.Biomass);

	RecomputeWaterInfluence();
	ClassifyBiomes();
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		BiomassCapacity[Cell] = ComputePlantCapacity(Cell);
	}

	Species = Snapshot.Species;
	for (FEvoSpecies& S : Species)
	{
		S.DeathsByCause.SetNumZeroed(static_cast<int32>(EEvoDeathCause::Count));
	}

	const FEvoCreatureTuning& Tuning = Config->Creature;
	Creatures.Reset(Snapshot.Creatures.Num());
	for (const FEvoCreatureSave& Save : Snapshot.Creatures)
	{
		if (!Grid->IsValidCell(Save.Cell))
		{
			continue;
		}
		FEvoCreature& C = Creatures.AddDefaulted_GetRef();
		C.Id = Save.Id;
		C.SpeciesId = Save.SpeciesId;
		C.Generation = Save.Generation;
		C.Genome = Save.Genome;
		C.Stats = GenomeConfig->ComputeStats(Save.Genome, Tuning);
		C.LifespanScale = Save.LifespanScale;
		C.Stats.Lifespan *= C.LifespanScale;
		C.Cell = Save.Cell;
		C.FacingCell = Grid->GetNeighbors(Save.Cell)[0];
		C.Energy = Save.Energy;
		C.Health = Save.Health;
		C.Age = Save.Age;
		C.ReproCooldown = Save.ReproCooldown;
		C.ThinkTimer = Rng.FRandRange(0.f, Tuning.ThinkInterval);
	}
	RebuildOccupancy();

	++TerrainVersion;
	++WorldGeneration;
	for (int32& Version : ChunkVersions)
	{
		++Version;
	}

	bRunning = true;
	TimeSpeed = EEvoTimeSpeed::Normal;
	SpeedBeforePause = EEvoTimeSpeed::Normal;
	UpdateStatistics(false);

	UE_LOG(LogEvolution, Log, TEXT("Simulation restored: t=%.1fs, %d creatures, %d species"), SimTime, Creatures.Num(), Species.Num());
	OnSimulationStarted.Broadcast();
	return true;
}
