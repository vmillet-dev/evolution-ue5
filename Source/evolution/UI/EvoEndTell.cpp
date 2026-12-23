// Evolution — how it ended, in words.

#include "UI/EvoEndTell.h"
#include "UI/EvoChronicleTell.h"
#include "UI/EvoNames.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoSpeciesTell.h"
#include "UI/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Powers/EvoPowerWords.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoEnd"

TArray<FName> EvoEndTell::GetSigns()
{
	return { TEXT("Hourglass"), TEXT("Sun"), TEXT("Young"), TEXT("Hungry"), TEXT("Predator"), TEXT("Epidemic"), TEXT("Fire"), TEXT("Cold"), TEXT("Heat"), TEXT("Drought"), TEXT("Rain"), TEXT("Altitude"), TEXT("Climate"), TEXT("Life"), TEXT("Globe") };
}

bool EvoEndTell::IsSilent(const UEvoSimulationSubsystem& Simulation)
{
	return Simulation.HasWorld() && !Simulation.IsBackdrop() && Simulation.GetTotalPopulation() == 0 && !Simulation.GetAllSpecies().IsEmpty();
}

FEvoFall EvoEndTell::Read(const UEvoSimulationSubsystem& Simulation)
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

FText EvoEndTell::Duration(const UEvoSimulationSubsystem& Simulation, float Seconds)
{
	const float Years = Seconds / FMath::Max(Simulation.GetYearSeconds(), 1.f);
	if (Years >= 1.5f) { return FText::Format(LOCTEXT("Years", "{0} years"), FMath::RoundToInt(Years)); }
	if (Years >= 0.875f) { return LOCTEXT("OneYear", "a year"); }
	if (Years >= 0.375f) { return FText::Format(LOCTEXT("Seasons", "{0} seasons"), FMath::RoundToInt(4.f * Years)); }
	return FText::Format(LOCTEXT("Minutes", "{0} {0}|plural(one=minute,other=minutes)"), FMath::Max(1, FMath::RoundToInt(Seconds / 60.f)));
}

FText EvoEndTell::Farewell(const UEvoSimulationSubsystem& Simulation, const FEvoFall& Fall)
{
	const FEvoSpecies* S = Simulation.FindSpecies(Fall.SpeciesId);
	if (!S) { return FText::GetEmpty(); }
	const FEvoSpecies* First = EvoSpeciesTell::First(Simulation, *S);
	const FText Lasted = FText::Format(LOCTEXT("Lasted", "Their story lasted {0}."), Duration(Simulation, Fall.End - (First ? First->FoundedTime : S->FoundedTime)));
	return Fall.Animal == INDEX_NONE ? Lasted : FText::Format(LOCTEXT("LastNamed", "The last {0} was called {1}. {2}"), S->Name, EvoNames::Of(Fall.Animal), Lasted);
}

TArray<FEvoFallStep> EvoEndTell::Steps(const UEvoSimulationSubsystem& Simulation, const FEvoFall& Fall)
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

const FEvoMomentCard* EvoEndTell::FindBefore(const UObject* WorldContext, const UEvoSimulationSubsystem& Simulation, const FEvoFall& Fall)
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

FText EvoEndTell::BackTo(const UEvoSimulationSubsystem& Simulation, float Time, int32 Cell)
{
	switch (Simulation.GetSeason(Cell, Simulation.GetYearPhase(Simulation.GetStepAt(Time))) / 3)
	{
	case 0: return LOCTEXT("BackSpring", "Back to spring");
	case 1: return LOCTEXT("BackSummer", "Back to summer");
	case 2: return LOCTEXT("BackAutumn", "Back to autumn");
	case 3: return LOCTEXT("BackWinter", "Back to winter");
	default: return LOCTEXT("BackBefore", "Back to before the fall");
	}
}

#undef LOCTEXT_NAMESPACE
