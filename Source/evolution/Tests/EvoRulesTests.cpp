// Evolution — the rules of a game follow the clock of the planet, not the pace of the screen.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Tests/EvoTestCompare.h"

BEGIN_DEFINE_SPEC(FEvoRulesSpec, "Evolution.Gameplay.Horloge", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TStrongObjectPtr<UEvoLevelDefinition> Level;

	/** The sandbox with a first goal reached in two minutes: the second one cools the planet down. */
	void MakeLevel()
	{
		Level.Reset(DuplicateObject<UEvoLevelDefinition>(EvoTest::FindLevel(EvoTest::Sandbox), GetTransientPackage()));
		if (UEvoObjective_Population* Goal = Cast<UEvoObjective_Population>(Level->Objectives[0])) { Goal->TargetPopulation = 40; }
		else { AddError(TEXT("Le premier objectif du bac à sable n'est plus une population")); }
		TestTrue(TEXT("Le deuxième objectif refroidit la planète"), Level->Objectives[1]->ClimateDriftPerMinute < 0.f);
	}
END_DEFINE_SPEC(FEvoRulesSpec)

void FEvoRulesSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		MakeLevel();
	});

	It(TEXT("Un objectif est atteint au même pas quelles que soient la vitesse et la cadence d'image"), [this]()
	{
		struct FCase { const TCHAR* Name; EEvoTimeSpeed Speed; float Frame; };
		const FCase Cases[] = { { TEXT("vitesse x100, 60 images/s"), EEvoTimeSpeed::VeryFast, 1.f / 60.f }, { TEXT("vitesse x100, 30 images/s"), EEvoTimeSpeed::VeryFast, 1.f / 30.f },
			{ TEXT("vitesse x100, 120 images/s"), EEvoTimeSpeed::VeryFast, 1.f / 120.f }, { TEXT("vitesse x10, 60 images/s"), EEvoTimeSpeed::Fast, 1.f / 60.f }, { TEXT("vitesse x1, 10 images/s"), EEvoTimeSpeed::Normal, 1.f / 10.f } };
		constexpr int64 LastStep = 3000;
		TStrongObjectPtr<UEvoSaveGame> Reference;
		for (const FCase& Case : Cases)
		{
			FEvoTestGame Game;
			FEvoGameSetup Setup;
			Setup.Seed = EvoTest::Seed;
			Game.Start(Level.Get(), Setup);
			Game.Clock().SetTimeSpeed(Case.Speed);
			Game.Clock().PauseAtStep(LastStep);
			for (int32 Frame = 0; Frame < 20000 && Game.Simulation().GetStepCount() < LastStep; ++Frame) { Game.Frame(Case.Frame); }
			if (!TestEqual(FString::Printf(TEXT("%s, pas atteint"), Case.Name), Game.Simulation().GetStepCount(), LastStep)) { return; }
			TestEqual(FString::Printf(TEXT("%s, objectif en cours"), Case.Name), Game.Objectives().GetCurrentObjectiveIndex(), 1);
			const TStrongObjectPtr<UEvoSaveGame> Now(EvoTest::WriteAndRead(Game));
			if (!Reference) { Reference.Reset(Now.Get()); continue; }
			TestEqual(FString::Printf(TEXT("%s, seconde où l'objectif a commencé"), Case.Name), Now->ObjectiveStartTime, Reference->ObjectiveStartTime);
			TestEqual(FString::Printf(TEXT("%s, dérive du climat"), Case.Name), Now->Simulation.GlobalTemperatureDrift, Reference->Simulation.GlobalTemperatureDrift);
			TestEqual(FString::Printf(TEXT("%s, première différence de biologie"), Case.Name), EvoTest::FindDifference(*Reference, *Now, EvoTest::EPart::Life), FString());
		}
	});

	It(TEXT("Une partie reprise juste avant le seuil atteint son objectif au même pas"), [this]()
	{
		TStrongObjectPtr<UEvoSaveGame> Before;
		float Expected = -1.f;
		{
			FEvoTestGame Game;
			FEvoGameSetup Setup;
			Setup.Seed = EvoTest::Seed;
			Game.Start(Level.Get(), Setup);
			// A transient level cannot be found again by path: the world is put back in the same launch.
			while (Game.Objectives().GetCurrentObjectiveIndex() == 0 && Game.Simulation().GetSimTime() < 600.f) { Before.Reset(EvoTest::WriteAndRead(Game)); Game.Simulation().RunFor(5.3f); }
			Expected = Game.Objectives().GetCurrentObjective()->StartTime;
			TestTrue(TEXT("Le monde gardé est remis en place"), Game.Simulation().RestoreSnapshot(Level.Get(), Before->Simulation));
			Game.Objectives().StartLevel(Level.Get(), Before->ObjectiveIndex, Before->ObjectiveStartTime);
			TestEqual(TEXT("Objectif en cours à la reprise"), Game.Objectives().GetCurrentObjectiveIndex(), 0);
			Game.Simulation().RunFor(5.3f);
			TestEqual(TEXT("Objectif atteint"), Game.Objectives().GetCurrentObjectiveIndex(), 1);
			TestEqual(TEXT("Seconde où il a été atteint"), Game.Objectives().GetCurrentObjective()->StartTime, Expected);
		}
	});

	It(TEXT("La biodiversité rapporte la même énergie, que le solde bouge souvent ou rarement"), [this]()
	{
		float Reference = -1.f;
		for (const int32 Every : { 1, 18, 120, 480 })
		{
			FEvoTestGame Game;
			Game.Start(EvoTest::Glaciation);
			Game.Powers().AddEnergy(-1000.f);
			UEvoSimulation& Sim = Game.Simulation();
			// Four minutes by halves of a second; a second species settles near the end, between two readings.
			for (int32 Half = 1; Half <= 480; ++Half)
			{
				if (Half == 401)
				{
					const FEvoGenome Founder = Sim.MakeFounderGenome(0);
					Sim.SpawnCreatures(Sim.CreateSpecies(FText::GetEmpty(), Founder), Founder, Game.GetCrowdedCell(), 20, 3.f);
				}
				Sim.RunFor(0.5f);
				// A movement of nothing: the balance is settled, as any gesture or save does.
				if (Half % Every == 0) { Game.Powers().AddEnergy(0.f); }
			}
			TestEqual(TEXT("Espèces établies à la fin de l'essai"), Sim.GetLivingSpeciesCount(Sim.GetConfig()->EstablishedPopulation), 2);
			const float Energy = Game.Powers().GetEnergy();
			TestTrue(TEXT("L'essai ne touche pas le plafond d'énergie"), Energy > 0.f && Energy < Game.Powers().GetMaxEnergy());
			if (Reference < 0.f) { Reference = Energy; }
			TestNearlyEqual(FString::Printf(TEXT("Énergie après quatre minutes, solde arrêté toutes les %.1f secondes"), 0.5f * Every), Energy, Reference, 0.01f);
		}
	});

	AfterEach([this]()
	{
		Level.Reset();
		Profile.Reset();
	});
}

#endif
