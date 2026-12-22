// Evolution — the book of the planet: the game itself. Rules, goals, report of a challenge, records of the same planet.

#include "UI/EvoBookWidget.h"
#include "UI/EvoBookText.h"
#include "UI/EvoCensusSubsystem.h"
#include "Narrative/EvoDirectorSubsystem.h"
#include "UI/EvoNewGameWidget.h"
#include "Core/EvoPlayerController.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/GameInstance.h"

#define LOCTEXT_NAMESPACE "EvoBook"

using namespace EvoBookText;

void UEvoBookWidget::ReadGame()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoLevelDefinition* Level = Sim->GetLevel();
	const UEvoSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
	const UEvoObjectiveSubsystem* Goals = GetObjectives();
	if (!Level || !Saves || !Goals) { return; }
	const FEvoGameSetup& Setup = Sim->GetSetup();
	const bool bChallenge = Level->Challenge.bEnabled;
	const FEvoStartWorld* World = Level->FindStart(Setup.World);
	const FText Place = !Setup.ModelName.IsEmpty() ? FText::Format(LOCTEXT("GameModel", "Your planet · {0}"), FText::FromString(Setup.ModelName)) : World ? World->Name : Level->Title;
	HeadingText = bChallenge ? FText::Format(LOCTEXT("GameChallenge", "Challenge · {0}"), Level->Title) : Place;
	SummaryText = FText::Format(LOCTEXT("GameSummary", "Seed {0} · {1} on the planet{2}{3}"), Id(Sim->GetSeed()), At(Sim->GetSimTime()),
		Setup.bFreeEvolution ? LOCTEXT("GameFree", " · free evolution") : FText::GetEmpty(), Setup.bWithLife ? FText::GetEmpty() : LOCTEXT("GameEmpty", " · started without life"));

	// Games that started from the very same planet, this one first.
	const FEvoGameRecord Now = UEvoSaveSubsystem::Describe(*Sim);
	TArray<FEvoGameRecord> Others = Saves->GetRecords(Now).FilterByPredicate([&Now](const FEvoGameRecord& G) { return G.GameId != Now.GameId; });
	Entries.Add({ 0, LOCTEXT("ThisGame", "This game"), Now.Outcome == EEvoGameOutcome::Won ? 3 : 0 });
	for (int32 I = 0; I < Others.Num(); ++I)
	{
		Entries.Add({ I + 1, FText::Format(Others[I].Outcome == EEvoGameOutcome::Won ? LOCTEXT("OtherWon", "{0} · won") : Others[I].Outcome == EEvoGameOutcome::Lost ? LOCTEXT("OtherLost", "{0} · lost") : LOCTEXT("OtherGame", "{0}"),
			FText::AsDateTime(Others[I].Date, EDateTimeStyle::Short, EDateTimeStyle::Short)), Others[I].Outcome == EEvoGameOutcome::Won ? 3 : 1 });
	}
	int32& Current = Subjects[static_cast<int32>(EEvoBookPage::Game)];
	if (Current < 0 || Current > Others.Num()) { Current = 0; }
	const FEvoGameRecord& Shown = Current == 0 ? Now : Others[Current - 1];

	auto Numbers = [this](const FEvoGameRecord& G)
	{
		Write(ELine::Body, FText::Format(LOCTEXT("GameNumbers", "{0} {0}|plural(one=species,other=species) together at best, {1} known · {2} individuals at best"), G.BestSpecies, G.KnownSpecies, FText::AsNumber(G.BestIndividuals)));
		Write(ELine::Body, FText::Format(LOCTEXT("GameLeft", "Alive at that point: {0} {0}|plural(one=species,other=species), {1} individuals"), G.LivingSpecies, FText::AsNumber(G.LivingIndividuals)));
		Write(ELine::Body, FText::Format(LOCTEXT("GameTold", "{0} {0}|plural(one=milestone,other=milestones) · {1} {1}|plural(one=first,other=firsts) · {2} {2}|plural(one=gesture,other=gestures)"), G.Milestones, G.Firsts, G.Gestures));
	};
	const UEvoResearchTree* Tree = Level->ResearchTree;
	auto Path = [&](const FEvoGameRecord& G)
	{
		TArray<FText> Names;
		for (const FName Node : G.Choices) { if (const FEvoResearchNode* N = Tree ? Tree->FindNode(Node) : nullptr) { Names.Add(N->DisplayName); } }
		if (!Names.IsEmpty()) { Write(ELine::Body, FText::Format(LOCTEXT("GamePath", "Path in the tree: {0}"), FText::Join(FText::FromString(TEXT(" → ")), Names))); }
	};

	if (Shown.Outcome != EEvoGameOutcome::Running)
	{
		const bool bWon = Shown.Outcome == EEvoGameOutcome::Won;
		Write(ELine::Title, bWon ? LOCTEXT("ReportWon", "Challenge won") : LOCTEXT("ReportLost", "Challenge lost"));
		const FText Why = Shown.Reason == EEvoLossReason::Time ? LOCTEXT("LostTime", "The time allowed ran out.") : Shown.Reason == EEvoLossReason::Lineage ? LOCTEXT("LostLineage", "The lineage to preserve died out.")
			: Shown.Reason == EEvoLossReason::Extinction ? LOCTEXT("LostAll", "Nothing lives on the planet any more.") : LOCTEXT("WonAll", "Every goal was reached.");
		Write(bWon ? ELine::Accent : ELine::Warning, FText::Format(LOCTEXT("ReportWhen", "{0} At {1} min. The chronicle and the codex tell how it came to this."), Why, Rounded(Shown.EndMinutes)));
	}
	else { Write(ELine::Title, Current == 0 ? LOCTEXT("GameSoFar", "So far") : LOCTEXT("GameThen", "That game")); }
	Numbers(Shown);
	Path(Shown);
	if (UEvoCensusSubsystem* Census = Current == 0 ? UEvoCensusSubsystem::Get(this) : nullptr)
	{
		Write(ELine::Body, FText::Format(LOCTEXT("GameRoom", "{0} species born here · {1} animals at once at best, for a capacity of {2}"), Sim->GetCensus().EvolvedSpecies,
			FText::AsNumber(Census->GetBestIndividuals()), FText::AsNumber(Sim->GetCapacity())));
		const FEvoPlanetMinute Minute = Census->GetLastMinute();
		Write(ELine::Title, LOCTEXT("GameMinute", "The last minute"));
		Write(ELine::Body, FText::Format(LOCTEXT("GameMinuteLives", "{0} {0}|plural(one=birth,other=births) · {1} {1}|plural(one=death,other=deaths) · {2} released · {3} {3}|plural(one=species,other=species) gone, over {4} s"),
			Minute.Births, Minute.Deaths, Minute.Released, Minute.Extinctions, FMath::RoundToInt(Minute.Seconds)));
		Write(ELine::Body, FText::Format(LOCTEXT("GameMinuteGrass", "Grass {0} → {1}"), FText::AsNumber(FMath::RoundToInt(Minute.GrassBefore)), FText::AsNumber(FMath::RoundToInt(Minute.GrassNow))));
	}

	if (Current == 0)
	{
		if (!Others.IsEmpty())
		{
			// The seed makes both games start the same: what differs comes from the player and from what followed.
			const FEvoGameRecord& Best = Others[0];
			Write(ELine::Title, LOCTEXT("GameCompare", "Against your best game on this planet"));
			Write(ELine::Body, UEvoNewGameWidget::DescribeRecord(Best));
			Path(Best);
			Write(ELine::Dim, LOCTEXT("GameFair", "Same relief, same seed, same first animals: with the same gestures at the same moments, the two games would be identical."));
		}
		if (Goals->GetObjectiveCount() > 0)
		{
			Write(ELine::Title, LOCTEXT("GameGoals", "Goals"));
			for (int32 I = 0; I < Level->Objectives.Num(); ++I)
			{
				if (!Level->Objectives[I]) { continue; }
				const FText What = Level->Objectives[I]->Description;
				const bool bCurrent = I == Goals->GetCurrentObjectiveIndex() && !Goals->IsLevelComplete();
				Write(bCurrent ? ELine::Accent : ELine::Body, I < Goals->GetCurrentObjectiveIndex() ? FText::Format(LOCTEXT("GoalDone", "Done · {0}"), What)
					: bCurrent ? FText::Format(LOCTEXT("GoalNow", "Now · {0} · {1}"), What, Goals->GetCurrentProgressText()) : FText::Format(LOCTEXT("GoalNext", "Next · {0}"), What));
			}
		}
		// Bonus goals the planet makes possible for now.
		const UEvoDirectorSubsystem* Director = UEvoDirectorSubsystem::Get(this);
		const TArray<FEvoChallengeView> Bonus = Director ? Director->GetActiveChallenges() : TArray<FEvoChallengeView>();
		if (!Bonus.IsEmpty())
		{
			Write(ELine::Title, LOCTEXT("GameBonus", "Bonus goals"));
			for (const FEvoChallengeView& View : Bonus) { Write(ELine::Body, FText::Format(LOCTEXT("GoalBonus", "{0} · {1}"), View.Description, View.Progress)); }
		}
		if (bChallenge)
		{
			Write(ELine::Title, LOCTEXT("GameRules", "Rules"));
			Write(ELine::Body, UEvoNewGameWidget::DescribeRules(*Level));
		}
	}
	if (!GameNote.IsEmpty()) { Write(ELine::Accent, GameNote); }
	Actions.Add({ LOCTEXT("PlayAgain", "Same planet, from the start"), TEXT("Restart"), 0 });
	Actions.Add({ LOCTEXT("KeepModel", "Keep this planet as a model"), TEXT("Model"), 0 });
}

void UEvoBookWidget::RunGameAction(FName Command)
{
	UEvoSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
	if (Command == TEXT("Restart"))
	{
		// Same rule as in the pause menu: the world of now is kept apart first. The new world closes the book.
		AEvoPlayerController* Controller = GetEvoController();
		if (Controller && !Controller->RestartPlanet()) { GameNote = LOCTEXT("RestartNotKept", "This world could not be kept: nothing was restarted."); }
	}
	else if (Command == TEXT("Model"))
	{
		const FString Name = FText::Format(LOCTEXT("ModelName", "Seed {0} at {1}"), Id(GetSimulation()->GetSeed()), At(GetSimulation()->GetSimTime())).ToString();
		GameNote = Saves->SaveModel(this, Name) ? FText::Format(LOCTEXT("ModelKept", "Kept as “{0}”: relief, sea and settings, without the life. Choose it in New game."), FText::FromString(Name)) : LOCTEXT("ModelFull", "Could not keep it: delete a model first in New game.");
	}
}

#undef LOCTEXT_NAMESPACE
