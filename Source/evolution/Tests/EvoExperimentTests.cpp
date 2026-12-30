// Evolution — experiments: they measure and report, they do not judge. Minutes long, out of the usual selection.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"

/**
 * What becomes of the genomes drawn for a litter, and of the splits when a hybrid has lost a parent. Two series of thirty seeds, thirty minutes, hunters
 * from the fifth: the conditions in which extinctions are compared.
 */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoBirthExperiment, "Evolution.Experiences.Naissances", EvoTest::Long)

void FEvoBirthExperiment::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const int32 First : { 1000, 3000 })
	{
		for (int32 Lot = 0; Lot < 3; ++Lot)
		{
			OutNames.Add(FString::Printf(TEXT("Serie%d.Lot%d"), First, Lot + 1));
			OutCommands.Add(FString::Printf(TEXT("%d"), First + 10 * Lot * 7919));
		}
	}
}

bool FEvoBirthExperiment::RunTest(const FString& Parameters)
{
	const int32 First = FCString::Atoi(*Parameters);
	int32 Alive = 0;
	for (int32 Index = 0; Index < 10; ++Index)
	{
		const FEvoTestProfile Profile;
		FEvoTestGame Game;
		const int32 Seed = First + Index * 7919;
		Game.Start(EvoTest::Sandbox, Seed);

		// Each litter paid for, against what the same parents would have on average: drawn apart, never in the stream of the game.
		const UEvoGenomeConfig& Genes = *Game.Simulation().GetGenomeConfig();
		FRandomStream Apart(Seed);
		double Size = 0.0, SizeSquared = 0.0;
		int32 Litters = 0;
		FEvoSimulationLab(Game.Simulation()).OnConception([&](const FEvoGenome& Mother, const FEvoGenome* Mate, TConstArrayView<FEvoGenome> Young)
		{
			double Got = 0.0, Expected = 0.0;
			for (const FEvoGenome& One : Young) { Got += Genes.GetBodySize(One) / Young.Num(); }
			constexpr int32 Draws = 24;
			for (int32 I = 0; I < Draws; ++I) { Expected += Genes.GetBodySize(Genes.Mutate(Mate ? Genes.Recombine(Mother, *Mate, Apart) : Mother, Apart)) / Draws; }
			Size += Got - Expected;
			SizeSquared += FMath::Square(Got - Expected);
			++Litters;
		});

		// Every genome that lived, to tell exactly from which side of a split a dead parent was.
		TMap<int32, FEvoGenome> Known;
		int32 Splits = 0, WithExact = 0, WithGuess = 0, Exact = 0, Guessed = 0, Judged = 0, Mistaken = 0, Members = 0;
		TArray<int32> Before;
		Before.SetNum(0);
		int32 KnownSpecies = Game.Simulation().GetAllSpecies().Num();
		for (int32 Minute = 0; Minute < 30; ++Minute)
		{
			if (Minute == 5 && Game.Simulation().GetTotalPopulation() >= 60) { Game.AddHunters(); KnownSpecies = Game.Simulation().GetAllSpecies().Num(); }
			for (int32 Second = 0; Second < 60; ++Second)
			{
				for (const FEvoCreature& C : Game.Simulation().GetCreatures()) { if (!Known.Contains(C.Id)) { Known.Add(C.Id, C.Genome); } }
				Game.Simulation().RunFor(1.f);
				const TArray<FEvoSpecies>& All = Game.Simulation().GetAllSpecies();
				for (; KnownSpecies < All.Num(); ++KnownSpecies)
				{
					const FEvoSpecies& Daughter = All[KnownSpecies];
					if (Daughter.ParentSpeciesId == INDEX_NONE || Daughter.SplitKind == EEvoSplitKind::Geographic || Daughter.SplitKind == EEvoSplitKind::Island) { continue; }
					// The two groups are the two species of now.
					float Centre[2][EvoMaxGenes] = {};
					int32 Count[2] = {};
					TMap<int32, uint8> Side;
					for (const FEvoCreature& C : Game.Simulation().GetCreatures())
					{
						if (!C.bAlive || (C.SpeciesId != Daughter.Id && C.SpeciesId != Daughter.ParentSpeciesId)) { continue; }
						const uint8 S = C.SpeciesId == Daughter.Id;
						Side.Add(C.Id, S);
						++Count[S];
						for (int32 G = 0; G < Genes.NumGenes(); ++G) { Centre[S][G] += C.Genome.Genes[G]; }
					}
					if (Count[0] == 0 || Count[1] == 0) { continue; }
					for (int32 S = 0; S < 2; ++S) { for (float& V : Centre[S]) { V /= Count[S]; } }
					const FEvoGeneScales Scales = Genes.MakeGeneScales();
					auto Nearest = [&](const float* G) { return static_cast<uint8>(Scales.Distance(G, Centre[1]) < Scales.Distance(G, Centre[0])); };
					int32 ExactHere = 0, GuessHere = 0;
					for (const FEvoCreature& C : Game.Simulation().GetCreatures())
					{
						if (!Side.Contains(C.Id) || C.ParentId == INDEX_NONE || C.OtherParentId == INDEX_NONE) { continue; }
						++Members;
						uint8 True[2], Guess[2];
						bool bAll = true;
						for (int32 P = 0; P < 2; ++P)
						{
							const int32 ParentId = P == 0 ? C.ParentId : C.OtherParentId;
							const FEvoGenome* Genome = Known.Find(ParentId);
							if (!Genome) { bAll = false; continue; }
							True[P] = Side.Contains(ParentId) ? Side[ParentId] : Nearest(Genome->Genes);
							// The same told only by the genes it handed down.
							double To[2] = {};
							for (const FEvoGeneScales::FScale& Scale : Scales.Scales)
							{
								const int32 G = Scale.Gene;
								const bool bExpressed = C.Origins.IsFather(G) == (P == 1);
								if (C.Origins.IsMutated(G) || (!bExpressed && C.Genome.Latent[G] < 0.f)) { continue; }
								const float Allele = bExpressed ? C.Genome.Genes[G] : C.Genome.Latent[G];
								for (int32 S = 0; S < 2; ++S) { To[S] += Scale.Weight * FMath::Square((Allele - Centre[S][G]) / Scale.Range); }
							}
							Guess[P] = To[1] < To[0];
							++Judged;
							Mistaken += Guess[P] != True[P];
						}
						if (!bAll) { continue; }
						ExactHere += True[0] != True[1];
						GuessHere += Guess[0] != Guess[1];
					}
					++Splits;
					Exact += ExactHere;
					Guessed += GuessHere;
					WithExact += ExactHere > 0;
					WithGuess += GuessHere > 0;
				}
			}
		}
		FEvoSimulationLab(Game.Simulation()).OnConception(nullptr);
		AddInfo(FString::Printf(TEXT("mesure=%d portees=%d ecarttaille=%.6f ecarttaille2=%.8f scissions=%d avecexact=%d avecdevine=%d exacts=%d devines=%d juges=%d erreurs=%d membres=%d"),
			Seed, Litters, Size, SizeSquared, Splits, WithExact, WithGuess, Exact, Guessed, Judged, Mistaken, Members));
		const FEvoConceptionDiagnostics& C = Game.Simulation().GetConceptionDiagnostics();
		const FEvoSpeciationDiagnostics& Checks = Game.Simulation().GetSpeciationDiagnostics();
		double MeanSize = 0.0;
		for (const FEvoCreature& One : Game.Simulation().GetCreatures()) { MeanSize += Genes.GetBodySize(One.Genome) / Game.Simulation().GetTotalPopulation(); }
		AddInfo(FString::Printf(TEXT("graine=%d animaux=%d especes=%d conçus=%d nonviables=%d sansplace=%d plafond=%d nes=%d taille=%.4f separations=%d hybrides=%d hybridesorphelins=%d"),
			Seed, Game.Simulation().GetTotalPopulation(), Game.Simulation().GetLivingSpeciesCount(1), C.Conceived, C.NotViable, C.NoRoom, C.OverCeiling, C.Born, MeanSize, Checks.Splits, Checks.ParentBridge, Checks.LostParentBridge));
		Alive += Game.Simulation().GetTotalPopulation() > 0;
		// Every young conceived is accounted for.
		TestEqual(FString::Printf(TEXT("Graine %d, jeunes conçus retrouvés"), Seed), C.NotViable + C.NoRoom + C.OverCeiling + C.Born, C.Conceived);
	}
	AddInfo(FString::Printf(TEXT("%d parties encore peuplées sur 10"), Alive));
	return true;
}

#endif
