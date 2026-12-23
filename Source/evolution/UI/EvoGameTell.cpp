// Evolution — what the interface says of a game.

#include "UI/EvoGameTell.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoNames.h"
#include "UI/EvoPageText.h"
#include "UI/EvoTell.h"
#include "Narrative/EvoDirectorSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoGame"

FText EvoGameTell::PlanetName(const UEvoSimulationSubsystem& Simulation)
{
	return EvoNames::OfPlanet(Simulation.GetSeed(), Simulation.GetSetup().World, Simulation.GetSetup().GetPrint());
}

FText EvoGameTell::Origin(const UEvoSimulationSubsystem& Simulation)
{
	const UEvoLevelDefinition* Level = Simulation.GetLevel();
	const FEvoGameSetup& Setup = Simulation.GetSetup();
	if (!Level) { return FText::GetEmpty(); }
	if (Level->Challenge.bEnabled) { return FText::Format(LOCTEXT("OriginChallenge", "Challenge: {0}"), Level->Title); }
	if (!Setup.ModelName.IsEmpty()) { return FText::Format(LOCTEXT("OriginModel", "Your model “{0}”"), FText::FromString(Setup.ModelName)); }
	const FEvoStartWorld* World = Level->FindStart(Setup.World);
	return World ? World->Name : FText::GetEmpty();
}

FText EvoGameTell::Seed(const UEvoSimulationSubsystem& Simulation)
{
	const FEvoGameSetup& Setup = Simulation.GetSetup();
	const FEvoStartWorld* World = Simulation.GetLevel() ? Simulation.GetLevel()->FindStart(Setup.World) : nullptr;
	// Identifiers have no thousands separator.
	const FText Number = FText::AsNumber(Simulation.GetSeed(), &FNumberFormattingOptions::DefaultNoGrouping());
	TArray<FText> Said;
	Said.Add(!Setup.ModelName.IsEmpty() ? FText::Format(LOCTEXT("SeedModel", "Seed {0}, on a relief you shaped."), Number)
		: World ? FText::Format(LOCTEXT("SeedWorld", "Seed {0}, world “{1}”, to share to play the same planet."), Number, World->Name) : FText::Format(LOCTEXT("SeedShare", "Seed {0}, to share to play the same planet."), Number));
	if (Setup.bFreeEvolution) { Said.Add(LOCTEXT("SaidFree", "Free evolution: everything is open from the start.")); }
	if (!Setup.bWithLife) { Said.Add(LOCTEXT("SaidEmpty", "Started without life.")); }
	return EvoPageText::Lines(Said);
}

TArray<FEvoGoalLine> EvoGameTell::Goals(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation)
{
	TArray<FEvoGoalLine> Out;
	const UEvoObjectiveSubsystem* Goals = UEvoObjectiveSubsystem::Get(WorldContext);
	const UEvoLevelDefinition* Level = Simulation.GetLevel();
	if (!Goals || !Level) { return Out; }
	const EEvoGameOutcome Outcome = Simulation.GetSetup().Outcome;
	const int32 Current = Goals->IsLevelComplete() ? Level->Objectives.Num() : Goals->GetCurrentObjectiveIndex();
	auto TellBonus = [&]()
	{
		const UEvoDirectorSubsystem* Director = UEvoDirectorSubsystem::Get(WorldContext);
		if (!Director || Outcome != EEvoGameOutcome::Running) { return; }
		for (const FEvoChallengeView& View : Director->GetActiveChallenges()) { Out.Add({ EEvoGoalState::Bonus, View.Description, FText::Format(LOCTEXT("Bonus", "{0}, a bonus: nothing hurries"), View.Progress), View.Fraction }); }
	};
	for (int32 I = 0; I < Level->Objectives.Num(); ++I)
	{
		const UEvoObjective* Goal = Level->Objectives[I];
		if (!Goal) { continue; }
		// What the planet proposes comes with the goal under way, before those still to come.
		if (I == Current + 1) { TellBonus(); }
		FEvoGoalLine& Line = Out.AddDefaulted_GetRef();
		Line.Title = Goal->Description;
		if (I != Current) { Line.State = I < Current ? EEvoGoalState::Reached : EEvoGoalState::Later; continue; }
		// Measured now, like the card of the goal. A decided challenge keeps the numbers it was decided on.
		const UEvoObjective* Live = Goals->GetCurrentObjective();
		const bool bLive = Live && Outcome == EEvoGameOutcome::Running;
		const FText Told = bLive ? Live->GetProgressText(&Simulation) : Goals->GetCurrentProgressText();
		Line.State = Outcome == EEvoGameOutcome::Lost ? EEvoGoalState::Missed : EEvoGoalState::Now;
		Line.Progress = bLive ? FMath::Clamp(Live->EvaluateProgress(&Simulation), 0.f, 1.f) : Told.IsEmpty() ? -1.f : Goals->GetCurrentProgress();
		Line.Line = Line.State == EEvoGoalState::Missed ? (Told.IsEmpty() ? LOCTEXT("Missed", "not reached") : FText::Format(LOCTEXT("MissedAt", "{0}, not reached"), Told))
			: Goal->EnergyReward > 0.f ? FText::Format(LOCTEXT("Reward", "{0}, and {1} energy to win"), Told, FMath::RoundToInt(Goal->EnergyReward)) : Told;
	}
	if (Current >= Level->Objectives.Num() - 1) { TellBonus(); }
	return Out;
}

bool EvoGameTell::Outcome(const FEvoGameRecord& Game, FText& OutTitle, FText& OutLine)
{
	if (Game.Outcome == EEvoGameOutcome::Running) { return false; }
	const bool bWon = Game.Outcome == EEvoGameOutcome::Won;
	OutTitle = bWon ? LOCTEXT("Won", "Challenge won") : LOCTEXT("Lost", "Challenge lost");
	const FText Why = Game.Reason == EEvoLossReason::Time ? LOCTEXT("LostTime", "The time allowed ran out.") : Game.Reason == EEvoLossReason::Lineage ? LOCTEXT("LostLineage", "The lineage to preserve died out.")
		: Game.Reason == EEvoLossReason::Extinction ? LOCTEXT("LostAll", "Nothing lives on the planet any more.") : LOCTEXT("WonAll", "Every goal was reached.");
	OutLine = FText::Format(LOCTEXT("Decided", "{0} It was minute {1}."), Why, FMath::FloorToInt(Game.EndMinutes));
	return true;
}

TArray<FEvoGameLine> EvoGameTell::Games(const UEvoSimulationSubsystem& Simulation, const UEvoSaveSubsystem& Saves, int32 Most)
{
	TArray<FEvoGameLine> Out;
	const FEvoGameRecord Now = UEvoSaveSubsystem::Describe(Simulation);
	Out.Add({ Now, true, Now.bFreeEvolution || !Simulation.IsResearchActive(), LOCTEXT("ThisGame", "This one") });
	// The best first.
	for (const FEvoGameRecord& G : Saves.GetRecords(Now)) { if (G.GameId != Now.GameId && Out.Num() < Most) { Out.Add({ G, false, G.bFreeEvolution, EvoTell::Capital(EvoTell::Ago(G.Date)) }); } }
	auto Measure = [](const FEvoGameLine& Game) { return Game.bFree ? Game.Record.BestSpecies : Game.Record.Choices.Num(); };
	int32 Best = 1;
	for (const FEvoGameLine& Game : Out) { Best = FMath::Max(Best, Measure(Game)); }
	for (FEvoGameLine& Game : Out)
	{
		const FEvoGameRecord& G = Game.Record;
		Game.Share = float(Measure(Game)) / Best;
		Game.Line = G.Outcome == EEvoGameOutcome::Won ? FText::Format(LOCTEXT("WonIn", "won in {0} min"), FMath::CeilToInt(G.EndMinutes)) : G.Outcome == EEvoGameOutcome::Lost ? FText::Format(LOCTEXT("LostAt", "lost at minute {0}"), FMath::FloorToInt(G.EndMinutes))
			: Game.bFree ? FText::Format(LOCTEXT("PlayedFree", "{0} {0}|plural(one=species,other=species), {1} min"), G.BestSpecies, FMath::FloorToInt(G.Minutes))
			: FText::Format(LOCTEXT("Played", "{0} {0}|plural(one=species,other=species), {1} {1}|plural(one=node,other=nodes)"), G.BestSpecies, G.Choices.Num());
	}
	return Out;
}

TArray<FText> EvoGameTell::Numbers(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation, const FEvoGameLine& Game)
{
	const FEvoGameRecord& G = Game.Record;
	TArray<FText> Out;
	Out.Add(Game.bNow ? FText::Format(LOCTEXT("BestRoom", "At best {0} species, {1} animals out of {2}"), G.BestSpecies, FText::AsNumber(G.BestIndividuals), FText::AsNumber(Simulation.GetCapacity()))
		: FText::Format(LOCTEXT("Best", "At best {0} species, {1} animals"), G.BestSpecies, FText::AsNumber(G.BestIndividuals)));
	int32 Born = 0;
	for (const FEvoSpecies& S : Simulation.GetAllSpecies()) { Born += S.ParentSpeciesId != INDEX_NONE; }
	Out.Add(Game.bNow ? FText::Format(LOCTEXT("KnownBorn", "{0} {0}|plural(one=species,other=species) known, {1} born here"), G.KnownSpecies, Born)
		: FText::Format(LOCTEXT("Known", "{0} {0}|plural(one=species,other=species) known, in {1} minutes"), G.KnownSpecies, FMath::FloorToInt(G.Minutes)));
	Out.Add(FText::Format(LOCTEXT("Told", "{0} {0}|plural(one=first,other=firsts), {1} {1}|plural(one=gesture,other=gestures), {2} {2}|plural(one=milestone,other=milestones)"), G.Firsts, G.Gestures, G.Milestones));
	UEvoCensusSubsystem* Census = Game.bNow ? UEvoCensusSubsystem::Get(WorldContext) : nullptr;
	if (Census)
	{
		const FEvoPlanetMinute Minute = Census->GetLastMinute();
		Out.Add(FText::Format(LOCTEXT("MinuteLives", "Last minute: {0} {0}|plural(one=birth,other=births), {1} {1}|plural(one=death,other=deaths)"), Minute.Births, Minute.Deaths));
	}
	return Out;
}

FText EvoGameTell::LastMinute(const UObject* WorldContext)
{
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(WorldContext);
	if (!Census) { return FText::GetEmpty(); }
	const FEvoPlanetMinute Minute = Census->GetLastMinute();
	return FText::Format(LOCTEXT("MinuteMore", "Over {0} s: {1} released, {2} {2}|plural(one=species,other=species) gone, grass from {3} to {4}."), FMath::RoundToInt(Minute.Seconds), Minute.Released, Minute.Extinctions,
		FText::AsNumber(FMath::RoundToInt(Minute.GrassBefore)), FText::AsNumber(FMath::RoundToInt(Minute.GrassNow)));
}

#undef LOCTEXT_NAMESPACE
