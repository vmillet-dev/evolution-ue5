// Evolution — words about a species.

#include "UI/EvoSpeciesTell.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoPageText.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTraitWords.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "UI/EvoPortraitSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoSpecies"

namespace
{
	FText Percent(float Value) { return FText::AsPercent(FMath::Clamp(Value, 0.f, 9.99f)); }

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
			W.Line = FText::Format(LOCTEXT("PerLife", "{0} young in a whole life"), EvoPageText::Rounded(P.LifetimeOffspring, 1));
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
		W.Numbers = FText::Format(LOCTEXT("WeightNumbers", "{0} {0}|plural(one=death,other=deaths) · weight {1}"), P.Deaths, EvoPageText::Rounded(P.Severity, 2));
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

FEvoForm EvoSpeciesTell::LastBody(const FEvoSpecies& Species)
{
	const FEvoSpecimenRecord* Last = Species.Specimens.FindByPredicate([](const FEvoSpecimenRecord& One) { return One.Kind == EEvoSpecimenKind::Last; });
	return FEvoForm(Species.Archetype, Last ? Last->Genome : Species.TypeSpecimen.CreatureId != INDEX_NONE ? Species.TypeSpecimen.Genome : Species.FounderGenome);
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

namespace
{
	/** 0 spring, 1 summer, 2 autumn, 3 winter: a season is centred on its peak, and the two sides of the planet are half a year apart. */
	int32 SeasonAt(const UEvoSimulationSubsystem& Simulation, float Time, bool bSouth) { return FMath::Clamp(FMath::FloorToInt32(FMath::Frac(Simulation.GetYearPhase(Simulation.GetStepAt(Time)) + (bSouth ? 0.625f : 0.125f)) * 4.f), 0, 3); }
}

TArray<FEvoTimeTick> EvoSpeciesTell::Years(const UEvoSimulationSubsystem& Simulation, float From, float To, int32 Most, int32 SeasonCell)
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
	if (All.Num() < 3 && Simulation.GetGrid().IsValidCell(SeasonCell) && !Simulation.DescribeSeason(SeasonCell).IsEmpty())
	{
		static const FText Names[] = { LOCTEXT("Spring", "spring"), LOCTEXT("Summer", "summer"), LOCTEXT("Autumn", "autumn"), LOCTEXT("Winter", "winter") };
		const bool bSouth = Simulation.GetGrid().GetCellCenter(SeasonCell).Z < 0.f;
		int32 Was = SeasonAt(Simulation, From, bSouth);
		const TArray<FEvoTimeTick> Kept = All;
		for (int32 I = 1; I <= Looks; ++I)
		{
			const float Time = FMath::Lerp(From, To, float(I) / Looks);
			const int32 Season = SeasonAt(Simulation, Time, bSouth);
			if (Season != Was && !Kept.ContainsByPredicate([&](const FEvoTimeTick& Tick) { return FMath::Abs(Tick.Time - Time) < 0.02f * (To - From); })) { All.Add({ Time, Names[Season], true }); }
			Was = Season;
		}
		All.StableSort([](const FEvoTimeTick& A, const FEvoTimeTick& B) { return A.Time < B.Time; });
	}
	return All;
}

FText EvoSpeciesTell::LongAgo(const UEvoSimulationSubsystem& Simulation, float Time)
{
	const float Years = FMath::Max(0.f, Simulation.GetSimTime() - Time) / FMath::Max(Simulation.GetYearSeconds(), 1.f);
	if (Years >= 0.875f && Years < 1.5f) { return LOCTEXT("YearAgo", "A year ago"); }
	if (Years >= 0.875f) { return FText::Format(LOCTEXT("YearsAgo", "{0} {0}|plural(one=year,other=years) ago"), FMath::Max(1, FMath::RoundToInt(Years))); }
	return Years >= 0.125f && Years < 0.375f ? LOCTEXT("SeasonAgo", "A season ago") : Years >= 0.375f ? FText::Format(LOCTEXT("SeasonsAgo", "{0} {0}|plural(one=season,other=seasons) ago"), FMath::Max(1, FMath::RoundToInt(4.f * Years))) : LOCTEXT("NotLongAgo", "Not long ago");
}

// ------------------------------------------------------------------------------------------------ Its place in the tree

void EvoSpeciesTell::Split(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& S, FText& Title, FText& Line)
{
	Title = Line = FText::GetEmpty();
	const FEvoEvent* Birth = Simulation.GetEvents().FindByPredicate([&S](const FEvoEvent& Event) { return Event.Type == EEvoEventType::Speciation && Event.GetSpecies(EEvoEventRole::Subject) == S.Id; });
	const FName Trait = Birth ? Birth->Consequence.Trait : NAME_None;
	FEvoAsset Gene;
	const bool bGene = !Trait.IsNone() && EvoTraitWords::Find(Simulation, Trait, Birth->Consequence.After > Birth->Consequence.Before, Gene);
	const FText Apart = bGene ? FText::Format(LOCTEXT("OneSide", "{0} on one side"), EvoTell::Small(Gene.Name)) : FText::GetEmpty();
	const bool bDiet = EvoTraitWords::IsDiet(Trait);
	switch (S.SplitKind)
	{
	case EEvoSplitKind::Geographic: Title = LOCTEXT("SplitBarrier", "A barrier"); Line = LOCTEXT("SplitBarrierLine", "split the herd"); break;
	case EEvoSplitKind::Island: Title = LOCTEXT("SplitIsland", "An island"); Line = LOCTEXT("SplitIslandLine", "kept some of them apart"); break;
	case EEvoSplitKind::Climatic:
		if (Trait == TEXT("ColdTolerance") || Trait == TEXT("Fur")) { Title = LOCTEXT("SplitCold", "The cold"); Line = LOCTEXT("SplitColdLine", "sorted the coats"); }
		else { Title = LOCTEXT("SplitClimates", "Two climates"); Line = Apart; }
		break;
	case EEvoSplitKind::Ecological:
		if (bDiet) { Title = LOCTEXT("SplitMenus", "Two menus"); Line = Apart; }
		else if (Trait == TEXT("Climbing")) { Title = LOCTEXT("SplitTrees", "The trees"); Line = LOCTEXT("SplitTreesLine", "some climbed, others stayed below"); }
		else { Title = LOCTEXT("SplitLives", "Two ways of life"); Line = bGene ? Apart : LOCTEXT("SplitLivesLine", "in the same place"); }
		break;
	case EEvoSplitKind::Behavioural: Title = LOCTEXT("SplitTastes", "Two tastes"); Line = bGene ? Apart : LOCTEXT("SplitTastesLine", "they no longer choose each other"); break;
	default: break;
	}
}

FText EvoSpeciesTell::End(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& S)
{
	if (!S.bExtinct) { return FText::GetEmpty(); }
	// What killed the most of them besides old age, unless the end itself was recorded with its cause.
	int32 Worst = INDEX_NONE;
	for (int32 Cause = 0; Cause < S.DeathsByCause.Num(); ++Cause)
	{
		if (Cause != EvoDeath::Fixed(EEvoDeathCause::OldAge) && Cause != EvoDeath::Development() && S.DeathsByCause[Cause] > (Worst == INDEX_NONE ? 0 : S.DeathsByCause[Worst])) { Worst = Cause; }
	}
	const FEvoEvent* Last = Simulation.GetEvents().FindByPredicate([&S](const FEvoEvent& Event) { return Event.Type == EEvoEventType::Extinction && Event.GetSpecies(EEvoEventRole::Subject) == S.Id; });
	if (Last && Last->Cause.Kind == EEvoEventCauseKind::Pressure)
	{
		switch (Last->Cause.Pressure)
		{
		case EEvoSelectionPressure::Food: return LOCTEXT("EndHunger", "starved");
		case EEvoSelectionPressure::Predation: return LOCTEXT("EndHunt", "caught to the last");
		case EEvoSelectionPressure::Reproduction: return LOCTEXT("EndBirths", "too few young");
		case EEvoSelectionPressure::Disease: return LOCTEXT("EndFever", "carried off by a fever");
		case EEvoSelectionPressure::Catastrophe: return LOCTEXT("EndWonder", "caught in a catastrophe");
		default: break;
		}
	}
	if (Worst == EvoDeath::Fixed(EEvoDeathCause::Starvation)) { return LOCTEXT("EndHunger", "starved"); }
	if (Worst == EvoDeath::Fixed(EEvoDeathCause::Predation)) { return LOCTEXT("EndHunt", "caught to the last"); }
	if (Worst == EvoDeath::Fixed(EEvoDeathCause::Disease)) { return LOCTEXT("EndFever", "carried off by a fever"); }
	if (Worst == EvoDeath::Fixed(EEvoDeathCause::Catastrophe)) { return LOCTEXT("EndWonder", "caught in a catastrophe"); }
	const FText Name = Worst != INDEX_NONE ? Simulation.GetDeathCauseName(Worst) : FText::GetEmpty();
	return Name.IsEmpty() ? LOCTEXT("EndUnknown", "died out") : FText::Format(LOCTEXT("EndBy", "ended by {0}"), Name);
}

FText EvoSpeciesTell::Story(const UEvoSimulationSubsystem& Simulation, const FEvoSpecies& S, bool bChanged)
{
	const FEvoSpecies* Mother = Simulation.FindSpecies(S.ParentSpeciesId);
	const FEvoSpecies& Root = *First(Simulation, S);
	auto How = [&S](const FText& Sentence) { return FText::Format(Sentence, S.Name); };
	if (S.Glides > 0 && (!Mother || Mother->Glides == 0)) { return How(LOCTEXT("StoryGlide", "How the {0} learned to glide")); }
	for (const FEvoBodyMilestone& M : Simulation.GetLifeRegistry().Milestones)
	{
		if (M.SpeciesId != S.Id) { continue; }
		if (M.Id == TEXT("Upright")) { return How(LOCTEXT("StoryUpright", "How the {0} stood up")); }
		if (M.Id == TEXT("RegainedLegs")) { return How(LOCTEXT("StoryLegs", "How the {0} got their legs back")); }
		if (M.Id == TEXT("PrehensileHands")) { return How(LOCTEXT("StoryHands", "How the {0} got hands")); }
	}
	auto Knows = [&](EEvoAdaptation Ability) { const int32 Bit = 1 << static_cast<int32>(Ability); return &Root != &S && (S.Ecology.Discoveries & Bit) != 0 && (Root.Ecology.Discoveries & Bit) == 0; };
	if (Knows(EEvoAdaptation::Flight)) { return How(LOCTEXT("StoryFly", "How the {0} took to the air")); }
	if (Knows(EEvoAdaptation::Swimming)) { return How(LOCTEXT("StorySwim", "How the {0} learned to swim")); }
	if (Knows(EEvoAdaptation::Digging)) { return How(LOCTEXT("StoryDig", "How the {0} learned to dig")); }
	if (Knows(EEvoAdaptation::Shell)) { return How(LOCTEXT("StoryShell", "How the {0} grew a shell")); }
	if (Knows(EEvoAdaptation::NightVision)) { return How(LOCTEXT("StoryNight", "How the {0} learned to see at night")); }
	if (S.ColonizedLayers & (1 << static_cast<int32>(EEvoHabitatLayer::Canopy))) { return How(LOCTEXT("StoryTrees", "How the {0} reached the trees")); }
	return bChanged ? How(LOCTEXT("StoryChanged", "How the {0} have changed")) : How(LOCTEXT("StorySame", "The {0} have hardly changed"));
}

TArray<FText> EvoSpeciesTell::Steps(const UEvoSimulationSubsystem& Simulation, int32 Archetype, const FEvoGenome& Before, const FEvoGenome& After)
{
	TArray<FText> Out;
	for (const FEvoAsset& One : EvoTraitWords::Compare(Simulation, After, Before, 2)) { Out.Add(EvoTell::Small(One.Name)); }
	const float Ratio = Simulation.ComputePhenotype(After, Archetype).BodyMass / FMath::Max(Simulation.ComputePhenotype(Before, Archetype).BodyMass, 0.01f);
	const FText Weight = Ratio <= 0.55f ? LOCTEXT("HalfWeight", "half the weight") : Ratio <= 0.72f ? LOCTEXT("ThirdLighter", "a third lighter") : Ratio <= 0.87f ? LOCTEXT("LittleLighter", "a little lighter")
		: Ratio >= 1.8f ? LOCTEXT("TwiceHeavy", "twice as heavy") : Ratio >= 1.4f ? LOCTEXT("HalfHeavier", "half as heavy again") : Ratio >= 1.15f ? LOCTEXT("LittleHeavier", "a little heavier") : FText::GetEmpty();
	if (!Weight.IsEmpty()) { if (Out.Num() > 1) { Out.SetNum(1); } Out.Add(Weight); }
	if (Out.IsEmpty()) { Out.Add(LOCTEXT("AlmostSame", "almost the same")); }
	return Out;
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
	case EEvoSpecimenKind::Largest: return FText::Format(LOCTEXT("RecordMass", "mass {0}"), EvoPageText::Rounded(Hero.Value, 2));
	case EEvoSpecimenKind::Fastest: return FText::Format(LOCTEXT("RecordSpeed", "{0} cells/s"), EvoPageText::Rounded(Hero.Value, 2));
	case EEvoSpecimenKind::Prolific: return FText::Format(LOCTEXT("RecordYoung", "{0} young"), FMath::RoundToInt(Hero.Value));
	default: return FText::Format(LOCTEXT("RecordGeneration", "generation {0}"), Hero.Generation);
	}
}

FText EvoSpeciesTell::State(const UEvoSimulationSubsystem& Simulation, const FEvoSpeciesReading& Reading)
{
	const FEvoSpecies* Species = Simulation.FindSpecies(Reading.SpeciesId);
	if (!Species) { return FText::GetEmpty(); }
	// The main pressure of the last report, when it shows in the number of the species or weighs a lot.
	const FEvoSelectionReport& Report = Species->SelectionReport;
	const FEvoSelectionPressure* Main = Report.Pressures.IsValidIndex(Report.MainPressure) ? &Report.Pressures[Report.MainPressure] : nullptr;
	const bool bWeighs = Main && (Main->Impact == EEvoPressureImpact::VeryUnfavorable || (Main->Impact == EEvoPressureImpact::Unfavorable && (Reading.bDanger || Reading.Trend < 0)));
	if (bWeighs && Reading.Trend <= 0)
	{
		switch (Main->Kind)
		{
		case EEvoSelectionPressure::Food: return Species->Diet == EEvoDiet::Herbivore ? NSLOCTEXT("EvoTell", "StateFood", "short of food") : NSLOCTEXT("EvoTell", "StatePrey", "short of prey");
		case EEvoSelectionPressure::Predation: return NSLOCTEXT("EvoTell", "StatePredation", "hunted too much");
		case EEvoSelectionPressure::Competition: return NSLOCTEXT("EvoTell", "StateCrowded", "too many for the room they have");
		case EEvoSelectionPressure::Reproduction: return NSLOCTEXT("EvoTell", "StateBirths", "too few births");
		case EEvoSelectionPressure::Disease: return NSLOCTEXT("EvoTell", "StateDisease", "an illness is spreading");
		case EEvoSelectionPressure::Catastrophe: return NSLOCTEXT("EvoTell", "StateCatastrophe", "struck by a catastrophe");
		case EEvoSelectionPressure::Environment:
		{
			// Too cold or too hot: the side that killed the most.
			const int32 Low = EvoDeath::Environment(Main->FactorIndex, false), High = EvoDeath::Environment(Main->FactorIndex, true);
			auto Deaths = [Species](int32 Cause) { return Species->DeathsByCause.IsValidIndex(Cause) ? Species->DeathsByCause[Cause] : 0; };
			const FText Name = Simulation.GetDeathCauseName(Deaths(High) > Deaths(Low) ? High : Low);
			if (!Name.IsEmpty()) { return FText::Format(NSLOCTEXT("EvoTell", "StateClimate", "held back by {0}"), Name); }
			break;
		}
		default: break;
		}
	}
	const int32 Before = Reading.Count - Reading.Change;
	return Reading.Trend > 0 ? (Reading.Change >= 0.2f * FMath::Max(Before, 1) ? NSLOCTEXT("EvoTell", "StateFast", "growing fast") : NSLOCTEXT("EvoTell", "StateGrowing", "growing"))
		: Reading.Trend < 0 ? NSLOCTEXT("EvoTell", "StateFalling", "fewer and fewer") : NSLOCTEXT("EvoTell", "StateStable", "steady");
}

#undef LOCTEXT_NAMESPACE
