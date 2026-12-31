// Evolution — why an animal goes where it goes: each reason weighs as it should, and keeping them changes nothing.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Simulation/EvoDecision.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"

BEGIN_DEFINE_SPEC(FEvoDecisionSpec, "Evolution.Rapide.Decisions", EvoTest::Quick)
	/** A grazer on the ground, half fed, that fears hunters and likes its own kind. */
	static FEvoChooser MakeGrazer()
	{
		FEvoChooser Out;
		Out.Layers = { 0, 1 };
		Out.Hunger = 0.5f;
		Out.Fear = 4.f;
		Out.HerdAttraction = 1.f;
		Out.CrowdPenalty = 0.5f;
		Out.DistancePenalty = 1.f;
		Out.LayerChangePenalty = 2.f;
		return Out;
	}
	static FEvoChooser MakeHunter()
	{
		FEvoChooser Out = MakeGrazer();
		Out.Fear = 0.f;
		Out.bEatsMeat = Out.bHunting = true;
		Out.PreyAttraction = 3.f;
		return Out;
	}
	static FEvoPlace MakePlace(int32 Cell, float Food = 0.f)
	{
		FEvoPlace Out;
		Out.Cell = Cell;
		Out.Food = Food;
		return Out;
	}
	static FEvoWorth Weigh(const FEvoChooser& Who, TFunctionRef<void(FEvoPlace&)> Change)
	{
		FEvoPlace Place = MakePlace(1, 10.f);
		Change(Place);
		return EvoDecision::Weigh(Who, Place, 0.f);
	}
	/** The word for a choice between where it stands (cell 0) and that place. */
	static EEvoIntention Explain(const FEvoChooser& Who, const FEvoPlace& Here, const FEvoPlace& Place)
	{
		FEvoDecision Choice;
		Choice.Here = Here;
		Choice.Place = Place;
		Choice.HereWorth = EvoDecision::Weigh(Who, Here, 0.f);
		Choice.Worth = EvoDecision::Weigh(Who, Place, 0.f);
		return EvoDecision::Explain(Who, Choice);
	}
	void ExpectReason(const TCHAR* Case, EEvoIntention Found, EEvoIntention Expected)
	{
		TestEqual(FString::Printf(TEXT("%s : raison du choix"), Case), static_cast<int32>(Found), static_cast<int32>(Expected));
	}
END_DEFINE_SPEC(FEvoDecisionSpec)

void FEvoDecisionSpec::Define()
{
	It(TEXT("Chaque terme d'un choix ne compte que pour qui il concerne, et leur somme est la note du lieu"), [this]()
	{
		const FEvoChooser Grazer = MakeGrazer(), Hunter = MakeHunter();
		const FEvoWorth Plain = Weigh(Grazer, [](FEvoPlace&) {});
		FEvoChooser Starving = Grazer;
		Starving.Hunger = 1.f;
		TestGreaterThan(TEXT("La même herbe attire davantage un affamé"), Weigh(Starving, [](FEvoPlace&) {}).Food, Plain.Food);
		TestEqual(TEXT("Un chasseur en vue pèse sur un brouteur"), Weigh(Grazer, [](FEvoPlace& P) { P.Hunters = 2; }).Fear, -8.f);
		TestEqual(TEXT("Il ne fait pas peur à un chasseur"), Weigh(Hunter, [](FEvoPlace& P) { P.Hunters = 2; }).Fear, 0.f);
		TestEqual(TEXT("Des voisins encombrent un brouteur"), Weigh(Grazer, [](FEvoPlace& P) { P.Others = 6; }).Crowd, -3.f);
		TestEqual(TEXT("Ils n'encombrent pas un chasseur : ce sont des proies"), Weigh(Hunter, [](FEvoPlace& P) { P.Others = 6; P.Prey = 6; }).Crowd, 0.f);
		TestEqual(TEXT("Au-delà de trois, une proie de plus ne change rien"), Weigh(Hunter, [](FEvoPlace& P) { P.Prey = 9; }).Prey, Weigh(Hunter, [](FEvoPlace& P) { P.Prey = 3; }).Prey);
		FEvoChooser Fed = Hunter;
		Fed.bHunting = false;
		TestEqual(TEXT("Un chasseur repu ne cherche pas de proie"), Weigh(Fed, [](FEvoPlace& P) { P.Prey = 3; }).Prey, 0.f);
		TestTrue(TEXT("Un compagnon attire, un partenaire davantage"), Weigh(Grazer, [](FEvoPlace& P) { P.bCompany = P.bMate = true; }).Company > Weigh(Grazer, [](FEvoPlace& P) { P.bCompany = true; }).Company && Plain.Company == 0.f);
		TestEqual(TEXT("Changer de milieu coûte"), Weigh(Grazer, [](FEvoPlace& P) { P.Layer = 1; }).LayerChange, -2.f);
		TestEqual(TEXT("Une zone d'expérience sans concurrence n'encombre personne"), Weigh(Grazer, [](FEvoPlace& P) { P.Others = 6; P.Rivalry = 0.f; }).Crowd, 0.f);
		const FEvoWorth All = Weigh(Grazer, [](FEvoPlace& P) { P.Hunters = 1; P.Others = 3; P.Ring = 2; P.Hardship = 1.5f; P.bCompany = true; P.Layer = 1; });
		TestEqual(TEXT("La note est la somme des termes"), All.Total, All.Food + All.Company + All.Hardship + All.Distance + All.Fear + All.Luck + All.Prey + All.Crowd + All.LayerChange);
	});

	It(TEXT("Le mot qui résume un choix dit ce qui l'a emporté"), [this]()
	{
		const FEvoChooser Grazer = MakeGrazer();
		const FEvoPlace Here = MakePlace(0, 5.f);
		ExpectReason(TEXT("Il reste où il y a à manger"), Explain(Grazer, Here, Here), EEvoIntention::Food);
		ExpectReason(TEXT("Il reste sans rien à manger"), Explain(Grazer, MakePlace(0), MakePlace(0)), EEvoIntention::Stay);
		ExpectReason(TEXT("Il part vers mieux"), Explain(Grazer, Here, MakePlace(1, 9.f)), EEvoIntention::Food);
		FEvoPlace Milder = MakePlace(1, 5.f), Harsh = Here, Herd = MakePlace(1, 5.f), Mate = MakePlace(1, 5.f);
		Harsh.Hardship = 6.f;
		Herd.bCompany = Mate.bCompany = Mate.bMate = true;
		ExpectReason(TEXT("Il fuit la rigueur"), Explain(Grazer, Harsh, Milder), EEvoIntention::Comfort);
		ExpectReason(TEXT("Il rejoint les siens"), Explain(Grazer, Here, Herd), EEvoIntention::Company);
		ExpectReason(TEXT("Il cherche un partenaire"), Explain(Grazer, Here, Mate), EEvoIntention::Mate);
		FEvoChooser Threatened = Grazer;
		Threatened.bThreatened = true;
		ExpectReason(TEXT("Il s'éloigne d'un chasseur, quoi qu'il y ait là-bas"), Explain(Threatened, Here, Mate), EEvoIntention::Safety);
		FEvoPlace Prey = MakePlace(1);
		Prey.Prey = 1;
		ExpectReason(TEXT("Un chasseur affamé va vers une proie"), Explain(MakeHunter(), Here, Prey), EEvoIntention::Hunt);
	});

	It(TEXT("Garder les raisons d'un animal ne change rien à la partie, et elles sont celles de son dernier choix"), [this]()
	{
		const FEvoTestProfile Profile;
		uint32 Worlds[2] = {};
		int32 Told = 0, Went = 0, Explored = 0;
		for (const bool bWatched : { false, true })
		{
			FEvoTestGame Game;
			Game.StartFree();
			UEvoSimulation& Sim = Game.Simulation();
			int32 Id = INDEX_NONE;
			for (int32 Step = 0; Step < 2400; ++Step)
			{
				if (bWatched && !Sim.FindCreature(Id) && !Sim.GetCreatures().IsEmpty())
				{
					// The first one, then another when it dies.
					Id = Sim.GetCreatures().Last().Id;
					Sim.WatchDecisions(Id);
					TestNull(TEXT("Aucune raison avant un premier choix"), Sim.GetWatchedDecision());
				}
				const FEvoDecision* Previous = Sim.GetWatchedDecision();
				const bool bCompared = Previous && Previous->Compared > 0;
				Sim.RunFor(Sim.GetStepDuration());
				const FEvoDecision* Choice = Sim.GetWatchedDecision();
				const FEvoCreature* Animal = Sim.FindCreature(Id);
				if (bCompared && Animal && Animal->Intention == EEvoIntention::Explore)
				{
					++Explored;
					TestTrue(TEXT("L'exploration remplace le choix précédent"), Choice && Choice->Intention == EEvoIntention::Explore
						&& static_cast<float>(Choice->Time) == Sim.GetSimTime() && Choice->Compared == 0 && Choice->Place.Ring == 1);
				}
				if (!Choice || !Animal || static_cast<float>(Choice->Time) != Sim.GetSimTime())
				{
					continue;
				}
				++Told;
				TestEqual(TEXT("Le mot est celui que la fiche montre"), static_cast<int32>(Choice->Intention), static_cast<int32>(Animal->Intention));
				TestTrue(TEXT("Le lieu choisi vaut au moins celui où il était"), Choice->Worth.Total >= Choice->HereWorth.Total);
				// A sea or a ridge on the way may hold it back; it never leaves without having chosen to.
				const bool bMoves = Animal->TargetCell != INDEX_NONE;
				TestTrue(TEXT("En route, il va vers le lieu choisi"), !bMoves || (Choice->Leaves() && (Animal->TargetCell == Choice->Place.FirstStep || Animal->TargetCell == Animal->Cell)));
				Went += bMoves;
				TestTrue(TEXT("Le nombre de lieux comparés est borné par sa vue"), Choice->Compared <= Sim.GetGrid().GetRings(Choice->Here.Cell, Animal->Phenotype.VisionRings).Num() * EvoLayerCount);
			}
			Worlds[bWatched] = Sim.ComputeStateChecksum();
		}
		TestTrue(FString::Printf(TEXT("Assez de choix gardés (%d), et de départs (%d)"), Told, Went), Told > 20 && Went > 5);
		TestGreaterThan(TEXT("Une exploration après un choix comparé"), Explored, 0);
		TestEqual(TEXT("Le monde, avec et sans témoin de ses choix"), Worlds[1], Worlds[0]);
	});
}

#endif
