// Evolution — sheet of an animal.

#include "UI/EvoAnimalPageWidget.h"
#include "Save/EvoAlbum.h"
#include "UI/EvoObserveWidget.h"
#include "UI/EvoAlbumViewWidget.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdButton.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoPageText.h"
#include "UI/EvoPortraitDisc.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTimeline.h"
#include "UI/EvoTrack.h"
#include "UI/EvoTraitWords.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoAnimal"

bool UEvoAnimalPageWidget::bNumbers = false;

using namespace EvoPageText;

void UEvoAnimalPageWidget::NativeConstruct()
{
	FollowButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFollow);
	SpeciesButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSpecies);
	NumbersButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNumbers);
	OthersButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleOthers);
	if (UButton* One = Named<UButton>(TEXT("TabButton"), 0)) { One->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTab0); }
	if (UButton* One = Named<UButton>(TEXT("TabButton"), 1)) { One->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTab1); }
	if (UButton* One = Named<UButton>(TEXT("TabButton"), 2)) { One->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTab2); }
	if (UButton* One = Named<UButton>(TEXT("TabButton"), 3)) { One->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTab3); }
	for (int32 I = 0; I < MaxRelatives; ++I) { if (UEvoIdButton* One = Named<UEvoIdButton>(TEXT("Kin"), I)) { One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleKin); } }
	for (int32 I = 0; I < MaxShots; ++I) { if (UEvoIdButton* One = Named<UEvoIdButton>(TEXT("Shot"), I)) { One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleShot); } }
	for (int32 I = 0; I < MaxNear; ++I) { if (UEvoIdButton* One = Named<UEvoIdButton>(TEXT("Near"), I)) { One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleKin); } }
	Super::NativeConstruct();
	ApplyTab();
}

// ------------------------------------------------------------------------------------------------ Who

bool UEvoAnimalPageWidget::FindKeptBody(const FEvoSpecies& Species, int32 CreatureId, FEvoGenome& Out)
{
	if (CreatureId < 0) { return false; }
	if (Species.TypeSpecimen.CreatureId == CreatureId) { Out = Species.TypeSpecimen.Genome; return true; }
	const FEvoSpecimenRecord* Kept = Species.Specimens.FindByPredicate([CreatureId](const FEvoSpecimenRecord& One) { return One.CreatureId == CreatureId; });
	if (Kept) { Out = Kept->Genome; }
	return Kept != nullptr;
}

void UEvoAnimalPageWidget::ShowPortrait(UEvoPortraitDisc& Disc, const UWidget& Context, int32 CreatureId)
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(&Context);
	if (!Simulation) { return; }
	const FEvoLifeRegistry& Life = Simulation->GetLifeRegistry();
	const int32 Record = Life.Find(CreatureId);
	const bool bLiving = Simulation->FindCreature(CreatureId) != nullptr;
	Disc.SetGone(!bLiving);
	if (bLiving) { Disc.ShowCreature(CreatureId); return; }
	const FEvoSpecies* Species = Record != INDEX_NONE ? Simulation->FindSpecies(Life.Species[Record]) : nullptr;
	FEvoGenome Kept;
	if (Species && FindKeptBody(*Species, CreatureId, Kept)) { Disc.ShowForm(FEvoForm(Species->Archetype, Kept)); }
	else { Disc.ShowSpecies(Species ? Species->Id : INDEX_NONE); }
}

bool UEvoAnimalPageWidget::ReadSubject(FSubject& Out) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld() || Creature == INDEX_NONE) { return false; }
	const FEvoLifeRegistry& Life = Simulation->GetLifeRegistry();
	Out.Living = Simulation->FindCreature(Creature);
	Out.Record = Life.Find(Creature);
	if (!Out.Living && Out.Record == INDEX_NONE) { return false; }
	Out.SpeciesId = Out.Living ? Out.Living->SpeciesId : Life.Species[Out.Record];
	const FEvoSpecies* Species = Simulation->FindSpecies(Out.SpeciesId);
	Out.Archetype = Species ? Species->Archetype : 0;
	if (Out.Living)
	{
		Out.bBody = true;
		Out.Genome = Out.Living->Genome;
		Out.Phenotype = Out.Living->Phenotype;
		Out.Cell = Out.Living->Cell;
	}
	else if (Species && FindKeptBody(*Species, Creature, Out.Genome))
	{
		Out.bBody = true;
		Out.Phenotype = Simulation->ComputePhenotype(Out.Genome, Out.Archetype);
	}
	return true;
}

FText UEvoAnimalPageWidget::GetPageName() const { return EvoNames::Of(Creature); }

void UEvoAnimalPageWidget::Show(int32 CreatureId)
{
	if (CreatureId != Creature)
	{
		Creature = CreatureId;
		Forget();
	}
	Open();
}

void UEvoAnimalPageWidget::Forget()
{
	Skills.Reset();
	SkillClock = 0.;
	Lands.Reset();
	bCounting = false;
	bBodyRead = false;
	Relatives.Reset();
	Near.Reset();
	KinGroup = 0;
}

void UEvoAnimalPageWidget::ShowTab(EEvoAnimalTab InTab)
{
	Tab = InTab;
	ApplyTab();
	RefreshNow();
}

void UEvoAnimalPageWidget::SetNumbers(bool bShown)
{
	bNumbers = bShown;
	ApplyTab();
	RefreshNow();
}

void UEvoAnimalPageWidget::ApplyTab()
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	for (int32 I = 0; I < 4; ++I)
	{
		const bool bThis = I == int32(Tab);
		SetShown(Named<UWidget>(TEXT("Tab"), I), bThis);
		if (UWidget* Mark = Named<UWidget>(TEXT("TabMark"), I)) { Mark->SetVisibility(bThis ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
		if (UTextBlock* Text = Named<UTextBlock>(TEXT("TabText"), I)) { Text->SetColorAndOpacity(FSlateColor(bThis ? Style.Ivory : Style.Quiet)); }
	}
	SetShown(NumbersMark, bNumbers);
}

// ------------------------------------------------------------------------------------------------ Reading

void UEvoAnimalPageWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	FSubject One;
	if (!IsOpen() || !Controller || !ReadSubject(One)) { return; }
	const FEvoLifeRegistry& Life = Simulation->GetLifeRegistry();
	const FEvoSpecies* Species = Simulation->FindSpecies(One.SpeciesId);
	const FText Kind = Species ? Species->Name : FText::GetEmpty();

	// ---- On the left: the animal itself
	Figure->SetGone(!One.Living);
	if (One.Living) { Figure->ShowCreature(Creature); }
	else if (One.bBody) { Figure->ShowForm(FEvoForm(One.Archetype, One.Genome)); }
	else { Figure->ShowSpecies(One.SpeciesId); }
	SetText(NameText, EvoNames::Of(Creature));
	if (One.Living) { SetText(KindText, EvoTell::Who(*Simulation, *One.Living)); }
	else
	{
		const FText Death = EvoTell::Death(*Simulation, Life.Causes[One.Record]);
		SetText(KindText, FText::Format(LOCTEXT("GoneKind", "{0}, {1}"), Kind, Death.IsEmpty() ? LOCTEXT("NoLonger", "no longer lives") : Death));
	}
	const int32 Generation = One.Record != INDEX_NONE ? Life.Generations[One.Record] : One.Living->Generation;
	const FText Rank = Generation <= 1 ? LOCTEXT("RankFirst", "One of the very first") : FText::Format(LOCTEXT("Rank", "{0} {0}|plural(one=generation,other=generations) after the first"), Generation - 1);
	SetText(RankText, bNumbers ? FText::Format(LOCTEXT("RankNumber", "{0} · no. {1}"), Rank, FText::AsNumber(Creature, &FNumberFormattingOptions::DefaultNoGrouping())) : Rank);
	SetShown(FollowButton->GetParent(), One.Living != nullptr);
	SetText(FollowText, Controller->GetFollowedCreature() == Creature ? LOCTEXT("Unfollow", "Stop following") : LOCTEXT("Follow", "Follow"));

	// ---- On the right: the tab open. Without its body, two of them have nothing to say.
	const bool bNeedsBody = Tab == EEvoAnimalTab::Body || Tab == EEvoAnimalTab::Place;
	SetShown(LostText, bNeedsBody && !One.bBody);
	SetShown(BodyPart, One.bBody && !bNumbers);
	SetShown(GenePart, One.bBody && bNumbers);
	SetShown(PlacePart, One.bBody);
	switch (Tab)
	{
	case EEvoAnimalTab::Life: ReadLife(One); break;
	case EEvoAnimalTab::Family: ReadFamily(One); break;
	case EEvoAnimalTab::Body: if (One.bBody) { if (bNumbers) { ReadGenes(One); } else { ReadBody(One); } } break;
	default: if (One.bBody) { ReadPlaces(One); } break;
	}
}

void UEvoAnimalPageWidget::ReadLife(const FSubject& One)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FEvoLifeRegistry& Life = Simulation->GetLifeRegistry();
	const float Now = Simulation->GetSimTime();
	const float Born = One.Record != INDEX_NONE ? Life.Born[One.Record] : Now - (One.Living ? One.Living->Age : 0.f);
	const float Died = !One.Living && One.Record != INDEX_NONE ? Life.Died[One.Record] : -1.f;
	const FEvoFamily Family = Simulation->GetFamily(Creature);
	SetShown(NeedPart, One.Living != nullptr);
	if (One.Living)
	{
		const FEvoCreature& C = *One.Living;
		FText Why;
		SetText(WantText, EvoTell::WantAndWhy(*Simulation, C, Why));
		SetText(WhyText, Why.IsEmpty() ? EvoTell::Place(*Simulation, C.Cell) : FText::Format(LOCTEXT("PlaceAndWhy", "{0}. {1}"), EvoTell::Place(*Simulation, C.Cell), Why));
		const TArray<FEvoNeed> All = Simulation->GetNeeds(Creature);
		TArray<const FEvoNeed*> Told;
		for (const TCHAR* Id : { TEXT("Hunger"), TEXT("Fear") }) { if (const FEvoNeed* Need = All.FindByPredicate([Id](const FEvoNeed& N) { return N.Id == FName(Id); })) { Told.Add(Need); } }
		const FEvoNeed* Third = nullptr;
		for (const FEvoNeed& Need : All) { if (!Told.Contains(&Need) && (!Third || Need.Urgency > Third->Urgency)) { Third = &Need; } }
		if (Third) { Told.Add(Third); }
		TArray<FText> Fine, Felt;
		for (const FEvoNeed& Need : All)
		{
			if (Told.Contains(&Need)) { continue; }
			(Need.Urgency < 0.05f ? Fine : Felt).Add(Need.Urgency < 0.05f ? EvoTell::Small(Need.Label) : FText::Format(LOCTEXT("AlsoFelt", "{0} {1}"), EvoTell::Small(Need.Label), EvoTell::Urgency(Need.Urgency)));
		}
		for (int32 I = 0; I < MaxNeeds; ++I)
		{
			UTextBlock* Name = Named<UTextBlock>(TEXT("Need"), I);
			UTextBlock* Word = Named<UTextBlock>(TEXT("NeedWord"), I);
			UEvoTrack* Gauge = Named<UEvoTrack>(TEXT("NeedGauge"), I);
			if (!Name || !Word || !Gauge) { continue; }
			const FEvoNeed* Need = Told.IsValidIndex(I) ? Told[I] : nullptr;
			const bool bUrgent = Need && Need->Urgency >= 0.8f;
			SetText(Name, Need ? Need->Label : FText::GetEmpty());
			SetText(Word, !Need ? FText::GetEmpty() : bNumbers ? FText::Format(LOCTEXT("WordAndShare", "{0}, {1}"), EvoTell::Urgency(Need->Urgency), FText::AsPercent(Need->Urgency)) : EvoTell::Urgency(Need->Urgency));
			Word->SetColorAndOpacity(FSlateColor(bUrgent ? Style.Ember : Style.Quiet));
			Gauge->SetValue(Need ? Need->Urgency : 0.f);
			Gauge->SetFill(bUrgent ? Style.Ember : Style.Ivory);
		}
		SetShown(FineTitle, Felt.IsEmpty());
		SetText(FineText, Felt.IsEmpty() ? Commas(Fine) : FText::Format(LOCTEXT("AlsoText", "Also: {0}"), Commas(Felt)));
		SetText(LifeNumbers, bNumbers ? Dots({ FText::Format(LOCTEXT("Energy", "energy {0}"), FText::AsPercent(C.Energy / FMath::Max(C.Phenotype.MaxEnergy, 1.f))), FText::Format(LOCTEXT("Health", "health {0}"), FText::AsPercent(C.Health)),
			FText::Format(LOCTEXT("AgeOf", "{0} s old, may live {1} s"), FMath::RoundToInt(C.Age), FMath::RoundToInt(C.Phenotype.Lifespan)),
			C.Ecology.Fever > 0.f ? FText::Format(LOCTEXT("Fever", "fever for {0} s more"), FMath::RoundToInt(C.Ecology.Fever)) : C.Ecology.Immunity > 0.f ? LOCTEXT("Immune", "immune for now") : LOCTEXT("NotIll", "not ill") }) : FText::GetEmpty());
	}
	else
	{
		const FText Death = One.Record != INDEX_NONE ? EvoTell::Death(*Simulation, Life.Causes[One.Record]) : FText::GetEmpty();
		SetText(WantText, FText::Format(LOCTEXT("GoneTitle", "{0} has lived"), EvoNames::Of(Creature)));
		SetText(WhyText, FText::Format(LOCTEXT("GoneWhen", "{0}, in {1}."), EvoTell::Capital(Death.IsEmpty() ? LOCTEXT("NoLonger", "no longer lives") : Death), EvoTell::When(*Simulation, Died, INDEX_NONE)));
		SetText(LifeNumbers, bNumbers ? FText::Format(LOCTEXT("Lived", "lived {0} s"), FMath::RoundToInt(FMath::Max(Died - Born, 0.f))) : FText::GetEmpty());
	}

	// ---- Its photographs, the last ones, in the order of its life
	Shots = UEvoAlbumViewWidget::FindOf(*this, Creature, MaxShots);
	SetShown(ShotsPart, !Shots.IsEmpty());
	UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(this);
	for (int32 I = 0; I < MaxShots; ++I)
	{
		UEvoIdButton* Button = Named<UEvoIdButton>(TEXT("Shot"), I);
		const FEvoPhotoCard* Card = Shots.IsValidIndex(I) ? Album->Find(Shots[I]) : nullptr;
		SetShown(Named<UWidget>(TEXT("ShotBox"), I), Card != nullptr);
		if (!Button || !Card) { continue; }
		Button->Id = Shots[I];
		if (UImage* Picture = Named<UImage>(TEXT("ShotPicture"), I)) { UEvoAlbumViewWidget::Fill(*Picture, Album->GetPicture(Shots[I], false), 314.f / 150.f); }
		SetText(Named<UTextBlock>(TEXT("ShotText"), I), FText::Format(LOCTEXT("ShotWhen", "{0}, {1}"), EvoTell::Capital(UEvoObserveWidget::SayHour(Card->Hour, false)), EvoTell::When(*Simulation, Card->Seconds, Card->Cell)));
	}

	// ---- Without any, those around it now: the closest relatives within a few cells. Once it is gone, those it leaves.
	Near.Reset();
	if (One.Living) { EvoTell::Kin(*Simulation, *One.Living, Near); }
	else { for (const int32 Child : Family.Children) { if (Near.Num() < MaxNear && Simulation->FindCreature(Life.Ids[Child])) { Near.Add(Life.Ids[Child]); } } }
	SetShown(AroundPart, Shots.IsEmpty() && (One.Living || !Near.IsEmpty()));
	SetText(AroundTitle, One.Living ? LOCTEXT("AroundIt", "Close to it now") : LOCTEXT("LeftBehind", "Those it leaves"));
	SetShown(NearPart, !Near.IsEmpty());
	SetShown(NearNone, Near.IsEmpty());
	for (int32 I = 0; I < MaxNear; ++I)
	{
		UWidget* Whole = Named<UWidget>(TEXT("NearBox"), I);
		SetShown(Whole, Near.IsValidIndex(I));
		if (!Whole || !Near.IsValidIndex(I)) { continue; }
		if (UEvoIdButton* Button = Named<UEvoIdButton>(TEXT("Near"), I)) { Button->Id = Near[I]; }
		if (UEvoPortraitDisc* Disc = Named<UEvoPortraitDisc>(TEXT("NearPortrait"), I)) { ShowPortrait(*Disc, *this, Near[I]); }
		SetText(Named<UTextBlock>(TEXT("NearName"), I), EvoNames::Of(Near[I]));
		const int32 Record = Life.Find(Near[I]);
		SetText(Named<UTextBlock>(TEXT("NearRole"), I), Record == Family.Mother ? LOCTEXT("ItsMother", "its mother") : Record == Family.Father ? LOCTEXT("ItsFather", "its father") : Family.Children.Contains(Record) ? LOCTEXT("ItsYoung", "its young") : LOCTEXT("ItsSibling", "its sibling"));
	}

	// ---- The line of its life: what the records know, and how far it may still go
	const float Lifespan = One.bBody ? One.Phenotype.Lifespan : FMath::Max(Died - Born, 1.f), Maturity = One.bBody ? One.Phenotype.MaturityAge : 0.f;
	const float Until = Died >= 0.f ? Died : FMath::Max(Born + Lifespan, Now + 0.04f * Lifespan);
	TArray<FEvoMoment> Moments;
	auto Add = [&Moments](float Time, const FText& Title, const FText& Line, EEvoMoment Look, int32 Weight) { Moments.Add({ Time, Title, Line, Look, INDEX_NONE, Weight }); };
	Add(Born, LOCTEXT("Birth", "Birth"), EvoTell::When(*Simulation, Born, One.Cell), EEvoMoment::Dot, 5);
	if (Maturity > 0.f && Born + Maturity < Until)
	{
		const bool bPassed = Born + Maturity <= (Died >= 0.f ? Died : Now);
		Add(Born + Maturity, LOCTEXT("Grown", "Adult"), bPassed ? FText::Format(LOCTEXT("GrownAt", "at {0} of its life"), FText::AsPercent(Maturity / FMath::Max(Lifespan, 1.f))) : LOCTEXT("GrownSoon", "soon"), bPassed ? EEvoMoment::Dot : EEvoMoment::Open, 3);
	}
	// Its young, one mark per litter.
	TArray<TPair<float, int32>> Litters;
	for (const int32 Child : Family.Children)
	{
		if (!Litters.IsEmpty() && FMath::Abs(Litters.Last().Key - Life.Born[Child]) < 0.05f * Lifespan) { ++Litters.Last().Value; }
		else { Litters.Add({ Life.Born[Child], 1 }); }
	}
	for (const TPair<float, int32>& Litter : Litters) { Add(Litter.Key, FText::Format(LOCTEXT("Litter", "{0} young"), Litter.Value), FText::GetEmpty(), EEvoMoment::Dot, 2); }
	if (One.Living)
	{
		const float Left = 1.f - (Now - Born) / FMath::Max(Lifespan, 1.f);
		const int32 Children = FMath::Max(Family.Children.Num(), One.Living->Offspring);
		Add(Now, LOCTEXT("Today", "Today"), Children > 0 ? FText::Format(LOCTEXT("TodayYoung", "{0} young so far"), Children) : LOCTEXT("TodayNone", "no young yet"), EEvoMoment::Place, 6);
		Add(Until, Left > 0.6f ? LOCTEXT("LeftLong", "A whole life") : Left > 0.35f ? LOCTEXT("LeftHalf", "Half a life") : Left > 0.1f ? LOCTEXT("LeftShort", "A little longer") : LOCTEXT("LeftNone", "Its last moments"), LOCTEXT("LeftIf", "if nothing happens to it"), EEvoMoment::Open, 4);
	}
	else { Add(Died, LOCTEXT("End", "The end"), EvoTell::When(*Simulation, Died, INDEX_NONE), EEvoMoment::Ember, 6); }
	LifeLine->SetSpan(Born, Until, Died >= 0.f ? 0.f : Now);
	LifeLine->SetMoments(MoveTemp(Moments));
	SetShown(TodayDisc, One.Living != nullptr);
	if (One.Living)
	{
		TodayDisc->ShowCreature(Creature);
		FVector2D At;
		if (auto* Frame = Cast<UCanvasPanelSlot>(TodayDisc->Slot); Frame && LifeLine->Locate(Now, At)) { Frame->SetPosition(At); }
	}
}

void UEvoAnimalPageWidget::ReadBody(const FSubject& One)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FEvoSpecies* Species = Simulation->FindSpecies(One.SpeciesId);
	SetText(CompareTitle, FText::Format(LOCTEXT("Against", "Beside the other {0}"), Species ? Species->Name : FText::GetEmpty()));

	// ---- Skills, beside the mean of its species: measured again once a second
	const double Clock = FPlatformTime::Seconds();
	if (Clock - SkillClock > 1.)
	{
		SkillClock = Clock;
		int32 Heat = INDEX_NONE;
		for (int32 F = 0; F < Simulation->GetNumFactors(); ++F) { if (Cast<UEvoTemperatureFactor>(Simulation->GetFactor(F))) { Heat = F; break; } }
		const float Climbs = Simulation->GetConfig()->MinClimbAbility;
		auto Swim = [](const FEvoPhenotype& P) { return P.BaseSpeed * P.Body.SwimGait; };
		// In the trees or in the water: the one this species is made for.
		float MeanClimb = 0.f, MeanFins = 0.f;
		int32 Count = 0;
		for (const FEvoCreature& C : Simulation->GetCreatures()) { if (C.bAlive && C.SpeciesId == One.SpeciesId) { MeanClimb += C.Phenotype.Climbing; MeanFins += C.Phenotype.Fins; ++Count; } }
		const bool bSwims = Count > 0 && MeanFins / Count > 0.2f && MeanClimb / Count < Climbs;
		using FRead = TFunction<float(const FEvoPhenotype&)>;
		const TPair<FText, FRead> Reads[MaxSkills] = {
			{ bSwims ? LOCTEXT("SkillSwim", "Swim") : LOCTEXT("SkillClimb", "Climb"), bSwims ? FRead(Swim) : FRead([](const FEvoPhenotype& P) { return P.Climbing; }) },
			{ LOCTEXT("SkillRun", "Run"), [](const FEvoPhenotype& P) { return P.Speed; } },
			{ LOCTEXT("SkillSee", "See far"), [](const FEvoPhenotype& P) { return P.Perception; } },
			{ LOCTEXT("SkillDefend", "Defend itself"), [](const FEvoPhenotype& P) { return P.Defense; } },
			// From the heat it needs (30 degrees) down to what it stands.
			{ LOCTEXT("SkillCold", "Stand the cold"), [Heat](const FEvoPhenotype& P) { return Heat == INDEX_NONE ? 0.f : FMath::Max(0.f, 30.f - P.Tolerance[Heat].Low); } } };
		Skills.Reset();
		Compared = 0;
		for (const TPair<FText, FRead>& Read : Reads)
		{
			FSkill& Skill = Skills.AddDefaulted_GetRef();
			Skill.Name = Read.Key;
			Skill.Own = Read.Value(One.Phenotype);
			float Sum = 0.f;
			int32 Others = 0;
			for (const FEvoCreature& C : Simulation->GetCreatures())
			{
				if (!C.bAlive) { continue; }
				const float Value = Read.Value(C.Phenotype);
				// The length of the bar: the best of the planet, whatever its species.
				Skill.Most = FMath::Max(Skill.Most, Value);
				if (C.SpeciesId != One.SpeciesId) { continue; }
				Sum += Value;
				++Others;
				Skill.Rank += C.Id != Creature && Value > Skill.Own + 1e-4f;
			}
			Skill.Mean = Others > 0 ? Sum / Others : Skill.Own;
			Skill.Most = FMath::Max3(Skill.Most, Skill.Own, 1e-3f);
			Compared = Others;
		}
	}
	for (int32 I = 0; I < MaxSkills; ++I)
	{
		UTextBlock* Name = Named<UTextBlock>(TEXT("Skill"), I);
		UTextBlock* Word = Named<UTextBlock>(TEXT("SkillWord"), I);
		UEvoTrack* Track = Named<UEvoTrack>(TEXT("SkillTrack"), I);
		if (!Name || !Word || !Track || !Skills.IsValidIndex(I)) { continue; }
		const FSkill& Skill = Skills[I];
		// Against the mean of its own kind, on the scale of the planet: a tenth of the scale is a difference that shows.
		const float Gap = (Skill.Own - Skill.Mean) / FMath::Max(Skill.Mean, 0.12f * Skill.Most);
		const bool bNone = Skill.Own < 0.03f * Skill.Most && Skill.Mean < 0.03f * Skill.Most;
		const bool bPoor = Gap < -0.25f && !bNone;
		SetText(Name, Skill.Name);
		SetText(Word, bNone ? LOCTEXT("SkillNone", "none of them do") : Skill.Rank == 0 && Compared >= 4 && Gap > 0.03f ? LOCTEXT("SkillBest", "the best of all") : Gap > 0.25f ? LOCTEXT("SkillMuch", "much better") : Gap > 0.07f ? LOCTEXT("SkillMore", "a little better")
			: Gap > -0.07f ? LOCTEXT("SkillSame", "like the others") : Gap > -0.25f ? LOCTEXT("SkillLess", "a little worse") : LOCTEXT("SkillPoor", "much worse"));
		Word->SetColorAndOpacity(FSlateColor(bPoor ? Style.Ember : Style.Quiet));
		Track->SetValue(Skill.Own / Skill.Most);
		Track->SetFill(bPoor ? Style.Ember : Style.Ivory);
		Track->SetBefore(Compared > 1 ? Skill.Mean / Skill.Most : -1.f);
	}
	if (bBodyRead) { return; }
	bBodyRead = true;

	// ---- What it has more than the first of its lineage, and what that costs
	const TArray<int32> Line = Simulation->GetSpeciesAncestry(One.SpeciesId);
	const FEvoSpecies* First = Line.IsEmpty() ? Species : Simulation->FindSpecies(Line.Last());
	const TArray<FEvoAsset> Assets = First ? EvoTraitWords::Compare(*Simulation, One.Genome, First->TypeSpecimen.Genome, MaxAssets) : TArray<FEvoAsset>();
	SetShown(AssetNone, Assets.IsEmpty());
	for (int32 I = 0; I < MaxAssets; ++I)
	{
		SetShown(Named<UWidget>(TEXT("Asset"), I), Assets.IsValidIndex(I));
		if (!Assets.IsValidIndex(I)) { continue; }
		SetText(Named<UTextBlock>(TEXT("AssetName"), I), Assets[I].Name);
		SetText(Named<UTextBlock>(TEXT("AssetGain"), I), Assets[I].Gain);
		SetText(Named<UTextBlock>(TEXT("AssetPrice"), I), Assets[I].Price);
	}

	// ---- From whom it has its genes
	const UEvoGenomeConfig* Genome = Simulation->GetGenomeConfig();
	const FEvoGeneOrigins* Origins = One.Living ? &One.Living->Origins : nullptr;
	const bool bKnown = Origins && Origins->bKnown;
	int32 Counts[3] = {};
	for (int32 G = 0; bKnown && G < Genome->NumGenes(); ++G) { ++Counts[Origins->IsMutated(G) ? 2 : Origins->IsFather(G) ? 1 : 0]; }
	SetShown(OriginBars, bKnown);
	SetShown(Named<UWidget>(TEXT("OriginWords")), bKnown);
	SetShown(OriginNone, !bKnown);
	SetText(OriginNone, One.Living && One.Living->ParentId <= 0 ? LOCTEXT("OriginFounder", "Nobody: it was placed on the planet, without parents.") : LOCTEXT("OriginUnknown", "Nobody kept the origin of its genes."));
	SetText(OriginCount, bKnown ? FText::Format(LOCTEXT("OriginCount", "{0} genes"), Genome->NumGenes()) : FText::GetEmpty());
	if (!bKnown) { return; }
	const FText Words[3] = { FText::Format(LOCTEXT("FromMother", "{0} from its mother, {1}"), Counts[0], EvoNames::Of(One.Living->ParentId)), FText::Format(LOCTEXT("FromFather", "{0} from its father, {1}"), Counts[1], EvoNames::Of(One.Living->OtherParentId)),
		Counts[2] > 0 ? FText::Format(LOCTEXT("FromItself", "{0} new"), Counts[2]) : LOCTEXT("FromNothing", "none new") };
	for (int32 I = 0; I < 3; ++I)
	{
		UWidget* Bar = Named<UWidget>(TEXT("OriginBar"), I);
		if (!Bar) { continue; }
		SetShown(Bar, Counts[I] > 0);
		if (UHorizontalBoxSlot* Frame = Cast<UHorizontalBoxSlot>(Bar->Slot)) { FSlateChildSize Size(ESlateSizeRule::Fill); Size.Value = float(FMath::Max(Counts[I], 1)); Frame->SetSize(Size); }
		SetShown(Named<UWidget>(TEXT("OriginSaid"), I), Counts[I] > 0 || I == 2);
		SetText(Named<UTextBlock>(TEXT("OriginText"), I), Words[I]);
	}
}

void UEvoAnimalPageWidget::ReadGenes(const FSubject& One)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoGenomeConfig* Genome = Simulation->GetGenomeConfig();
	const FEvoSpecies* Species = Simulation->FindSpecies(One.SpeciesId);
	const FEvoGeneOrigins* O = One.Living && One.Living->Origins.bKnown ? &One.Living->Origins : nullptr;
	const FEvoPhenotype& P = One.Phenotype;
	SetText(BodyNumbers, Dots({ FText::Format(LOCTEXT("Mass", "mass {0}"), Rounded(P.BodyMass, 2)), FText::Format(LOCTEXT("SpeedOf", "speed {0} cells/s"), Rounded(P.Speed, 2)), FText::Format(LOCTEXT("Burn", "burns {0} per s at rest"), Rounded(P.BaseBurn, 2)),
		FText::Format(LOCTEXT("Reserve", "reserve {0}"), FMath::RoundToInt(P.MaxEnergy)), FText::Format(LOCTEXT("SeesFar", "sees {0} cells away"), P.VisionRings), FText::Format(LOCTEXT("LitterOf", "{0} young per birth"), P.LitterSize),
		FText::Format(LOCTEXT("AdultAt", "adult at {0} s"), FMath::RoundToInt(P.MaturityAge)), FText::Format(LOCTEXT("Defence", "defence {0}"), FText::AsPercent(P.Defense)), FText::Format(LOCTEXT("Resistance", "resistance to illness {0}"), FText::AsPercent(P.Resistance)) }));
	// Its own mutations first, then what sets it apart from its species the most.
	TArray<int32> Order;
	for (int32 G = 0; G < Genome->NumGenes(); ++G) { Order.Add(G); }
	auto Mean = [&](int32 G) { return Species ? Species->GeneMean.Values[G] : One.Genome.Genes[G]; };
	Order.StableSort([&](int32 A, int32 B)
	{
		const bool bA = O && O->IsMutated(A), bB = O && O->IsMutated(B);
		return bA != bB ? bA : FMath::Abs(One.Genome.Genes[A] - Mean(A)) > FMath::Abs(One.Genome.Genes[B] - Mean(B));
	});
	TArray<FText> Names, Values, Means, Froms;
	const FText Mother = LOCTEXT("OfMother", "mother"), Father = LOCTEXT("OfFather", "father"), Own = LOCTEXT("OfItself", "its own"), Unknown = FText::FromString(TEXT("–"));
	for (const int32 G : Order)
	{
		Names.Add(Genome->Genes[G].DisplayName);
		const bool bHidden = Genome->Genes[G].bDiploid && One.Genome.Latent[G] >= 0.f;
		Values.Add(bHidden ? FText::Format(LOCTEXT("ValueHidden", "{0}  (hidden copy {1})"), FText::AsPercent(One.Genome.Genes[G]), FText::AsPercent(One.Genome.Latent[G])) : FText::AsPercent(One.Genome.Genes[G]));
		Means.Add(FText::AsPercent(Mean(G)));
		Froms.Add(!O ? Unknown : O->IsMutated(G) ? Own : O->IsFather(G) ? Father : Mother);
	}
	for (int32 M = 0; M < Genome->NumModules(); ++M)
	{
		Names.Add(Genome->Modules[M].DisplayName);
		Values.Add(FText::Format(LOCTEXT("Level", "level {0}"), One.Genome.GetModule(M)));
		Means.Add(Species && Species->ModuleMean.IsValidIndex(M) ? Rounded(Species->ModuleMean[M], 1) : Unknown);
		Froms.Add(!O ? Unknown : O->IsModuleMutated(M) ? Own : O->IsModuleFather(M) ? Father : Mother);
	}
	SetText(GeneNames, Lines(Names));
	SetText(GeneValues, Lines(Values));
	SetText(GeneMeans, Lines(Means));
	SetText(GeneFrom, Lines(Froms));
}

void UEvoAnimalPageWidget::ReadFamily(const FSubject& One)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FEvoLifeRegistry& Life = Simulation->GetLifeRegistry();
	const FEvoFamily Family = Simulation->GetFamily(Creature);

	// Places of the tree, as on the board: 0 to 3 the grandparents, 4 and 5 the parents, 6 to 9 those born of the same parents, 10 itself, 11 to 15 its young.
	Relatives.Init(INDEX_NONE, MaxRelatives);
	FText Roles[MaxRelatives];
	auto Put = [&](int32 Spot, int32 Record, const FText& Role) { if (Life.Ids.IsValidIndex(Record)) { Relatives[Spot] = Life.Ids[Record]; Roles[Spot] = Role; } };
	Put(4, Family.Mother, LOCTEXT("ItsMother", "its mother"));
	Put(5, Family.Father, LOCTEXT("ItsFather", "its father"));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 Parent = Side ? Family.Father : Family.Mother;
		if (Parent == INDEX_NONE) { continue; }
		Put(Side * 2, Life.Find(Life.Mothers[Parent]), LOCTEXT("ItsGrandmother", "grandparent"));
		Put(Side * 2 + 1, Life.Find(Life.Fathers[Parent]), LOCTEXT("ItsGrandfather", "grandparent"));
	}
	auto LivingFirst = [&Life](TArray<int32> Records) { Records.StableSort([&Life](int32 A, int32 B) { return (Life.Died[A] < 0.f) != (Life.Died[B] < 0.f) ? Life.Died[A] < 0.f : A > B; }); return Records; };
	TArray<int32> Siblings = LivingFirst(Family.Siblings);
	Siblings.Append(LivingFirst(Family.HalfSiblings));
	const TArray<int32> Children = LivingFirst(Family.Children);
	const int32 SiblingSlots[] = { 7, 8, 6, 9 }, ChildSlots[5][5] = { { 13 }, { 12, 14 }, { 12, 13, 14 }, { 11, 12, 14, 15 }, { 11, 12, 13, 14, 15 } };
	// Four of the one and five of the other have a place: the rest come in turn.
	const int32 Groups = FMath::Max3(1, FMath::DivideAndRoundUp(Siblings.Num(), 4), FMath::DivideAndRoundUp(Children.Num(), 5));
	KinGroup %= Groups;
	const int32 FromSibling = FMath::Min(KinGroup, FMath::Max(FMath::DivideAndRoundUp(Siblings.Num(), 4) - 1, 0)) * 4, FromChild = FMath::Min(KinGroup, FMath::Max(FMath::DivideAndRoundUp(Children.Num(), 5) - 1, 0)) * 5;
	const int32 Brood = FMath::Min(Siblings.Num() - FromSibling, 4), Young = FMath::Min(Children.Num() - FromChild, 5);
	for (int32 I = 0; I < Brood; ++I) { const int32 Kin = Siblings[FromSibling + I]; Put(SiblingSlots[I], Kin, Family.Siblings.Contains(Kin) ? LOCTEXT("ItsSibling", "its sibling") : LOCTEXT("ItsHalf", "its half sibling")); }
	for (int32 I = 0; I < Young; ++I) { Put(ChildSlots[Young - 1][I], Children[FromChild + I], LOCTEXT("ItsYoung", "its young")); }
	Relatives[10] = Creature;
	const int32 Others = Siblings.Num() - Brood + Children.Num() - Young;
	SetShown(OthersButton, Others > 0);
	SetText(OthersText, FText::Format(LOCTEXT("SeeOthers", "See the {0} {0}|plural(one=other,other=others)"), Others));

	for (int32 I = 0; I < MaxRelatives; ++I)
	{
		UWidget* Whole = Named<UWidget>(TEXT("KinBox"), I);
		SetShown(Whole, Relatives[I] != INDEX_NONE);
		if (!Whole || Relatives[I] == INDEX_NONE) { continue; }
		const int32 Record = Life.Find(Relatives[I]);
		const bool bGone = Record != INDEX_NONE && Life.Died[Record] >= 0.f;
		if (UEvoIdButton* Button = Named<UEvoIdButton>(TEXT("Kin"), I)) { Button->Id = I == 10 ? INDEX_NONE : Relatives[I]; }
		if (UEvoPortraitDisc* Disc = Named<UEvoPortraitDisc>(TEXT("KinPortrait"), I)) { ShowPortrait(*Disc, *this, Relatives[I]); Disc->SetChosen(I == 10); }
		if (UTextBlock* Name = Named<UTextBlock>(TEXT("KinName"), I)) { SetText(Name, EvoNames::Of(Relatives[I])); Name->SetColorAndOpacity(FSlateColor(bGone ? Style.Quiet : Style.Ivory)); }
		UTextBlock* Role = Named<UTextBlock>(TEXT("KinRole"), I);
		if (!Role) { continue; }
		FText Line = Roles[I];
		// Of another species: the parents of the first ones of a new species.
		const FEvoSpecies* Kind = Record != INDEX_NONE && Life.Species[Record] != One.SpeciesId ? Simulation->FindSpecies(Life.Species[Record]) : nullptr;
		if (Kind) { Line = FText::Format(LOCTEXT("RoleOther", "{0}, {1}"), Line, Kind->Name); }
		const FText Death = bGone ? EvoTell::Death(*Simulation, Life.Causes[Record]) : FText::GetEmpty();
		if (I < 4 || (I == 10 && bGone)) { Line = !bGone ? LOCTEXT("StillAlive", "still alive") : Death.IsEmpty() ? LOCTEXT("NoLonger", "no longer lives") : Death; }
		else if (I == 10 && One.Living) { Line = EvoTell::Stage(*One.Living); }
		else if (bGone) { Line = FText::Format(LOCTEXT("RoleGone", "{0} †"), Line); }
		SetText(Role, Line);
	}

	// ---- The links, from one place to the next: those of the tree of the builder (EvoGlassBuilder), in the pixels of this tab
	TArray<FEvoAimLine> Links;
	const FLinearColor Colour = UEvoUIStyle::WithAlpha(Style.Ivory, 0.42f);
	auto Link = [&Links, &Colour](TArray<FVector2f> Points) { FEvoAimLine& L = Links.AddDefaulted_GetRef(); L.Points = MoveTemp(Points); L.Colour = Colour; L.Thickness = 1.5f; };
	auto Middle = [this](int32 Spot)
	{
		const UWidget* Whole = Named<UWidget>(TEXT("KinBox"), Spot);
		const auto* Frame = Whole ? Cast<UCanvasPanelSlot>(Whole->Slot) : nullptr;
		const auto* Disc = Named<UEvoPortraitDisc>(TEXT("KinPortrait"), Spot);
		// Centred on its place, its portrait at the top.
		return Frame && Disc ? FVector2f(Frame->GetPosition()) + FVector2f(0.f, Disc->Diameter * 0.5f) : FVector2f::ZeroVector;
	};
	auto Radius = [this](int32 Spot) { const auto* Disc = Named<UEvoPortraitDisc>(TEXT("KinPortrait"), Spot); return Disc ? Disc->Diameter * 0.5f + 3.f : 0.f; };
	auto Has = [this](int32 Spot) { return Relatives[Spot] != INDEX_NONE; };
	auto Couple = [&](int32 A, int32 B, const FVector2f& Child, float Rad)
	{
		// The two joined, and down to the child from the middle.
		if (!Has(A) && !Has(B)) { return; }
		const FVector2f From = Middle(A), To = Middle(B);
		const float X = Child.X;
		if (Has(A)) { Link({ From + FVector2f(Radius(A), 0.f), FVector2f(X, From.Y) }); }
		if (Has(B)) { Link({ To - FVector2f(Radius(B), 0.f), FVector2f(X, To.Y) }); }
		Link({ FVector2f(X, From.Y), Child - FVector2f(0.f, Rad) });
	};
	if (Has(4)) { Couple(0, 1, Middle(4), Radius(4)); }
	if (Has(5)) { Couple(2, 3, Middle(5), Radius(5)); }
	Couple(4, 5, Middle(10), Radius(10));
	const float Beam = Middle(10).Y - Radius(10) - 26.f;
	for (const int32 Spot : { 6, 7, 8, 9 })
	{
		if (!Has(Spot) || (!Has(4) && !Has(5))) { continue; }
		const FVector2f At = Middle(Spot);
		Link({ FVector2f(Middle(10).X, Beam), FVector2f(At.X, Beam), At - FVector2f(0.f, Radius(Spot)) });
	}
	const FVector2f Me = Middle(10);
	const float Rail = Middle(13).Y - Radius(13) - 24.f;
	if (Young > 0) { Link({ FVector2f(Me.X, Rail - 34.f), FVector2f(Me.X, Rail) }); }
	for (int32 Spot = 11; Spot <= 15; ++Spot)
	{
		if (Has(Spot)) { const FVector2f At = Middle(Spot); Link({ FVector2f(Me.X, Rail), FVector2f(At.X, Rail), At - FVector2f(0.f, Radius(Spot)) }); }
	}
	FamilyLinks->SetLines(MoveTemp(Links));

	const int32 Born = FMath::Max(Family.Children.Num(), One.Living ? One.Living->Offspring : 0);
	TArray<FText> Told;
	if (Family.Siblings.Num() > 0) { Told.Add(FText::Format(LOCTEXT("CountSiblings", "{0} {0}|plural(one=sibling,other=siblings)"), Family.Siblings.Num())); }
	if (Family.HalfSiblings.Num() > 0) { Told.Add(FText::Format(LOCTEXT("CountHalf", "{0} half {0}|plural(one=sibling,other=siblings)"), Family.HalfSiblings.Num())); }
	if (Born > 0) { Told.Add(FText::Format(LOCTEXT("CountYoung", "{0} young"), Born)); }
	if (Family.Grandchildren > 0) { Told.Add(FText::Format(LOCTEXT("CountGrand", "{0} grandchildren"), Family.Grandchildren)); }
	if (Family.LivingDescendants > 0) { Told.Add(FText::Format(LOCTEXT("CountAlive", "{0} {0}|plural(one=descendant,other=descendants) alive"), Family.LivingDescendants)); }
	const bool bFounder = One.Record != INDEX_NONE && Life.Mothers[One.Record] <= 0;
	SetText(FamilyText, bFounder && Told.IsEmpty() ? LOCTEXT("FamilyFounder", "Placed on the planet, without parents, and no young yet.") : bFounder ? FText::Format(LOCTEXT("FamilyFounderAnd", "Placed on the planet, without parents. {0}."), Commas(Told))
		: Told.IsEmpty() ? LOCTEXT("FamilyAlone", "Neither sibling nor young.") : FText::Format(LOCTEXT("FamilyAll", "{0}."), EvoTell::Capital(Commas(Told))));
}

void UEvoAnimalPageWidget::ReadPlaces(const FSubject& One)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();

	// ---- What it stands, on the scale of each factor, and where it is now
	int32 Shown = 0;
	const TArray<FEvoFactorFit> Fits = Simulation->GetFactorFit(One.Phenotype, One.Cell != INDEX_NONE ? One.Cell : 0);
	for (const FEvoFactorFit& Fit : Fits)
	{
		const UEvoEnvironmentFactor* Factor = Simulation->GetFactor(Fit.Factor);
		UEvoTrack* Track = Named<UEvoTrack>(TEXT("FactorTrack"), Shown);
		if (!Factor || !Track || Shown >= MaxFactors) { continue; }
		const float Min = Factor->HeatmapRamp.Min, Max = FMath::Max(Factor->HeatmapRamp.Max, Min + KINDA_SMALL_NUMBER);
		auto Place = [Min, Max](float Value) { return FMath::Clamp((Value - Min) / (Max - Min), 0.f, 1.f); };
		const EEvoReadingScale Scale = Factor->IsA<UEvoTemperatureFactor>() ? EEvoReadingScale::Heat : Factor->IsA<UEvoHumidityFactor>() ? EEvoReadingScale::Moisture : Factor->IsA<UEvoAltitudeFactor>() ? EEvoReadingScale::Relief : EEvoReadingScale::Growth;
		if (Track->Scale != Style.GetScale(Scale)) { Track->SetScale(Style.GetScale(Scale)); }
		Track->SetRange(Fit.bHasLow ? Place(Fit.Low) : 0.f, Fit.bHasHigh ? Place(Fit.High) : 1.f);
		SetText(Named<UTextBlock>(TEXT("Factor"), Shown), Factor->DisplayName);
		UTextBlock* Value = Named<UTextBlock>(TEXT("FactorValue"), Shown);
		const bool bHere = One.Living != nullptr;
		const FText Range = Fit.bHasLow && Fit.bHasHigh ? FText::Format(LOCTEXT("RangeBoth", "{0} to {1}"), Factor->FormatValue(Fit.Low), Factor->FormatValue(Fit.High)) : Fit.bHasLow ? FText::Format(LOCTEXT("RangeLow", "above {0}"), Factor->FormatValue(Fit.Low)) : FText::Format(LOCTEXT("RangeHigh", "below {0}"), Factor->FormatValue(Fit.High));
		if (Value)
		{
			SetText(Value, bHere ? Factor->FormatValue(Fit.Value) : Range);
			Value->SetColorAndOpacity(FSlateColor(bHere && Fit.Stress > 0.f ? Style.Ember : Style.Ivory));
		}
		UTextBlock* Word = Named<UTextBlock>(TEXT("FactorWord"), Shown);
		if (Word)
		{
			const FText Verdict = !bHere ? FText::GetEmpty() : Fit.Stress <= 0.f ? LOCTEXT("FitGood", "suits it") : Fit.Damage > 0.004f ? LOCTEXT("FitHarm", "harms it") : LOCTEXT("FitCosts", "costs it energy");
			SetText(Word, !bNumbers ? Verdict : bHere && Fit.Burn > 0.f ? FText::Format(LOCTEXT("FitNumbers", "{0} · {1} energy/s"), Range, Rounded(Fit.Burn, 2)) : Range);
			Word->SetColorAndOpacity(FSlateColor(bHere && Fit.Stress > 0.f ? Style.Ember : Style.Quiet));
		}
		UEvoPortraitDisc* Disc = Named<UEvoPortraitDisc>(TEXT("FactorDisc"), Shown);
		SetShown(Disc, bHere);
		if (Disc && bHere)
		{
			Disc->ShowCreature(Creature);
			const float Width = float(Track->GetCachedGeometry().GetLocalSize().X);
			if (auto* Frame = Cast<UCanvasPanelSlot>(Disc->Slot); Frame && Width > 1.f) { Frame->SetPosition(FVector2D(Cast<UCanvasPanelSlot>(Track->Slot)->GetPosition().X + Place(Fit.Value) * Width, Frame->GetPosition().Y)); }
		}
		++Shown;
	}
	for (int32 I = Shown; I < MaxFactors; ++I) { SetShown(Named<UWidget>(TEXT("FactorRow"), I), false); }

	// ---- The lands, counted once: the kindest first
	if (Lands.IsEmpty())
	{
		Lands.SetNum(EvoBiomeCount);
		NextCell = 0;
		CountedBody = One.Phenotype;
		CountedArchetype = One.Archetype;
		bCounting = true;
	}
	TArray<int32> Order;
	for (int32 Land = 1; Land < EvoBiomeCount; ++Land) { if (Lands[Land].Cells >= 3) { Order.Add(Land); } }
	auto Share = [this](int32 Land) { return float(Lands[Land].Good) / FMath::Max(Lands[Land].Cells, 1); };
	Order.StableSort([&](int32 A, int32 B) { return Share(A) > Share(B); });
	const int32 Home = One.Living ? Simulation->GetBiomes()[One.Cell] : INDEX_NONE;
	for (int32 I = 0; I < MaxLands; ++I)
	{
		SetShown(Named<UWidget>(TEXT("Land"), I), !bCounting && Order.IsValidIndex(I));
		if (bCounting || !Order.IsValidIndex(I)) { continue; }
		const int32 Land = Order[I];
		const float Good = Share(Land);
		const bool bHard = Good < 0.25f;
		SetText(Named<UTextBlock>(TEXT("LandName"), I), Simulation->GetBiomeSet()->GetBiomeName(static_cast<EEvoBiome>(Land)));
		if (UEvoTrack* Gauge = Named<UEvoTrack>(TEXT("LandGauge"), I)) { Gauge->SetValue(Good); Gauge->SetFill(bHard ? Style.Ember : Style.Ivory); }
		if (UTextBlock* Word = Named<UTextBlock>(TEXT("LandWord"), I))
		{
			const FText Says = Good > 0.85f ? LOCTEXT("LandGreat", "at ease") : Good > 0.6f ? LOCTEXT("LandGood", "fine") : Good > 0.4f ? LOCTEXT("LandSome", "possible") : Good > 0.25f ? LOCTEXT("LandHard", "hard") : Good > 0.04f ? LOCTEXT("LandVery", "very hard") : LOCTEXT("LandNone", "no");
			SetText(Word, bNumbers ? FText::Format(LOCTEXT("LandNumbers", "{0}, {1}/s"), FText::AsPercent(Good), Rounded(Lands[Land].Balance / Lands[Land].Cells, 1)) : Land == Home && Good > 0.4f ? LOCTEXT("LandHome", "lives there") : Says);
			Word->SetColorAndOpacity(FSlateColor(bHard ? Style.Ember : Style.Quiet));
		}
	}
	SetText(LandHelp, bCounting ? LOCTEXT("LandCounting", "Looking around the planet…") : LOCTEXT("LandHelp", "Where grazing alone would keep it alive"));

	// ---- What feeds it, the most energy first
	struct FMeal { int32 Food; float Value; };
	TArray<FMeal> Meals;
	for (int32 F = 0; F < Simulation->GetNumFoods(); ++F) { const float Value = Simulation->GetFoodValue(One.Phenotype, One.Archetype, F); if (Value > 0.02f) { Meals.Add({ F, Value }); } }
	Meals.StableSort([](const FMeal& A, const FMeal& B) { return A.Value > B.Value; });
	SetShown(FoodNone, Meals.IsEmpty());
	TArray<FText> Rest;
	for (int32 I = MaxFoods; I < Meals.Num(); ++I) { const FText Name = EvoTell::Small(Simulation->GetFood(Meals[I].Food)->DisplayName); Rest.Add(bNumbers ? FText::Format(LOCTEXT("FoodRest", "{0} ×{1}"), Name, Rounded(Meals[I].Value, 2)) : Name); }
	SetText(FoodMore, Rest.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("FoodMore", "And less well: {0}"), Commas(Rest)));
	for (int32 I = 0; I < MaxFoods; ++I)
	{
		SetShown(Named<UWidget>(TEXT("Food"), I), Meals.IsValidIndex(I));
		if (!Meals.IsValidIndex(I)) { continue; }
		const UEvoFoodResource* Food = Simulation->GetFood(Meals[I].Food);
		// Against what this body burns at rest while it eats.
		const float Pays = Meals[I].Value * One.Phenotype.EatRate / FMath::Max(One.Phenotype.BaseBurn, 0.01f);
		SetText(Named<UTextBlock>(TEXT("FoodName"), I), Food->DisplayName);
		SetText(Named<UTextBlock>(TEXT("FoodWord"), I), bNumbers ? FText::Format(LOCTEXT("FoodNumbers", "×{0}"), Rounded(Meals[I].Value, 2)) : Pays > 3.f ? LOCTEXT("FoodGreat", "fills it up") : Pays > 1.6f ? LOCTEXT("FoodEnough", "is enough") : LOCTEXT("FoodLittle", "barely enough"));
		if (UImage* Sign = Named<UImage>(TEXT("FoodSign"), I)) { if (UTexture2D* Picture = EvoTell::FindSign(Food->Id); Picture && Sign->GetBrush().GetResourceObject() != Picture) { Sign->SetBrushResourceObject(Picture); } }
	}
}

// ------------------------------------------------------------------------------------------------ Along the frames

void UEvoAnimalPageWidget::CountLands()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld()) { return; }
	// A third of the planet, a few cells at a time: the sheet opens at once.
	for (int32 Done = 0; Done < 48 && NextCell < Simulation->GetNumCells(); ++Done, NextCell += 3)
	{
		const FEvoHabitatPerformance P = Simulation->EvaluatePerformance(CountedBody, CountedArchetype, NextCell);
		FLand& Land = Lands[static_cast<int32>(P.Biome)];
		++Land.Cells;
		Land.Good += P.bViable;
		Land.Balance += P.EnergyBalance;
	}
	bCounting = NextCell < Simulation->GetNumCells();
}

void UEvoAnimalPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!IsOpen()) { return; }
	if (bCounting) { CountLands(); }
	// On a narrow screen the animal gives way to the panel.
	const float Width = float(Geometry.GetLocalSize().X);
	if (Width > 1.f && Width != LastWidth)
	{
		LastWidth = Width;
		const float Room = FMath::Min(GetRoom(Geometry, 1060.f, 80.f), 800.f);
		PlaceFigure(*Figure, Room, 800.f, 728.f, 92.f);
		// Its name in the same column.
		const float Left = Room > 600.f ? 80.f : 32.f;
		if (USizeBox* Column = Named<USizeBox>(TEXT("LeftColumn")))
		{
			Column->SetWidthOverride(Room - Left - 8.f);
			if (auto* Frame = Cast<UCanvasPanelSlot>(Column->Slot)) { Frame->SetPosition(FVector2D(Left, Frame->GetPosition().Y)); }
		}
	}
}

void UEvoAnimalPageWidget::HandleShot(int32 Number)
{
	const AEvoPlayerController* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowPhotos(Number); }
}

void UEvoAnimalPageWidget::HandleFollow()
{
	AEvoPlayerController* Controller = GetEvoController();
	if (!Controller) { return; }
	if (Controller->GetFollowedCreature() == Creature) { Controller->StopFollowing(); RefreshNow(); return; }
	// Back to the world, beside it.
	Close();
	Controller->FollowCreature(Creature);
}

void UEvoAnimalPageWidget::HandleSpecies()
{
	FSubject One;
	AEvoPlayerController* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget() && ReadSubject(One)) { Controller->GetHUDWidget()->ShowSpecies(One.SpeciesId); }
}

#undef LOCTEXT_NAMESPACE
