// Evolution — how it ended, in words.

#include "UI/EvoEndTell.h"
#include "UI/EvoChronicleTell.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoSpeciesTell.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Powers/EvoPowerWords.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "EvoEnd"

TArray<FName> EvoEndTell::GetSigns()
{
	return { TEXT("Hourglass"), TEXT("Sun"), TEXT("Young"), TEXT("Hungry"), TEXT("Predator"), TEXT("Epidemic"), TEXT("Fire"), TEXT("Cold"), TEXT("Heat"), TEXT("Drought"), TEXT("Rain"), TEXT("Altitude"), TEXT("Climate"), TEXT("Life"), TEXT("Globe"), TEXT("Play"), TEXT("Night"), TEXT("FamilyAnimals"), TEXT("Star") };
}

bool EvoEndTell::IsSilent(const UEvoSimulation& Simulation)
{
	const UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(&Simulation);
	return Simulation.HasWorld() && !(Clock && Clock->IsBackdrop()) && Simulation.GetTotalPopulation() == 0 && !Simulation.GetAllSpecies().IsEmpty();
}

FEvoFall EvoEndTell::Read(const UEvoSimulation& Simulation)
{
	FEvoFall Out;
	const FEvoLifeRegistry& Life = Simulation.GetLifeRegistry();
	int32 At = INDEX_NONE;
	for (int32 I = 0; I < Life.Num(); ++I) { if (Life.Died[I] >= 0.f && (At == INDEX_NONE || Life.Died[I] >= Life.Died[At])) { At = I; } }
	if (At != INDEX_NONE)
	{
		Out.Animal = Life.Ids[At];
		Out.SpeciesId = Life.Species[At];
		Out.End = Life.Died[At];
	}
	// A save from before the registry: the last species to go.
	else { for (const FEvoSpecies& S : Simulation.GetAllSpecies()) { if (S.bExtinct && S.ExtinctTime >= Out.End) { Out.SpeciesId = S.Id; Out.End = S.ExtinctTime; } } }
	const FEvoSpecies* Species = Simulation.FindSpecies(Out.SpeciesId);
	if (!Species) { return FEvoFall(); }

	// The last time they were still as many as during the ten minutes before, or nearly.
	constexpr int32 Steps = 360;
	const float Span = FMath::Clamp(Out.End, 1.f, 7200.f), From = Out.End - Span, Step = Span / (Steps - 1);
	TArray<float> Numbers;
	Numbers.SetNumZeroed(Steps);
	for (const FEvoHill& Hill : EvoChronicleTell::GetHills(Simulation, From, Out.End, Steps)) { for (int32 I = 0; I < Steps; ++I) { Numbers[I] += Hill.Numbers[I]; } }
	// A planet can fall silent more than once: only the last story counts.
	int32 Birth = Steps - 1;
	while (Birth > 0 && Numbers[Birth] < 0.5f) { --Birth; }
	const int32 Alone = Birth;
	while (Birth > 0 && Numbers[Birth - 1] >= 0.5f) { --Birth; }
	const int32 Back = FMath::CeilToInt(600.f / Step);
	Out.Start = From + Step * Birth;
	Out.High = FMath::RoundToInt(Numbers[Birth]);
	for (int32 I = Alone; I >= Birth; --I)
	{
		float High = 0.f;
		for (int32 J = FMath::Max(Birth, I - Back); J <= I; ++J) { High = FMath::Max(High, Numbers[J]); }
		if (High >= 2.f && Numbers[I] >= 0.7f * High) { Out.Start = From + Step * I; Out.High = FMath::RoundToInt(Numbers[I]); break; }
	}

	// Where it comes from, as far as the simulation knows.
	const TArray<FEvoEvent>& Events = Simulation.GetEvents();
	const FEvoEvent* Event = nullptr;
	for (const FEvoEvent& One : Events) { if (One.Type == EEvoEventType::Extinction && One.GetSpecies(EEvoEventRole::Subject) == Out.SpeciesId) { Event = &One; } }
	// Kept with the event: a planet found again has the same seasons.
	Out.Cell = Event && Event->Context.Cell != INDEX_NONE ? Event->Context.Cell : Species->LastDeathCell;
	FEvoEvent Origin;
	for (int32 Guard = 0; Event && Guard < 8 && Simulation.GetEvent(Event->Cause.EventId, Origin); ++Guard)
	{
		Event = Events.FindByPredicate([&Origin](const FEvoEvent& One) { return One.Id == Origin.Id; });
		// A pressure that grew, a number that fell: they are the fall itself.
		if (Event && Event->Type != EEvoEventType::PopulationCrash && Event->Type != EEvoEventType::PressureShift) { Out.Cause = Event->Id; Out.CauseTime = Event->Time; }
	}

	// Those who died since then, and of what.
	struct FTurn { float Time; int32 Change; };
	TArray<FTurn> Turns;
	int32 There = 0;
	for (int32 I = 0; I < Life.Num(); ++I)
	{
		if (Life.Born[I] > Out.Start) { ++Out.Births; Turns.Add({ Life.Born[I], 1 }); }
		if (Life.Died[I] <= Out.Start) { continue; }
		++Out.Deaths;
		There += Life.Born[I] <= Out.Start;
		Turns.Add({ Life.Died[I], -1 });
		if (Life.Causes[I] >= Out.DeathsByCause.Num()) { Out.DeathsByCause.SetNumZeroed(Life.Causes[I] + 1); }
		++Out.DeathsByCause[Life.Causes[I]];
	}
	// The curve is drawn every few seconds; the registry knows each of them.
	if (There > 0) { Out.High = There; }
	int32 Named = 0;
	for (int32 C = 0; C < Out.DeathsByCause.Num(); ++C)
	{
		if (C == EvoDeath::Fixed(EEvoDeathCause::OldAge) || C == EvoDeath::Development()) { continue; }
		Named += Out.DeathsByCause[C];
		if (Out.DeathsByCause[C] > (Out.Worst == INDEX_NONE ? 0 : Out.DeathsByCause[Out.Worst])) { Out.Worst = C; }
	}
	// Most of them simply grew old: the others are not what decided.
	if (Named * 3 < Out.Deaths) { Out.Worst = INDEX_NONE; }

	// Backwards from the last one: since when there were so few of them.
	Out.Last = FMath::Clamp(FMath::RoundToInt(0.12f * Out.High), 2, 12);
	Turns.Sort([](const FTurn& A, const FTurn& B) { return A.Time != B.Time ? A.Time > B.Time : A.Change < B.Change; });
	Out.LastSince = Out.Start;
	int32 Alive = 0;
	for (const FTurn& Turn : Turns)
	{
		Alive -= Turn.Change;
		if (Alive > Out.Last) { Out.LastSince = Turn.Time; break; }
		Out.LastBirths += Turn.Change > 0;
	}
	if (Alive <= Out.Last) { Out.Last = FMath::Max(1, FMath::Min(Out.Last, Out.Deaths)); }
	return Out;
}

FText EvoEndTell::Duration(const UEvoSimulation& Simulation, float Seconds)
{
	const float Years = Seconds / FMath::Max(Simulation.GetCalendar().GetYearSeconds(), 1.f);
	if (Years >= 1.5f) { return FText::Format(LOCTEXT("Years", "{0} years"), FMath::RoundToInt(Years)); }
	if (Years >= 0.875f) { return LOCTEXT("OneYear", "a year"); }
	if (Years >= 0.375f) { return FText::Format(LOCTEXT("Seasons", "{0} seasons"), FMath::RoundToInt(4.f * Years)); }
	return FText::Format(LOCTEXT("Minutes", "{0} {0}|plural(one=minute,other=minutes)"), FMath::Max(1, FMath::RoundToInt(Seconds / 60.f)));
}

FText EvoEndTell::Farewell(const UEvoSimulation& Simulation, const FEvoFall& Fall)
{
	const FEvoSpecies* S = Simulation.FindSpecies(Fall.SpeciesId);
	if (!S) { return FText::GetEmpty(); }
	const FEvoSpecies* First = EvoSpeciesTell::First(Simulation, *S);
	const FText Lasted = FText::Format(LOCTEXT("Lasted", "Their story lasted {0}."), Duration(Simulation, Fall.End - (First ? First->FoundedTime : S->FoundedTime)));
	return Fall.Animal == INDEX_NONE ? Lasted : FText::Format(LOCTEXT("LastNamed", "The last {0} was called {1}. {2}"), S->Name, EvoNames::Of(Fall.Animal), Lasted);
}

TArray<FEvoFallStep> EvoEndTell::Steps(const UEvoSimulation& Simulation, const FEvoFall& Fall)
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FEvoSpecies* S = Simulation.FindSpecies(Fall.SpeciesId);
	TArray<FEvoFallStep> Out;
	if (!S) { return Out; }

	// ---- Where it began: what the simulation holds for its origin, otherwise their last good day.
	FEvoFallStep& First = Out.AddDefaulted_GetRef();
	FEvoEvent Origin;
	FEvoNews Words;
	if (Fall.Cause != INDEX_NONE && Simulation.GetEvent(Fall.Cause, Origin) && UEvoNewsSubsystem::Write(Simulation, Origin, Words))
	{
		First = { Words.Title, Words.Line, Words.Sign.IsNone() ? nullptr : Style.FindSign(Words.Sign), Words.SpeciesId };
		if (!First.Sign && First.SpeciesId == INDEX_NONE) { First.Sign = Style.FindSign(TEXT("Hourglass")); }
		if (Origin.Type == EEvoEventType::ClimateShift)
		{
			// It went on: what counts is what they lived through, from the first of them to the last.
			const FEvoSpecies* Founder = EvoSpeciesTell::First(Simulation, *S);
			const float Came = Founder ? Founder->FoundedTime : S->FoundedTime;
			float Then = 0.f, Now = 0.f;
			for (const FEvoEvent& One : Simulation.GetEvents())
			{
				if (One.Type != EEvoEventType::ClimateShift || One.Time > Fall.End) { continue; }
				Now = One.Consequence.After;
				if (One.Time <= Came) { Then = Now; }
			}
			if (FMath::Abs(Now - Then) >= 1.f)
			{
				First.Title = Now < Then ? LOCTEXT("LongCold", "A cold that stayed") : LOCTEXT("LongHeat", "A heat that stayed");
				First.Line = FText::Format(Now < Then ? LOCTEXT("ColderThan", "{0} colder than when they came") : LOCTEXT("WarmerThan", "{0} warmer than when they came"), EvoPowerWords::Degrees(FMath::Abs(Now - Then), false));
				First.Sign = Style.FindSign(Now < Then ? TEXT("Cold") : TEXT("Heat"));
			}
		}
	}
	else
	{
		First.Title = FText::Format(LOCTEXT("StillMany", "Still {0} animals"), FText::AsNumber(FMath::Max(Fall.High, 1)));
		First.Line = EvoTell::Capital(EvoTell::When(Simulation, Fall.Start, Fall.Cell));
		First.Sign = Style.FindSign(TEXT("Sun"));
	}

	// ---- What it did to them.
	FEvoFallStep& Second = Out.AddDefaulted_GetRef();
	const int32 Taken = Fall.DeathsByCause.IsValidIndex(Fall.Worst) ? Fall.DeathsByCause[Fall.Worst] : 0;
	Second.Line = FText::Format(LOCTEXT("OutOf", "{0} of the {1} deaths that followed"), FText::AsNumber(Taken), FText::AsNumber(Fall.Deaths));
	if (Fall.Worst == INDEX_NONE)
	{
		Second.Title = LOCTEXT("TooFewYoung", "Too few young");
		Second.Line = FText::Format(LOCTEXT("BirthsDeaths", "{0} {0}|plural(one=birth,other=births) for {1} deaths"), Fall.Births, Fall.Deaths);
		Second.Sign = Style.FindSign(TEXT("Young"));
	}
	else if (Fall.Worst == EvoDeath::Fixed(EEvoDeathCause::Starvation)) { Second.Title = LOCTEXT("Hunger", "Nothing left to eat"); Second.Sign = Style.FindSign(TEXT("Hungry")); }
	else if (Fall.Worst == EvoDeath::Fixed(EEvoDeathCause::Predation)) { Second.Title = LOCTEXT("Hunted", "Hunted to the last"); Second.Sign = Style.FindSign(TEXT("Predator")); }
	else if (Fall.Worst == EvoDeath::Fixed(EEvoDeathCause::Disease)) { Second.Title = LOCTEXT("Fever", "A fever among them"); Second.Sign = Style.FindSign(TEXT("Epidemic")); }
	else if (Fall.Worst == EvoDeath::Fixed(EEvoDeathCause::Catastrophe)) { Second.Title = LOCTEXT("Wonder", "A catastrophe"); Second.Sign = Style.FindSign(TEXT("Fire")); }
	else
	{
		// A factor of the world, too low or too high.
		const int32 Factor = (Fall.Worst - EvoFixedDeathCauses) / 2;
		const bool bLow = (Fall.Worst - EvoFixedDeathCauses) % 2 == 0;
		Second.Title = EvoTell::Capital(Simulation.GetDeathCauseName(Fall.Worst));
		const UEvoEnvironmentFactor* Which = Simulation.GetFactor(Factor);
		const FName Id = Which ? Which->Id : NAME_None;
		Second.Sign = Style.FindSign(Id == TEXT("Temperature") ? (bLow ? TEXT("Cold") : TEXT("Heat")) : Id == TEXT("Humidity") ? (bLow ? TEXT("Drought") : TEXT("Rain")) : Id == TEXT("Altitude") ? TEXT("Altitude") : TEXT("Climate"));
	}

	// ---- The last ones.
	FEvoFallStep& Last = Out.AddDefaulted_GetRef();
	Last.SpeciesId = Fall.SpeciesId;
	Last.Title = Fall.Last > 1 ? FText::Format(LOCTEXT("LastOnes", "The last {0}"), Fall.Last) : LOCTEXT("LastOne", "The last one");
	const float Together = Fall.End - Fall.LastSince;
	Last.Line = Together < 6.f && Fall.Last > 1 ? LOCTEXT("SameDay", "Gone almost together")
		: Fall.LastBirths == 0 ? (Fall.Last > 1 ? LOCTEXT("NoYoung", "No young was born among them") : LOCTEXT("Alone", "Nobody left to meet"))
		: FText::Format(LOCTEXT("NotEnough", "{0} {0}|plural(one=young was born,other=young were born), not enough"), Fall.LastBirths);
	return Out;
}

const FEvoMomentCard* EvoEndTell::FindBefore(const UObject* WorldContext, const UEvoSimulation& Simulation, const FEvoFall& Fall)
{
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(WorldContext);
	const FEvoPlanetEntry* Here = Planets ? Planets->GetCurrent() : nullptr;
	if (!Here) { return nullptr; }
	// Before its cause when that one is close, otherwise before the fall; at worst the last day when there was someone left to save.
	const FEvoMomentCard *Best = nullptr, *Late = nullptr;
	const bool bClose = Fall.CauseTime >= 0.f && Fall.CauseTime > Fall.Start - 900.f;
	for (const float Until : { bClose ? FMath::Min(Fall.CauseTime, Fall.Start) : Fall.Start, Fall.Start })
	{
		for (const FEvoMomentCard& Card : Here->Moments)
		{
			// Another story of the same planet is no way back into this one.
			if (Card.Setup.GameId != Simulation.GetSetup().GameId || Card.Individuals < 2 || Card.Seconds >= Fall.End) { continue; }
			if (Card.Seconds <= Until && (!Best || Card.Seconds > Best->Seconds)) { Best = &Card; }
			if (Card.Individuals >= FMath::Max(4, Fall.High / 4) && (!Late || Card.Seconds > Late->Seconds)) { Late = &Card; }
		}
		if (Best) { return Best; }
	}
	return Late;
}

FText EvoEndTell::BackTo(const UEvoSimulation& Simulation, float Time, int32 Cell)
{
	switch (Simulation.GetSeason(Cell, Simulation.GetCalendar().GetYearPhase(Simulation.GetCalendar().GetStepAt(Time))) / 3)
	{
	case 0: return LOCTEXT("BackSpring", "Back to spring");
	case 1: return LOCTEXT("BackSummer", "Back to summer");
	case 2: return LOCTEXT("BackAutumn", "Back to autumn");
	case 3: return LOCTEXT("BackWinter", "Back to winter");
	default: return LOCTEXT("BackBefore", "Back to before the fall");
	}
}

// ------------------------------------------------------------------------------------------------ The end of a challenge

int32 EvoEndTell::FindWitness(const UEvoSimulation& Simulation)
{
	const FEvoSpecies* Main = nullptr;
	for (const FEvoSpecies& S : Simulation.GetAllSpecies()) { if (!S.bExtinct && S.Population > 0 && S.LineageId == Simulation.GetAllSpecies()[0].LineageId && (!Main || S.Population > Main->Population)) { Main = &S; } }
	if (!Main) { for (const FEvoSpecies& S : Simulation.GetAllSpecies()) { if (S.Population > 0 && (!Main || S.Population > Main->Population)) { Main = &S; } } }
	if (!Main) { return INDEX_NONE; }
	TMap<int32, int32> Together;
	for (const FEvoCreature& C : Simulation.GetCreatures()) { if (C.bAlive && C.SpeciesId == Main->Id) { ++Together.FindOrAdd(C.Cell); } }
	int32 Best = INDEX_NONE;
	float Score = -1.e9f;
	for (const FEvoCreature& C : Simulation.GetCreatures())
	{
		if (!C.bAlive || C.SpeciesId != Main->Id) { continue; }
		// On the ground, grown up, among its own.
		const float Now = Together.FindRef(C.Cell) + (C.Age >= C.Phenotype.MaturityAge ? 3.f : 0.f) + (C.Layer == static_cast<uint8>(EEvoHabitatLayer::Ground) ? 4.f : 0.f);
		if (Now > Score) { Score = Now; Best = C.Id; }
	}
	return Best;
}

TArray<FVector2f> EvoEndTell::CountAlong(const UEvoSimulation& Simulation, bool bLineage, float Until)
{
	const FEvoLifeRegistry& Life = Simulation.GetLifeRegistry();
	const TArray<FEvoSpecies>& Species = Simulation.GetAllSpecies();
	TArray<FVector2f> Out;
	if (Species.IsEmpty()) { return Out; }
	auto Counts = [&](int32 Id) { return !bLineage || (Species.IsValidIndex(Id) && Species[Id].LineageId == Species[0].LineageId); };
	if (Life.Num() < Simulation.GetConfig()->MaxLifeRecords)
	{
		TArray<FVector2f> Turns;
		for (int32 I = 0; I < Life.Num(); ++I)
		{
			if (!Counts(Life.Species[I])) { continue; }
			if (Life.Born[I] <= Until) { Turns.Add(FVector2f(Life.Born[I], 1.f)); }
			if (Life.Died[I] >= 0.f && Life.Died[I] <= Until) { Turns.Add(FVector2f(Life.Died[I], -1.f)); }
		}
		Turns.Sort([](const FVector2f& A, const FVector2f& B) { return A.X != B.X ? A.X < B.X : A.Y > B.Y; });
		float Alive = 0.f;
		for (const FVector2f& Turn : Turns)
		{
			Alive += Turn.Y;
			if (!Out.IsEmpty() && Out.Last().X == Turn.X) { Out.Last().Y = Alive; }
			else { Out.Add(FVector2f(Turn.X, Alive)); }
		}
		return Out;
	}
	// The oldest of a long game are forgotten: its curves are not.
	constexpr int32 Steps = 600;
	Out.SetNum(Steps);
	for (int32 I = 0; I < Steps; ++I) { Out[I] = FVector2f(Until * I / (Steps - 1), 0.f); }
	for (const FEvoHill& Hill : EvoChronicleTell::GetHills(Simulation, 0.f, Until, Steps, 1000)) { for (int32 I = 0; Counts(Hill.SpeciesId) && I < Steps; ++I) { Out[I].Y += FMath::RoundToFloat(Hill.Numbers[I]); } }
	return Out;
}

FEvoVerdict EvoEndTell::ReadVerdict(const UObject* WorldContext, const UEvoSimulation& Simulation)
{
	FEvoVerdict Out;
	const UEvoLevelDefinition* Level = Simulation.GetLevel();
	const UEvoObjectiveSubsystem* Goals = UEvoObjectiveSubsystem::Get(WorldContext);
	const FEvoGameSetup& Setup = Simulation.GetSetup();
	if (!Level || !Goals || !Level->Challenge.bEnabled || Setup.Outcome == EEvoGameOutcome::Running || Level->Objectives.IsEmpty()) { return Out; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	Out.bValid = true;
	Out.bWon = Setup.Outcome == EEvoGameOutcome::Won;
	Out.Kicker = FText::Format(Out.bWon ? LOCTEXT("KickerWon", "{0}, challenge won") : LOCTEXT("KickerLost", "{0}, challenge lost"), Level->Title);

	// ---- The number that decided it: of the last goal when it is won, of the one under way otherwise
	const UEvoObjective* Goal = Out.bWon ? Level->Objectives.Last().Get() : Level->Objectives[FMath::Clamp(Goals->GetCurrentObjectiveIndex(), 0, Level->Objectives.Num() - 1)].Get();
	const bool bCounts = Goal && Goal->Measure(&Simulation, Out.Have, Out.Need);
	if (!bCounts) { Out.Have = Out.bWon ? Level->Objectives.Num() : Goals->GetCurrentObjectiveIndex(); Out.Need = Level->Objectives.Num(); }
	const UEvoObjective_Endure* Endure = Cast<UEvoObjective_Endure>(Goal);
	const bool bLineage = Endure && Endure->bFirstLineage;
	Out.Counted = Out.bWon && !Level->Challenge.WonLine.IsEmpty() ? Level->Challenge.WonLine : bCounts ? Goal->GetCounted(Out.Have) : FText::Format(LOCTEXT("GoalsReached", "{0}|plural(one=goal was reached.,other=goals were reached.)"), Out.Have);
	Out.Needed = FText::Format(LOCTEXT("Needed", "{0} were needed."), FText::AsNumber(Out.Need));
	if (Out.bWon) { Out.Title = !Level->Challenge.WonTitle.IsEmpty() ? Level->Challenge.WonTitle : LOCTEXT("WonTitle", "The challenge is won"); }
	else if (Setup.Reason == EEvoLossReason::Extinction) { Out.Title = LOCTEXT("NoneLeft", "None of them is left"); }
	else if (Setup.Reason == EEvoLossReason::Lineage) { Out.Title = LOCTEXT("LineageGone", "The lineage has died out"); }
	else { Out.Title = Goal && bCounts ? Goal->GetMissing(FMath::Max(1, Out.Need - Out.Have)) : LOCTEXT("TimeUp", "The time has run out"); }

	// ---- Its numbers along the way
	const float End = Setup.EndTime > 0.f ? Setup.EndTime : Simulation.GetSimTime();
	const TArray<FVector2f> Along = CountAlong(Simulation, bLineage, End);
	if (Along.IsEmpty()) { return Out; }
	FVector2f Start = Along[0], Low(0.f, 1.e9f), High(0.f, -1.f);
	for (const FVector2f& At : Along)
	{
		if (At.X <= 1.f) { Start = At; }
		if (At.X > 30.f && At.X < End - 20.f && At.Y <= Low.Y) { Low = At; }
		if (At.X < End - 20.f && At.Y >= High.Y) { High = At; }
	}
	using EKind = FEvoVerdictPoint::EKind;
	auto Add = [&Out](EKind Kind, float Time, int32 Alive, const FText& Title, const FText& Line, UTexture2D* Sign)
	{
		FEvoVerdictPoint& Point = Out.Points.AddDefaulted_GetRef();
		Point = { Kind, Time, Alive, Title, Line, Sign };
	};
	auto Living = [](int32 Number) { return FText::Format(LOCTEXT("PointAlive", "{0} alive"), FText::AsNumber(Number)); };
	Add(EKind::Start, 0.f, FMath::RoundToInt(Start.Y), LOCTEXT("PointStart", "The start"), FText::Format(LOCTEXT("PointAnimals", "{0} {0}|plural(one=animal,other=animals)"), FMath::RoundToInt(Start.Y)), Style.FindSign(TEXT("Play")));
	// Won after losing many of them, or still growing when time ran out, the worst day tells it best; in the other cases, the best one.
	const bool bGrowing = High.X > End - FMath::Max(60.f, 0.08f * End);
	const bool bWorst = (Out.bWon || bGrowing) && Low.Y < Start.Y;
	const FVector2f Far = bWorst ? Low : High;
	if (bWorst) { Add(EKind::Worst, Far.X, FMath::RoundToInt(Far.Y), LOCTEXT("PointWorst", "The worst moment"), Living(FMath::RoundToInt(Far.Y)), Style.FindSign(TEXT("Night"))); }
	else { Add(EKind::Peak, Far.X, FMath::RoundToInt(Far.Y), LOCTEXT("PointPeak", "The peak"), Living(FMath::RoundToInt(Far.Y)), Style.FindSign(TEXT("FamilyAnimals"))); }

	// ---- The strongest event close to it. It says what happened then, never that it is the reason.
	const TArray<FEvoStoryMoment> Moments = EvoChronicleTell::GetMoments(WorldContext, Simulation, EEvoStoryFilter::All);
	const FEvoStoryMoment* Turn = nullptr;
	float Best = -1.e9f;
	for (const FEvoStoryMoment& M : Moments)
	{
		if (M.Time < 20.f || M.Time > End - 1.f || (M.SpeciesId != INDEX_NONE && M.bGone && Simulation.GetTotalPopulation() == 0)) { continue; }
		// What happens among the hunters, or to a herd brought there, is not their story.
		const FEvoSpecies* Whose = Simulation.FindSpecies(M.SpeciesId);
		if (Whose && Whose->LineageId != Simulation.GetAllSpecies()[0].LineageId) { continue; }
		// It turned there, or just after: what came long before is another matter.
		const float Gap = M.Time - Far.X, Away = Gap < 0.f ? 60.f + 3.f * -Gap : Gap;
		const float Score = M.Weight + (Out.bWon ? (M.bGesture ? 12.f : 0.f) : (M.bDanger ? 20.f : 0.f)) - Away / 6.f;
		if (Score > Best) { Best = Score; Turn = &M; }
	}
	if (Turn)
	{
		Out.Turning = Turn->Id;
		Add(EKind::Turning, Turn->Time, 0, LOCTEXT("PointTurn", "The turning point"), Turn->bGesture ? FText::Format(LOCTEXT("YourGesture", "your gesture: {0}"), EvoTell::Small(Turn->Title)) : EvoTell::Small(Turn->Title), Turn->Sign ? Turn->Sign : Style.FindSign(TEXT("Star")));
	}
	Add(EKind::End, End, bLineage ? Simulation.CountFirstLineage() : Simulation.GetTotalPopulation(), LOCTEXT("PointEnd", "The end"), Living(bLineage ? Simulation.CountFirstLineage() : Simulation.GetTotalPopulation()), Style.FindSign(Out.bWon ? TEXT("Sun") : TEXT("Hourglass")));
	Out.Points.StableSort([](const FEvoVerdictPoint& A, const FEvoVerdictPoint& B) { return A.Time < B.Time; });

	// ---- What happened, in two short sentences
	if (!Out.bWon)
	{
		TArray<FText> Said;
		const FEvoLifeRegistry& Life = Simulation.GetLifeRegistry();
		const TArray<FEvoSpecies>& Species = Simulation.GetAllSpecies();
		auto Counts = [&](int32 I) { return !bLineage || (Species.IsValidIndex(Life.Species[I]) && Species[Life.Species[I]].LineageId == Species[0].LineageId); };
		auto Fall = [&](float From, int32& Deaths, int32& Births, int32& Worst, int32& Taken)
		{
			TArray<int32> Causes;
			Deaths = Births = Taken = 0;
			Worst = INDEX_NONE;
			for (int32 I = 0; I < Life.Num(); ++I)
			{
				if (!Counts(I)) { continue; }
				Births += Life.Born[I] > From && Life.Born[I] <= End;
				if (Life.Died[I] <= From || Life.Died[I] > End) { continue; }
				++Deaths;
				if (Life.Causes[I] >= Causes.Num()) { Causes.SetNumZeroed(Life.Causes[I] + 1); }
				if (++Causes[Life.Causes[I]] > Taken) { Taken = Causes[Life.Causes[I]]; Worst = Life.Causes[I]; }
			}
		};
		int32 Deaths = 0, Births = 0, Worst = INDEX_NONE, Taken = 0;
		const int32 Missing = Out.Need - Out.Have;
		Fall(End - 60.f, Deaths, Births, Worst, Taken);
		// It was played on the last minute, or it had been falling for long.
		if (Endure && Setup.Reason == EEvoLossReason::Time && Deaths > Births && Deaths >= Missing) { Said.Add(FText::Format(LOCTEXT("LastMinute", "In the last minute, {0} {0}|plural(one=animal,other=animals) died ({1}: {2})."), Deaths, Simulation.GetDeathCauseName(Worst), Taken)); }
		else if (!Endure && Setup.Reason == EEvoLossReason::Time) { Said.Add(FText::Format(LOCTEXT("Reached", "Reached: {0}."), Goal ? Goal->GetProgressText(&Simulation) : FText::GetEmpty())); }
		else if (bGrowing && Setup.Reason == EEvoLossReason::Time)
		{
			int32 Then = 0;
			for (const FVector2f& At : Along) { if (At.X <= End - 300.f) { Then = FMath::RoundToInt(At.Y); } }
			Said.Add(FText::Format(LOCTEXT("StillGrowing", "Their number was still rising: {0} five minutes before, {1} at the end. Time is what was missing."), FText::AsNumber(Then), FText::AsNumber(Out.Have)));
		}
		else
		{
			Fall(High.X, Deaths, Births, Worst, Taken);
			if (Deaths > 0 && Worst == EvoDeath::Fixed(EEvoDeathCause::OldAge)) { Said.Add(FText::Format(LOCTEXT("TooFewBirths", "Since the peak, {0} {0}|plural(one=birth,other=births) for {1} {1}|plural(one=death,other=deaths), most of them of old age: too few young to take their place."), Births, Deaths)); }
			else if (Deaths > 0) { Said.Add(FText::Format(LOCTEXT("SincePeak", "Since the peak, {0} {0}|plural(one=death,other=deaths) for {1} {1}|plural(one=birth,other=births). First cause: {2}, {3} times."), Deaths, Births, Simulation.GetDeathCauseName(Worst), Taken)); }
		}
		// Where the others hold: what to look at next time.
		TMap<FString, TPair<FText, int32>> Places;
		int32 All = 0;
		for (const FEvoCreature& C : Simulation.GetCreatures())
		{
			if (!C.bAlive || (bLineage && Species[C.SpeciesId].LineageId != Species[0].LineageId)) { continue; }
			const FText Place = EvoTell::Place(Simulation, C.Cell);
			TPair<FText, int32>& Here = Places.FindOrAdd(Place.ToString());
			Here.Key = Place;
			++Here.Value;
			++All;
		}
		const TPair<FText, int32>* Most = nullptr;
		for (const auto& Pair : Places) { if (!Most || Pair.Value.Value > Most->Value) { Most = &Pair.Value; } }
		if (Most && All > 3 && Most->Value >= 0.3f * All) { Said.Add(FText::Format(LOCTEXT("Held", "Where they hold best: {0}, {1} of {2}."), EvoTell::Small(Most->Key), Most->Value, All)); }
		Out.Story = FText::Join(FText::AsCultureInvariant(TEXT(" ")), Said);
	}

	// ---- What to beat
	const UGameInstance* Instance = Simulation.GetWorld()->GetGameInstance();
	const UEvoSaveSubsystem* Saves = Instance ? Instance->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	int32 Before = -1;
	bool bWonBefore = false;
	float Fastest = 0.f;
	if (Saves)
	{
		for (const FEvoGameRecord& G : Saves->GetRecords(UEvoSaveSubsystem::Describe(Simulation)))
		{
			if (G.GameId == Setup.GameId || G.Outcome == EEvoGameOutcome::Running) { continue; }
			Before = FMath::Max(Before, G.LivingIndividuals);
			if (G.Outcome == EEvoGameOutcome::Won) { Fastest = bWonBefore ? FMath::Min(Fastest, G.EndMinutes) : G.EndMinutes; bWonBefore = true; }
		}
	}
	const int32 Now = Simulation.GetTotalPopulation();
	if (Endure && !bLineage) { Out.Record = FMath::Max(Before, Now) <= 0 ? FText::GetEmpty() : Before < 0 ? (Out.bWon ? LOCTEXT("FirstWin", "Your first victory here") : FText::Format(LOCTEXT("ToBeat", "Record to beat: {0} alive"), FText::AsNumber(Now))) : Now > Before ? FText::Format(LOCTEXT("NewRecord", "New record: {0} alive, {1} until now"), FText::AsNumber(Now), FText::AsNumber(Before)) : FText::Format(LOCTEXT("ToBeat", "Record to beat: {0} alive"), FText::AsNumber(Before)); }
	else if (Out.bWon) { Out.Record = !bWonBefore ? LOCTEXT("FirstWin", "Your first victory here") : FText::Format(End / 60.f < Fastest ? LOCTEXT("Faster", "Won in {0} min, faster than ever") : LOCTEXT("WonInRecord", "Won in {0} min, the record is {1}"), FMath::CeilToInt(End / 60.f), FMath::CeilToInt(Fastest)); }
	else if (bWonBefore) { Out.Record = FText::Format(LOCTEXT("WonBefore", "You have already won it, in {0} min"), FMath::CeilToInt(Fastest)); }
	return Out;
}

#undef LOCTEXT_NAMESPACE
