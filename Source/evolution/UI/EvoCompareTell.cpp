// Evolution — two populations of a species side by side.

#include "UI/EvoCompareTell.h"
#include "UI/EvoPageText.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTraitWords.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoCompare"

using namespace EvoPageText;

namespace EvoCompareWords
{
	/** A place by its ground, alone and inside a sentence. */
	static FText Name(int32 Biome, bool bInside)
	{
		switch (static_cast<EEvoBiome>(Biome))
		{
		case EEvoBiome::Ocean:		return bInside ? LOCTEXT("InSea", "At sea") : LOCTEXT("Sea", "The sea");
		case EEvoBiome::Coast:		return bInside ? LOCTEXT("InCoast", "On the coast") : LOCTEXT("Coast", "The coast");
		case EEvoBiome::Forest:		return bInside ? LOCTEXT("InForest", "In the forest") : LOCTEXT("Forest", "The forest");
		case EEvoBiome::Desert:		return bInside ? LOCTEXT("InDesert", "In the desert") : LOCTEXT("Desert", "The desert");
		case EEvoBiome::Tundra:		return bInside ? LOCTEXT("InTundra", "In the tundra") : LOCTEXT("Tundra", "The tundra");
		case EEvoBiome::Ice:		return bInside ? LOCTEXT("InIce", "On the ice") : LOCTEXT("Ice", "The ice");
		case EEvoBiome::Mountain:	return bInside ? LOCTEXT("InMountain", "In the mountains") : LOCTEXT("Mountain", "The mountains");
		default:					return bInside ? LOCTEXT("InPlain", "On the plain") : LOCTEXT("Plain", "The plain");
		}
	}

	static FText Times(float Ratio)
	{
		return Ratio >= 10.f ? LOCTEXT("Times10", "ten times as many animals") : Ratio >= 5.f ? LOCTEXT("Times5", "five times as many animals") : Ratio >= 4.f ? LOCTEXT("Times4", "four times as many animals")
			: Ratio >= 3.f ? LOCTEXT("Times3", "three times as many animals") : Ratio >= 2.f ? LOCTEXT("Times2", "twice as many animals") : Ratio >= 1.5f ? LOCTEXT("Times15", "half as many animals again") : LOCTEXT("TimesFew", "a few more animals");
	}

	/** The first cause of death besides old age, and how many it took. */
	static int32 MainCause(const FEvoColony& H, int32& OutNumber)
	{
		int32 Cause = INDEX_NONE;
		OutNumber = 0;
		for (const TPair<int32, int32>& One : H.DeathsByCause) { if (One.Key != EvoDeath::Fixed(EEvoDeathCause::OldAge) && One.Value > OutNumber) { OutNumber = One.Value; Cause = One.Key; } }
		return Cause;
	}

	/** "In the snow, 7 Brioumi starved." */
	static FText Died(const UEvoSimulationSubsystem& Simulation, const FText& Where, const FText& Species, int32 Cause, int32 Number)
	{
		const FText Pattern = Cause == EvoDeath::Fixed(EEvoDeathCause::Starvation) ? LOCTEXT("Starved", "{0}, {1} {2} {1}|plural(one=starved,other=starved).")
			: Cause == EvoDeath::Fixed(EEvoDeathCause::Predation) ? LOCTEXT("Hunted", "{0}, {1} {2} {1}|plural(one=was,other=were) caught by hunters.")
			: Cause == EvoDeath::Fixed(EEvoDeathCause::Disease) ? LOCTEXT("Ill", "{0}, {1} {2} died of illness.")
			: Cause == EvoDeath::Fixed(EEvoDeathCause::Catastrophe) ? LOCTEXT("Struck", "{0}, {1} {2} {1}|plural(one=was,other=were) taken by a catastrophe.") : LOCTEXT("Killed", "{0}, {3} killed {1} {2}.");
		return FText::Format(Pattern, Where, Number, Species, Simulation.GetDeathCauseName(Cause));
	}

	static FText Born(const FText& Where, int32 Number) { return Number > 0 ? FText::Format(LOCTEXT("Births", "{0}, {1} {1}|plural(one=young was,other=young were) born."), Where, Number) : FText::Format(LOCTEXT("NoBirth", "{0}, no young was born."), Where); }
	static FText Both(const FText& A, const FText& B) { return FText::Format(LOCTEXT("Both", "{0} {1}"), A, B); }
}

int32 EvoCompareTell::Judge(int32 AliveA, int32 AliveB, int32 Events, float Seconds, float& OutTimes)
{
	const int32 Most = FMath::Max(AliveA, AliveB), Least = FMath::Min(AliveA, AliveB);
	OutTimes = 1.f;
	if (Most == 0) { return INDEX_NONE; }
	const int32 Ahead = AliveA > AliveB ? 0 : 1;
	if (Least == 0) { OutTimes = 0.f; return Ahead; }
	OutTimes = float(Most) / Least;
	// Ten animals settled a moment ago, one more birth on a side: that is chance, not a place.
	if (Seconds < 40.f || Events < 6 || Most - Least < 3 || OutTimes < 1.2f) { return INDEX_NONE; }
	return Ahead;
}

bool EvoCompareTell::Read(const UEvoSimulationSubsystem& Simulation, int32 SpeciesId, FEvoGapReading& Out)
{
	using namespace EvoCompareWords;
	Out = FEvoGapReading();
	const FEvoSpecies* S = Simulation.FindSpecies(SpeciesId);
	const UEvoGenomeConfig* Genome = Simulation.GetGenomeConfig();
	if (!S || !Genome || !Simulation.ComparePopulations(SpeciesId, Out.Pair)) { return false; }
	const FEvoPopulationGroup* G[2] = { &Out.Pair.A, &Out.Pair.B };
	const bool bColonies = Out.Pair.By == EEvoComparedBy::Colonies;
	Out.Seconds = bColonies ? FMath::Max(0.f, Simulation.GetSimTime() - G[0]->History.Start) : 0.f;

	// ---- The two places. The same letter always stands on the same side.
	const TArray<uint8>& Biomes = Simulation.GetBiomes();
	int32 Ground[2];
	for (int32 K = 0; K < 2; ++K) { Ground[K] = bColonies && Biomes.IsValidIndex(G[K]->HomeCell) ? Biomes[G[K]->HomeCell] : int32(G[K]->Biome); }
	for (int32 K = 0; K < 2; ++K)
	{
		const FText Letter = K ? LOCTEXT("LetterB", "B") : LOCTEXT("LetterA", "A");
		if (Out.Pair.By == EEvoComparedBy::Zone) { Out.Names[K] = Out.Inside[K] = G[K]->Place; }
		else if (Ground[0] != Ground[1]) { Out.Names[K] = Name(Ground[K], false); Out.Inside[K] = Name(Ground[K], true); }
		else if (bColonies) { Out.Names[K] = FText::Format(LOCTEXT("Colony", "Colony {0}"), Letter); Out.Inside[K] = FText::Format(LOCTEXT("InColony", "In colony {0}"), Letter); }
		else { Out.Names[K] = Out.Inside[K] = EvoTell::Place(Simulation, G[K]->HomeCell); }
		// A colony that is gone has no climate of its own any more: that of its place.
		const float Degrees = G[K]->Count > 0 || !Simulation.GetTemperatures().IsValidIndex(G[K]->HomeCell) ? G[K]->Temperature : Simulation.GetTemperatures()[G[K]->HomeCell];
		Out.Under[K] = FText::Format(G[K]->Count > 0 ? LOCTEXT("Under", "{0}°, {1} alive") : LOCTEXT("UnderGone", "{0}°, the colony is gone"), FText::AsNumber(FMath::RoundToInt(Degrees)), FText::AsNumber(G[K]->Count));
	}

	// ---- The sentence
	const FEvoColony* H[2] = { &G[0]->History, &G[1]->History };
	int32 Taken[2], Cause[2];
	for (int32 K = 0; K < 2; ++K) { Cause[K] = MainCause(*H[K], Taken[K]); }
	auto Fate = [&](int32 K) { return Cause[K] != INDEX_NONE ? Died(Simulation, Out.Inside[K], S->Name, Cause[K], Taken[K]) : Born(Out.Inside[K], H[K]->Births); };
	auto Luck = [&](int32 K) { return H[K]->Deaths == 0 ? FText::Format(LOCTEXT("NobodyDied", "{0}, nobody has died."), Out.Inside[K]) : Born(Out.Inside[K], H[K]->Births); };
	if (bColonies)
	{
		float Ratio;
		const int32 Events = H[0]->Births + H[0]->Deaths + H[1]->Births + H[1]->Deaths;
		Out.Winner = Judge(G[0]->Count, G[1]->Count, Events, Out.Seconds, Ratio);
		if (Out.Winner != INDEX_NONE)
		{
			Out.Headline = FText::Format(LOCTEXT("Wins", "{0} wins: {1}"), Out.Names[Out.Winner], Ratio <= 0.f ? LOCTEXT("OtherGone", "the other colony has died out") : Times(Ratio));
			Out.Story = Both(Fate(1 - Out.Winner), Luck(Out.Winner));
		}
		else if (G[0]->Count + G[1]->Count == 0) { Out.Headline = LOCTEXT("BothGone", "Neither colony has survived"); Out.Story = Both(Fate(0), Fate(1)); }
		else if (Out.Seconds < 40.f || Events < 6)
		{
			Out.Headline = LOCTEXT("TooEarly", "Too early to tell them apart");
			Out.Story = LOCTEXT("TooEarlyWhy", "The same animals stand in both places. Let some of them be born and die.");
		}
		else
		{
			Out.Headline = FMath::Max(G[0]->Count, G[1]->Count) >= 10 ? LOCTEXT("BothWell", "Both colonies are doing just as well") : LOCTEXT("BothBadly", "Both colonies are struggling");
			Out.Story = Both(Fate(0), Fate(1));
		}
	}
	else
	{
		// Nobody settled them at the same time: nothing to win, only what the genes have become.
		const UEvoSimulationConfig* Config = Simulation.GetConfig();
		const float Far = Config ? Out.Pair.Divergence / FMath::Max(Config->SpeciationDistance, 0.01f) : 0.f;
		Out.Headline = Far < 0.25f ? LOCTEXT("Apart0", "Nothing sets these two populations apart yet") : Far < 0.6f ? LOCTEXT("Apart1", "These two populations begin to differ")
			: Far < 1.f ? LOCTEXT("Apart2", "These two populations are already different") : LOCTEXT("Apart3", "These two populations are as far apart as two species");
		Out.Story = FText::Format(LOCTEXT("GeneDistance", "Their genes are {0} apart. A species splits at about {1}."), FText::AsPercent(Out.Pair.Divergence), FText::AsPercent(Config ? Config->SpeciationDistance : 0.f));
	}

	// ---- The lines. A gap goes from 0 to 1, so that a birth and a gene can be sorted together.
	enum class EUnit : uint8 { Number, Decimal, Seconds, Share, Degrees };
	auto Write = [](float Value, EUnit Unit)
	{
		return Unit == EUnit::Share ? FText::AsPercent(Value) : Unit == EUnit::Seconds ? FText::Format(LOCTEXT("SecondsUnit", "{0} s"), FText::AsNumber(FMath::RoundToInt(Value)))
			: Unit == EUnit::Degrees ? FText::Format(LOCTEXT("DegreesUnit", "{0}°"), FText::AsNumber(FMath::RoundToInt(Value))) : Rounded(Value, Unit == EUnit::Decimal ? 1 : 0);
	};
	// Better: 1 when more is better, -1 when less is, 0 when neither is. Weight: how much the numbers behind can be trusted.
	auto Add = [&](FName Id, const FText& Name, float A, float B, EUnit Unit, int32 Better, const FText& Tip, float Weight = 1.f) -> FEvoGapLine&
	{
		FEvoGapLine& L = Out.Lines.AddDefaulted_GetRef();
		L.Id = Id;
		L.Name = Name;
		L.Values[0] = A;
		L.Values[1] = B;
		const float Apart = FMath::Abs(A - B), Most = FMath::Max(FMath::Abs(A), FMath::Abs(B));
		L.Gap = Weight * FMath::Clamp(Unit == EUnit::Share ? 1.5f * Apart : Unit == EUnit::Degrees ? Apart / 30.f : Most > 0.f ? Apart / Most : 0.f, 0.f, 1.f);
		for (int32 K = 0; K < 2; ++K) { L.Texts[K] = Write(L.Values[K], Unit); }
		// Two values written the same are the same.
		if (L.Texts[0].EqualTo(L.Texts[1])) { L.Gap = 0.f; }
		L.Side = L.Gap <= 0.f ? INDEX_NONE : (A > B) == (Better >= 0) ? 0 : 1;
		L.bBetter = Better != 0;
		L.Tip = Tip;
		return L;
	};
	auto PerSide = [&](const FText& A, const FText& B) { return FText::Format(LOCTEXT("PerSide", "{0}: {1}\n{2}: {3}"), Out.Names[0], A, Out.Names[1], B); };
	if (bColonies)
	{
		const float Minutes = FMath::Max(Out.Seconds / 60.f, 0.01f);
		Add(TEXT("Births"), LOCTEXT("BirthsLine", "Births"), H[0]->Births, H[1]->Births, EUnit::Number, 1, FText::Format(LOCTEXT("BirthsTip", "Since they were settled.\n{0}"),
			PerSide(FText::Format(LOCTEXT("PerMinute", "{0} per minute"), Rounded(H[0]->Births / Minutes)), FText::Format(LOCTEXT("PerMinute", "{0} per minute"), Rounded(H[1]->Births / Minutes)))), FMath::Min(1.f, FMath::Max(H[0]->Births, H[1]->Births) / 5.f));
		const int32 Came[2] = { FMath::Max(H[0]->Founders + H[0]->Births, 1), FMath::Max(H[1]->Founders + H[1]->Births, 1) };
		auto Causes = [&](int32 K)
		{
			TArray<TPair<int32, int32>> All = H[K]->DeathsByCause.Array();
			All.StableSort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Value > B.Value; });
			TArray<FText> Parts;
			for (int32 I = 0; I < FMath::Min(All.Num(), 3); ++I) { Parts.Add(FText::Format(LOCTEXT("CauseNumber", "{0} ({1})"), Simulation.GetDeathCauseName(All[I].Key), All[I].Value)); }
			return Parts.IsEmpty() ? LOCTEXT("NoDeath", "nobody") : Commas(Parts);
		};
		FEvoGapLine& Deaths = Add(TEXT("Deaths"), LOCTEXT("DeathsLine", "Deaths"), float(H[0]->Deaths) / Came[0], float(H[1]->Deaths) / Came[1], EUnit::Share, -1,
			FText::Format(LOCTEXT("DeathsTip", "Out of all those who lived there: a colony with many young also loses more of them.\n{0}"), PerSide(Causes(0), Causes(1))));
		for (int32 K = 0; K < 2; ++K) { Deaths.Texts[K] = FText::Format(LOCTEXT("OutOf", "{0} of {1}"), FText::AsNumber(H[K]->Deaths), FText::AsNumber(Came[K])); }
		Add(TEXT("Founders"), LOCTEXT("FoundersLine", "Founders alive"), G[0]->SurvivingFounders, G[1]->SurvivingFounders, EUnit::Number, 1, FText::Format(LOCTEXT("FoundersTip", "Of the {0} settled in each place."), H[0]->Founders), FMath::Min(1.f, H[0]->Founders / 5.f));
		if (H[0]->Lived > 1. && H[1]->Lived > 1.)
		{
			Add(TEXT("Lived"), LOCTEXT("LivedLine", "Time lived"), float(H[0]->Lived / Came[0]), float(H[1]->Lived / Came[1]), EUnit::Seconds, 1, LOCTEXT("LivedTip", "How long each of them has lived here so far, on average."));
			float Sum[2] = { 0.f, 0.f };
			for (int32 K = 0; K < 2; ++K) { for (const TPair<FName, float>& Meal : H[K]->Meals) { Sum[K] += Meal.Value; } }
			Add(TEXT("Found"), LOCTEXT("FoundLine", "Food found"), float(60. * Sum[0] / H[0]->Lived), float(60. * Sum[1] / H[1]->Lived), EUnit::Number, 1, LOCTEXT("FoundTip", "Energy one of them finds in a minute."));
			TArray<FName> Foods;
			for (int32 K = 0; K < 2; ++K) { for (const TPair<FName, float>& Meal : H[K]->Meals) { if (Sum[K] > 0.f && Meal.Value >= 0.05f * Sum[K]) { Foods.AddUnique(Meal.Key); } } }
			for (const FName Id : Foods)
			{
				const UEvoFoodResource* Food = Simulation.GetFood(Simulation.FindFood(Id));
				const float* Eaten[2] = { H[0]->Meals.Find(Id), H[1]->Meals.Find(Id) };
				Add(*(FString(TEXT("Food.")) + Id.ToString()), FText::Format(LOCTEXT("FoodLine", "{0} in the meals"), Food ? Food->DisplayName : LOCTEXT("Hunting", "Hunting")),
					Eaten[0] && Sum[0] > 0.f ? *Eaten[0] / Sum[0] : 0.f, Eaten[1] && Sum[1] > 0.f ? *Eaten[1] / Sum[1] : 0.f, EUnit::Share, 0, LOCTEXT("FoodTip", "Its share of the energy they have eaten since they were settled."));
			}
			Add(TEXT("Warmth"), LOCTEXT("WarmthLine", "Temperature felt"), float(H[0]->TemperatureSeconds / H[0]->Lived), float(H[1]->TemperatureSeconds / H[1]->Lived), EUnit::Degrees, 0, LOCTEXT("WarmthTip", "Where they have lived since they were settled."));
			Add(TEXT("Moisture"), LOCTEXT("MoistureLine", "Moisture felt"), float(H[0]->HumiditySeconds / H[0]->Lived), float(H[1]->HumiditySeconds / H[1]->Lived), EUnit::Share, 0,
				G[0]->Count && G[1]->Count ? FText::Format(LOCTEXT("MoistureTip", "Where they have lived since they were settled. Now:\n{0}"), PerSide(FText::AsPercent(G[0]->Humidity), FText::AsPercent(G[1]->Humidity))) : LOCTEXT("WarmthTip", "Where they have lived since they were settled."));
		}
	}
	else
	{
		Add(TEXT("Alive"), LOCTEXT("AliveLine", "Alive"), G[0]->Count, G[1]->Count, EUnit::Number, 0, LOCTEXT("AliveTip", "They did not arrive together: a larger number does not say that a place is better."));
		Add(TEXT("Warmth"), LOCTEXT("WarmthNow", "Temperature"), G[0]->Temperature, G[1]->Temperature, EUnit::Degrees, 0, LOCTEXT("NowTip", "Where they are now, on average."));
		Add(TEXT("Moisture"), LOCTEXT("MoistureNow", "Moisture"), G[0]->Humidity, G[1]->Humidity, EUnit::Share, 0, LOCTEXT("NowTip", "Where they are now, on average."));
	}
	if (G[0]->Count && G[1]->Count)
	{
		const float Trust = FMath::Min(1.f, (G[0]->Count + G[1]->Count) / 10.f);
		const FText Living = LOCTEXT("LivingTip", "Those alive now, on average.");
		Add(TEXT("Reserves"), LOCTEXT("ReservesLine", "Reserves"), G[0]->EnergyRatio, G[1]->EnergyRatio, EUnit::Share, 1, LOCTEXT("ReservesTip", "How full they are, on average. Empty, they starve."), Trust);
		Add(TEXT("Ill"), LOCTEXT("IllLine", "Ill"), G[0]->SickShare, G[1]->SickShare, EUnit::Share, -1, LOCTEXT("IllTip", "The share of them that has a fever now."), Trust);
		Add(TEXT("Young"), LOCTEXT("YoungLine", "Young per adult"), G[0]->YoungPerAdult, G[1]->YoungPerAdult, EUnit::Decimal, 1, LOCTEXT("YoungTip", "How fast they are having young now."), Trust);
		Add(TEXT("Age"), LOCTEXT("AgeLine", "Average age"), G[0]->MeanAge, G[1]->MeanAge, EUnit::Seconds, 0, Living, Trust);
		Add(TEXT("Generation"), LOCTEXT("GenerationLine", "Generation"), G[0]->MeanGeneration, G[1]->MeanGeneration, EUnit::Number, 0, Living, Trust);
	}
	for (const FName Id : Out.Pair.TopGenes)
	{
		const int32 Gene = Genome->FindGene(Id);
		if (Gene == INDEX_NONE) { continue; }
		FEvoAsset Words;
		const bool bNamed = EvoTraitWords::Find(Simulation, Id, true, Words);
		Add(*(FString(TEXT("Gene.")) + Id.ToString()), bNamed ? Words.Name : Genome->Genes[Gene].DisplayName, G[0]->Genes.Values[Gene], G[1]->Genes.Values[Gene], EUnit::Share, 0,
			FText::Format(LOCTEXT("GeneTip", "Gene \"{0}\", average of those alive. One of the four that differ the most."), Genome->Genes[Gene].DisplayName));
	}
	Out.Lines.StableSort([](const FEvoGapLine& A, const FEvoGapLine& B) { return A.Gap > B.Gap; });
	for (const FEvoGapLine& L : Out.Lines) { Out.NumClear += L.Gap >= Same; }
	return true;
}

#undef LOCTEXT_NAMESPACE
