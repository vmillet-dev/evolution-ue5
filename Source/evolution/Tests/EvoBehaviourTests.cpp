// Evolution — what the genes of behaviour give and take. They change no body: they act where an animal decides. So the same question is asked again and
// again at many places of a planet, to an animal that has little of the gene, then much of it.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSpeciesArchetype.h"

BEGIN_DEFINE_SPEC(FEvoBehaviourSpec, "Evolution.Genetique.Comportements", EvoTest::Quick)
	static constexpr float Little = 0.1f, Much = 0.9f;

	/** A place far from the others. Best is the neighbour of Home with the most grass, Second the next one. */
	struct FSite { int32 Home = INDEX_NONE, Best = INDEX_NONE, Second = INDEX_NONE; };
	/** Means over all the answers: how often it goes to each neighbour, the grass where it goes, and its share of it. */
	struct FAnswers { double Best = 0., Second = 0., Grass = 0., Share = 0.; };

	/** Attacks on the grazers, and those they came out of alive. */
	struct FAttacks { int32 Made = 0, Escaped = 0; double GetSuccess() const { return Made > 0 ? 1. - double(Escaped) / Made : 0.; } };

	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	TUniquePtr<FEvoSimulationLab> Lab;
	TArray<FSite> Sites;
	/** Species 0 grazes, the hunters have a species of their own. */
	int32 Hunters = INDEX_NONE;
	FEvoGenome Grazer, Hunter;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	FEvoGenome With(FEvoGenome Genome, const TCHAR* Gene, float Value) const { Genome.Set(Sim().GetGenomeConfig()->FindGene(Gene), Value); return Genome; }

	/** A young adult of that body, right there. */
	int32 Add(int32 Species, const FEvoGenome& Genome, int32 Cell)
	{
		if (!Sim().SpawnCreatures(Species, Genome, Cell, 1, 0.f)) { return INDEX_NONE; }
		const int32 Id = Sim().GetCreatures().Last().Id;
		Renew(Id, Genome, Cell, 0.5f);
		return Id;
	}
	void Renew(int32 Id, const FEvoGenome& Genome, int32 Cell, float Energy)
	{
		Lab->SetGenome(Id, Genome);
		Lab->SetEnergy(Id, Energy);
		Lab->Place(Id, Cell, 0);
	}

	void FindSites()
	{
		const TArray<float>& Grass = Sim().GetBiomass();
		const TArray<float>& Heights = Sim().GetAltitudes();
		TSet<int32> Taken;
		for (const FEvoCreature& C : Sim().GetCreatures()) { Taken.Add(C.Cell); }
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell)
		{
			TArray<int32> Around, Next(Sim().GetGrid().GetNeighbors(Cell));
			TArray<float> Weights;
			Sim().GetGrid().GatherCellsInRadius(Cell, 5.f, Around, Weights);
			if (Heights[Cell] < 0.f || Next.ContainsByPredicate([&](int32 One) { return Heights[One] < 0.f; }) || Around.ContainsByPredicate([&](int32 One) { return Taken.Contains(One); })) { continue; }
			Next.Sort([&](int32 A, int32 B) { return Grass[A] > Grass[B]; });
			Sites.Add({ Cell, Next[0], Next[1] });
			Taken.Append(Around);
		}
	}

	/** Lets the grass of a cell grow to a level (units of biomass). */
	void Grow(int32 Cell, float Level) { Sim().ChangePlants({ Cell }, { 1.f }, (Level - Sim().GetBiomass()[Cell]) / Sim().GetMaxBiomass()); }

	/** Where a grazer goes from the home of each site. Everybody is put back in place before each step: only its decision counts. */
	FAnswers Ask(const TCHAR* Gene, float Value, int32 OtherSpecies, const FEvoGenome& Other, int32 OthersEach, int32 FSite::* OthersAt, float MoreAtBest, float MoreAtSecond)
	{
		constexpr int32 Rounds = 30, Steps = 15;
		const FEvoGenome Asked = With(Grazer, Gene, Value);
		TArray<int32> Animals, Others;
		for (const FSite& Site : Sites)
		{
			Animals.Add(Add(0, Asked, Site.Home));
			for (int32 I = 0; I < OthersEach; ++I) { Others.Add(Add(OtherSpecies, Other, Site.*OthersAt)); }
		}
		Lab->Reseed(1);
		FAnswers Out;
		for (int32 Round = 0; Round < Rounds; ++Round)
		{
			for (const FSite& Site : Sites)
			{
				float Around = 0.f;
				for (const int32 One : Sim().GetGrid().GetNeighbors(Site.Home)) { if (One != Site.Best && One != Site.Second) { Around = FMath::Max(Around, Sim().GetBiomass()[One]); } }
				Grow(Site.Best, Around + MoreAtBest);
				Grow(Site.Second, Around + MoreAtSecond);
			}
			TArray<int32> Goes;
			Goes.Init(INDEX_NONE, Sites.Num());
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				// Fed hunters hunt nothing, and a herd that has eaten stays where it is.
				for (int32 I = 0; I < Others.Num(); ++I) { Renew(Others[I], Other, Sites[I / OthersEach].*OthersAt, 1.f); }
				for (int32 S = 0; S < Sites.Num(); ++S) { if (Goes[S] == INDEX_NONE) { Renew(Animals[S], Asked, Sites[S].Home, 0.5f); } }
				Lab->StepCreatures(1);
				for (int32 S = 0; S < Sites.Num(); ++S)
				{
					const FEvoCreature* C = Sim().FindCreature(Animals[S]);
					if (C && Goes[S] == INDEX_NONE) { Goes[S] = C->TargetCell; }
				}
			}
			for (int32 S = 0; S < Sites.Num(); ++S)
			{
				const int32 Cell = Goes[S] == INDEX_NONE ? Sites[S].Home : Goes[S];
				Out.Best += Cell == Sites[S].Best;
				Out.Second += Cell == Sites[S].Second;
				Out.Grass += Sim().GetBiomass()[Cell];
				Out.Share += Sim().GetBiomass()[Cell] / (1. + (OtherSpecies == 0 && Cell == Sites[S].*OthersAt ? OthersEach : 0));
			}
		}
		for (double* One : { &Out.Best, &Out.Second, &Out.Grass, &Out.Share }) { *One /= FMath::Max(1, Rounds * Sites.Num()); }
		Remove(Animals);
		Remove(Others);
		return Out;
	}

	/** Hungry hunters meet grazers in the same cell, again and again, each time with animals that have not met before. */
	FAttacks Attack(int32 PreyEach, float PreySociability, int32 HuntersEach, float HunterSociability)
	{
		constexpr int32 Rounds = 80, Steps = 10;
		const FEvoGenome Prey = With(With(Grazer, TEXT("Caution"), Much), TEXT("Sociability"), PreySociability), Killer = With(Hunter, TEXT("Sociability"), HunterSociability);
		Lab->Reseed(1);
		FAttacks Out;
		for (int32 Round = 0; Round < Rounds; ++Round)
		{
			TArray<int32> Preys, Killers;
			for (const FSite& Site : Sites)
			{
				for (int32 I = 0; I < PreyEach; ++I) { Preys.Add(Add(0, Prey, Site.Home)); }
				for (int32 I = 0; I < HuntersEach; ++I) { Killers.Add(Add(Hunters, Killer, Site.Home)); }
			}
			const auto Count = [this]() { const FEvoSelectionTally& Tally = Sim().GetAllSpecies()[0].SelectionTally; return FIntPoint(Tally.AttacksSuffered, Tally.Escapes); };
			const FIntPoint Before = Count();
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				for (int32 I = 0; I < Preys.Num(); ++I) { Renew(Preys[I], Prey, Sites[I / PreyEach].Home, 0.95f); }
				for (int32 I = 0; I < Killers.Num(); ++I) { Renew(Killers[I], Killer, Sites[I / HuntersEach].Home, 0.3f); }
				Lab->StepCreatures(1);
			}
			const FIntPoint After = Count();
			Out.Made += After.X - Before.X;
			Out.Escaped += After.Y - Before.Y;
			Remove(Preys);
			Remove(Killers);
		}
		return Out;
	}

	void Remove(const TArray<int32>& Animals)
	{
		for (const int32 One : Animals) { Lab->Kill(One); }
		Lab->StepCreatures(1);
	}
END_DEFINE_SPEC(FEvoBehaviourSpec)

void FEvoBehaviourSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->StartAlone(EvoTest::Seed);
		Lab = MakeUnique<FEvoSimulationLab>(Sim());
		int32 Archetype = 0;
		while (Archetype < Sim().GetNumArchetypes() - 1 && Sim().GetArchetype(Archetype)->Diet != EEvoDiet::Carnivore) { ++Archetype; }
		Grazer = Sim().GetAllSpecies()[0].FounderGenome;
		Hunter = Sim().MakeFounderGenome(Archetype);
		Hunters = Sim().CreateSpecies(FText::GetEmpty(), Hunter, Archetype);
		FindSites();
	});

	// One neighbour is far richer than the others, and a hunter stands on it.
	It(TEXT("Un animal prudent laisse l'herbe où un chasseur se tient ; sans chasseur, il mange aussi bien qu'un autre"), [this]()
	{
		const FAnswers Bold = Ask(TEXT("Caution"), Little, Hunters, Hunter, 1, &FSite::Best, 26.f, 0.f), Careful = Ask(TEXT("Caution"), Much, Hunters, Hunter, 1, &FSite::Best, 26.f, 0.f);
		TestLessThan(TEXT("Il gagne : part des choix qui le mènent au chasseur, contre la moitié d'un imprudent"), Careful.Best, 0.5 * Bold.Best);
		TestLessThan(TEXT("Il perd : l'herbe là où il va, contre les trois quarts d'un imprudent"), Careful.Grass, 0.75 * Bold.Grass);
		const FAnswers Quiet = Ask(TEXT("Caution"), Little, 0, Grazer, 0, &FSite::Best, 26.f, 0.f), Same = Ask(TEXT("Caution"), Much, 0, Grazer, 0, &FSite::Best, 26.f, 0.f);
		TestGreaterThan(TEXT("Sans chasseur : l'herbe là où il va, contre neuf dixièmes d'un imprudent"), Same.Grass, 0.9 * Quiet.Grass);
	});

	It(TEXT("Un animal agressif ose l'herbe où un chasseur se tient"), [this]()
	{
		const FAnswers Shy = Ask(TEXT("Aggression"), Little, Hunters, Hunter, 1, &FSite::Best, 26.f, 0.f), Daring = Ask(TEXT("Aggression"), Much, Hunters, Hunter, 1, &FSite::Best, 26.f, 0.f);
		TestGreaterThan(TEXT("Il gagne : l'herbe là où il va, contre un tiers de plus qu'un timide"), Daring.Grass, 1.33 * Shy.Grass);
		TestGreaterThan(TEXT("Il risque : part des choix qui le mènent au chasseur, contre le double d'un timide"), Daring.Best, 2. * Shy.Best);
	});

	// Two rich neighbours: nobody on one, a companion on the other, a little richer.
	It(TEXT("Un animal sociable rejoint un compagnon, et partage son herbe"), [this]()
	{
		const FAnswers Lone = Ask(TEXT("Sociability"), Little, 0, Grazer, 1, &FSite::Second, 20.f, 24.f), Social = Ask(TEXT("Sociability"), Much, 0, Grazer, 1, &FSite::Second, 20.f, 24.f);
		TestGreaterThan(TEXT("Il gagne un compagnon : part des choix qui l'y mènent, contre un solitaire et trois sur dix"), Social.Second, Lone.Second + 0.3);
		TestLessThan(TEXT("Il perd : sa part de l'herbe, contre les trois quarts d'un solitaire"), Social.Share, 0.75 * Lone.Share);
	});

	It(TEXT("Deux animaux sociables veillent l'un sur l'autre : les attaques réussissent moins souvent"), [this]()
	{
		const FAttacks Lone = Attack(2, Little, 1, 0.5f), Social = Attack(2, Much, 1, 0.5f);
		TestGreaterThan(TEXT("Attaques observées"), FMath::Min(Lone.Made, Social.Made), 500);
		TestLessThan(TEXT("Attaques réussies, contre neuf dixièmes de celles sur deux solitaires"), Social.GetSuccess(), 0.9 * Lone.GetSuccess());
	});

	It(TEXT("Deux chasseurs sociables attaquent ensemble : moins d'attaques, plus souvent réussies"), [this]()
	{
		const FAttacks Lone = Attack(1, 0.5f, 2, Little), Social = Attack(1, 0.5f, 2, Much);
		TestGreaterThan(TEXT("Attaques observées"), FMath::Min(Lone.Made, Social.Made), 500);
		TestGreaterThan(TEXT("Ils gagnent : attaques réussies, contre un dixième de plus que deux solitaires"), Social.GetSuccess(), 1.1 * Lone.GetSuccess());
		TestLessThan(TEXT("Ils perdent : nombre d'attaques, contre quatre cinquièmes de deux solitaires"), double(Social.Made), 0.8 * Lone.Made);
	});

	AfterEach([this]()
	{
		Sites.Reset();
		Lab.Reset();
		Game.Reset();
		Profile.Reset();
	});
}

#endif
