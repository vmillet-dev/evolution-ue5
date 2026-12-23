// Evolution — what the interface says of a game.

#include "UI/EvoGameTell.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoNames.h"
#include "UI/EvoPageText.h"
#include "UI/EvoTell.h"
#include "Core/EvoSettings.h"
#include "Narrative/EvoDirectorSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Narrative/EvoChronicleDefinition.h"
#include "Research/EvoResearchTree.h"
#include "Powers/EvoPowerDefinition.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoGame"

FText EvoGameTell::PlanetName(const UEvoSimulationSubsystem& Simulation)
{
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(&Simulation);
	return Planets ? Planets->GetNameOfNow(Simulation) : EvoNames::OfPlanet(Simulation.GetSeed(), Simulation.GetSetup().World, Simulation.GetSetup().GetPrint());
}

TArray<FText> EvoGameTell::Story(const UEvoSimulationSubsystem& Simulation)
{
	TArray<FText> Out;
	auto NameOf = [&Simulation](int32 Id) { const FEvoSpecies* S = Simulation.FindSpecies(Id); return S ? S->Name : FText::GetEmpty(); };
	// How the last species were born, those that still live.
	TArray<const FEvoSpecies*> Born;
	const FEvoSpecies* Lost = nullptr;
	const FEvoSpecies* Most = nullptr;
	for (const FEvoSpecies& S : Simulation.GetAllSpecies())
	{
		if (S.bExtinct) { if (!Lost || S.ExtinctTime > Lost->ExtinctTime) { Lost = &S; } continue; }
		if (!Most || S.Population > Most->Population) { Most = &S; }
		if (S.ParentSpeciesId != INDEX_NONE && S.SplitKind != EEvoSplitKind::Unknown) { Born.Add(&S); }
	}
	Born.StableSort([](const FEvoSpecies& A, const FEvoSpecies& B) { return A.FoundedTime > B.FoundedTime; });
	for (int32 I = 0; I < FMath::Min(Born.Num(), 2); ++I)
	{
		const FText Who = Born[I]->Name, From = NameOf(Born[I]->ParentSpeciesId);
		switch (Born[I]->SplitKind)
		{
		case EEvoSplitKind::Geographic: Out.Add(FText::Format(LOCTEXT("StoryBarrier", "The {0} left the {1} the day a barrier came between them."), Who, From)); break;
		case EEvoSplitKind::Island: Out.Add(FText::Format(LOCTEXT("StoryIsland", "The {0} became a species of their own on an island, far from the {1}."), Who, From)); break;
		case EEvoSplitKind::Climatic: Out.Add(FText::Format(LOCTEXT("StoryClimate", "The {0} drew away from the {1} by getting used to another climate."), Who, From)); break;
		case EEvoSplitKind::Ecological: Out.Add(FText::Format(LOCTEXT("StoryLife", "The {0} drew away from the {1} by living another way: other places, other meals."), Who, From)); break;
		default: Out.Add(FText::Format(LOCTEXT("StoryMates", "The {0} stopped choosing their mates among the {1}."), Who, From)); break;
		}
	}
	// The last firsts of the planet.
	const UEvoChronicleDefinition* Definition = Simulation.GetChronicleDefinition();
	const TArray<FEvoFirstRecord>& Firsts = Simulation.GetChronicle().Firsts;
	for (int32 I = Firsts.Num() - 1, Told = 0; I >= 0 && Told < 2; --I)
	{
		const FEvoFirstDefinition* First = Definition ? Definition->FindFirst(Firsts[I].Id) : nullptr;
		if (First) { Out.Add(FText::Format(LOCTEXT("StoryFirst", "{0}. {1}"), EvoTell::Capital(First->Title), First->Sentence)); ++Told; }
	}
	if (Lost) { Out.Add(FText::Format(LOCTEXT("StoryLost", "The {0} are gone. There were {1} of them in their best days."), Lost->Name, FText::AsNumber(Lost->PeakPopulation))); }
	if (Most)
	{
		int32 Generation = 0;
		for (const FEvoCreature& C : Simulation.GetCreatures()) { if (C.bAlive && C.SpeciesId == Most->Id) { Generation = FMath::Max(Generation, C.Generation); } }
		Out.Add(FText::Format(LOCTEXT("StoryNow", "{0} {1} live here, {2} {2}|plural(one=generation,other=generations) after the first day."), FText::AsNumber(Most->Population), Most->Name, Generation));
	}
	else { Out.Add(LOCTEXT("StoryEmpty", "Nothing lives here any more. The planet is waiting.")); }
	return Out;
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

TArray<FEvoFact> EvoGameTell::Facts(const UEvoLevelDefinition& Level)
{
	TArray<FEvoFact> Out;
	const FEvoChallengeRules& Rules = Level.Challenge;
	const UEvoObjective_Endure* Last = Level.Objectives.IsEmpty() ? nullptr : Cast<UEvoObjective_Endure>(Level.Objectives.Last());
	if (Rules.MinutesLimit > 0.f)
	{
		// Some are decided on the last minute only, the others as soon as every goal is reached.
		const bool bHold = Last && Last->Minutes >= Rules.MinutesLimit - 0.01f;
		Out.Add({ TEXT("Hourglass"), FText::Format(bHold ? LOCTEXT("FactHold", "{0} minutes to hold") : LOCTEXT("FactMost", "{0} minutes at most"), FMath::RoundToInt32(Rules.MinutesLimit)) });
	}
	for (const UEvoObjective* Goal : Level.Objectives) { if (Goal && Out.Num() < 3) { Out.Add({ Goal->GetSign(), Goal->GetBrief() }); } }
	if (Out.Num() < 3 && !Rules.Handicap.IsEmpty()) { Out.Add({ TEXT("Lock"), Rules.Handicap }); }
	return Out;
}

FText EvoGameTell::Record(const FEvoGameRecord& R)
{
	const FText Found = FText::Format(LOCTEXT("RecordFound", "{0} {0}|plural(one=species,other=species) and {1} individuals at best, {2} {2}|plural(one=milestone,other=milestones)"), R.BestSpecies, FText::AsNumber(R.BestIndividuals), R.Milestones);
	if (R.Outcome == EEvoGameOutcome::Won) { return FText::Format(LOCTEXT("RecordWon", "won in {0} min · {1}"), EvoPageText::Rounded(R.EndMinutes), Found); }
	if (R.Outcome == EEvoGameOutcome::Lost) { return FText::Format(LOCTEXT("RecordLost", "lost at {0} min · {1}"), EvoPageText::Rounded(R.EndMinutes), Found); }
	return FText::Format(LOCTEXT("RecordPlayed", "{0} min played · {1}"), FMath::RoundToInt(R.Minutes), Found);
}

FText EvoGameTell::Rules(const UEvoLevelDefinition& Level)
{
	TArray<FText> Lines;
	if (!Level.Objectives.IsEmpty())
	{
		Lines.Add(Level.Objectives.Num() > 1 ? LOCTEXT("RulesGoalsOrder", "Goals, in this order:") : LOCTEXT("RulesGoal", "Goal:"));
		int32 Number = 0;
		for (const UEvoObjective* Goal : Level.Objectives) { if (Goal) { Lines.Add(FText::Format(LOCTEXT("RulesGoalLine", "   {0}. {1}"), ++Number, Goal->Description)); } }
	}
	const FEvoChallengeRules& Rules = Level.Challenge;
	if (Rules.bEnabled)
	{
		if (Rules.MinutesLimit > 0.f) { Lines.Add(FText::Format(LOCTEXT("RulesTime", "Time allowed: {0} minutes of the planet, whatever the speed."), FMath::RoundToInt(Rules.MinutesLimit))); }
		if (Rules.bLineageMustSurvive) { Lines.Add(LOCTEXT("RulesLineage", "Lost if the lineage of the first species dies out.")); }
		for (const FText& Note : Rules.Notes) { Lines.Add(Note); }
	}
	if (Level.ResearchTree)
	{
		Lines.Add(Rules.bEnabled && Rules.MaxResearchChoices > 0 ? FText::Format(LOCTEXT("RulesChoices", "Research: {0} choices at most. They cannot be changed afterwards."), Rules.MaxResearchChoices)
			: LOCTEXT("RulesTree", "Research: one choice for each milestone, and no limit."));
	}
	TArray<FText> Free, Paid;
	auto Sort = [&](const TArray<TObjectPtr<UEvoPowerDefinition>>& Tools)
	{
		for (const UEvoPowerDefinition* Tool : Tools)
		{
			if (!Tool) { continue; }
			if (!Level.bUseDivineEnergy || Tool->Cost <= 0.f || (Tool->IsEditingTool() && Level.bFreeEditing)) { Free.Add(Tool->DisplayName); }
			else { Paid.Add(FText::Format(LOCTEXT("ToolCost", "{0} {1}"), Tool->DisplayName, FMath::RoundToInt(Tool->Cost))); }
		}
	};
	Sort(Level.Powers);
	Sort(Level.Palette);
	const FText Comma = FText::FromString(TEXT(", "));
	const UEvoLevelDefinition* Sandbox = UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous();
	if (Rules.bEnabled && Sandbox)
	{
		TArray<FText> Missing;
		for (const auto* List : { &Sandbox->Powers, &Sandbox->Palette })
		{
			for (const TObjectPtr<UEvoPowerDefinition>& Tool : *List) { if (Tool && !Level.Powers.Contains(Tool) && !Level.Palette.Contains(Tool)) { Missing.Add(Tool->DisplayName); } }
		}
		if (!Missing.IsEmpty()) { Lines.Add(FText::Format(LOCTEXT("RulesMissing", "Not available here: {0}."), FText::Join(Comma, Missing))); }
	}
	if (!Free.IsEmpty()) { Lines.Add(FText::Format(LOCTEXT("RulesFree", "Free tools: {0}."), FText::Join(Comma, Free))); }
	if (!Paid.IsEmpty()) { Lines.Add(FText::Format(LOCTEXT("RulesPaid", "Tools that cost divine energy ({0} at the start, {1} at most): {2}."), FMath::RoundToInt(Level.StartingEnergy), FMath::RoundToInt(Level.MaxEnergy), FText::Join(Comma, Paid))); }
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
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
