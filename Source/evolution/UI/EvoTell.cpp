// Evolution — words of the interface.

#include "UI/EvoTell.h"
#include "UI/EvoCensusSubsystem.h"
#include "Ecology/EvoFoodResource.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoLensSet.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoTell"

FText EvoTell::Small(const FText& Text)
{
	const FString Words = Text.ToString();
	return Words.IsEmpty() ? Text : FText::FromString(FText::FromString(Words.Left(1)).ToLower().ToString() + Words.RightChop(1));
}

FText EvoTell::Capital(const FText& Text)
{
	const FString Words = Text.ToString();
	return Words.IsEmpty() ? Text : FText::FromString(FText::FromString(Words.Left(1)).ToUpper().ToString() + Words.RightChop(1));
}

FText EvoTell::Ago(const FDateTime& Then)
{
	const FTimespan Gap = FDateTime::Now() - Then;
	const int32 Minutes = FMath::FloorToInt32(Gap.GetTotalMinutes());
	return Minutes < 1 ? LOCTEXT("JustNow", "just now") : Minutes < 60 ? FText::Format(LOCTEXT("MinutesAgo", "{0} min ago"), Minutes)
		: Minutes < 24 * 60 ? FText::Format(LOCTEXT("HoursAgo", "{0} h ago"), Minutes / 60) : FText::Format(LOCTEXT("OnDate", "on {0}"), FText::AsDate(Then, EDateTimeStyle::Long));
}

FText EvoTell::Place(const UEvoSimulationSubsystem& Simulation, int32 Cell)
{
	const UEvoBiomeSet* Biomes = Simulation.GetBiomeSet();
	if (!Biomes || !Simulation.HasWorld() || !Simulation.GetGrid().IsValidCell(Cell)) { return FText::GetEmpty(); }
	const FText Biome = Biomes->GetBiomeName(static_cast<EEvoBiome>(Simulation.GetBiomes()[Cell]));
	const float Latitude = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Simulation.GetGrid().GetCellCenter(Cell).Z, -1.f, 1.f)));
	const FText Side = FMath::Abs(Latitude) < 15.f ? LOCTEXT("PlaceEquator", "{0} near the equator")
		: Latitude > 60.f ? LOCTEXT("PlaceFarNorth", "{0} in the far north") : Latitude > 0.f ? LOCTEXT("PlaceNorth", "{0} in the north")
		: Latitude < -60.f ? LOCTEXT("PlaceFarSouth", "{0} in the far south") : LOCTEXT("PlaceSouth", "{0} in the south");
	return FText::Format(Side, Biome);
}

FText EvoTell::Stage(const FEvoCreature& C)
{
	const float Maturity = FMath::Max(C.Phenotype.MaturityAge, 0.1f), Through = (C.Age - Maturity) / FMath::Max(C.Phenotype.Lifespan - Maturity, 0.1f);
	return C.Age < 0.3f * Maturity ? LOCTEXT("StageNewborn", "newborn") : C.Age < Maturity ? LOCTEXT("StageYoung", "young") : Through < 0.35f ? LOCTEXT("StageYoungAdult", "young adult")
		: Through < 0.75f ? LOCTEXT("StageAdult", "adult") : LOCTEXT("StageOld", "old");
}

FText EvoTell::Who(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& C)
{
	const FEvoSpecies* Species = Simulation.FindSpecies(C.SpeciesId);
	return FText::Format(LOCTEXT("Who", "{0}, {1}"), Species ? Species->Name : FText::GetEmpty(), Stage(C));
}

FText EvoTell::Urgency(float Value)
{
	return Value < 0.05f ? NSLOCTEXT("EvoBook", "NeedNone", "none") : Value < 0.45f ? NSLOCTEXT("EvoBook", "NeedSlight", "slight") : Value < 0.8f ? NSLOCTEXT("EvoBook", "NeedStrong", "strong") : NSLOCTEXT("EvoBook", "NeedUrgent", "urgent");
}

FText EvoTell::Want(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& C)
{
	FText Why;
	const FText Does = FText::Format(LOCTEXT("Sentence", "{0}."), WantAndWhy(Simulation, C, Why));
	return Why.IsEmpty() ? Does : FText::Format(LOCTEXT("TwoSentences", "{0} {1}"), Does, Why);
}

FText EvoTell::When(const UEvoSimulationSubsystem& Simulation, float Time, int32 Cell)
{
	const int64 Step = Simulation.GetStepAt(Time);
	const FText Season = Simulation.HasWorld() && Simulation.GetGrid().IsValidCell(Cell) ? Simulation.DescribeSeason(Cell, Simulation.GetYearPhase(Step)) : FText::GetEmpty();
	return Season.IsEmpty() ? FText::Format(LOCTEXT("InYear", "year {0}"), Simulation.GetYearAt(Step)) : FText::Format(LOCTEXT("SeasonInYear", "{0}, year {1}"), Season, Simulation.GetYearAt(Step));
}

UTexture2D* EvoTell::FindSign(FName Id)
{
	const UEvoLensSet& Lenses = UEvoLensSet::Get();
	const TObjectPtr<UTexture2D>* Found = Lenses.Pictures.Find(Id);
	return Found && *Found ? Found->Get() : Lenses.OtherPicture.Get();
}

FText EvoTell::Some(const UEvoFoodResource& Food)
{
	static const TMap<FName, FText> Words = {
		{ TEXT("Grass"), LOCTEXT("SomeGrass", "some grass") }, { TEXT("Fruit"), LOCTEXT("SomeFruit", "some fruit") }, { TEXT("Carcass"), LOCTEXT("SomeCarcass", "a carcass") },
		{ TEXT("Leaves"), LOCTEXT("SomeLeaves", "some leaves") }, { TEXT("Insects"), LOCTEXT("SomeInsects", "some insects") }, { TEXT("Seeds"), LOCTEXT("SomeSeeds", "some seeds") },
		{ TEXT("Algae"), LOCTEXT("SomeAlgae", "some algae") }, { TEXT("Tubers"), LOCTEXT("SomeTubers", "some tubers") }, { TEXT("Lichen"), LOCTEXT("SomeLichen", "some lichen") } };
	const FText* Known = Words.Find(Food.Id);
	return Known ? *Known : Small(Food.DisplayName);
}

FText EvoTell::Doing(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& C)
{
	if (C.State == EEvoCreatureState::Gliding) { return Simulation.DescribeIntention(C); }
	if (const UEvoFoodResource* Meal = C.MealFood >= 0 ? Simulation.GetFood(C.MealFood) : nullptr) { return FText::Format(LOCTEXT("DoesEat", "Eats {0}"), Some(*Meal)); }
	if (C.Intention != EEvoIntention::Food || C.Diet == EEvoDiet::Carnivore || C.MealFood == -2 || C.FeedTimer > 0.f) { return Simulation.DescribeIntention(C); }
	// What feeds it the most where it goes, or where it stands.
	const bool bMoves = Simulation.GetGrid().IsValidCell(C.TargetCell);
	const int32 Cell = bMoves ? C.TargetCell : C.Cell;
	const uint8 Layer = bMoves ? C.TargetLayer : C.Layer;
	const UEvoFoodResource* Best = nullptr;
	float Most = 0.f;
	for (int32 F = 0; F < Simulation.GetNumFoods(); ++F)
	{
		const UEvoFoodResource* Food = Simulation.GetFood(F);
		if (!Food || static_cast<uint8>(Food->Layer) != Layer) { continue; }
		const float Worth = Simulation.GetFoodValue(C.Phenotype, C.Archetype, F) * FMath::Min(Simulation.GetFoodAmount(F, Cell) / FMath::Max(Simulation.GetFoodDisplayMax(F), 0.01f), 0.5f);
		if (Worth > Most) { Most = Worth; Best = Food; }
	}
	if (!Best) { return Simulation.DescribeIntention(C); }
	const FText Where = Best->Layer == EEvoHabitatLayer::Canopy ? LOCTEXT("SeeksHigh", "Looks for {0} in the trees") : Best->Layer == EEvoHabitatLayer::Burrow ? LOCTEXT("SeeksLow", "Looks for {0} in the ground")
		: Best->Layer == EEvoHabitatLayer::Water || Best->Layer == EEvoHabitatLayer::Seabed ? LOCTEXT("SeeksWater", "Looks for {0} in the water") : LOCTEXT("Seeks", "Looks for {0}");
	return FText::Format(Where, Some(*Best));
}

FText EvoTell::Death(const UEvoSimulationSubsystem& Simulation, int32 Cause)
{
	if (Cause == EvoDeath::Fixed(EEvoDeathCause::Starvation)) { return LOCTEXT("DiedHunger", "died of hunger"); }
	if (Cause == EvoDeath::Fixed(EEvoDeathCause::OldAge)) { return LOCTEXT("DiedOld", "died of old age"); }
	if (Cause == EvoDeath::Fixed(EEvoDeathCause::Predation)) { return LOCTEXT("DiedCaught", "caught by a hunter"); }
	if (Cause == EvoDeath::Fixed(EEvoDeathCause::Catastrophe)) { return LOCTEXT("DiedWonder", "taken by a catastrophe"); }
	if (Cause == EvoDeath::Fixed(EEvoDeathCause::Disease)) { return LOCTEXT("DiedIll", "died of illness"); }
	const FText Name = Simulation.GetDeathCauseName(Cause);
	return Name.IsEmpty() ? Name : FText::Format(LOCTEXT("DiedBy", "killed by {0}"), Name);
}

FText EvoTell::WantAndWhy(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& C, FText& Why)
{
	const FText Does = Doing(Simulation, C);
	Why = FText::GetEmpty();
	for (const FEvoNeed& Need : Simulation.GetNeeds(C.Id)) { if (Need.Id == FName(TEXT("Fear")) && Need.Urgency >= 0.75f) { Why = LOCTEXT("WhyHunter", "A hunter is close."); } }
	const float Reserve = C.Energy / FMath::Max(C.Phenotype.MaxEnergy, 1.f);
	if (Why.IsEmpty() && Reserve < 0.5f)
	{
		if (C.Diet != EEvoDiet::Herbivore)
		{
			if (Simulation.HuntingOpportunity(C.Cell) < 0.3f) { Why = LOCTEXT("WhyNoPrey", "Hardly any prey within reach."); }
		}
		else
		{
			// The food this body gets the most from in its layer: how much is left where it stands.
			int32 Best = INDEX_NONE;
			float Value = 0.f;
			for (int32 F = 0; F < Simulation.GetNumFoods(); ++F)
			{
				const UEvoFoodResource* Food = Simulation.GetFood(F);
				const float Worth = Food && static_cast<uint8>(Food->Layer) == C.Layer ? Simulation.GetFoodValue(C.Phenotype, C.Archetype, F) : 0.f;
				if (Worth > Value) { Value = Worth; Best = F; }
			}
			if (Best != INDEX_NONE && Simulation.GetFoodAmount(Best, C.Cell) < 0.12f * Simulation.GetFoodDisplayMax(Best))
			{
				Why = Best == C.MealFood ? LOCTEXT("WhyLastFood", "Hardly any is left here.") : FText::Format(LOCTEXT("WhyNoFood", "{0}: hardly any left here."), Simulation.GetFood(Best)->DisplayName);
			}
		}
	}
	if (Why.IsEmpty() && C.Ecology.Fever > 0.f) { Why = LOCTEXT("WhyFever", "It is ill."); }
	return Does;
}

FText EvoTell::Kin(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& C, TArray<int32>& OutIds)
{
	OutIds.Reset();
	const FEvoLifeRegistry& Life = Simulation.GetLifeRegistry();
	const FEvoFamily Family = Simulation.GetFamily(C.Id);
	const FEvoHexGrid& Grid = Simulation.GetGrid();
	const FVector3f Here = Grid.GetCellCenter(C.Cell);
	const float Close = FMath::Cos(3.2f * Grid.GetMeanCellAngle());
	auto Near = [&](int32 Index) -> int32
	{
		if (!Life.Ids.IsValidIndex(Index) || Life.Died[Index] >= 0.f) { return INDEX_NONE; }
		const FEvoCreature* Other = Simulation.FindCreature(Life.Ids[Index]);
		return Other && (Grid.GetCellCenter(Other->Cell) | Here) >= Close ? Other->Id : INDEX_NONE;
	};
	TArray<FText> Parts;
	auto One = [&](int32 Index, const FText& Role) { const int32 Id = Near(Index); if (Id != INDEX_NONE) { OutIds.Add(Id); Parts.Add(Role); } };
	auto Several = [&](const TArray<int32>& Indices, const FText& Role)
	{
		int32 Count = 0;
		for (const int32 Index : Indices) { const int32 Id = Near(Index); if (Id != INDEX_NONE) { OutIds.Add(Id); ++Count; } }
		if (Count > 0) { Parts.Add(FText::Format(Role, Count)); }
	};
	One(Family.Mother, LOCTEXT("KinMother", "its mother"));
	One(Family.Father, LOCTEXT("KinFather", "its father"));
	Several(Family.Children, LOCTEXT("KinChildren", "{0} young"));
	Several(Family.Siblings, LOCTEXT("KinSiblings", "{0} {0}|plural(one=sibling,other=siblings)"));
	return Parts.IsEmpty() ? LOCTEXT("KinNone", "No close relative nearby") : FText::Format(LOCTEXT("KinNear", "Close by: {0}"), FText::Join(LOCTEXT("KinComma", ", "), Parts));
}

FText EvoTell::State(const UEvoSimulationSubsystem& Simulation, const FEvoSpeciesReading& Reading)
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
		case EEvoSelectionPressure::Food: return Species->Diet == EEvoDiet::Herbivore ? LOCTEXT("StateFood", "short of food") : LOCTEXT("StatePrey", "short of prey");
		case EEvoSelectionPressure::Predation: return LOCTEXT("StatePredation", "hunted too much");
		case EEvoSelectionPressure::Competition: return LOCTEXT("StateCrowded", "too many for the room they have");
		case EEvoSelectionPressure::Reproduction: return LOCTEXT("StateBirths", "too few births");
		case EEvoSelectionPressure::Disease: return LOCTEXT("StateDisease", "an illness is spreading");
		case EEvoSelectionPressure::Catastrophe: return LOCTEXT("StateCatastrophe", "struck by a catastrophe");
		case EEvoSelectionPressure::Environment:
		{
			// Too cold or too hot: the side that killed the most.
			const int32 Low = EvoDeath::Environment(Main->FactorIndex, false), High = EvoDeath::Environment(Main->FactorIndex, true);
			auto Deaths = [Species](int32 Cause) { return Species->DeathsByCause.IsValidIndex(Cause) ? Species->DeathsByCause[Cause] : 0; };
			const FText Name = Simulation.GetDeathCauseName(Deaths(High) > Deaths(Low) ? High : Low);
			if (!Name.IsEmpty()) { return FText::Format(LOCTEXT("StateClimate", "held back by {0}"), Name); }
			break;
		}
		default: break;
		}
	}
	const int32 Before = Reading.Count - Reading.Change;
	return Reading.Trend > 0 ? (Reading.Change >= 0.2f * FMath::Max(Before, 1) ? LOCTEXT("StateFast", "growing fast") : LOCTEXT("StateGrowing", "growing"))
		: Reading.Trend < 0 ? LOCTEXT("StateFalling", "fewer and fewer") : LOCTEXT("StateStable", "steady");
}

#undef LOCTEXT_NAMESPACE
