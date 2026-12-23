// Evolution — page of a species.

#include "UI/EvoSpeciesPageWidget.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoNames.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTell.h"
#include "UI/EvoTrack.h"
#include "UI/EvoTraitWords.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoPlayerController.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Narrative/EvoChronicleDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoSpecies"

bool UEvoSpeciesPageWidget::bNumbers = false;

namespace
{
	FText Rounded(float Value, int32 Digits = 1)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = Digits;
		return FText::AsNumber(Value, &Options);
	}
	FText Lines(const TArray<FText>& Parts) { return FText::Join(FText::FromString(TEXT("\n")), Parts); }
	FText Commas(const TArray<FText>& Parts) { return FText::Join(LOCTEXT("Comma", ", "), Parts); }
	FText Pair(const FText& Label, const FText& Value) { return FText::Format(LOCTEXT("Pair", "{0}: {1}"), Label, Value); }
}

void UEvoSpeciesPageWidget::NativeConstruct()
{
	NumbersButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNumbers);
	FindButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFind);
	LineageButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLineage);
	CompareButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCompare);
	RenameButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRename);
	NameBox->OnTextCommitted.AddUniqueDynamic(this, &ThisClass::HandleNamed);
	History->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleMoment);
	GeneButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGene);
	for (int32 I = 0; I < MaxHeroes; ++I) { if (UEvoIdButton* One = Named<UEvoIdButton>(TEXT("Hero"), I)) { One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleHero); } }
	Super::NativeConstruct();
	StopNaming();
}

FText UEvoSpeciesPageWidget::GetPageName() const
{
	const FEvoSpecies* S = GetSimulation() ? GetSimulation()->FindSpecies(Species) : nullptr;
	return S ? FText::Format(LOCTEXT("PageName", "The {0}"), S->Name) : FText::GetEmpty();
}

void UEvoSpeciesPageWidget::Show(int32 SpeciesId)
{
	if (SpeciesId != Species)
	{
		Species = SpeciesId;
		if (UScrollBox* Scroll = Cast<UScrollBox>(NumberPart)) { Scroll->ScrollToStart(); }
	}
	Clock = 0.;
	StopNaming();
	Open();
}

void UEvoSpeciesPageWidget::SetNumbers(bool bShown)
{
	bNumbers = bShown;
	Clock = 0.;
	RefreshNow();
}

// ------------------------------------------------------------------------------------------------ Reading

void UEvoSpeciesPageWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoSpecies* S = Simulation && Simulation->HasWorld() ? Simulation->FindSpecies(Species) : nullptr;
	if (!IsOpen() || !S) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	const FEvoSpeciesReading* Now = Census ? Census->Find(Species) : nullptr;
	const int32 Alive = Now ? Now->Count : 0;

	SetText(NameText, S->Name);
	SetText(OriginText, EvoSpeciesTell::Origin(*Simulation, *S));
	TArray<FText> Titles;
	if (const UEvoChronicleDefinition* Definition = Simulation->GetChronicleDefinition())
	{
		for (const TPair<int32, float>& Title : Simulation->GetSpeciesTitles(Species))
		{
			const FEvoTitleDefinition& T = Definition->Titles[Title.Key];
			Titles.Add(bNumbers ? FText::Format(LOCTEXT("TitleRecord", "{0} ({1})"), T.Title, FText::Format(T.Record, FMath::RoundToInt(Title.Value))) : T.Title);
		}
	}
	if (Titles.Num() > 3 && !bNumbers) { Titles.SetNum(3); }
	SetText(TitleText, FText::Join(FText::FromString(TEXT(" · ")), Titles));
	SetShown(FindButton->GetParent(), Alive > 0);
	SetShown(CompareButton->GetParent(), Alive > 0);
	Figure->SetGone(Alive == 0);
	if (Alive > 0) { Figure->ShowSpecies(Species); }
	else
	{
		// Nobody is left to be photographed: the last one the records kept, otherwise the first.
		const FEvoSpecimenRecord* Last = S->Specimens.FindByPredicate([](const FEvoSpecimenRecord& One) { return One.Kind == EEvoSpecimenKind::Last; });
		Figure->ShowForm(FEvoForm(S->Archetype, Last ? Last->Genome : S->TypeSpecimen.CreatureId != INDEX_NONE ? S->TypeSpecimen.Genome : S->FounderGenome));
	}

	// ---- Their number, against a year ago or their first day
	SetText(AliveText, FText::AsNumber(Alive));
	SetText(AliveWord, S->bExtinct ? LOCTEXT("AliveNone", "none is left") : FText::Format(LOCTEXT("Alive", "{0}|plural(one=alive,other=alive)"), Alive));
	const TArray<FVector2f> Curve = EvoSpeciesTell::Curve(*Simulation, *S);
	const float Today = Simulation->GetSimTime(), Year = Simulation->GetYearSeconds(), Then = Today - Year;
	FText Delta;
	if (S->bExtinct) { Delta = FText::Format(LOCTEXT("DeltaPeak", "{0} at their best"), FText::AsNumber(S->PeakPopulation)); }
	else if (!Curve.IsEmpty())
	{
		const bool bYear = S->FoundedTime <= Then;
		float Before = Curve[0].Y;
		if (bYear) { for (const FVector2f& Point : Curve) { if (Point.X > Then) { break; } Before = Point.Y; } }
		const int32 Gap = Alive - FMath::RoundToInt(Before);
		Delta = Gap == 0 ? (bYear ? LOCTEXT("SameYear", "as many as a year ago") : LOCTEXT("SameFirst", "as many as on their first day"))
			: FText::Format(Gap > 0 ? (bYear ? LOCTEXT("MoreYear", "{0} more than a year ago") : LOCTEXT("MoreFirst", "{0} more than on their first day")) : (bYear ? LOCTEXT("LessYear", "{0} fewer than a year ago") : LOCTEXT("LessFirst", "{0} fewer than on their first day")), FText::AsNumber(FMath::Abs(Gap)));
	}
	SetText(DeltaText, Delta);
	DeltaText->SetColorAndOpacity(FSlateColor(S->bExtinct || (Now && Now->bDanger) ? Style.Ember : Style.Glacier));
	SetShown(NumbersMark, bNumbers);
	SetShown(WordPart, !bNumbers);
	SetShown(NumberPart, bNumbers);
	SetShown(GeneButton, bNumbers);

	const double Real = FPlatformTime::Seconds();
	if (Real - Clock < 1.) { return; }
	Clock = Real;
	ReadHistory(*S);
	if (bNumbers) { ReadNumbers(*S); }
	else { ReadWords(*S); }
}

void UEvoSpeciesPageWidget::ReadHistory(const FEvoSpecies& S)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const UEvoGenomeConfig* Genome = Simulation->GetGenomeConfig();
	const float From = S.FoundedTime, To = FMath::Max(S.bExtinct ? S.ExtinctTime : Simulation->GetSimTime(), From + 1.f);
	TArray<FEvoTimeCurve> Curves;
	FEvoTimeCurve& Number = Curves.AddDefaulted_GetRef();
	Number.Points = EvoSpeciesTell::Curve(*Simulation, S);
	Number.Colour = Style.Ivory;
	float Most = 1.f;
	for (const FVector2f& Point : Number.Points) { Most = FMath::Max(Most, Point.Y); }
	History->Ceiling = Most * 1.14f;
	if (bNumbers && Genome->NumGenes() > 0)
	{
		// A gene over it, from 0 to 100 % of the height.
		CurveGene %= Genome->NumGenes();
		FEvoTimeCurve& Gene = Curves.AddDefaulted_GetRef();
		Gene.Points = EvoSpeciesTell::Curve(*Simulation, S, CurveGene);
		for (FVector2f& Point : Gene.Points) { Point.Y *= History->Ceiling; }
		Gene.Colour = Style.Glacier;
		Gene.Fill = 0.f;
		Gene.Thickness = 1.5f;
		SetText(GeneText, FText::Format(LOCTEXT("GeneDrawn", "In blue: {0}, {1}"), EvoTell::Small(Genome->GetGeneDisplayName(CurveGene)), FText::AsPercent(S.GeneMean.Get(CurveGene))));
	}
	History->SetSpan(From, To);
	History->SetCurves(MoveTemp(Curves));
	History->SetTicks(EvoSpeciesTell::Years(*Simulation, From, To));
	TArray<FEvoMoment> Moments = EvoSpeciesTell::Moments(*Simulation, S, From, To);
	if (!S.bExtinct) { Moments.Add({ To, FText::GetEmpty(), FText::GetEmpty(), EEvoMoment::Dot, INDEX_NONE, 0 }); }
	History->SetMoments(MoveTemp(Moments));
}

void UEvoSpeciesPageWidget::ReadWords(const FEvoSpecies& S)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();

	// ---- What weighs on them
	const TArray<FEvoWeight> Weights = EvoSpeciesTell::Weights(*Simulation, S);
	SetShown(WeightNone, Weights.IsEmpty());
	SetText(WeightNone, S.bExtinct ? LOCTEXT("WeightGone", "Nothing any more.") : S.SelectionReport.WindowSeconds <= 0.f ? LOCTEXT("WeightSoon", "Known after a first minute of life.") : LOCTEXT("WeightNone", "Nothing weighs on them for now."));
	for (int32 I = 0; I < MaxWeights; ++I)
	{
		SetShown(Named<UWidget>(TEXT("Weight"), I), Weights.IsValidIndex(I));
		if (!Weights.IsValidIndex(I)) { continue; }
		const FEvoWeight& One = Weights[I];
		SetText(Named<UTextBlock>(TEXT("WeightName"), I), One.Name);
		SetText(Named<UTextBlock>(TEXT("WeightLine"), I), One.Line);
		for (int32 Step = 0; Step < 3; ++Step)
		{
			if (UImage* Bar = Named<UImage>(*FString::Printf(TEXT("WeightBar%d_"), I), Step)) { Bar->SetColorAndOpacity(Step >= One.Level ? Style.Track : One.Level == 3 ? Style.Ember : Style.Ivory); }
		}
	}

	// ---- What they eat
	const TArray<FEvoMealShare> Meals = EvoSpeciesTell::Meals(*Simulation, S);
	SetShown(MealNone, Meals.IsEmpty());
	for (int32 I = 0; I < MaxMeals; ++I)
	{
		SetShown(Named<UWidget>(TEXT("Meal"), I), Meals.IsValidIndex(I));
		if (!Meals.IsValidIndex(I)) { continue; }
		SetText(Named<UTextBlock>(TEXT("MealName"), I), Meals[I].Name);
		SetText(Named<UTextBlock>(TEXT("MealShare"), I), FText::AsPercent(Meals[I].Share));
		if (UEvoTrack* Gauge = Named<UEvoTrack>(TEXT("MealGauge"), I)) { Gauge->SetValue(Meals[I].Share); }
		if (UImage* Sign = Named<UImage>(TEXT("MealSign"), I)) { if (UTexture2D* Picture = EvoTell::FindSign(Meals[I].Id); Picture && Sign->GetBrush().GetResourceObject() != Picture) { Sign->SetBrushResourceObject(Picture); } }
	}

	// ---- What changed since the first day of their lineage
	const FEvoSpecies& First = *EvoSpeciesTell::First(*Simulation, S);
	const FEvoGenome Then = First.TypeSpecimen.CreatureId != INDEX_NONE ? First.TypeSpecimen.Genome : First.FounderGenome;
	const TArray<FEvoAsset> Changes = EvoTraitWords::Compare(*Simulation, EvoSpeciesTell::MeanBody(S), Then, MaxChanges);
	SetShown(ChangeNone, Changes.IsEmpty());
	for (int32 I = 0; I < MaxChanges; ++I)
	{
		SetShown(Named<UWidget>(TEXT("Change"), I), Changes.IsValidIndex(I));
		if (!Changes.IsValidIndex(I)) { continue; }
		const FEvoAsset& One = Changes[I];
		// The name tells what they are now ("Fewer legs"): the word, how far they have come.
		const float Gap = FMath::Abs(One.Now - One.Before);
		SetText(Named<UTextBlock>(TEXT("ChangeName"), I), One.Name);
		SetText(Named<UTextBlock>(TEXT("ChangeWord"), I), One.Before <= 0.001f ? LOCTEXT("ChangeNew", "new") : Gap < 0.18f ? LOCTEXT("ChangeLittle", "a little") : Gap < 0.35f ? LOCTEXT("ChangeClear", "clearly") : LOCTEXT("ChangeLot", "a lot"));
		if (UEvoTrack* Track = Named<UEvoTrack>(TEXT("ChangeTrack"), I)) { Track->SetValue(One.Now); Track->SetBefore(One.Before); }
	}
}

void UEvoSpeciesPageWidget::SetFact(int32 Index, const TArray<FText>& Said)
{
	SetShown(Named<UWidget>(TEXT("Fact"), Index), !Said.IsEmpty());
	SetText(Named<UTextBlock>(TEXT("FactText"), Index), Lines(Said));
}

/** Everything the old page of the book measured, sorted by what it is about. */
void UEvoSpeciesPageWidget::ReadNumbers(const FEvoSpecies& S)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoSimulationConfig* Config = Simulation->GetConfig();
	const UEvoGenomeConfig* Genome = Simulation->GetGenomeConfig();
	const FEvoSelectionReport& Report = S.SelectionReport;
	const FEvoEcologyRecord& E = S.Ecology;
	int32 Sick = 0, Carriers = 0;
	int32 Residents[EvoLayerCount] = {};
	int32 Ready[static_cast<int32>(EEvoAdaptation::Shell) + 1] = {};
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (C.SpeciesId != S.Id || !C.bAlive) { continue; }
		Sick += C.Ecology.Fever > 0.f;
		Carriers += C.Ecology.Parasite > 0.f;
		++Residents[C.Layer];
		for (const FEvoAdaptationRule& Rule : Config->Adaptations) { Ready[static_cast<int32>(Rule.Ability)] += Simulation->HasAbility(C, Rule.Ability); }
	}

	// ---- 0: what weighs on them
	TArray<FText> Said;
	for (const FEvoWeight& One : EvoSpeciesTell::Weights(*Simulation, S)) { Said.Add(Pair(One.Name, One.Numbers)); }
	if (Report.WindowSeconds > 0.f) { Said.Add(FText::Format(LOCTEXT("LastMinute", "Last minute: {0} births, {1} deaths"), Report.Births, Report.Deaths)); }
	if (Report.Hunts > 0)
	{
		const UEvoSpeciesArchetype* Kind = Simulation->GetArchetype(S.Archetype);
		Said.Add(FText::Format(LOCTEXT("Hunts", "Hunts: {0} catches out of {1} ({2}), prey up to {3} times its mass"), Report.Kills, Report.Hunts, FText::AsPercent(float(Report.Kills) / Report.Hunts), Rounded(Kind ? Kind->MaxPreyMassRatio : 1.f)));
	}
	if (Report.AttacksSuffered > 0) { Said.Add(FText::Format(LOCTEXT("Attacks", "Attacked {0} times, escaped {1} ({2})"), Report.AttacksSuffered, Report.Escapes, FText::AsPercent(float(Report.Escapes) / Report.AttacksSuffered))); }
	SetFact(0, Said);

	// ---- 1: what they eat
	Said.Reset();
	for (const FEvoMealShare& Meal : EvoSpeciesTell::Meals(*Simulation, S)) { Said.Add(Pair(Meal.Name, FText::AsPercent(Meal.Share))); }
	TArray<FText> Known;
	for (int32 F = 0; F < Simulation->GetNumFoods(); ++F) { if (S.KnownFoods > 0 && (S.KnownFoods & (1 << F))) { Known.Add(EvoTell::Small(Simulation->GetFood(F)->DisplayName)); } }
	if (S.KnownFoods > 0 && (S.KnownFoods & (1 << Simulation->GetNumFoods()))) { Known.Add(LOCTEXT("KnownHunt", "prey")); }
	if (!Known.IsEmpty()) { Said.Add(FText::Format(LOCTEXT("KnownFoods", "Since their beginning: {0}"), Commas(Known))); }
	if (E.Dispersals > 0) { Said.Add(FText::Format(LOCTEXT("SeedsSown", "Seeds sown: {0}"), FText::AsNumber(E.Dispersals))); }
	if (E.SharedRemains > 0.5f) { Said.Add(FText::Format(LOCTEXT("Scraps", "Energy from the scraps of a hunt: {0}"), FText::AsNumber(FMath::RoundToInt(E.SharedRemains)))); }
	if (E.ContestedEnergy > 0.5f) { Said.Add(FText::Format(LOCTEXT("Contested", "Energy lost to rivals: {0}"), FText::AsNumber(FMath::RoundToInt(E.ContestedEnergy)))); }
	SetFact(1, Said);

	// ---- 2: what they stand
	Said.Reset();
	for (int32 F = 0; F < Simulation->GetNumFactors() && F < S.MeanToleranceLow.Num(); ++F)
	{
		const UEvoEnvironmentFactor* Factor = Simulation->GetFactor(F);
		if (!Factor) { continue; }
		const FText Low = Factor->FormatValue(S.MeanToleranceLow[F]), High = Factor->FormatValue(S.MeanToleranceHigh[F]);
		if (Factor->bHasLowLimit && Factor->bHasHighLimit) { Said.Add(Pair(Factor->DisplayName, FText::Format(LOCTEXT("RangeBoth", "{0} to {1}"), Low, High))); }
		else if (Factor->bHasLowLimit) { Said.Add(Pair(Factor->DisplayName, FText::Format(LOCTEXT("RangeLow", "above {0}"), Low))); }
		else if (Factor->bHasHighLimit) { Said.Add(Pair(Factor->DisplayName, FText::Format(LOCTEXT("RangeHigh", "below {0}"), High))); }
	}
	SetFact(2, Said);

	// ---- 3: how they lived and died since their beginning
	Said.Reset();
	const FText Diet = S.Diet == EEvoDiet::Carnivore ? LOCTEXT("Carnivore", "Carnivore") : S.Diet == EEvoDiet::Omnivore ? LOCTEXT("Omnivore", "Omnivore") : LOCTEXT("Herbivore", "Herbivore");
	const int32 Pairs = FMath::RoundToInt(S.MeanLegPairs);
	Said.Add(FText::Format(LOCTEXT("BodyLine", "{0}, {1}, {2} young per birth"), Diet, Pairs == 0 ? LOCTEXT("NoLegs", "no legs to walk on") : FText::Format(LOCTEXT("LegPairs", "{0} {0}|plural(one=pair of legs,other=pairs of legs)"), Pairs), FMath::RoundToInt(S.MeanLitterSize)));
	Said.Add(FText::Format(LOCTEXT("GenerationLine", "Generations {0} to {1}, {2} births, {3} alive at most"), FText::AsNumber(FMath::Max(1, S.FoundedGeneration)), FText::AsNumber(S.MaxGeneration), FText::AsNumber(S.TotalBirths), FText::AsNumber(S.PeakPopulation)));
	Said.Add(FText::Format(LOCTEXT("HealthLine", "Ill: {0}. With parasites: {1}. Recovered: {2}"), Sick, Carriers, FText::AsNumber(E.Recoveries)));
	if (E.Drained > 0.5f) { Said.Add(FText::Format(LOCTEXT("Drained", "Energy taken by parasites: {0}"), FText::AsNumber(FMath::RoundToInt(E.Drained)))); }
	TArray<int32> Causes;
	int32 Deaths = 0;
	for (int32 Cause = 0; Cause < S.DeathsByCause.Num(); ++Cause) { Deaths += S.DeathsByCause[Cause]; if (S.DeathsByCause[Cause] > 0) { Causes.Add(Cause); } }
	Causes.StableSort([&S](int32 A, int32 B) { return S.DeathsByCause[A] > S.DeathsByCause[B]; });
	for (int32 I = 0; I < FMath::Min(Causes.Num(), 6); ++I) { Said.Add(FText::Format(LOCTEXT("DeathLine", "{0}: {1} of {2} deaths"), EvoTell::Capital(Simulation->GetDeathCauseName(Causes[I])), FText::AsNumber(S.DeathsByCause[Causes[I]]), FText::AsNumber(Deaths))); }
	SetFact(3, Said);

	// ---- 4: where they live, and their journeys
	Said.Reset();
	TArray<FText> Lands, Layers, Past;
	for (int32 B = 0; B < EvoBiomeCount; ++B) { if (S.ColonizedBiomes & (1 << B)) { Lands.Add(EvoTell::Small(Simulation->GetBiomeSet()->GetBiomeName(static_cast<EEvoBiome>(B)))); } }
	for (uint8 L = 0; L < EvoLayerCount; ++L)
	{
		const FEvoHabitat* Habitat = Simulation->Habitat(L);
		if (Habitat && Residents[L] > 0) { Layers.Add(FText::Format(LOCTEXT("LayerCount", "{0} ({1})"), EvoTell::Small(Habitat->Name), FText::AsNumber(Residents[L]))); }
		if (Habitat && (S.ColonizedLayers & (1 << L))) { Past.Add(EvoTell::Small(Habitat->Name)); }
	}
	if (!Lands.IsEmpty()) { Said.Add(FText::Format(LOCTEXT("SettledIn", "Settled in: {0}"), Commas(Lands))); }
	if (!Layers.IsEmpty()) { Said.Add(FText::Format(LOCTEXT("LivesNow", "Now: {0}"), Commas(Layers))); }
	if (!Past.IsEmpty()) { Said.Add(FText::Format(LOCTEXT("LivedIn", "Since their beginning: {0}"), Commas(Past))); }
	if (E.Crossings + E.IslandMatings + E.IslandOffspring > 0) { Said.Add(FText::Format(LOCTEXT("Crossings", "Arrivals on another land: {0}. Couples from two lands: {1}, their young: {2}"), FText::AsNumber(E.Crossings), FText::AsNumber(E.IslandMatings), FText::AsNumber(E.IslandOffspring))); }
	for (int32 I = E.Routes.Num() - 1; I >= 0 && I >= E.Routes.Num() - 6; --I)
	{
		const FEvoRoute& Route = E.Routes[I];
		if (!Route.Cells.IsEmpty()) { Said.Add(FText::Format(LOCTEXT("RouteLine", "{0}, {1} of them: {2} → {3}"), EvoTell::When(*Simulation, Route.Time, INDEX_NONE), FText::AsNumber(Route.Group), EvoTell::Place(*Simulation, Route.Cells[0]), EvoTell::Place(*Simulation, Route.Cells.Last()))); }
	}
	SetFact(4, Said);

	// ---- 5: what they can do
	Said.Reset();
	for (const FEvoBlessing& B : Simulation->GetBlessings())
	{
		const int32 Gene = B.LineageId == S.LineageId ? Genome->FindGene(B.Gene) : INDEX_NONE;
		if (Gene != INDEX_NONE) { Said.Add(FText::Format(LOCTEXT("Blessing", "Blessing: {0}, {1} s left"), EvoTell::Small(Genome->Genes[Gene].DisplayName), FMath::CeilToInt(B.Remaining))); }
	}
	for (const FEvoAdaptationRule& Rule : Config->Adaptations)
	{
		const int32 Bit = static_cast<int32>(Rule.Ability);
		const bool bSeen = (E.Discoveries & (1 << Bit)) != 0;
		if (bSeen || Ready[Bit] > 0) { Said.Add(FText::Format(bSeen ? LOCTEXT("AbilitySeen", "{0}: seen, {1} can") : LOCTEXT("AbilityReady", "{0}: never seen yet, {1} could"), Rule.Name, FText::AsNumber(Ready[Bit]))); }
	}
	// Each count is a real group: only the animals that meet the three conditions together can launch.
	const UEvoInnovationDefinition* Glide = Config->Gliding;
	const int32 Module = Glide ? Genome->FindModule(Glide->RequiredModule) : INDEX_NONE, Trait = Glide ? Genome->FindTrait(Glide->RequiredTrait) : INDEX_NONE;
	if (Module != INDEX_NONE && Trait != INDEX_NONE && !S.bExtinct)
	{
		const FEvoGlidingPotential P = Simulation->GetGlidingPotential(S.Id);
		const float MinTrait = Glide->RequiredTrait == Genome->ClimbingTrait ? FMath::Max(Glide->MinTrait, Config->MinClimbAbility) : Glide->MinTrait;
		Said.Add(S.Glides > 0 ? FText::Format(LOCTEXT("GlideSeen", "{0}: {1} landings"), Glide->DisplayName, FText::AsNumber(S.Glides)) : FText::Format(LOCTEXT("GlideReady", "{0}: never seen yet, {1} could"), Glide->DisplayName, FText::AsNumber(P.Ready)));
		Said.Add(FText::Format(LOCTEXT("GlideNeeds", "It takes {0} at level {1} (best {2}, {3} have it), {4} of {5} at least ({6}) and trees over {7} of the place ({8} live there)"),
			EvoTell::Small(Genome->Modules[Module].DisplayName), Glide->MinLevel, P.BestLevel, FText::AsNumber(P.WithModule), EvoTell::Small(Genome->Traits[Trait].DisplayName), FText::AsPercent(MinTrait), FText::AsNumber(P.WithTrait),
			FText::AsPercent(FMath::Max(Glide->MinTreeCover, Config->MinCanopyCover)), FText::AsNumber(P.InHabitat)));
	}
	if (E.PackHunts + E.Watches > 0) { Said.Add(FText::Format(LOCTEXT("Together", "Hunts in a group: {0}. Attacks seen by a sentry: {1}"), FText::AsNumber(E.PackHunts), FText::AsNumber(E.Watches))); }
	SetFact(5, Said);

	// ---- 6: their history
	Said.Reset();
	const FText Split = S.DescribeSplit();
	if (!Split.IsEmpty()) { Said.Add(Split); }
	TArray<FText> Daughters;
	for (const int32 Id : Simulation->GetDaughterSpecies(S.Id)) { if (const FEvoSpecies* One = Simulation->FindSpecies(Id)) { Daughters.Add(One->bExtinct ? FText::Format(LOCTEXT("Dead", "{0} †"), One->Name) : One->Name); } }
	if (!Daughters.IsEmpty()) { Said.Add(FText::Format(LOCTEXT("Daughters", "Species born of them: {0}"), Commas(Daughters))); }
	for (int32 I = Simulation->GetEvents().Num() - 1, Told = 0; I >= 0 && Told < 10; --I)
	{
		const FEvoEvent& Event = Simulation->GetEvents()[I];
		if (!Event.Involves(S.Id) || (Event.Importance == EEvoEventImportance::Minor && Event.Type != EEvoEventType::SpeciesIntroduced)) { continue; }
		Said.Add(FText::Format(LOCTEXT("HistoryLine", "{0} · {1}"), UEvoJournalSubsystem::FormatSimTime(Event.Time), UEvoJournalSubsystem::DescribeSimulationEvent(*Simulation, Event)));
		++Told;
	}
	SetFact(6, Said);

	// ---- Every gene: at the beginning of the species, now, how much it varies, and the animal followed when it is one of them
	const AEvoPlayerController* Controller = GetEvoController();
	const FEvoCreature* Followed = Controller ? Simulation->FindCreature(Controller->GetFollowedCreature()) : nullptr;
	if (Followed && Followed->SpeciesId != S.Id) { Followed = nullptr; }
	TArray<int32> Order;
	for (int32 G = 0; G < Genome->NumGenes(); ++G) { Order.Add(G); }
	auto Moved = [&S](int32 G) { return FMath::Abs(S.GeneMean.Values[G] - S.FounderGenome.Genes[G]); };
	Order.StableSort([&Moved](int32 A, int32 B) { return Moved(A) > Moved(B); });
	TArray<FText> Names, Before, Now, Spread, Theirs;
	for (const int32 G : Order)
	{
		Names.Add(Genome->Genes[G].DisplayName);
		Before.Add(FText::AsPercent(S.FounderGenome.Genes[G]));
		Now.Add(FText::AsPercent(S.GeneMean.Values[G]));
		Spread.Add(FText::Format(LOCTEXT("Spread", "± {0}"), FText::AsPercent(S.GeneStdDev.Values[G])));
		if (Followed) { Theirs.Add(FText::AsPercent(Followed->Genome.Genes[G])); }
	}
	for (int32 M = 0; M < Genome->NumModules(); ++M)
	{
		Names.Add(Genome->Modules[M].DisplayName);
		Before.Add(FText::Format(LOCTEXT("Level", "level {0}"), S.FounderGenome.GetModule(M)));
		Now.Add(S.ModuleMean.IsValidIndex(M) ? Rounded(S.ModuleMean[M]) : FText::FromString(TEXT("–")));
		Spread.Add(FText::FromString(TEXT("–")));
		if (Followed) { Theirs.Add(FText::Format(LOCTEXT("Level", "level {0}"), Followed->Genome.GetModule(M))); }
	}
	SetText(GeneNames, Lines(Names));
	SetText(GeneBefore, Lines(Before));
	SetText(GeneNow, Lines(Now));
	SetText(GeneSpread, Lines(Spread));
	SetText(GeneFollowed, Lines(Theirs));
	SetText(FollowedHead, Followed ? EvoNames::Of(Followed->Id) : FText::GetEmpty());

	// ---- Those the records remember
	Heroes.Reset();
	for (const FEvoSpecimenRecord& One : S.Specimens) { if (One.CreatureId != INDEX_NONE && Heroes.Num() < MaxHeroes) { Heroes.Add(One.CreatureId); } }
	for (int32 I = 0, Kept = 0; I < MaxHeroes; ++I)
	{
		while (S.Specimens.IsValidIndex(Kept) && S.Specimens[Kept].CreatureId == INDEX_NONE) { ++Kept; }
		SetShown(Named<UWidget>(TEXT("HeroBox"), I), Heroes.IsValidIndex(I));
		if (!Heroes.IsValidIndex(I)) { continue; }
		const FEvoSpecimenRecord& One = S.Specimens[Kept++];
		if (UEvoIdButton* Button = Named<UEvoIdButton>(TEXT("Hero"), I)) { Button->Id = One.CreatureId; }
		if (UEvoPortraitDisc* Disc = Named<UEvoPortraitDisc>(TEXT("HeroPortrait"), I)) { UEvoAnimalPageWidget::ShowPortrait(*Disc, *this, One.CreatureId); }
		SetText(Named<UTextBlock>(TEXT("HeroName"), I), EvoNames::Of(One.CreatureId));
		SetText(Named<UTextBlock>(TEXT("HeroRole"), I), EvoSpeciesTell::HeroTitle(One.Kind));
		SetText(Named<UTextBlock>(TEXT("HeroRecord"), I), EvoSpeciesTell::HeroRecord(One));
	}
	SetShown(Named<UWidget>(TEXT("HeroPart")), !Heroes.IsEmpty());
}

void UEvoSpeciesPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	const float Width = float(Geometry.GetLocalSize().X);
	if (!IsOpen() || Width <= 1.f || Width == LastWidth) { return; }
	LastWidth = Width;
	const float Room = FMath::Min(GetRoom(Geometry, 900.f, 76.f), 944.f);
	PlaceFigure(*Figure, Room, 930.f, 912.f, 200.f);
	const float Left = Room > 700.f ? 76.f : 32.f;
	for (const TCHAR* Name : { TEXT("LeftColumn"), TEXT("OrderColumn") })
	{
		USizeBox* Column = Named<USizeBox>(Name);
		if (!Column) { continue; }
		Column->SetWidthOverride(Room - Left - 12.f);
		if (auto* Frame = Cast<UCanvasPanelSlot>(Column->Slot)) { Frame->SetPosition(FVector2D(Left, Frame->GetPosition().Y)); }
	}
	if (USizeBox* Name = Named<USizeBox>(TEXT("NameFrame"))) { Name->SetMaxDesiredWidth(Room - Left - 12.f - 64.f); }
}

// ------------------------------------------------------------------------------------------------ What the player asks

void UEvoSpeciesPageWidget::HandleFind()
{
	const AEvoPlayerController* Controller = GetEvoController();
	UEvoHUDWidget* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
	if (!Hud) { return; }
	const int32 Wanted = Species;
	Hud->ClosePages();
	// Lights the species, then leads to its largest herd.
	if (Hud->GetChosenSpecies() != Wanted) { Hud->ChooseSpecies(Wanted); }
	Hud->NextHerd();
}

void UEvoSpeciesPageWidget::HandleLineage() { if (const AEvoPlayerController* Controller = GetEvoController(); Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowLineage(Species); } }
void UEvoSpeciesPageWidget::HandleCompare() { if (const AEvoPlayerController* Controller = GetEvoController(); Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowComparison(Species); } }
void UEvoSpeciesPageWidget::HandleMoment(int32 EventId) { if (const AEvoPlayerController* Controller = GetEvoController(); Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowBook(EEvoBookPage::Chronicle, EventId); } }
void UEvoSpeciesPageWidget::HandleHero(int32 CreatureId) { if (const AEvoPlayerController* Controller = GetEvoController(); Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowAnimal(CreatureId); } }

void UEvoSpeciesPageWidget::HandleGene()
{
	++CurveGene;
	Clock = 0.;
	RefreshNow();
}

void UEvoSpeciesPageWidget::HandleRename()
{
	const FEvoSpecies* S = GetSimulation() ? GetSimulation()->FindSpecies(Species) : nullptr;
	if (!S) { return; }
	NameBox->SetText(S->Name);
	NameBox->SetVisibility(ESlateVisibility::Visible);
	NameRow->SetVisibility(ESlateVisibility::Collapsed);
	NameBox->SetKeyboardFocus();
	bNaming = true;
}

void UEvoSpeciesPageWidget::HandleNamed(const FText& Text, ETextCommit::Type Method)
{
	if (!bNaming) { return; }
	// Escape gives the name back (GoBack); anything else keeps what was typed, unless there is nothing.
	if (UEvoSimulationSubsystem* Simulation = GetSimulation(); Simulation && Method != ETextCommit::OnCleared && !Text.IsEmptyOrWhitespace()) { Simulation->RenameSpecies(Species, Text); }
	StopNaming();
	RefreshNow();
}

bool UEvoSpeciesPageWidget::GoBack()
{
	if (!bNaming) { return false; }
	StopNaming();
	return true;
}

void UEvoSpeciesPageWidget::StopNaming()
{
	bNaming = false;
	NameBox->SetVisibility(ESlateVisibility::Collapsed);
	NameRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

#undef LOCTEXT_NAMESPACE
