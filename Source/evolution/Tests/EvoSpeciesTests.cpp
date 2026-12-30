// Evolution — when a species parts in two on the same land: two herds that no longer meet do, unless a living hybrid still ties them.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoGenomeConfig.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationLab.h"
#include "Tests/EvoTestCompare.h"
#include "Engine/World.h"

BEGIN_DEFINE_SPEC(FEvoSpeciesSpec, "Evolution.Genetique.Especes", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	static constexpr uint8 Ground = static_cast<uint8>(EEvoHabitatLayer::Ground);
	/** The two herds, and one animal alone between them. */
	TArray<int32> Herds[2];
	int32 Alone = INDEX_NONE;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	FEvoSimulationLab Lab() const { return FEvoSimulationLab(Sim()); }

	/** Steps on foot from a cell to all those of the same land (none: another land). */
	TArray<int32> MeasureWay(int32 From) const
	{
		TArray<int32> Way, Queue = { From };
		Way.Init(INDEX_NONE, Sim().GetGrid().Num());
		Way[From] = 0;
		for (int32 I = 0; I < Queue.Num(); ++I)
		{
			for (const int32 Next : Sim().GetGrid().GetNeighbors(Queue[I]))
			{
				if (Way[Next] == INDEX_NONE && Sim().IsCellLayerOpen(Next, Ground))
				{
					Way[Next] = Way[Queue[I]] + 1;
					Queue.Add(Next);
				}
			}
		}
		return Way;
	}

	TArray<int32> ReadIds() const
	{
		TArray<int32> Out;
		for (const FEvoCreature& C : Sim().GetCreatures())
		{
			Out.Add(C.Id);
		}
		return Out;
	}

	/** Animals of the first species, all in one cell. */
	TArray<int32> Settle(const FEvoGenome& Genome, int32 Cell, int32 Count)
	{
		const TSet<int32> Before(ReadIds());
		Sim().SpawnCreatures(0, Genome, Cell, Count, 2.f);
		TArray<int32> Out;
		for (const int32 Id : ReadIds())
		{
			if (!Before.Contains(Id))
			{
				Lab().SetGenome(Id, Genome);
				Lab().Place(Id, Cell, Ground);
				Out.Add(Id);
			}
		}
		return Out;
	}

	/** Two herds of the first species on one land, far apart and unlike each other, one animal alone half way, and nobody else. */
	bool PartHerds()
	{
		const int32 Home = Game->GetCrowdedCell();
		const TArray<int32> Way = MeasureWay(Home);
		const int32 There = Way.IndexOfByKey(12), Between = Way.IndexOfByKey(6);
		if (!TestTrue(TEXT("La même terre est assez longue pour deux troupeaux"), There != INDEX_NONE && Between != INDEX_NONE))
		{
			return false;
		}
		// Every gene half its range away: another size, another coat, and tempers too far apart to court each other.
		const UEvoGenomeConfig& Genes = *Sim().GetGenomeConfig();
		FEvoGenome Genomes[2] = { Sim().FindSpecies(0)->FounderGenome, Sim().FindSpecies(0)->FounderGenome };
		for (int32 Gene = 0; Gene < Genes.NumGenes(); ++Gene)
		{
			const FEvoGeneDefinition& Definition = Genes.Genes[Gene];
			for (int32 Side = 0; Side < 2; ++Side)
			{
				Genomes[Side].Genes[Gene] = Genomes[Side].Latent[Gene] = FMath::Lerp(Definition.MinValue, Definition.MaxValue, Side == 0 ? 0.25f : 0.75f);
			}
		}
		constexpr int32 HerdSize = 24;
		for (const int32 Id : ReadIds())
		{
			Lab().Kill(Id);
		}
		Herds[0] = Settle(Genomes[0], Home, HerdSize);
		Herds[1] = Settle(Genomes[1], There, HerdSize);
		const TArray<int32> Last = Settle(Genomes[0], Between, 1);
		Alone = Last.IsEmpty() ? INDEX_NONE : Last[0];
		return TestTrue(TEXT("Deux troupeaux et un animal seul"), Herds[0].Num() == HerdSize && Herds[1].Num() == HerdSize && Alone != INDEX_NONE)
			&& TestTrue(TEXT("La règle stricte est celle du jeu : un seul hybride suffit"), Sim().GetConfig()->MaxHybridShare < 0.f);
	}

	/** Species that have lived on the planet, once the simulation has looked for new ones. */
	int32 CountSpecies()
	{
		Lab().CheckSpecies();
		return Sim().GetAllSpecies().Num();
	}
	/** Splits a hybrid has prevented, and those where one of its parents was dead. */
	FIntPoint CountTies() const { return FIntPoint(Sim().GetSpeciationDiagnostics().ParentBridge, Sim().GetSpeciationDiagnostics().LostParentBridge); }

	/** Another launch of the game on the same world. */
	bool Resume()
	{
		const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(*Game));
		Game.Reset();
		Game = MakeUnique<FEvoTestGame>();
		return TestTrue(TEXT("Le monde gardé est remis en place"), Game->Saves().Restore(Game->GetWorld(), *Kept));
	}
END_DEFINE_SPEC(FEvoSpeciesSpec)

void FEvoSpeciesSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartFree();
	});

	It(TEXT("Deux troupeaux du même pays qui ne se rencontrent plus deviennent deux espèces"), [this]()
	{
		if (!PartHerds())
		{
			return;
		}
		const int32 Before = Sim().GetAllSpecies().Num();
		TestEqual(TEXT("Espèces, une de plus"), CountSpecies(), Before + 1);
		TestEqual(TEXT("Aucun hybride ne les liait"), CountTies(), FIntPoint(0, 0));
		// Which of the two keeps the name does not matter: each herd is of one species, and not the other's.
		const int32 First = Sim().FindCreature(Herds[0][0])->SpeciesId, Second = Sim().FindCreature(Herds[1][0])->SpeciesId;
		TestNotEqual(TEXT("Un troupeau et l'autre"), First, Second);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (const int32 Id : Herds[Side])
			{
				TestEqual(TEXT("Un animal et son troupeau"), Sim().FindCreature(Id)->SpeciesId, Side == 0 ? First : Second);
			}
		}
	});

	It(TEXT("Un seul hybride vivant les garde ensemble : avec ses deux parents, puis un, puis aucun, et après une reprise ; à sa mort, elles se séparent"), [this]()
	{
		if (!PartHerds())
		{
			return;
		}
		const int32 Mother = Herds[0][0], Father = Herds[1][0], Before = Sim().GetAllSpecies().Num();
		if (!TestTrue(TEXT("L'animal seul est leur enfant"), Lab().MakeChild(Alone, Mother, Father)))
		{
			return;
		}
		TestEqual(TEXT("Espèces, ses deux parents en vie"), CountSpecies(), Before);
		TestEqual(TEXT("Séparations retenues par lui, dont celles où un parent est mort"), CountTies(), FIntPoint(1, 0));

		Lab().Kill(Mother);
		TestEqual(TEXT("Espèces, sa mère morte"), CountSpecies(), Before);
		TestEqual(TEXT("Séparations retenues par lui, dont une sans sa mère"), CountTies(), FIntPoint(2, 1));

		// The genes of the mother are in the save: nothing else says any more on which side she was.
		if (!Resume())
		{
			return;
		}
		TestEqual(TEXT("Espèces, sa mère morte, partie reprise"), CountSpecies(), Before);
		TestEqual(TEXT("Séparations retenues dans la partie reprise"), CountTies(), FIntPoint(1, 1));

		Lab().Kill(Father);
		TestEqual(TEXT("Espèces, ses deux parents morts"), CountSpecies(), Before);
		if (!Resume())
		{
			return;
		}
		TestEqual(TEXT("Espèces, ses deux parents morts, partie reprise"), CountSpecies(), Before);
		TestEqual(TEXT("Séparations retenues, partie reprise une seconde fois"), CountTies(), FIntPoint(1, 1));

		Lab().Kill(Alone);
		TestEqual(TEXT("Espèces, une fois l'hybride mort"), CountSpecies(), Before + 1);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
		Herds[0].Reset();
		Herds[1].Reset();
		Alone = INDEX_NONE;
	});
}

#endif
