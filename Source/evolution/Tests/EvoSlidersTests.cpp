// Evolution — the three sliders of a new planet, over every world of the sandbox: water, warmth, relief.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Narrative/EvoNames.h"
#include "Planet/EvoPlanetSliders.h"
#include "Save/EvoSaveGame.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Tests/EvoTestCompare.h"
#include "UObject/StrongObjectPtr.h"

BEGIN_DEFINE_SPEC(FEvoSlidersSpec, "Evolution.Gameplay.Curseurs", EvoTest::Quick)
	static UEvoLevelDefinition& Sandbox() { return *EvoTest::FindLevel(EvoTest::Sandbox); }
	/** The world of the level itself, then those it proposes. */
	static TArray<TPair<FString, FEvoPlanetGenParams>> ListWorlds()
	{
		TArray<TPair<FString, FEvoPlanetGenParams>> Out = { { TEXT("Monde du niveau"), Sandbox().Planet } };
		for (const FEvoStartWorld& One : Sandbox().Starts) { Out.Emplace(One.Id.ToString(), One.Planet); }
		return Out;
	}
	static FEvoGameSetup Shape(const FEvoPlanetSliders& Sliders, int32 Seed)
	{
		FEvoGameSetup Out;
		Out.Seed = Seed;
		Out.bOwnPlanet = Sliders.Apply(Sandbox().Planet, Out.Planet);
		return Out;
	}
END_DEFINE_SPEC(FEvoSlidersSpec)

void FEvoSlidersSpec::Define()
{
	It(TEXT("Un curseur laissé en place, ou remis à sa place, ne change rien au monde choisi"), [this]()
	{
		for (const TPair<FString, FEvoPlanetGenParams>& World : ListWorlds())
		{
			const FEvoPlanetSliders At = FEvoPlanetSliders::Read(World.Value);
			FEvoPlanetGenParams Out;
			TestTrue(World.Key + TEXT(" : intact"), !At.Apply(World.Value, Out) && Out.Print() == World.Value.Print());
			if (At.Water > 0.99f) { continue; }
			FEvoPlanetSliders Moved = At;
			Moved.Water = FMath::Min(1.f, At.Water + 0.2f);
			TestTrue(World.Key + TEXT(" : bougé, c'est une autre planète"), Moved.Apply(World.Value, Out) && Out.Print() != World.Value.Print());
			Moved.Water = At.Water;
			TestFalse(World.Key + TEXT(" : remis à sa place"), Moved.Apply(World.Value, Out));
		}
	});

	It(TEXT("Chaque curseur va toujours dans le même sens, sans à-coup, et ne touche que ses propres nombres"), [this]()
	{
		const TCHAR* Names[] = { TEXT("eau"), TEXT("chaleur"), TEXT("relief") };
		for (const TPair<FString, FEvoPlanetGenParams>& World : ListWorlds())
		{
			for (int32 Which = 0; Which < 3; ++Which)
			{
				FEvoPlanetGenParams Last;
				float Jump = 0.f, Back = 0.f;
				bool bAlone = true;
				for (int32 I = 0; I <= 400; ++I)
				{
					FEvoPlanetSliders S = FEvoPlanetSliders::Read(World.Value);
					(Which == 0 ? S.Water : Which == 1 ? S.Warmth : S.Relief) = I / 400.f;
					FEvoPlanetGenParams P;
					S.Apply(World.Value, P);
					if (I > 0)
					{
						const float Step = Which == 0 ? P.OceanCoverage - Last.OceanCoverage : Which == 1 ? (P.GlobalTemperatureOffset - Last.GlobalTemperatureOffset) / 24.f
							: 0.5f * (P.LandHeight - Last.LandHeight + P.RidgeStrength - Last.RidgeStrength);
						Jump = FMath::Max(Jump, FMath::Abs(Step));
						Back = FMath::Min(Back, Step);
						bAlone &= (Which == 0 || P.OceanCoverage == Last.OceanCoverage) && (Which == 1 || P.GlobalTemperatureOffset == Last.GlobalTemperatureOffset)
							&& (Which == 2 || (P.LandHeight == Last.LandHeight && P.RidgeStrength == Last.RidgeStrength));
					}
					Last = P;
				}
				const FString Name = FString::Printf(TEXT("%s, %s"), *World.Key, Names[Which]);
				TestGreaterEqual(Name + TEXT(" : plus grand recul"), Back, 0.f);
				TestLessThan(Name + TEXT(" : plus grand saut entre deux crans"), Jump, 0.02f);
				TestTrue(Name + TEXT(" : ne touche à rien d'autre"), bAlone);
			}
		}
	});

	It(TEXT("Une planète intacte garde son nom, une planète à soi en a un autre"), [this]()
	{
		FEvoGameSetup Plain;
		Plain.Seed = 8919;
		const FEvoGameSetup Own = Shape({ 0.9f, 0.5f, 0.4f }, 8919);
		TestEqual(TEXT("Nom de la planète intacte"), EvoNames::OfPlanet(8919, NAME_None, Plain.GetPrint()).ToString(), EvoNames::OfPlanet(8919).ToString());
		TestNotEqual(TEXT("Nom de la planète à soi"), EvoNames::OfPlanet(8919, NAME_None, Own.GetPrint()).ToString(), EvoNames::OfPlanet(8919).ToString());
	});

	It(TEXT("Une planète à soi garde ses curseurs dans sa sauvegarde et dans le modèle qu'on en tire, sans les laisser à la suivante"), [this]()
	{
		const FEvoTestProfile Profile;
		FEvoTestGame Game;
		UEvoSimulation& Sim = Game.Simulation();
		const FEvoGameSetup Own = Shape({ 0.86f, 0.2f, 0.95f }, 8919);
		if (!TestTrue(TEXT("Les curseurs font une planète à soi"), Own.bOwnPlanet)) { return; }
		Game.Start(&Sandbox(), Own);
		Sim.RunFor(60.f);
		const float Offset = Sim.GetPlanetParams().GlobalTemperatureOffset;
		TestEqual(TEXT("Chaleur demandée"), Offset, Own.Planet.GlobalTemperatureOffset);
		const uint32 Then = Sim.ComputeStateChecksum(), Print = Sim.GetSetup().GetPrint();
		const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(Game));
		FEvoPlanetModel Model;
		Sim.CapturePlanet(Model);

		Game.Start(EvoTest::Sandbox, 5);
		TestTrue(TEXT("La planète suivante n'en hérite pas"), !Sim.GetSetup().bOwnPlanet && Sim.GetPlanetParams().GlobalTemperatureOffset == Sandbox().Planet.GlobalTemperatureOffset);

		TestTrue(TEXT("Reprise, elle est la même avec les siens"), Kept && Sim.RestoreSnapshot(&Sandbox(), Kept->Simulation) && Sim.ComputeStateChecksum() == Then && Sim.GetSetup().GetPrint() == Print && Sim.GetPlanetParams().GlobalTemperatureOffset == Offset);
		FEvoGameSetup FromModel;
		FromModel.Seed = 77;
		Game.Start(&Sandbox(), FromModel, &Model);
		TestTrue(TEXT("Le modèle les garde aussi"), Sim.GetSetup().bOwnPlanet && Sim.GetPlanetParams().GlobalTemperatureOffset == Offset && Sim.GetSetup().ModelPrint != 0);
	});
}

#endif
