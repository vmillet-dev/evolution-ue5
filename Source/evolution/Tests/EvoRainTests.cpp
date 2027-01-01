// Evolution — the rain of a planet: forests far from the water, and a climate that stays that of the game or of the model it began with.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Simulation/EvoGameSetup.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSnapshot.h"

BEGIN_DEFINE_SPEC(FEvoRainSpec, "Evolution.Environnement.Pluie", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	const UEvoSimulation& Sim() const { return Game->Simulation(); }

	/** The planet of a world and a seed, without its life. Contrast: another than that of the world. */
	void Open(const FEvoStartWorld& World, int32 Seed, TOptional<float> Contrast = {}, const FEvoPlanetModel* Model = nullptr)
	{
		FEvoGameSetup Setup;
		Setup.World = World.Id;
		Setup.Seed = Seed;
		Setup.bWithLife = false;
		Setup.bOwnPlanet = Contrast.IsSet();
		Setup.Planet = World.Planet;
		Setup.Planet.RainContrast = Contrast.Get(0.f);
		Game->Start(EvoTest::FindLevel(EvoTest::Sandbox), Setup, Model);
	}

	/** Wooded cells next to the water and further, and cells of the shore without a wood. */
	struct FWoods { int32 Shore = 0, Inland = 0, BareShore = 0; };
	FWoods CountWoods() const
	{
		FWoods Out;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell)
		{
			if (Sim().GetAltitudes()[Cell] < 0.f) { continue; }
			const bool bShore = Sim().GetGrid().GetNeighbors(Cell).ContainsByPredicate([this](int32 Near) { return Sim().GetAltitudes()[Near] < 0.f; });
			const bool bWood = Sim().HasCanopy(Cell);
			Out.Shore += bWood && bShore;
			Out.Inland += bWood && !bShore;
			Out.BareShore += !bWood && bShore;
		}
		return Out;
	}

	/** Largest gap between what two climates tend to, cell by cell. */
	static float FindGap(const TArray<float>& A, const TArray<float>& B)
	{
		float Out = A.Num() == B.Num() ? 0.f : 1.f;
		for (int32 Cell = 0; Cell < A.Num() && Cell < B.Num(); ++Cell) { Out = FMath::Max(Out, FMath::Abs(A[Cell] - B[Cell])); }
		return Out;
	}
	TArray<float> ReadMoisture() const
	{
		TArray<float> Out;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell) { Out.Add(Sim().GetSettledHumidity(Cell)); }
		return Out;
	}
END_DEFINE_SPEC(FEvoRainSpec)

void FEvoRainSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
	});
	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});

	It(TEXT("Sur les mondes qui ont de grandes terres, des forêts poussent loin de l'eau et une partie des côtes reste nue"), [this]()
	{
		for (const TCHAR* World : { TEXT("Generated"), TEXT("Plain") })
		{
			for (const int32 Seed : { 8919, 64352, 1000 })
			{
				Open(*EvoTest::FindLevel(EvoTest::Sandbox)->FindStart(World), Seed);
				const FWoods Woods = CountWoods();
				TestTrue(FString::Printf(TEXT("%s, graine %d : %d cases boisées loin de l'eau, %d au bord, %d cases de rive sans arbres"), World, Seed, Woods.Inland, Woods.Shore, Woods.BareShore),
					Woods.Inland >= 80 && Woods.BareShore >= 60);
			}
		}
	});

	It(TEXT("Sans contraste, l'humidité ne dépend que de la mer et du chaud : c'est le climat des parties d'avant"), [this]()
	{
		Open(*EvoTest::FindLevel(EvoTest::Sandbox)->FindStart(TEXT("Generated")), EvoTest::Seed, 0.f);
		TestEqual(TEXT("Cases boisées loin de l'eau"), CountWoods().Inland, 0);
	});

	It(TEXT("Le premier troupeau naît à découvert, au milieu des terres les plus vertes et non dans une oasis"), [this]()
	{
		for (int32 Index = 0; Index < 10; ++Index)
		{
			Game->StartAlone(1000 + 7919 * Index);
			// Grass the land its first generations walk can bear: around the best open place of the planet, and around the one where the herd was released.
			auto GetGrass = [this](int32 Middle)
			{
				TArray<int32> Around;
				TArray<float> Weights;
				Sim().GetGrid().GatherCellsInRadius(Middle, 9.f, Around, Weights);
				float Out = 0.f;
				for (const int32 Cell : Around) { Out += Sim().GetBiomassCapacity()[Cell] / Around.Num(); }
				return Out;
			};
			float Best = 0.f;
			for (int32 Cell = 0; Cell < Sim().GetNumCells(); ++Cell) { Best = Sim().GetAltitudes()[Cell] >= 0.f && !Sim().HasCanopy(Cell) ? FMath::Max(Best, GetGrass(Cell)) : Best; }
			const int32 Born = Sim().GetEvents()[0].Context.Cell;
			const float Share = GetGrass(Born) / Best;
			TestTrue(FString::Printf(TEXT("Graine %d : %.0f %% de l'herbe du meilleur endroit, %s"), 1000 + 7919 * Index, 100.f * Share, Sim().HasCanopy(Born) ? TEXT("sous les arbres") : TEXT("à découvert")),
				Share > 0.9f && !Sim().HasCanopy(Born));
		}
	});

	It(TEXT("Une nouvelle planète commence le matin de son premier troupeau, où qu'il naisse"), [this]()
	{
		for (int32 Index = 0; Index < 10; ++Index)
		{
			Game->StartAlone(1000 + 7919 * Index);
			auto CountInTheDark = [this]()
			{
				int32 Out = 0;
				for (const FEvoCreature& Creature : Sim().GetCreatures()) { Out += Sim().IsCellNight(Creature.Cell); }
				return Out;
			};
			TestEqual(FString::Printf(TEXT("Graine %d : animaux dans la nuit à l'ouverture"), 1000 + 7919 * Index), CountInTheDark(), 0);
			Game->Simulation().RunFor(60.f);
			// Near a pole in winter the day is short: some have walked into the evening.
			TestTrue(FString::Printf(TEXT("Graine %d : %d animaux sur %d dans la nuit après une minute"), 1000 + 7919 * Index, CountInTheDark(), Sim().GetCreatures().Num()), CountInTheDark() * 4 <= Sim().GetCreatures().Num());
		}
	});

	It(TEXT("Une partie reprise garde sa pluie, et une partie qui n'en avait pas garde son climat"), [this]()
	{
		const FEvoStartWorld& World = *EvoTest::FindLevel(EvoTest::Sandbox)->FindStart(TEXT("Generated"));
		Open(World, EvoTest::Seed);
		const TArray<float> Rainy = ReadMoisture();
		FEvoSimulationSnapshot Snapshot;
		Sim().CaptureSnapshot(Snapshot);
		Open(World, 77);
		TestTrue(TEXT("La partie est remise en place"), Game->Simulation().RestoreSnapshot(Sim().GetLevel(), Snapshot));
		TestNearlyEqual(TEXT("Écart d'humidité après la reprise"), FindGap(ReadMoisture(), Rainy), 0.f, 1e-5f);

		Open(World, EvoTest::Seed, 0.f);
		const TArray<float> Even = ReadMoisture();
		TestTrue(TEXT("La pluie change le climat de cette graine"), FindGap(Even, Rainy) > 0.2f);
		// As they were written before version 21: their world has a contrast today, their save knows nothing of it.
		Sim().CaptureSnapshot(Snapshot);
		Snapshot.Setup.bOwnPlanet = false;
		Snapshot.Version = 20;
		TestTrue(TEXT("La partie d'avant est remise en place"), Game->Simulation().RestoreSnapshot(Sim().GetLevel(), Snapshot));
		TestNearlyEqual(TEXT("Écart d'humidité d'une partie d'avant"), FindGap(ReadMoisture(), Even), 0.f, 1e-5f);
	});

	It(TEXT("Une planète gardée comme modèle emporte sa pluie, même sous une autre graine"), [this]()
	{
		const FEvoStartWorld& World = *EvoTest::FindLevel(EvoTest::Sandbox)->FindStart(TEXT("Generated"));
		Open(World, EvoTest::Seed);
		const TArray<float> Kept = ReadMoisture();
		FEvoPlanetModel Model;
		Sim().CapturePlanet(Model);
		Open(World, 77, {}, &Model);
		TestNearlyEqual(TEXT("Écart d'humidité avec le modèle"), FindGap(ReadMoisture(), Kept), 0.f, 1e-4f);
		const uint32 WithRain = Model.Print();
		Model.Rainfall.Reset();
		TestNotEqual(TEXT("Empreinte du modèle, avec et sans sa pluie"), WithRain, Model.Print());
		Open(World, 77, {}, &Model);
		TestEqual(TEXT("Un modèle d'avant la pluie : cases boisées loin de l'eau"), CountWoods().Inland, 0);
	});
}

#endif
