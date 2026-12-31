// Evolution — the comparison the other tests rely on: a change is found, named, and told in its own part.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Save/EvoSaveGame.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Tests/EvoTestCompare.h"

BEGIN_DEFINE_SPEC(FEvoCompareSpec, "Evolution.Rapide.Comparaison", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	TStrongObjectPtr<UEvoSaveGame> One, Other;

	/** Found in the part it belongs to, with its path, and in no other. */
	void Expect(EvoTest::EPart Part, const TCHAR* Where)
	{
		for (const EvoTest::EPart Each : { EvoTest::EPart::Life, EvoTest::EPart::Rules, EvoTest::EPart::Story })
		{
			const FString Found = EvoTest::FindDifference(*One, *Other, Each);
			if (Each == Part) { TestTrue(FString::Printf(TEXT("Différence « %s » située à %s"), *Found, Where), Found.Contains(Where)); }
			else { TestEqual(TEXT("Différence annoncée dans une autre partie"), Found, FString()); }
		}
	}
END_DEFINE_SPEC(FEvoCompareSpec)

void FEvoCompareSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
		Game->Simulation().RunFor(30.f);
		One.Reset(EvoTest::WriteAndRead(*Game));
		Other.Reset(EvoTest::WriteAndRead(*Game));
	});

	It(TEXT("Deux sauvegardes du même instant sont identiques"), [this]()
	{
		for (const EvoTest::EPart Each : { EvoTest::EPart::Life, EvoTest::EPart::Rules, EvoTest::EPart::Story }) { TestEqual(TEXT("Différence"), EvoTest::FindDifference(*One, *Other, Each), FString()); }
	});

	It(TEXT("Le délai de décision d'un animal est une différence de biologie"), [this]()
	{
		Other->Simulation.Creatures[3].ThinkTimer += 0.01f;
		Expect(EvoTest::EPart::Life, TEXT("ThinkTimer"));
	});

	It(TEXT("Un sens déplacé sur la tête est une différence de biologie"), [this]()
	{
		for (UEvoSaveGame* Each : { One.Get(), Other.Get() })
		{
			FEvoBodyGenome& Body = Each->Simulation.Creatures[0].Genome.BodyGraph;
			Body.Version = FMath::Max<uint8>(Body.Version, 1);
			Body.NumSenses = 1;
		}
		Other->Simulation.Creatures[0].Genome.BodyGraph.Senses[0].Height += 0.25f;
		Expect(EvoTest::EPart::Life, TEXT("Senses[0]"));
	});

	It(TEXT("Chaque attribut d'un sens compte dans l'empreinte actuelle, à nombre de sens égal"), [this]()
	{
		UEvoSimulation& Sim = Game->Simulation();
		FEvoSimulationLab Lab(Sim);
		const FEvoCreature& Animal = Sim.GetCreatures()[0];
		FEvoGenome Genome = Animal.Genome;
		FEvoBodyGenome& Body = Genome.BodyGraph;
		Body.Version = FEvoBodyGenome::CurrentVersion;
		Body.NumSenses = 1;
		FEvoSenseSlotGene& Sense = Body.Senses[0];
		Sense = FEvoSenseSlotGene();
		Sense.Key = 1;
		Sense.Kind = EEvoSenseSlotKind::Eye;
		if (!TestTrue(TEXT("Génome en place"), Lab.SetGenome(Animal.Id, Genome))) { return; }
		const FEvoSenseSlotGene Original = Sense;
		const uint32 Current = Sim.ComputeStateChecksum();
		const uint32 Legacy = Sim.ComputeStateChecksum(UEvoSimulation::EChecksum::V20);
		auto Check = [&](const TCHAR* Name)
		{
			Lab.SetGenome(Animal.Id, Genome);
			TestTrue(Name, Sim.ComputeStateChecksum() != Current);
			TestEqual(TEXT("Compatibilité V20"), Sim.ComputeStateChecksum(UEvoSimulation::EChecksum::V20), Legacy);
			Sense = Original;
		};
		Sense.Key = 2;
		Check(TEXT("Identifiant"));
		Sense.Kind = EEvoSenseSlotKind::Ear;
		Check(TEXT("Nature"));
		Sense.bPaired = false;
		Check(TEXT("Symétrie"));
		Sense.Position += 0.25f;
		Check(TEXT("Position"));
		Sense.Height += 0.25f;
		Check(TEXT("Hauteur"));
	});

	It(TEXT("L'énergie divine est une différence de règles"), [this]()
	{
		Other->DivineEnergy += 1.f;
		Expect(EvoTest::EPart::Rules, TEXT("DivineEnergy"));
	});

	It(TEXT("Un événement en moins est une différence de récit"), [this]()
	{
		if (!TestTrue(TEXT("Cette partie a des événements"), Other->Simulation.Events.Num() > 0)) { return; }
		Other->Simulation.Events.Pop();
		Expect(EvoTest::EPart::Story, TEXT("Events"));
	});

	It(TEXT("Un cumul du rapport de sélection est une différence de récit, pas de biologie"), [this]()
	{
		Other->Simulation.Species[0].SelectionTally.Births += 1;
		Expect(EvoTest::EPart::Story, TEXT("SelectionTally.Births"));
	});

	AfterEach([this]()
	{
		One.Reset();
		Other.Reset();
		Game.Reset();
		Profile.Reset();
	});
}

#endif
