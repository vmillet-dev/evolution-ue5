// Evolution — what the game asks for and points at: objectives, challenges, the director and the maps it reads. They judge the world, never change it.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Objectives/EvoDirectorSubsystem.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Engine/World.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoObjectivesSpec, "Evolution.Gameplay.Objectifs", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	/** A challenge anybody wins: one animal alive for that long. */
	UEvoLevelDefinition* MakeEasyChallenge(float Minutes, float MinutesLimit) const
	{
		UEvoLevelDefinition* Level = DuplicateObject<UEvoLevelDefinition>(EvoTest::FindLevel(TEXT("DA_Challenge_Archipelago")), GetTransientPackage());
		UEvoObjective_Endure* Goal = NewObject<UEvoObjective_Endure>(Level);
		Goal->Minutes = Minutes;
		Goal->MinAnimals = 1;
		Level->Objectives = { Goal };
		if (MinutesLimit > 0.f) { Level->Challenge.MinutesLimit = MinutesLimit; }
		return Level;
	}
	void Play(UEvoLevelDefinition* Level, float Seconds)
	{
		FEvoGameSetup Setup;
		Setup.Seed = 12;
		Game->Start(Level, Setup);
		Sim().RunFor(Seconds);
	}
	EEvoGameOutcome GetOutcome() const { return Sim().GetSetup().Outcome; }
END_DEFINE_SPEC(FEvoObjectivesSpec)

void FEvoObjectivesSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
	});

	It(TEXT("Vivre au froid ne compte que les animaux nés et grandis au froid depuis que c'est demandé"), [this]()
	{
		Game->Start(EvoTest::Sandbox);
		UEvoLevelDefinition* Level = Sim().GetLevel();
		const int32 Index = Level->Objectives.IndexOfByPredicate([](const UEvoObjective* One) { const auto* Cold = Cast<UEvoObjective_TemperatureTolerance>(One); return Cold && Cold->bCold && Cold->RequiredNatives > 0; });
		if (!TestNotEqual(TEXT("Rang de l'objectif du froid"), Index, int32(INDEX_NONE))) { return; }
		// Everybody stands where it is freezing, grown up.
		FEvoSimulationSnapshot Cold;
		Sim().CaptureSnapshot(Cold);
		Cold.SimTime = 120.f;
		for (FEvoCreatureSave& C : Cold.Creatures)
		{
			Cold.Temperature[C.Cell] = -10.f;
			C.Age = 40.f;
			C.Ecology.BornAt = 60.f;
		}
		auto GetProgress = [&](int32 Parent, float Birth, float Maturity, float StartTime)
		{
			for (FEvoCreatureSave& C : Cold.Creatures) { C.ParentId = Parent; C.Ecology.BirthTemperature = Birth; C.Ecology.MaturityTemperature = Maturity; }
			Sim().RestoreSnapshot(Level, Cold);
			Game->Objectives().StartLevel(Level, Index, StartTime);
			return Game->Objectives().GetCurrentProgress();
		};
		TestEqual(TEXT("Avancement avec des fondateurs déposés là"), GetProgress(INDEX_NONE, -10.f, -10.f, 30.f), 0.f);
		TestEqual(TEXT("Avancement avec des petits grandis au chaud"), GetProgress(10000, -10.f, -9.f, 30.f), 0.f);
		TestEqual(TEXT("Avancement avec des petits nés avant l'objectif"), GetProgress(10000, -10.f, -10.f, -1.f), 0.f);
		TestGreaterThan(TEXT("Avancement avec des petits nés et grandis au froid"), GetProgress(10000, -10.f, -10.f, 30.f), 0.f);
	});

	It(TEXT("Un défi recommencé après une victoire n'est pas gagné d'avance"), [this]()
	{
		UEvoLevelDefinition* Easy = MakeEasyChallenge(0.5f, 0.f);
		Play(Easy, 40.f);
		TestTrue(TEXT("Gagné à la demi-minute demandée"), GetOutcome() == EEvoGameOutcome::Won && FMath::IsNearlyEqual(Sim().GetSetup().EndTime, 30.f, 5.f));
		Play(Easy, 0.f);
		TestTrue(TEXT("La nouvelle partie est en cours"), GetOutcome() == EEvoGameOutcome::Running);
		Sim().RunFor(40.f);
		TestTrue(TEXT("Elle se gagne à son tour"), GetOutcome() == EEvoGameOutcome::Won);
	});

	It(TEXT("Un défi perdu le reste, même rouvert quand son but serait atteint, et ne rapporte plus rien"), [this]()
	{
		UEvoLevelDefinition* Short = MakeEasyChallenge(0.5f, 0.2f);
		Play(Short, 60.f);
		TestTrue(TEXT("Perdu faute de temps"), GetOutcome() == EEvoGameOutcome::Lost);
		const float Energy = Game->Powers().GetEnergy();
		Game->Objectives().StartLevel(Short, 0, 0.f);
		TestTrue(TEXT("Le but n'est pas atteint après coup"), Game->Objectives().GetCurrentObjectiveIndex() == 0 && !Game->Objectives().IsLevelComplete() && GetOutcome() == EEvoGameOutcome::Lost);
		TestEqual(TEXT("Énergie après la réouverture"), Game->Powers().GetEnergy(), Energy);
	});

	It(TEXT("Le bac à sable ne garde rien d'un défi, et aucune des deux parties ne prend la place de l'autre"), [this]()
	{
		Game->Start(TEXT("DA_Challenge_Archipelago"), 1000);
		Sim().RunFor(5.f);
		Game->Start(EvoTest::Sandbox, 1000);
		TestTrue(TEXT("Retouche libre, aucune limite, partie en cours"), Game->Powers().HasFreeEditing() && Sim().GetResearch().MaxChoices == 0 && !Game->Objectives().IsChallenge() && GetOutcome() == EEvoGameOutcome::Running);
		TestEqual(TEXT("Outils du bac à sable"), Game->Powers().GetAvailablePowers().Num(), Sim().GetLevel()->Powers.Num() + Sim().GetLevel()->Palette.Num());
		if (!TestTrue(TEXT("Le bac à sable est gardé"), Game->Planets().KeepNow(Game->GetWorld(), EEvoMomentKind::Kept))) { return; }
		const uint32 Own = Game->Planets().GetCurrent()->Id;
		Game->Start(TEXT("DA_Challenge_Archipelago"), 1000);
		if (!TestTrue(TEXT("Le défi est gardé"), Game->Planets().KeepNow(Game->GetWorld(), EEvoMomentKind::Kept))) { return; }
		TestNotEqual(TEXT("Planète du défi"), Game->Planets().GetCurrent()->Id, Own);
		TestTrue(TEXT("Le bac à sable a toujours son moment"), Game->Planets().Find(Own) && Game->Planets().Find(Own)->Moments.Num() == 1);
	});

	It(TEXT("Le directeur propose des défis et signale ce qui se passe, et les cartes d'écologie se lisent, sans rien changer au monde"), [this]()
	{
		Game->Start(EvoTest::Sandbox);
		TestTrue(TEXT("Une glace est posée"), Game->Use(TEXT("DA_Power_Ice"), Sim().GetCreatures()[0].Cell));
		Sim().RunFor(65.f);
		const uint32 Before = Sim().ComputeStateChecksum();
		UEvoDirectorSubsystem& Director = *UEvoDirectorSubsystem::Get(Game->GetWorld());
		Director.Analyse();
		TestTrue(TEXT("Des défis du moment et des signaux"), !Director.GetActiveChallenges().IsEmpty() && Director.GetSignalCount() > 0);
		for (const EEvoHeatmapSource Source : { EEvoHeatmapSource::Potential, EEvoHeatmapSource::Refuges, EEvoHeatmapSource::Famine })
		{
			const TArray<float> Map = Sim().GetEcologyMap(Source);
			TestTrue(FString::Printf(TEXT("Carte %s : une valeur de 0 à 1 par case"), *UEnum::GetValueAsString(Source)), Map.Num() == Sim().GetNumCells() && !Map.ContainsByPredicate([](float V) { return !(V >= 0.f && V <= 1.f); }));
		}
		TestEqual(TEXT("Le monde après ces lectures"), Sim().ComputeStateChecksum(), Before);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
