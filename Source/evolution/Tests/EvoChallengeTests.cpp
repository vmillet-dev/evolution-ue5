// Evolution — the challenges: never won by themselves, and what a simple player makes of them.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveGame.h"
#include "Simulation/EvoSimulation.h"
#include "Tests/EvoTestCompare.h"
#include "UI/EvoEndTell.h"
#include "UI/EvoGameTell.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	/** One step at a time: a game stops on the very step that decides it. */
	void RunUntilDecided(FEvoTestGame& Game, float Seconds)
	{
		UEvoSimulation& Sim = Game.Simulation();
		const float Step = Sim.GetStepDuration();
		for (int32 Left = FMath::RoundToInt(Seconds / Step); Left > 0 && Sim.GetSetup().Outcome == EEvoGameOutcome::Running; --Left) { Sim.RunFor(Step); }
	}

	/** Once a minute, within the energy allowed: carries life to the greenest empty land, shelters, waters and sows around the largest herd, takes the first research open. */
	int32 PlayMinute(FEvoTestGame& Game, const UEvoLevelDefinition& Level, int32 Minute)
	{
		UEvoSimulation& Sim = Game.Simulation();
		int32 Gestures = 0;
		const TArray<uint16>& Counts = Sim.GetCreatureCounts();
		int32 Herd = 0;
		for (int32 Cell = 0; Cell < Counts.Num(); ++Cell) { if (Counts[Cell] > Counts[Herd]) { Herd = Cell; } }
		if (Cast<UEvoObjective_Lands>(Game.Objectives().GetCurrentObjective()) && Minute > 2)
		{
			TMap<int32, int32> Animals;
			for (const FEvoCreature& C : Sim.GetCreatures())
			{
				++Animals.FindOrAdd(Sim.GetLands().Of(C.Cell));
			}
			int32 Best = INDEX_NONE;
			for (int32 Cell = 0; Cell < Counts.Num(); ++Cell)
			{
				if (Sim.IsCellLayerOpen(Cell, 0) && Sim.GetLands().GetSizeAround(Cell) > 25 && Animals.FindRef(Sim.GetLands().Of(Cell)) < 4 && (Best == INDEX_NONE || Sim.GetBiomass()[Cell] > Sim.GetBiomass()[Best]))
				{
					Best = Cell;
				}
			}
			Gestures += Best != INDEX_NONE && Game.Use(TEXT("DA_Power_Life"), Best);
		}
		if (Level.Challenge.bLineageMustSurvive && Minute % 4 == 0) { Gestures += Game.Use(TEXT("DA_Power_Sanctuary"), Herd, 3.f); }
		Gestures += Game.Use(TEXT("DA_Power_Rain"), Herd, 3.f);
		Gestures += Game.Use(TEXT("DA_Power_Seed"), Herd, 3.f);
		while (Sim.GetResearch().Choices > 0)
		{
			const FEvoResearchNode* Pick = Level.ResearchTree->Nodes.FindByPredicate([&Sim](const FEvoResearchNode& Node) { return Sim.CanChooseNode(Node.Id); });
			if (!Pick || !Sim.ChooseNode(Pick->Id)) { break; }
		}
		return Gestures;
	}

	/** The whole challenge. Gives the number of gestures. */
	int32 PlayChallenge(FEvoTestGame& Game, UEvoLevelDefinition& Level, int32 Seed, bool bPlayer)
	{
		FEvoGameSetup Setup;
		Setup.Seed = Seed;
		Game.Start(&Level, Setup);
		int32 Gestures = 0;
		for (int32 Minute = 0; Minute < FMath::CeilToInt(Level.Challenge.MinutesLimit) && Game.Simulation().GetSetup().Outcome == EEvoGameOutcome::Running; ++Minute)
		{
			if (bPlayer) { Gestures += PlayMinute(Game, Level, Minute); }
			RunUntilDecided(Game, 60.f);
		}
		RunUntilDecided(Game, 5.f);
		return Gestures;
	}

	/** What the page of the verdict says of a challenge that was lost, against the living and against the curves of the species. */
	void CheckVerdict(FAutomationTestBase& Test, const FEvoTestGame& Game, const UEvoLevelDefinition& Level)
	{
		const UEvoSimulation& Sim = Game.Simulation();
		const FEvoVerdict V = EvoEndTell::ReadVerdict(Game.GetWorld(), Sim);
		if (!Test.TestTrue(TEXT("Le verdict est lu"), V.bValid && !V.bWon)) { return; }
		const auto* Endure = Cast<UEvoObjective_Endure>(Level.Objectives[Game.Objectives().GetCurrentObjectiveIndex()].Get());
		const bool bLineage = Endure && Endure->bFirstLineage;
		const int32 Root = Sim.GetAllSpecies()[0].LineageId;
		int32 Alive = 0;
		for (const FEvoCreature& C : Sim.GetCreatures()) { Alive += !bLineage || Sim.FindSpecies(C.SpeciesId)->LineageId == Root; }
		if (Endure) { Test.TestTrue(FString::Printf(TEXT("%d sur %d, comme les vivants (%d) et l'objectif (%d)"), V.Have, V.Need, Alive, Endure->MinAnimals), V.Have == Alive && V.Need == Endure->MinAnimals); }
		Test.TestTrue(TEXT("Il manquait quelque chose, et le verdict dit ce qui s'est passé"), V.Have < V.Need && !V.Title.IsEmpty() && !V.Story.IsEmpty());
		Test.TestTrue(TEXT("Du premier jour au dernier, trois moments au moins"), V.Points.Num() >= 3 && V.Points[0].Kind == FEvoVerdictPoint::EKind::Start && V.Points.Last().Kind == FEvoVerdictPoint::EKind::End);
		for (int32 I = 0; I < V.Points.Num(); ++I)
		{
			const FEvoVerdictPoint& One = V.Points[I];
			Test.TestTrue(FString::Printf(TEXT("Moment %d : dans l'ordre, avec ses mots"), I + 1), (I == 0 || One.Time >= V.Points[I - 1].Time) && !One.Title.IsEmpty() && !One.Line.IsEmpty());
			if (One.Kind != FEvoVerdictPoint::EKind::Worst && One.Kind != FEvoVerdictPoint::EKind::Peak) { continue; }
			// The curves are sampled now and then: a few animals may come and go between two samples.
			const int32 Slack = 3 + One.Alive / 12;
			for (float Time = 40.f; Time < Sim.GetSetup().EndTime - 24.f; Time += 5.f)
			{
				int32 Then = 0;
				for (const FEvoSpecies& S : Sim.GetAllSpecies())
				{
					const int32 At = FMath::RoundToInt((Time - S.FoundedTime) / FMath::Max(S.HistorySampleInterval, 0.1f)) - 1;
					if ((!bLineage || S.LineageId == Root) && S.PopulationHistory.IsValidIndex(At)) { Then += FMath::RoundToInt(S.PopulationHistory[At]); }
				}
				const bool bBeyond = Then > 0 && (One.Kind == FEvoVerdictPoint::EKind::Worst ? Then < One.Alive - Slack : Then > One.Alive + Slack);
				if (bBeyond) { Test.AddError(FString::Printf(TEXT("« %s » dit %d animaux, et il y en avait %d à la seconde %.0f"), *One.Title.ToString(), One.Alive, Then, Time)); break; }
			}
		}
	}

	const TCHAR* Challenges[] = { TEXT("Archipelago"), TEXT("Glaciation"), TEXT("Refuge") };
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoChallengeAloneTest, "Evolution.Regression.Defis.SansJoueur", EvoTest::Quick)

void FEvoChallengeAloneTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const TCHAR* Name : Challenges) { OutNames.Add(Name); OutCommands.Add(Name); }
}

bool FEvoChallengeAloneTest::RunTest(const FString& Name)
{
	UEvoLevelDefinition* Level = EvoTest::FindLevel(*(TEXT("DA_Challenge_") + Name));
	if (!TestNotNull(TEXT("Le défi est dans les réglages du projet"), Level)) { return false; }
	const FEvoTestProfile Profile;
	FEvoTestGame Game;
	const FString Rules = EvoGameTell::Rules(*Level).ToString();
	TestTrue(FString::Printf(TEXT("Les limites sont annoncées : %s"), *Rules), Rules.Contains(FString::FromInt(FMath::RoundToInt(Level->Challenge.MinutesLimit))) && Rules.Contains(FString::FromInt(Level->Challenge.MaxResearchChoices)));
	PlayChallenge(Game, *Level, Level->Seed, false);
	TestTrue(TEXT("Les limites sont appliquées"), !Game.Powers().HasFreeEditing() && Game.Simulation().GetResearch().MaxChoices == Level->Challenge.MaxResearchChoices);
	const FEvoGameSetup End = Game.Simulation().GetSetup();
	TestLessEqual(TEXT("Fin du défi, contre sa limite (minutes)"), End.EndTime / 60.f, Level->Challenge.MinutesLimit + 0.1f);
	CheckVerdict(*this, Game, *Level);
	const TStrongObjectPtr<UEvoSaveGame> Kept(EvoTest::WriteAndRead(Game));
	TestTrue(TEXT("Une reprise garde l'issue et son heure"), Kept && Game.Simulation().RestoreSnapshot(Level, Kept->Simulation) && Game.Simulation().GetSetup().Outcome == End.Outcome && Game.Simulation().GetSetup().EndTime == End.EndTime);
	TestEqual(FString::Printf(TEXT("Issue sur la planète du défi, graine %d, %d animaux à la fin"), Level->Seed, End.EndIndividuals), StaticEnum<EEvoGameOutcome>()->GetNameStringByValue(static_cast<int64>(End.Outcome)), FString(TEXT("Lost")));
	return true;
}

/** Is a challenge neither won by itself nor lost whatever one does? Eight planets per lot, without a player then with a simple one. Reports, does not judge. */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoChallengeExperiment, "Evolution.Experiences.Defis", EvoTest::Long)

void FEvoChallengeExperiment::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const TCHAR* Name : Challenges)
	{
		for (int32 Lot = 0; Lot < 3; ++Lot) { OutNames.Add(FString::Printf(TEXT("%s.Lot%d"), Name, Lot + 1)); OutCommands.Add(FString::Printf(TEXT("%s %d"), Name, Lot)); }
	}
}

bool FEvoChallengeExperiment::RunTest(const FString& Parameters)
{
	FString Name, Lot;
	Parameters.Split(TEXT(" "), &Name, &Lot);
	UEvoLevelDefinition* Level = EvoTest::FindLevel(*(TEXT("DA_Challenge_") + Name));
	if (!TestNotNull(TEXT("Le défi est dans les réglages du projet"), Level)) { return false; }
	for (const bool bPlayer : { false, true })
	{
		int32 Won = 0;
		for (int32 I = 0; I < 8; ++I)
		{
			const int32 Index = 8 * FCString::Atoi(*Lot) + I, Seed = Index == 0 ? Level->Seed : 1000 + Index * 7919;
			const FEvoTestProfile Profile;
			FEvoTestGame Game;
			const int32 Gestures = PlayChallenge(Game, *Level, Seed, bPlayer);
			const FEvoGameSetup& End = Game.Simulation().GetSetup();
			Won += End.Outcome == EEvoGameOutcome::Won;
			AddInfo(FString::Printf(TEXT("defi=%s joueur=%d graine=%d gagne=%d minute=%.1f animaux=%d especes=%d gestes=%d"), *Name, bPlayer, Seed, End.Outcome == EEvoGameOutcome::Won, End.EndTime / 60.f,
				End.EndIndividuals, End.EndSpecies, Gestures));
		}
		AddInfo(FString::Printf(TEXT("%s, %s : %d gagnés sur 8"), *Name, bPlayer ? TEXT("joueur simple") : TEXT("sans joueur"), Won));
	}
	return true;
}

#endif
