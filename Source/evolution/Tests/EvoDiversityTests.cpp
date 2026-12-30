// Evolution — what life becomes on its own: how many animals, how many species and how they parted, how different the members of a species are. One line per
// planet in Saved/Automation/Telemetry/Diversite.csv (plain ASCII and commas: no accent there).

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSpeciesTypes.h"

namespace
{
	/** Spread of the genes among the living members of a species, each gene with the weight it has in the birth of a species; averaged over the animals. */
	double MeasureGenes(const UEvoSimulation& Sim)
	{
		const UEvoGenomeConfig& Genes = *Sim.GetGenomeConfig();
		struct FSpread { double Sum[EvoMaxGenes] = {}, Squares[EvoMaxGenes] = {}; int32 Count = 0; };
		TMap<int32, FSpread> Species;
		for (const FEvoCreature& C : Sim.GetCreatures())
		{
			FSpread& One = Species.FindOrAdd(C.SpeciesId);
			++One.Count;
			for (int32 G = 0; G < Genes.NumGenes(); ++G) { One.Sum[G] += C.Genome.Genes[G]; One.Squares[G] += FMath::Square(double(C.Genome.Genes[G])); }
		}
		double Out = 0., Weights = 0.;
		for (int32 G = 0; G < Genes.NumGenes(); ++G)
		{
			Weights += Genes.Genes[G].SpeciationWeight;
			for (const TPair<int32, FSpread>& Item : Species)
			{
				const FSpread& One = Item.Value;
				Out += Genes.Genes[G].SpeciationWeight * One.Count * FMath::Sqrt(FMath::Max(0., One.Squares[G] / One.Count - FMath::Square(One.Sum[G] / One.Count)));
			}
		}
		return Sim.GetCreatures().IsEmpty() || Weights <= 0. ? 0. : Out / Weights / Sim.GetCreatures().Num();
	}
}

/**
 * Ten planets, thirty minutes, nobody plays: with every gene possible from the first day, then the same with hunters released once there is a herd to hunt.
 * Observes and tells; an extinction is a result like another. To be compared before and after a change of the rules of life.
 */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoDiversityExperiment, "Evolution.Experiences.Diversite", EvoTest::Long)

void FEvoDiversityExperiment::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	OutNames = { TEXT("Sans chasseurs"), TEXT("Avec des chasseurs") };
	OutCommands = { TEXT("0"), TEXT("10") };
}

bool FEvoDiversityExperiment::RunTest(const FString& HunterMinute)
{
	SetTelemetryStorage(TEXT("Diversite"));
	constexpr int32 Planets = 10, Minutes = 30;
	static const TPair<EEvoSplitKind, const TCHAR*> Kinds[] = { { EEvoSplitKind::Geographic, TEXT("Separees par le relief") }, { EEvoSplitKind::Island, TEXT("Separees par la mer") }, { EEvoSplitKind::Climatic, TEXT("Separees par le climat") },
		{ EEvoSplitKind::Ecological, TEXT("Separees par la nourriture") }, { EEvoSplitKind::Behavioural, TEXT("Separees par le mode de vie") } };
	int32 Inhabited = 0, Living = 0, Born = 0;
	FString Animals;
	for (int32 Index = 0; Index < Planets; ++Index)
	{
		const int32 Seed = 1000 + 7919 * Index;
		const FEvoTestProfile Profile;
		FEvoTestGame Game;
		Game.StartAlone(Seed);
		Game.PlayMinutes(Minutes, FCString::Atoi(*HunterMinute));
		const UEvoSimulation& Sim = Game.Simulation();
		TMap<FString, double> Line = { { TEXT("Animaux"), double(Sim.GetTotalPopulation()) }, { TEXT("Chasseurs"), double(Sim.GetPopulationByDiet(EEvoDiet::Carnivore)) }, { TEXT("Especes vivantes"), double(Sim.GetLivingSpeciesCount()) },
			{ TEXT("Ecart des genes dans une espece"), MeasureGenes(Sim) } };
		int32 Gone = 0, Daughters = 0, Generation = 0, High = 0;
		for (const auto& Kind : Kinds) { Line.Add(Kind.Value, 0.); }
		for (const FEvoSpecies& One : Sim.GetAllSpecies())
		{
			Gone += One.bExtinct;
			Generation = FMath::Max(Generation, One.MaxGeneration);
			if (One.ParentSpeciesId == INDEX_NONE) { continue; }
			++Daughters;
			for (const auto& Kind : Kinds) { if (One.SplitKind == Kind.Key) { Line[Kind.Value] += 1.; } }
		}
		for (const FEvoCreature& C : Sim.GetCreatures()) { High += C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy); }
		Line.Append(TMap<FString, double>{ { TEXT("Especes nees"), double(Daughters) }, { TEXT("Especes eteintes"), double(Gone) }, { TEXT("Generations"), double(Generation) }, { TEXT("Dans les arbres"), double(High) },
			{ TEXT("Prises faites avec les mains"), double(Sim.GetCarryLedger().Grasps) } });
		AddTelemetryData(Line, FString::Printf(TEXT("Graine %d"), Seed));
		Inhabited += Sim.GetTotalPopulation() > 0;
		Living += Sim.GetLivingSpeciesCount();
		Born += Daughters;
		Animals += FString::Printf(TEXT(" %d"), Sim.GetTotalPopulation());
	}
	const FString Summary = FString::Printf(TEXT("%d planètes habitées sur %d après %d minutes, %.1f espèces vivantes et %.1f nées en moyenne, animaux :%s"), Inhabited, Planets, Minutes, double(Living) / Planets, double(Born) / Planets, *Animals);
	if (2 * Inhabited < Planets || Born == 0) { AddWarning(Summary); } else { AddInfo(Summary); }
	return true;
}

#endif
