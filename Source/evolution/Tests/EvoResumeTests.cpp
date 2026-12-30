// Evolution — a game left and taken up again goes on as if it had never been left.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Simulation/EvoLevelDefinition.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Tests/EvoTestCompare.h"
#include "Engine/World.h"

BEGIN_DEFINE_SPEC(FEvoResumeSpec, "Evolution.Sauvegardes.Reprise", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	TStrongObjectPtr<UEvoSaveGame> Kept;

	void Keep() { Kept.Reset(EvoTest::WriteAndRead(*Game)); }
	/** Another launch of the game, on the world that was kept. */
	bool Resume()
	{
		Game.Reset();
		Game = MakeUnique<FEvoTestGame>();
		return TestTrue(TEXT("Le monde gardé est remis en place"), Kept.IsValid() && Game->Saves().Restore(Game->GetWorld(), *Kept));
	}
	void ExpectSame(const TCHAR* What, const UEvoSaveGame& Expected, const UEvoSaveGame& Actual, EvoTest::EPart Part)
	{
		TestEqual(What, EvoTest::FindDifference(Expected, Actual, Part), FString());
	}
	/** Craters of the meteor told by the chronicle (several at the same place are one gesture). */
	int32 CountImpacts() const
	{
		const FText Name = Game->FindTool(TEXT("DA_Power_Meteor"))->DisplayName;
		int32 Count = 0;
		for (const FEvoIntervention& One : Game->Simulation().GetChronicle().Interventions) { Count += One.Label.ToString() == Name.ToString() ? One.Strokes : 0; }
		return Count;
	}
	bool LaunchMeteor(int32 Cell)
	{
		FText Why;
		return TestTrue(TEXT("La météorite est lancée"), Game->Powers().ExecutePower(Game->FindTool(TEXT("DA_Power_Meteor")), Cell, Why));
	}
END_DEFINE_SPEC(FEvoResumeSpec)

void FEvoResumeSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
	});

	Describe(TEXT("Une partie reprise"), [this]()
	{
		// Kept in the middle of a window of the selection reports and between two updates of every system.
		for (const TCHAR* Level : { EvoTest::Sandbox, EvoTest::Glaciation })
		{
			It(FString::Printf(TEXT("finit exactement comme la partie continue (%s)"), Level), [this, Level]()
			{
				Game->Start(Level);
				Game->Simulation().RunFor(150.3f);
				Keep();
				Game->Simulation().RunFor(120.f);
				const TStrongObjectPtr<UEvoSaveGame> Expected(EvoTest::WriteAndRead(*Game));
				if (!Resume()) { return; }
				Game->Simulation().RunFor(120.f);
				const TStrongObjectPtr<UEvoSaveGame> Actual(EvoTest::WriteAndRead(*Game));
				ExpectSame(TEXT("Biologie, première différence"), *Expected, *Actual, EvoTest::EPart::Life);
				ExpectSame(TEXT("Règles, première différence"), *Expected, *Actual, EvoTest::EPart::Rules);
				ExpectSame(TEXT("Récit, première différence"), *Expected, *Actual, EvoTest::EPart::Story);
			});
		}

		It(TEXT("rouverte aussitôt gardée, n'a rien changé"), [this]()
		{
			Game->Start();
			Game->Simulation().RunFor(90.f);
			Keep();
			// What is left of the rays of mutation, just under the threshold where they stop.
			Kept->Simulation.MutationBoost[0] = 0.00997f;
			if (!Resume()) { return; }
			const TStrongObjectPtr<UEvoSaveGame> Again(EvoTest::WriteAndRead(*Game));
			TestEqual(TEXT("Reste du bonus de mutation"), Again->Simulation.MutationBoost[0], 0.00997f);
			ExpectSame(TEXT("Biologie, première différence"), *Kept, *Again, EvoTest::EPart::Life);
			ExpectSame(TEXT("Règles, première différence"), *Kept, *Again, EvoTest::EPart::Rules);
			ExpectSame(TEXT("Récit, première différence"), *Kept, *Again, EvoTest::EPart::Story);
		});
	});

	Describe(TEXT("Une météorite payée"), [this]()
	{
		BeforeEach([this]()
		{
			Game->Start(EvoTest::Glaciation);
			Game->Clock().SetTimeSpeed(EEvoTimeSpeed::Paused);
			Game->Powers().AddEnergy(1000.f);
		});

		It(TEXT("tombe une seule fois après chaque reprise, sans second paiement"), [this]()
		{
			const float Before = Game->Powers().GetEnergy(), Cost = Game->FindTool(TEXT("DA_Power_Meteor"))->Cost;
			if (!LaunchMeteor(Game->GetCrowdedCell())) { return; }
			Game->Frames(48);
			TestEqual(TEXT("Énergie après le geste"), Game->Powers().GetEnergy(), Before - Cost);
			TestEqual(TEXT("Impacts avant 1,6 seconde"), CountImpacts(), 0);
			Keep();
			// Twice from the same file: neither launch may spend what the other needs.
			for (int32 Launch = 1; Launch <= 2; ++Launch)
			{
				if (!Resume()) { return; }
				Game->Clock().SetTimeSpeed(EEvoTimeSpeed::Paused);
				Game->Frames(30);
				TestEqual(FString::Printf(TEXT("Reprise %d, impacts 0,5 seconde plus tard"), Launch), CountImpacts(), 0);
				Game->Frames(300);
				TestEqual(FString::Printf(TEXT("Reprise %d, impacts à la fin"), Launch), CountImpacts(), 1);
				TestEqual(FString::Printf(TEXT("Reprise %d, énergie"), Launch), Game->Powers().GetEnergy(), Before - Cost);
			}
		});

		It(TEXT("déjà tombée ne retombe pas, et deux météorites tombent toutes les deux"), [this]()
		{
			const int32 Cell = Game->GetCrowdedCell();
			if (!LaunchMeteor(Cell)) { return; }
			Game->Frames(120);
			TestEqual(TEXT("Impact de la première"), CountImpacts(), 1);
			Game->Powers().AddEnergy(1000.f);
			if (!LaunchMeteor(Cell)) { return; }
			Game->Frames(30);
			Game->Powers().AddEnergy(1000.f);
			if (!LaunchMeteor(Cell)) { return; }
			Game->Frames(12);
			Keep();
			if (!Resume()) { return; }
			TestEqual(TEXT("À la reprise"), CountImpacts(), 1);
			TestEqual(TEXT("En chemin"), Game->Powers().GetPendingImpacts().Num(), 2);
			Game->Frames(300);
			TestEqual(TEXT("À la fin"), CountImpacts(), 3);
		});
	});

	Describe(TEXT("Le droit d'annuler un relief"), [this]()
	{
		BeforeEach([this]()
		{
			Game->Start(EvoTest::Glaciation);
			Game->Clock().SetTimeSpeed(EEvoTimeSpeed::Paused);
			Game->Powers().AddEnergy(1000.f);
			FText Why;
			TestTrue(TEXT("Le relief est levé"), Game->Powers().ExecutePower(Game->FindTool(TEXT("DA_Power_Raise")), Game->GetCrowdedCell(), Why));
		});

		It(TEXT("garde le temps qui lui restait quand la partie a été fermée"), [this]()
		{
			Game->Frames(120);
			Keep();
			// This world has already lived for a while before the save is put back.
			Game.Reset();
			Game = MakeUnique<FEvoTestGame>();
			Game->Frames(200, 0.1f);
			TestTrue(TEXT("Le monde gardé est remis en place"), Game->Saves().Restore(Game->GetWorld(), *Kept));
			TestNearlyEqual(TEXT("Secondes restantes, 2 secondes après le geste"), Game->Powers().GetUndoTimeRemaining(), 8.f, 0.05f);
			TestTrue(TEXT("Encore annulable"), Game->Powers().CanUndo());
		});

		It(TEXT("ne revient pas une fois passé"), [this]()
		{
			Game->Frames(120, 0.1f);
			TestFalse(TEXT("Annulable avant de quitter"), Game->Powers().CanUndo());
			Keep();
			if (!Resume()) { return; }
			TestFalse(TEXT("Annulable après la reprise"), Game->Powers().CanUndo());
		});

		It(TEXT("d'une ancienne sauvegarde est considéré comme passé"), [this]()
		{
			Keep();
			Kept->UndoStack.Last().UndoLeft = -1.f;
			if (!Resume()) { return; }
			TestFalse(TEXT("Annulable sans durée connue"), Game->Powers().CanUndo());
		});
	});

	AfterEach([this]()
	{
		Kept.Reset();
		Game.Reset();
		Profile.Reset();
	});
}

#endif
