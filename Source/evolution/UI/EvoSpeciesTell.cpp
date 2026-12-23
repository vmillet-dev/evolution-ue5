// Evolution — words about a species.

#include "UI/EvoSpeciesTell.h"
#include "UI/EvoTell.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoSpecies"

namespace
{
	FText Percent(float Value) { return FText::AsPercent(FMath::Clamp(Value, 0.f, 9.99f)); }
	FText Decimals(float Value, int32 Digits)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = Digits;
		return FText::AsNumber(Value, &Options);
	}

	/** Hunters within two cells of one of them: how many, and of which species most are. */
	int32 CountHunters(const UEvoSimulationSubsystem& Simulation, int32 SpeciesId, int32& OutSpecies)
	{
		const FEvoHexGrid& Grid = Simulation.GetGrid();
		TArray<bool> Around;
		Around.Init(false, Grid.Num());
		for (const FEvoCreature& C : Simulation.GetCreatures())
		{
			if (!C.bAlive || C.SpeciesId != SpeciesId || Around[C.Cell]) { continue; }
			Around[C.Cell] = true;
		}
		for (int32 Ring = 0; Ring < 2; ++Ring)
		{
			const TArray<bool> Inside = Around;
			for (int32 Cell = 0; Cell < Grid.Num(); ++Cell) { if (Inside[Cell]) { for (const int32 Next : Grid.GetNeighbors(Cell)) { Around[Next] = true; } } }
		}
		TMap<int32, int32> Found;
		int32 Most = 0;
		for (const FEvoCreature& C : Simulation.GetCreatures())
		{
			if (!C.bAlive || C.Diet == EEvoDiet::Herbivore || C.SpeciesId == SpeciesId || !Around[C.Cell]) { continue; }
			const int32 Count = ++Found.FindOrAdd(C.SpeciesId);
			if (Count > Most) { Most = Count; OutSpecies = C.SpeciesId; }
		}
		return Most;
	}
}

const FEvoSpecies* EvoSpeciesTell::First(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& Species)
{
	const TArray<int32> Line = Simulation.GetSpeciesAncestry(Species.Id);
	const FEvoSpecies* Root = Line.IsEmpty() ? nullptr : Simulation.FindSpecies(Line.Last());
	return Root ? Root : &Species;
}

FText EvoSpeciesTell::Origin(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& S)
{
	const FEvoSpecies* Parent = Simulation.FindSpecies(S.ParentSpeciesId);
	// Where: the event of its birth, when the history still has it.
	int32 Cell = INDEX_NONE;
	for (const FEvoEvent& Event : Simulation.GetEvents())
	{
		if ((Event.Type == EEvoEventType::Speciation || Event.Type == EEvoEventType::SpeciesIntroduced) && Event.GetSpecies(EEvoEventRole::Subject) == S.Id) { Cell = Event.Context.Cell; break; }
	}
	const FText Came = Parent ? FText::Format(LOCTEXT("OriginBorn", "Born of the {0}, {1}."), Parent->Name, EvoTell::When(Simulation, S.FoundedTime, Cell))
		: S.FoundedTime < 1.f ? LOCTEXT("OriginFirst", "They were there on the first day.") : FText::Format(LOCTEXT("OriginPlaced", "Placed on the planet, {0}."), EvoTell::When(Simulation, S.FoundedTime, Cell));
	if (!S.bExtinct) { return Came; }
	return FText::Format(LOCTEXT("OriginGone", "{0} The last one died in {1}."), Came, EvoTell::When(Simulation, S.ExtinctTime, INDEX_NONE));
}

TArray<FEvoWeight> EvoSpeciesTell::Weights(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& S)
{
	TArray<FEvoWeight> Out;
	const FEvoSelectionReport& Report = S.SelectionReport;
	if (Report.WindowSeconds <= 0.f || S.bExtinct) { return Out; }
	int32 Ill = 0;
	for (const FEvoCreature& C : Simulation.GetCreatures()) { Ill += C.bAlive && C.SpeciesId == S.Id && C.Ecology.Fever > 0.f; }
	for (const FEvoSelectionPressure& P : Report.Pressures)
	{
		if (P.Impact == EEvoPressureImpact::Favorable || P.Severity < 0.5f * Simulation.GetConfig()->FavorableSeverity || (P.Impact == EEvoPressureImpact::Neutral && P.Severity < Simulation.GetConfig()->FavorableSeverity)) { continue; }
		FEvoWeight W;
		W.Kind = P.Kind;
		W.Severity = P.Severity;
		W.Level = P.Impact == EEvoPressureImpact::VeryUnfavorable ? 3 : P.Impact == EEvoPressureImpact::Unfavorable ? 2 : 1;
		const FText Died = P.Deaths > 0 ? FText::Format(LOCTEXT("Died", "{0} {0}|plural(one=death,other=deaths) in the last minute"), P.Deaths) : FText::GetEmpty();
		switch (P.Kind)
		{
		case EEvoSelectionPressure::Environment:
		{
			const UEvoEnvironmentFactor* Factor = Simulation.GetFactor(P.FactorIndex);
			if (!Factor) { continue; }
			// On which side of what they stand: counted on the living, then on the dead.
			int32 Below = 0, Above = 0;
			for (const FEvoCreature& C : Simulation.GetCreatures())
			{
				if (!C.bAlive || C.SpeciesId != S.Id) { continue; }
				const float Value = Simulation.GetFactorValue(P.FactorIndex, C.Cell);
				const FEvoToleranceWindow& Range = C.Phenotype.Tolerance[P.FactorIndex];
				Below += Factor->bHasLowLimit && Value < Range.Low;
				Above += Factor->bHasHighLimit && Value > Range.High;
			}
			auto Dead = [&](bool bAbove) { const int32 Cause = EvoDeath::Environment(P.FactorIndex, bAbove); return S.DeathsByCause.IsValidIndex(Cause) ? S.DeathsByCause[Cause] : 0; };
			const bool bAbove = Above != Below ? Above > Below : Dead(true) > Dead(false);
			const int32 Now = bAbove ? Above : Below;
			W.Name = bAbove ? Factor->HighStressName : Factor->LowStressName;
			if (W.Name.IsEmpty()) { W.Name = Factor->DisplayName; }
			W.Line = Now > 0 ? FText::Format(LOCTEXT("InIt", "{0} of them are in it now"), FText::AsNumber(Now)) : !Died.IsEmpty() ? Died : FText::Format(LOCTEXT("CostsEnergy", "costs them {0} more energy"), Percent(P.EnergyCost));
			break;
		}
		case EEvoSelectionPressure::Food:
		{
			W.Name = LOCTEXT("Hunger", "hunger");
			// The food they live on, where they live: how much is left of it.
			const TArray<FEvoMealShare> Eaten = Meals(Simulation, S);
			const int32 Food = Eaten.IsEmpty() ? INDEX_NONE : Simulation.FindFood(Eaten[0].Id);
			double Left = 0.;
			int32 Places = 0;
			for (const FEvoCreature& C : Simulation.GetCreatures()) { if (Food != INDEX_NONE && C.bAlive && C.SpeciesId == S.Id) { Left += FMath::Min(Simulation.GetFoodAmount(Food, C.Cell) / FMath::Max(Simulation.GetFoodDisplayMax(Food), 0.01f), 1.f); ++Places; } }
			W.Line = Places > 0 && Left / Places < 0.3 ? FText::Format(LOCTEXT("FoodLeft", "{0}: little of it is left"), Eaten[0].Name) : S.Diet != EEvoDiet::Herbivore ? LOCTEXT("FewPrey", "too few prey within reach") : !Died.IsEmpty() ? Died : LOCTEXT("FoodFar", "there is not enough for all of them");
			break;
		}
		case EEvoSelectionPressure::Predation:
		{
			W.Name = LOCTEXT("Hunt", "the hunt");
			int32 Hunters = INDEX_NONE;
			const int32 Near = CountHunters(Simulation, S.Id, Hunters);
			const FEvoSpecies* Who = Simulation.FindSpecies(Hunters);
			W.Line = Near > 0 && Who ? FText::Format(LOCTEXT("Prowl", "{0} {1} {0}|plural(one=prowls,other=prowl) around them"), Near, Who->Name) : P.EscapeRate >= 0.f ? FText::Format(LOCTEXT("Escape", "they escape {0} of the attacks"), Percent(P.EscapeRate)) : Died;
			break;
		}
		case EEvoSelectionPressure::Competition:
			W.Name = P.BlockedBirthShare >= P.EnergyCost ? LOCTEXT("Room", "the lack of room") : LOCTEXT("Rivals", "the rivals");
			W.Line = P.BlockedBirthShare >= P.EnergyCost ? FText::Format(LOCTEXT("Blocked", "{0} of the births must wait"), Percent(P.BlockedBirthShare)) : FText::Format(LOCTEXT("Taken", "they take {0} of their food"), Percent(P.EnergyCost));
			break;
		case EEvoSelectionPressure::Reproduction:
			W.Name = LOCTEXT("Births", "too few births");
			W.Line = FText::Format(LOCTEXT("PerLife", "{0} young in a whole life"), Decimals(P.LifetimeOffspring, 1));
			break;
		case EEvoSelectionPressure::Disease:
			W.Name = LOCTEXT("Illness", "illness");
			W.Line = Ill > 0 ? FText::Format(LOCTEXT("IllNow", "{0} {0}|plural(one=is,other=are) ill now"), Ill) : Died;
			break;
		case EEvoSelectionPressure::Catastrophe:
			W.Name = LOCTEXT("Catastrophes", "catastrophes");
			W.Line = Died;
			break;
		default:
			W.Name = LOCTEXT("Unborn", "bodies that do not form");
			W.Line = FText::Format(LOCTEXT("UnbornShare", "{0} of the young are never born"), Percent(P.FailedConceptionShare));
			break;
		}
		W.Name = EvoTell::Capital(W.Name);
		W.Numbers = FText::Format(LOCTEXT("WeightNumbers", "{0} {0}|plural(one=death,other=deaths) · weight {1}"), P.Deaths, Decimals(P.Severity, 2));
		Out.Add(MoveTemp(W));
	}
	Out.StableSort([](const FEvoWeight& A, const FEvoWeight& B) { return A.Severity > B.Severity; });
	return Out;
}

TArray<FEvoMealShare> EvoSpeciesTell::Meals(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& S)
{
	TArray<FEvoMealShare> Out;
	const FEvoSelectionReport& Report = S.SelectionReport;
	float Eaten = Report.MeatEnergy;
	for (const float Energy : Report.FoodSources) { Eaten += Energy; }
	if (Eaten <= 0.f) { return Out; }
	for (int32 F = 0; F < Report.FoodSources.Num(); ++F)
	{
		if (const UEvoFoodResource* Food = Simulation.GetFood(F); Food && Report.FoodSources[F] >= 0.005f * Eaten) { Out.Add({ Food->Id, Food->DisplayName, Report.FoodSources[F] / Eaten }); }
	}
	if (Report.MeatEnergy >= 0.005f * Eaten) { Out.Add({ TEXT("Hunting"), LOCTEXT("MealHunt", "Prey"), Report.MeatEnergy / Eaten }); }
	Out.StableSort([](const FEvoMealShare& A, const FEvoMealShare& B) { return A.Share > B.Share; });
	return Out;
}

FEvoGenome EvoSpeciesTell::MeanBody(const FEvoSpecies& S)
{
	FEvoGenome Out = S.TypeSpecimen.CreatureId != INDEX_NONE ? S.TypeSpecimen.Genome : S.FounderGenome;
	for (int32 G = 0; G < EvoMaxGenes; ++G) { Out.Genes[G] = S.GeneMean.Values[G]; }
	for (int32 M = 0; M < S.ModuleMean.Num() && M < EvoMaxModules; ++M) { Out.SetModule(M, FMath::RoundToInt(S.ModuleMean[M])); }
	Out.Hue = S.MeanHue;
	return Out;
}

// ------------------------------------------------------------------------------------------------ Along time

TArray<FVector2f> EvoSpeciesTell::Curve(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& S, int32 Gene)
{
	// Every species keeps its curve from its first day on, at a step that doubles when it grows long: its ends say where each point is.
	TArray<FVector2f> Out;
	const int32 Num = Gene == INDEX_NONE ? S.PopulationHistory.Num() : FMath::Min(S.PopulationHistory.Num(), S.GeneHistory.Num());
	const float To = S.bExtinct ? S.ExtinctTime : Simulation.GetSimTime();
	Out.Reserve(Num + 2);
	for (int32 I = 0; I < Num; ++I)
	{
		const float Time = FMath::Lerp(S.FoundedTime, To, Num > 1 ? float(I) / (Num - 1) : 0.f);
		Out.Emplace(Time, Gene == INDEX_NONE ? S.PopulationHistory[I] : S.GeneHistory[I].Values[Gene]);
	}
	if (Gene == INDEX_NONE && Num == 0) { Out.Emplace(S.FoundedTime, float(S.Population)); }
	return Out;
}

TArray<FEvoTimeTick> EvoSpeciesTell::Years(const UEvoSimulationSubsystem& Simulation, float From, float To, int32 Most)
{
	TArray<FEvoTimeTick> All;
	auto YearAt = [&Simulation](float Time) { return Simulation.GetYearAt(Simulation.GetStepAt(Time)); };
	All.Add({ From, FText::Format(LOCTEXT("Year", "Year {0}"), YearAt(From)) });
	// The length of a year can be changed by the player: each new one is looked for.
	const int32 Looks = 600;
	int32 Before = YearAt(From);
	for (int32 I = 1; I <= Looks; ++I)
	{
		const float Time = FMath::Lerp(From, To, float(I) / Looks);
		const int32 Year = YearAt(Time);
		if (Year == Before) { continue; }
		float Low = FMath::Lerp(From, To, float(I - 1) / Looks), High = Time;
		for (int32 Half = 0; Half < 12; ++Half) { const float Middle = 0.5f * (Low + High); (YearAt(Middle) == Before ? Low : High) = Middle; }
		All.Add({ High, FText::Format(LOCTEXT("Year", "Year {0}"), Year) });
		Before = Year;
	}
	// The first one shares its place with the next when the line starts at the end of a year.
	if (All.Num() > 1 && All[1].Time - From < 0.09f * (To - From)) { All.RemoveAt(0); }
	int32 Each = 1;
	for (const int32 Step : { 1, 2, 5, 10, 20, 50, 100, 200, 500 }) { Each = Step; if (All.Num() / Step <= Most) { break; } }
	if (Each > 1)
	{
		TArray<FEvoTimeTick> Kept;
		for (int32 I = 0; I < All.Num(); I += Each) { Kept.Add(All[I]); }
		return Kept;
	}
	return All;
}

TArray<FEvoMoment> EvoSpeciesTell::Moments(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& S, float From, float To)
{
	using namespace EvoJournalWords;
	struct FFound { FEvoMoment Moment; int32 Kind; };
	TArray<FFound> All;
	auto Add = [&All, From, To](const FEvoEvent& Event, const FText& Title, int32 Weight, bool bEnd = false)
	{
		if (Event.Time <= From + 0.004f * (To - From) || Event.Time > To || Title.IsEmpty()) { return; }
		All.Add({ { Event.Time, Title, FText::GetEmpty(), bEnd ? EEvoMoment::Ember : EEvoMoment::Open, Event.Id, Weight }, static_cast<int32>(Event.Type) });
	};
	for (const FEvoEvent& Event : Simulation.GetEvents())
	{
		const bool bGlobal = Event.Type == EEvoEventType::ClimateShift;
		if (!bGlobal && !Event.Involves(S.Id)) { continue; }
		const FEvoEventConsequence& Result = Event.Consequence;
		const int32 Subject = Event.GetSpecies(EEvoEventRole::Subject);
		const int32 Strong = Event.Importance == EEvoEventImportance::Major ? 3 : Event.Importance == EEvoEventImportance::Notable ? 1 : 0;
		switch (Event.Type)
		{
		case EEvoEventType::Speciation:
			if (Event.GetSpecies(EEvoEventRole::Parent) == S.Id) { Add(Event, FText::Format(LOCTEXT("MomentSplit", "the {0} split off"), SpeciesName(Simulation, Subject)), 12); }
			break;
		case EEvoEventType::PopulationCrash: Add(Event, LOCTEXT("MomentCrash", "they collapse"), 9 + Strong); break;
		case EEvoEventType::PopulationBoom: Add(Event, LOCTEXT("MomentBoom", "they multiply"), 3 + Strong); break;
		case EEvoEventType::Extinction: if (Subject == S.Id) { Add(Event, LOCTEXT("MomentEnd", "the last one dies"), 20, true); } break;
		case EEvoEventType::Colonization: Add(Event, Result.Trait == FName(TEXT("Canopy")) ? LOCTEXT("MomentTrees", "they reach the trees") : LOCTEXT("MomentLands", "they reach other lands"), 5 + Strong); break;
		case EEvoEventType::DivinePower: if (Result.Count > 0) { Add(Event, EvoTell::Small(Event.Cause.SourceName), 7 + Strong); } break;
		case EEvoEventType::SpeciesIntroduced:
			if (Subject != S.Id) { Add(Event, FText::Format(LOCTEXT("MomentArrive", "the {0} arrive"), SpeciesName(Simulation, Subject)), 6); }
			break;
		case EEvoEventType::Innovation:
		{
			const UEvoInnovationDefinition* Gliding = Simulation.GetConfig()->Gliding;
			if (Gliding && Result.Trait == Gliding->Id) { Add(Event, LOCTEXT("MomentGlide", "they glide"), 9); }
			else if (const FEvoAdaptationRule* Rule = Simulation.GetConfig()->Adaptations.FindByPredicate([&Result](const FEvoAdaptationRule& R) { return Result.Trait == StaticEnum<EEvoAdaptation>()->GetNameByValue(static_cast<int64>(R.Ability)); })) { Add(Event, EvoTell::Small(Rule->Name), 7); }
			break;
		}
		case EEvoEventType::BodyMilestone: if (Result.Count == 0) { Add(Event, EvoTell::Small(FormName(Result.Trait)), 7); } break;
		case EEvoEventType::NewFood: Add(Event, Result.Trait == FName(TEXT("Hunting")) ? LOCTEXT("MomentHunt", "they hunt") : FText::Format(LOCTEXT("MomentFood", "new on the menu: {0}"), EvoTell::Small(FoodName(Simulation, Result.Trait))), 4); break;
		case EEvoEventType::Outbreak: Add(Event, LOCTEXT("MomentFever", "the fever"), 4 + Strong); break;
		case EEvoEventType::ClimateShift: Add(Event, Result.After < Result.Before ? LOCTEXT("MomentCold", "the climate cools") : LOCTEXT("MomentWarm", "the climate warms"), 5 + Strong); break;
		default: break;
		}
	}
	// The strongest of each kind in its stretch of time: a line where everything is marked marks nothing.
	All.StableSort([](const FFound& A, const FFound& B) { return A.Moment.Weight > B.Moment.Weight; });
	TArray<FEvoMoment> Out;
	TArray<TPair<int32, float>> Taken;
	for (const FFound& One : All)
	{
		if (Out.Num() >= 9) { break; }
		if (Taken.ContainsByPredicate([&](const TPair<int32, float>& Other) { return FMath::Abs(Other.Value - One.Moment.Time) < (Other.Key == One.Kind ? 0.14f : 0.02f) * (To - From); })) { continue; }
		Taken.Add({ One.Kind, One.Moment.Time });
		Out.Add(One.Moment);
	}
	Out.Sort([](const FEvoMoment& A, const FEvoMoment& B) { return A.Time < B.Time; });
	return Out;
}

// ------------------------------------------------------------------------------------------------ Its heroes

FText EvoSpeciesTell::HeroTitle(EEvoSpecimenKind Kind)
{
	switch (Kind)
	{
	case EEvoSpecimenKind::First: return LOCTEXT("HeroFirst", "The first one");
	case EEvoSpecimenKind::Last: return LOCTEXT("HeroLast", "The last one");
	case EEvoSpecimenKind::Oldest: return LOCTEXT("HeroOldest", "The longest life");
	case EEvoSpecimenKind::Largest: return LOCTEXT("HeroLargest", "The largest");
	case EEvoSpecimenKind::Fastest: return LOCTEXT("HeroFastest", "The fastest");
	default: return LOCTEXT("HeroProlific", "The most young");
	}
}

FText EvoSpeciesTell::HeroRecord(const FEvoSpecimenRecord& Hero)
{
	switch (Hero.Kind)
	{
	case EEvoSpecimenKind::Oldest: return FText::Format(LOCTEXT("RecordAge", "{0} s"), FMath::RoundToInt(Hero.Value));
	case EEvoSpecimenKind::Largest: return FText::Format(LOCTEXT("RecordMass", "mass {0}"), Decimals(Hero.Value, 2));
	case EEvoSpecimenKind::Fastest: return FText::Format(LOCTEXT("RecordSpeed", "{0} cells/s"), Decimals(Hero.Value, 2));
	case EEvoSpecimenKind::Prolific: return FText::Format(LOCTEXT("RecordYoung", "{0} young"), FMath::RoundToInt(Hero.Value));
	default: return FText::Format(LOCTEXT("RecordGeneration", "generation {0}"), Hero.Generation);
	}
}

#undef LOCTEXT_NAMESPACE
