// Evolution — how a game starts: its climate, its model, the way there, its records.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UI/EvoJourneySubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Planet/EvoPlanetSliders.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"

BEGIN_DEFINE_SPEC(FEvoStartSpec, "Evolution.Gameplay.Depart", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	UEvoJourneySubsystem& Journeys() const { return *UEvoJourneySubsystem::Get(Game->GetWorld()); }

	/** The best result is found again under the choices of the new planet page, for a game that was started from them. */
	void ExpectRecord(const TCHAR* Case, const FEvoGameSetup& Choice, uint32 Print, const FEvoPlanetModel* Model)
	{
		Game->Start(EvoTest::FindLevel(EvoTest::Sandbox), Choice, Model);
		Game->Simulation().RunFor(1.f);
		Game->Saves().RecordGame(Game->GetWorld());
		FEvoGameRecord Same;
		Same.Level = EvoTest::Sandbox;
		Same.World = Choice.World;
		Same.Seed = Choice.Seed;
		Same.ModelPrint = Print;
		Same.bFreeEvolution = Choice.bFreeEvolution;
		Same.bWithLife = Choice.bWithLife;
		TestEqual(FString::Printf(TEXT("Résultats retrouvés pour %s"), Case), Game->Saves().GetRecords(Same).Num(), 1);
	}
	FEvoModelInfo KeepModel(const TCHAR* Name)
	{
		FString Slot;
		TestTrue(TEXT("Le modèle est gardé"), Game->Saves().SaveModel(Game->GetWorld(), Name, &Slot));
		for (const FEvoModelInfo& One : Game->Saves().ListModels()) { if (One.Slot == Slot) { return One; } }
		AddError(FString::Printf(TEXT("Le modèle %s n'est pas dans la liste"), Name));
		return FEvoModelInfo();
	}
END_DEFINE_SPEC(FEvoStartSpec)

void FEvoStartSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
	});

	It(TEXT("Le refroidissement de Glaciation commence avec le temps de la partie, pas avant"), [this]()
	{
		Game->Start(EvoTest::Glaciation);
		const float Rate = Game->Simulation().GetPlanetParams().TemperatureDriftPerMinute;
		TestTrue(TEXT("Ce défi refroidit"), Rate < 0.f);
		TestEqual(TEXT("Dérive au premier instant (°C)"), Game->Simulation().GetGlobalTemperatureDrift(), 0.f);
		Game->Simulation().RunFor(60.f);
		TestNearlyEqual(TEXT("Dérive après une minute (°C)"), Game->Simulation().GetGlobalTemperatureDrift(), Rate, 0.01f);
	});

	It(TEXT("Le premier jour d'une autre planète rend son monde d'origine, même sans écran de chargement"), [this]()
	{
		// B has lived for a while, then the player is on A.
		Game->Start(EvoTest::Sandbox, 4242);
		const TArray<float> Relief(Game->Simulation().GetAltitudes());
		Game->Simulation().RunFor(120.f);
		if (!TestTrue(TEXT("La planète B est gardée"), Game->Planets().KeepNow(Game->GetWorld(), EEvoMomentKind::Kept))) { return; }
		const uint32 B = Game->Planets().GetCurrent()->Id;
		Game->Start(EvoTest::Sandbox, 1000);
		Game->Simulation().RunFor(10.f);

		FText Refused;
		Journeys().TravelToFirstDay(B, EEvoMomentKind::Left, [&Refused](const FText& Why) { Refused = Why; });
		TestTrue(FString::Printf(TEXT("Voyage refusé : %s"), *Refused.ToString()), Refused.IsEmpty());
		uint32 Planet = 0;
		int32 Moment = 0;
		TestNull(TEXT("Le dernier moment de B n'est pas rouvert"), Journeys().TakeSave(Planet, Moment));
		FEvoGameSetup Setup;
		FEvoPlanetModel Model;
		UEvoLevelDefinition* Level = Journeys().TakeLevel(Setup, Model);
		if (!TestNotNull(TEXT("Un nouveau départ est préparé"), Level)) { return; }
		TestEqual(TEXT("Graine de B"), Setup.Seed, 4242);
		TestEqual(TEXT("La partie appartient à B"), Journeys().TakeHome(), B);
		Game->Start(Level, Setup, &Model);
		TestTrue(TEXT("Temps de partie proche de zéro"), Game->Simulation().GetSimTime() < 1.f);
		TestTrue(TEXT("Relief d'origine"), Relief == TArray<float>(Game->Simulation().GetAltitudes()));
	});

	It(TEXT("Un modèle illisible est refusé avant de quitter le monde présent"), [this]()
	{
		FEvoGameSetup Setup;
		FEvoPlanetModel Model;
		TestFalse(TEXT("Départ annoncé"), Journeys().StartGame(EvoTest::FindLevel(EvoTest::Sandbox), Setup, TEXT("AucunModele")));
		TestFalse(TEXT("Le refus est sans explication"), Journeys().GetRefusal().IsEmpty());
		TestNull(TEXT("Rien n'est préparé"), Journeys().TakeLevel(Setup, Model));
	});

	It(TEXT("Le meilleur résultat est retrouvé pour un monde simple, des curseurs, un modèle et un modèle issu de curseurs"), [this]()
	{
		FEvoGameSetup Plain;
		Plain.Seed = 4242;
		ExpectRecord(TEXT("un monde simple"), Plain, Plain.GetPrint(), nullptr);
		const FEvoModelInfo Simple = KeepModel(TEXT("Simple"));

		FEvoGameSetup Shaped = Plain;
		FEvoPlanetSliders Sliders = FEvoPlanetSliders::Read(EvoTest::FindLevel(EvoTest::Sandbox)->Planet);
		Sliders.Water = Sliders.Water > 0.5f ? 0.3f : 0.7f;
		Shaped.bOwnPlanet = Sliders.Apply(EvoTest::FindLevel(EvoTest::Sandbox)->Planet, Shaped.Planet);
		TestTrue(TEXT("Les curseurs changent la planète"), Shaped.bOwnPlanet);
		ExpectRecord(TEXT("des curseurs"), Shaped, Shaped.GetPrint(), nullptr);
		const FEvoModelInfo FromSliders = KeepModel(TEXT("Curseurs"));

		for (const TPair<const TCHAR*, FEvoModelInfo>& Case : { TPair<const TCHAR*, FEvoModelInfo>(TEXT("un modèle"), Simple), TPair<const TCHAR*, FEvoModelInfo>(TEXT("un modèle issu de curseurs"), FromSliders) })
		{
			FEvoPlanetModel Model;
			TestTrue(TEXT("Le modèle se lit"), Game->Saves().LoadModel(Case.Value.Slot, Model));
			FEvoGameSetup Choice;
			Choice.Seed = Case.Value.Seed;
			Choice.World = Case.Value.World;
			ExpectRecord(Case.Key, Choice, Case.Value.Print, &Model);
		}
	});

	It(TEXT("Deux îles gardées en modèle rendent leur relief exact, sans leur passé, et deux graines y font deux vies"), [this]()
	{
		FEvoGameSetup Ocean;
		Ocean.World = TEXT("Ocean");
		Ocean.Seed = 31;
		Game->Start(EvoTest::FindLevel(EvoTest::Sandbox), Ocean);
		UEvoSimulation& Sim = Game->Simulation();
		const int32 West = Sim.GetGrid().FindNearestCell(FVector3f(1.f, -0.42f, 0.1f).GetSafeNormal()), East = Sim.GetGrid().FindNearestCell(FVector3f(1.f, 0.42f, 0.1f).GetSafeNormal());
		for (int32 Pass = 0; Pass < 24 && FMath::Min(Sim.GetAltitudes()[West], Sim.GetAltitudes()[East]) < 0.15f; ++Pass) { Game->Use(TEXT("DA_Power_Raise"), West, 4.f); Game->Use(TEXT("DA_Power_Raise"), East, 4.f); }
		if (!TestTrue(TEXT("Deux îles séparées sortent de l'océan"), Sim.GetAltitudes()[West] > 0.f && Sim.GetAltitudes()[East] > 0.f && Sim.GetLands().Of(West) != Sim.GetLands().Of(East)))
		{
			return;
		}
		Sim.RunFor(240.f);
		TestTrue(TEXT("La vie est apportée sur l'une d'elles"), Game->Use(TEXT("DA_Power_Life"), West) && Sim.GetTotalPopulation() > 0);
		const TArray<float> Relief(Sim.GetAltitudes());
		const FEvoModelInfo Kept = KeepModel(TEXT("Deux îles"));
		TestTrue(TEXT("Sa fiche dit son nom et ses terres"), Kept.Name == TEXT("Deux îles") && Kept.Lands == Sim.GetLands().Num());

		FEvoPlanetModel Model;
		if (!TestTrue(TEXT("Le modèle se lit"), Game->Saves().LoadModel(Kept.Slot, Model))) { return; }
		uint32 Ends[2] = {};
		for (int32 Life = 0; Life < 2; ++Life)
		{
			FEvoGameSetup Setup;
			Setup.Seed = 100 + Life;
			Setup.ModelName = Kept.Name;
			Game->Start(EvoTest::FindLevel(EvoTest::Sandbox), Setup, &Model);
			TestTrue(TEXT("Le relief est celui du modèle"), Relief == TArray<float>(Sim.GetAltitudes()));
			TestTrue(TEXT("Premier jour : une seule espèce, aucun geste, aucun passé"), Sim.GetTotalPopulation() > 0 && Sim.GetAllSpecies().Num() == 1 && Sim.GetSimTime() == 0.f && Sim.GetChronicle().Interventions.IsEmpty());
			Sim.RunFor(60.f);
			Ends[Life] = Sim.ComputeStateChecksum();
			// Started again from the game itself, without the file of the model.
			const FEvoGameSetup Own = Sim.GetSetup();
			const FEvoPlanetModel Shape = Sim.GetStartModel();
			Game->Start(EvoTest::FindLevel(EvoTest::Sandbox), Own, &Shape);
			Sim.RunFor(60.f);
			TestEqual(TEXT("La même graine y refait la même vie"), Sim.ComputeStateChecksum(), Ends[Life]);
		}
		TestNotEqual(TEXT("Vie de l'autre graine"), Ends[1], Ends[0]);
		Game->Saves().DeleteModel(Kept.Slot);
		TestTrue(TEXT("Supprimé, il quitte la liste"), Game->Saves().ListModels().IsEmpty());
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
