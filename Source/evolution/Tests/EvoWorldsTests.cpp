// Evolution — the worlds a game can start on: each is what its card announces, can be played again and can do without life.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Save/EvoSaveGame.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Tests/EvoTestCompare.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	/** The worlds of the sandbox, those without land included if asked. */
	void ListWorlds(TArray<FString>& OutNames, TArray<FString>& OutCommands, bool bWithoutLand)
	{
		const UEvoLevelDefinition* Sandbox = EvoTest::FindLevel(EvoTest::Sandbox);
		for (const FEvoStartWorld& One : Sandbox->Starts) { if (One.bHasLand || bWithoutLand) { OutNames.Add(One.Id.ToString()); OutCommands.Add(One.Id.ToString()); } }
	}
	int32 CountLand(const UEvoSimulation& Sim)
	{
		int32 Out = 0;
		for (const float Altitude : Sim.GetAltitudes()) { Out += Altitude >= 0.f; }
		return Out;
	}
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoWorldTest, "Evolution.Gameplay.Mondes", EvoTest::Quick)

void FEvoWorldTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const { ListWorlds(OutNames, OutCommands, true); }

bool FEvoWorldTest::RunTest(const FString& Id)
{
	const FEvoTestProfile Profile;
	FEvoTestGame Game;
	UEvoLevelDefinition* Sandbox = EvoTest::FindLevel(EvoTest::Sandbox);
	const FEvoStartWorld& World = *Sandbox->FindStart(FName(*Id));
	const UEvoSimulation& Sim = Game.Simulation();
	FEvoGameSetup Setup;
	Setup.World = World.Id;
	Setup.Seed = 777;

	Game.Start(Sandbox, Setup);
	TestEqual(TEXT("Des terres, comme annoncé"), CountLand(Sim) > 0, World.bHasLand);
	TestEqual(TEXT("Des animaux, comme annoncé"), Sim.GetTotalPopulation() > 0, World.bHasLand);
	TestEqual(TEXT("Humidité du monde"), Sim.GetPlanetParams().HumidityScale, World.Planet.HumidityScale);
	Game.Simulation().RunFor(90.f);
	const uint32 End = Sim.ComputeStateChecksum();
	const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(Game));

	Game.Start(Sandbox, Setup);
	Game.Simulation().RunFor(90.f);
	TestEqual(TEXT("La même planète, jouée une seconde fois"), Sim.ComputeStateChecksum(), End);

	Setup.bWithLife = false;
	Game.Start(Sandbox, Setup);
	Game.Simulation().RunFor(30.f);
	TestTrue(TEXT("Sans vie, personne ne naît"), Sim.GetTotalPopulation() == 0 && Sim.GetAllSpecies().IsEmpty());
	if (World.bHasLand)
	{
		int32 Green = 0;
		for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { if (Sim.IsCellLayerOpen(Cell, 0) && Sim.GetBiomass()[Cell] > Sim.GetBiomass()[Green]) { Green = Cell; } }
		TestTrue(TEXT("La vie s'y apporte ensuite"), Game.Use(TEXT("DA_Power_Life"), Green) && Sim.GetTotalPopulation() > 0);
	}

	// The first game, opened again after another planet, still follows its own rules.
	if (!TestTrue(TEXT("La partie est reprise"), Kept && Game.Simulation().RestoreSnapshot(Sandbox, Kept->Simulation))) { return false; }
	TestTrue(TEXT("La partie reprise est la même, sur le même monde"), Sim.ComputeStateChecksum() == End && Sim.GetSetup().World == World.Id && Sim.GetPlanetParams().HumidityScale == World.Planet.HumidityScale);
	return true;
}

/** Do the first animals live on each world? Five planets, fifteen minutes, nobody plays. Reports, does not judge. */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoWorldExperiment, "Evolution.Experiences.Mondes", EvoTest::Long)

void FEvoWorldExperiment::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const { ListWorlds(OutNames, OutCommands, false); }

bool FEvoWorldExperiment::RunTest(const FString& Id)
{
	UEvoLevelDefinition* Sandbox = EvoTest::FindLevel(EvoTest::Sandbox);
	int32 Alive = 0, Species = 0;
	FString Animals;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const FEvoTestProfile Profile;
		FEvoTestGame Game;
		FEvoGameSetup Setup;
		Setup.World = FName(*Id);
		Setup.Seed = Index == 0 ? Sandbox->Seed : 1000 + Index;
		Game.Start(Sandbox, Setup);
		Game.PlayMinutes(15);
		Alive += Game.Simulation().GetTotalPopulation() >= 10;
		Species += Game.Simulation().GetLivingSpeciesCount(1);
		Animals += FString::Printf(TEXT(" %d"), Game.Simulation().GetTotalPopulation());
	}
	AddInfo(FString::Printf(TEXT("%s : %d planètes habitées sur 5 après quinze minutes, %.1f espèces en moyenne, animaux :%s"), *Id, Alive, Species / 5.f, *Animals));
	return true;
}

#endif
