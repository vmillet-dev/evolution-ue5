// Evolution — the collection.

#include "UI/EvoCollectionViewWidget.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoAlbumViewWidget.h"
#include "UI/EvoChronicleTell.h"
#include "UI/EvoFaceSubsystem.h"
#include "UI/EvoFigure.h"
#include "UI/EvoGameTell.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoSpeciesTell.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoCollection"

namespace EvoCollectionLayout
{
	/** Cases: from the left, from the top, from one row to the next; what the panel on the right and the margins take. */
	constexpr float CaseLeft = 40.f, CaseTop = 128.f, CaseWide = 262.f, CaseStep = 274.f, RowStep = 424.f, Taken = 550.f;
	/** Discs of the firsts, inside the panel. */
	constexpr float DiscLeft = 32.f, DiscTop = 570.f, DiscSize = 44.f, DiscStep = 54.f, DiscRow = 52.f;
	constexpr int32 DiscsPerRow = 7;
}

void UEvoCollectionViewWidget::NativeConstruct()
{
	using namespace EvoCollectionLayout;
	FollowParent();
	BeforeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBefore);
	AfterButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleAfter);
	FSlateBrush Light;
	Light.SetResourceObject(UEvoPageWidget::MakeGlow(UEvoUIStyle::Get().Glacier, 0.22f, 0.02f));
	for (int32 I = 0; I < MaxCases; ++I)
	{
		if (auto* One = Named<UEvoIdButton>(TEXT("Case"), I)) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleCase); }
		if (auto* Glow = Named<UImage>(TEXT("CaseLight"), I)) { Glow->SetBrush(Light); }
	}
	for (int32 I = 0; I < MaxHeroes; ++I) { if (auto* One = Named<UEvoIdButton>(TEXT("Hero"), I)) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleHero); } }
	for (int32 I = 0; I < MaxFirsts; ++I) { if (auto* One = Named<UEvoIdButton>(TEXT("First"), I)) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleFirst); } }
	if (auto* Here = Named<UButton>(TEXT("WhereButton"), 0)) { Here->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleHere); }
	if (auto* All = Named<UButton>(TEXT("WhereButton"), 1)) { All->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleAll); }
	if (auto* Photos = Named<UButton>(TEXT("WhereButton"), 2)) { Photos->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePhotos); }
	PlaceCases();
	Super::NativeConstruct();
}

void UEvoCollectionViewWidget::OnEntered()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (Simulation && Simulation->GetSetup().GameId != Game) { Game = Simulation->GetSetup().GameId; Turned = 0; bAll = false; }
}

void UEvoCollectionViewWidget::ShowPhotos(int32 Number)
{
	bAll = false;
	bPhotos = true;
	AlbumView->Show(Number, true);
}

bool UEvoCollectionViewWidget::GoBack() { return bPhotos && AlbumView->GoBack(); }
void UEvoCollectionViewWidget::OnLeft() { AlbumView->OnLeft(); }

void UEvoCollectionViewWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	const float Width = float(Geometry.GetLocalSize().X);
	if (Width <= 1.f || Width == LastWidth) { return; }
	LastWidth = Width;
	const int32 Fits = FMath::Clamp(FMath::FloorToInt((Width - EvoCollectionLayout::Taken + 2.f) / EvoCollectionLayout::CaseStep), 2, MaxCases / 2), Before = Columns;
	// The same first case at the top left, whatever the width.
	if (Fits != Columns) { Turned = Turned * Columns / Fits; Columns = Fits; }
	PlaceCases();
	if (Before != Columns) { RefreshNow(); }
}

void UEvoCollectionViewWidget::PlaceCases()
{
	using namespace EvoCollectionLayout;
	const float Step = LastWidth > 1.f ? (LastWidth - Taken) / Columns : CaseStep;
	for (int32 I = 0; I < MaxCases; ++I)
	{
		const UWidget* Box = Named<UWidget>(TEXT("CaseBox"), I);
		if (auto* Place = Box ? Cast<UCanvasPanelSlot>(Box->Slot) : nullptr) { Place->SetPosition(FVector2D(CaseLeft + Step * (I % Columns), CaseTop + RowStep * (I / Columns))); }
	}
	if (auto* Place = Cast<UCanvasPanelSlot>(Pager->Slot)) { Place->SetPosition(FVector2D(CaseLeft + Step * (Columns - 1) + CaseWide, Place->GetPosition().Y)); }
}

void UEvoCollectionViewWidget::RunAction(FName Command, int32 Value)
{
	if (Command == TEXT("Where")) { bAll = Value == 1; bPhotos = Value == 2; Turned = 0; AlbumView->Show(0); RefreshNow(); return; }
	if (bPhotos) { AlbumView->RunAction(Command, Value); RefreshNow(); return; }
	if (Command == TEXT("Turn")) { Turned = FMath::Clamp(Turned + Value, 0, GetNumPages() - 1); RefreshNow(); return; }
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	AEvoPlayerController* Controller = GetEvoController();
	UEvoHUDWidget* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
	if (!Hud || !Simulation) { return; }
	if (Command == TEXT("Species") && Cases.IsValidIndex(Value) && Cases[Value].Elsewhere != INDEX_NONE) { Controller->OpenPlanets(Elsewhere[Cases[Value].Elsewhere].Planet); }
	else if (Command == TEXT("Hero") && bAll) { if (PlanetRows.IsValidIndex(Value)) { Controller->OpenPlanets(PlanetRows[Value]); } }
	else if (Command == TEXT("Species") && Cases.IsValidIndex(Value)) { Hud->ShowSpecies(Cases[Value].Species); }
	else if (Command == TEXT("Hero") && Heroes.IsValidIndex(Value))
	{
		// The records of the individuals are bounded: an animal of long ago may only be known by its species.
		const FEvoHero Hero = Heroes[Value];
		if (Hero.bAlive || Simulation->GetLifeRegistry().Find(Hero.CreatureId) != INDEX_NONE) { Hud->ShowAnimal(Hero.CreatureId); } else { Hud->ShowSpecies(Hero.SpeciesId); }
	}
	else if (Command == TEXT("First") && Firsts.IsValidIndex(Value) && Firsts[Value].HasCome()) { Hud->ShowBook(EEvoBookPage::Chronicle, Firsts[Value].EventId); }
}

FText UEvoCollectionViewWidget::GetSummary() const
{
	if (bPhotos) { return AlbumView->GetSummary(); }
	int32 Come = 0;
	for (int32 I = 0; I < Firsts.Num(); ++I) { Come += HasSeen(I); }
	return FText::Format(LOCTEXT("Summary", "{0} {0}|plural(one=species,other=species), {1} of {2} firsts"), SpeciesHere.Num() + Elsewhere.Num(), Come, Firsts.Num());
}

void UEvoCollectionViewWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld()) { return; }
	const int32 Chosen = bPhotos ? 2 : bAll ? 1 : 0;
	for (int32 I = 0; I < 3; ++I)
	{
		if (UTextBlock* Word = Named<UTextBlock>(TEXT("WhereText"), I)) { Word->SetColorAndOpacity(FSlateColor(I == Chosen ? UEvoUIStyle::Get().Ivory : UEvoUIStyle::Get().Quiet)); }
		if (UWidget* Mark = Named<UWidget>(TEXT("WhereMark"), I)) { Mark->SetVisibility(I == Chosen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
	}
	SetShown(CasesPart, !bPhotos);
	SetShown(AlbumView, bPhotos);
	SetShown(WherePart, !bPhotos || AlbumView->GetShown() == 0);
	if (bPhotos) { AlbumView->RefreshNow(); return; }
	SpeciesHere = EvoCollectionTell::Species(this, *Simulation);
	Heroes = EvoCollectionTell::Heroes(*Simulation);
	Firsts = EvoCollectionTell::Firsts(*Simulation);
	Elsewhere.Reset();
	SeenElsewhere.Reset();
	PlanetRows.Reset();
	if (bAll) { ReadElsewhere(); }
	SetText(SideTitle, bAll ? LOCTEXT("MyPlanets", "My planets") : LOCTEXT("Heroes", "The heroes"));
	ShowCases(*Simulation);
	if (bAll) { ShowPlanets(); } else { ShowHeroes(*Simulation); }
	for (int32 I = 0; I < MaxHeroes; ++I)
	{
		SetShown(Named<UWidget>(TEXT("PlanetGlobe"), I), bAll);
		SetShown(Named<UWidget>(TEXT("HeroPortrait"), I), !bAll);
	}
	ShowFirsts(*Simulation);
}

void UEvoCollectionViewWidget::ReadElsewhere()
{
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	UEvoFaceSubsystem* Faces = UEvoFaceSubsystem::Get(this);
	if (!Planets || !Faces) { return; }
	// Here, the living alone: those who are gone have their case in the collection of this planet.
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	SpeciesHere.RemoveAll([this, Simulation](int32 Id) { const FEvoSpecies* S = Simulation->FindSpecies(Id); return !S || EvoCollectionTell::Alive(this, *S) == 0; });
	for (const FEvoPlanetEntry* Entry : Planets->GetPlanets())
	{
		PlanetRows.Add(Entry->Id);
		if (Entry == Planets->GetCurrent()) { continue; }
		const int32 Number = Entry->GetNewest()->Number;
		const FText Place = UEvoPlanetsPageWidget::NameOf(*Planets, *Entry);
		for (int32 I = 0; I < Faces->GetAnimals(Entry->Id, Number).Num(); ++I) { Elsewhere.Add({ Entry->Id, Number, I, Place }); }
		if (const TSharedPtr<const FEvoPlanetFace> Face = Faces->GetFace(Entry->Id, Number))
		{
			for (int32 I = 0; I < Firsts.Num(); ++I) { if (Firsts[I].What && Face->Firsts.Contains(Firsts[I].What->Id)) { SeenElsewhere.FindOrAdd(I, Place); } }
		}
	}
}

void UEvoCollectionViewWidget::ShowPlanets()
{
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	UEvoFaceSubsystem* Faces = UEvoFaceSubsystem::Get(this);
	for (int32 I = 0; I < MaxHeroes; ++I)
	{
		const FEvoPlanetEntry* Entry = PlanetRows.IsValidIndex(I) ? Planets->Find(PlanetRows[I]) : nullptr;
		SetShown(Named<UWidget>(TEXT("HeroBox"), I), Entry != nullptr);
		if (!Entry) { continue; }
		if (UEvoGlobeDisc* Globe = Named<UEvoGlobeDisc>(TEXT("PlanetGlobe"), I)) { Globe->SetMap(Faces->GetGlobe(Entry->Id, Entry->GetNewest()->Number)); Globe->SetView(float(Entry->Id % 360u), 14.f); }
		SetText(Named<UTextBlock>(TEXT("HeroName"), I), UEvoPlanetsPageWidget::NameOf(*Planets, *Entry));
		SetText(Named<UTextBlock>(TEXT("HeroLine"), I), EvoTell::Capital(UEvoPlanetsPageWidget::AgeOf(*Entry)));
	}
}

void UEvoCollectionViewWidget::ShowCases(const UEvoSimulationSubsystem& Simulation)
{
	const int32 PerPage = 2 * Columns, Pages = GetNumPages();
	Turned = FMath::Clamp(Turned, 0, Pages - 1);
	Cases.Reset();
	for (int32 I = Turned * PerPage; I < FMath::Min((Turned + 1) * PerPage, SpeciesHere.Num() + Elsewhere.Num()); ++I)
	{
		FCase& Case = Cases.AddDefaulted_GetRef();
		if (I < SpeciesHere.Num()) { Case.Species = SpeciesHere[I]; } else { Case.Elsewhere = I - SpeciesHere.Num(); }
	}
	// What is left stands for what has not come yet.
	for (int32 I = 0; I < Firsts.Num() && Cases.Num() < PerPage; ++I) { if (!HasSeen(I) && !Firsts[I].What->Hint.IsEmpty()) { Cases.Add({ INDEX_NONE, I }); } }
	UEvoFaceSubsystem* Faces = UEvoFaceSubsystem::Get(this);
	const FText Here = bAll ? EvoGameTell::PlanetName(Simulation) : FText::GetEmpty();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	for (int32 I = 0; I < MaxCases; ++I)
	{
		SetShown(Named<UWidget>(TEXT("CaseBox"), I), Cases.IsValidIndex(I));
		if (!Cases.IsValidIndex(I)) { continue; }
		const FEvoSpecies* S = Simulation.FindSpecies(Cases[I].Species);
		const FElsewhere* Far = Elsewhere.IsValidIndex(Cases[I].Elsewhere) ? &Elsewhere[Cases[I].Elsewhere] : nullptr;
		const FEvoFaceForm* Away = Far && Faces && Faces->GetAnimals(Far->Planet, Far->Number).IsValidIndex(Far->Animal) ? &Faces->GetAnimals(Far->Planet, Far->Number)[Far->Animal] : nullptr;
		const FEvoFirstDefinition* Waiting = S || Far ? nullptr : Firsts[Cases[I].First].What;
		if (UWidget* Button = Named<UWidget>(TEXT("Case"), I)) { Button->SetVisibility(S || Far ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible); }
		if (UEvoFigure* Figure = Named<UEvoFigure>(TEXT("CaseFigure"), I))
		{
			SetShown(Figure, S || Away);
			if (Away) { Figure->SetGone(false); Figure->ShowForm(Away->Form); }
			const bool bGone = S && EvoCollectionTell::Alive(this, *S) == 0;
			if (S) { Figure->SetGone(bGone); if (bGone) { Figure->ShowForm(EvoSpeciesTell::LastBody(*S)); } else { Figure->ShowSpecies(S->Id); } }
		}
		if (UImage* Sign = Named<UImage>(TEXT("CaseSign"), I))
		{
			SetShown(Sign, Waiting != nullptr);
			if (Waiting) { Sign->SetBrushResourceObject(Style.FindSign(Waiting->Sign)); }
		}
		SetText(Named<UTextBlock>(TEXT("CaseName"), I), S ? S->Name : Away ? Away->Species : FText::GetEmpty());
		SetText(Named<UTextBlock>(TEXT("CaseLine"), I), S && !bAll ? EvoCollectionTell::Life(this, *S) : S ? FText::Format(LOCTEXT("AliveThere", "{0} on {1}"), EvoCollectionTell::Alive(this, *S), Here)
			: Away ? FText::Format(LOCTEXT("AliveThere", "{0} on {1}"), Away->Living, Far->Place) : FText::GetEmpty());
		SetText(Named<UTextBlock>(TEXT("CaseHint"), I), Waiting ? Waiting->Hint : FText::GetEmpty());
	}
	SetShown(Pager, Pages > 1);
	SetText(PageText, FText::Format(LOCTEXT("PageOf", "{0} of {1}"), Turned + 1, Pages));
	BeforeButton->SetIsEnabled(Turned > 0);
	AfterButton->SetIsEnabled(Turned < Pages - 1);
}

void UEvoCollectionViewWidget::ShowHeroes(const UEvoSimulationSubsystem& Simulation)
{
	for (int32 I = 0; I < MaxHeroes; ++I)
	{
		SetShown(Named<UWidget>(TEXT("HeroBox"), I), Heroes.IsValidIndex(I));
		if (!Heroes.IsValidIndex(I)) { continue; }
		const FEvoHero& Hero = Heroes[I];
		if (UEvoPortraitDisc* Disc = Named<UEvoPortraitDisc>(TEXT("HeroPortrait"), I))
		{
			Disc->SetGone(!Hero.bAlive);
			if (Hero.bAlive) { Disc->ShowCreature(Hero.CreatureId); } else { Disc->ShowForm(FEvoForm(Hero.Archetype, Hero.Genome)); }
		}
		SetText(Named<UTextBlock>(TEXT("HeroName"), I), Hero.Name);
		SetText(Named<UTextBlock>(TEXT("HeroLine"), I), Hero.Line);
	}
}

void UEvoCollectionViewWidget::ShowFirsts(const UEvoSimulationSubsystem& Simulation)
{
	using namespace EvoCollectionLayout;
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	TArray<FEvoAimLine> Dashed;
	int32 Come = 0;
	for (int32 I = 0; I < MaxFirsts; ++I)
	{
		SetShown(Named<UWidget>(TEXT("FirstBox"), I), Firsts.IsValidIndex(I));
		if (!Firsts.IsValidIndex(I)) { continue; }
		const bool bCome = HasSeen(I);
		Come += bCome;
		if (UImage* Sign = Named<UImage>(TEXT("FirstSign"), I))
		{
			Sign->SetBrushResourceObject(Style.FindSign(Firsts[I].What->Sign));
			Sign->SetColorAndOpacity(bCome ? Style.Ivory : UEvoUIStyle::WithAlpha(Style.Quiet, 0.6f));
		}
		if (UWidget* Ring = Named<UWidget>(TEXT("FirstRing"), I)) { Ring->SetVisibility(bCome ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
		if (bCome) { continue; }
		const FVector2f Centre(DiscLeft + DiscStep * (I % DiscsPerRow) + 0.5f * DiscSize, DiscTop + DiscRow * (I / DiscsPerRow) + 0.5f * DiscSize);
		FEvoAimLine& Rim = Dashed.AddDefaulted_GetRef();
		for (int32 K = 0; K <= 32; ++K) { Rim.Points.Add(Centre + (0.5f * DiscSize - 1.f) * FVector2f(FMath::Cos(UE_TWO_PI * K / 32.f), FMath::Sin(UE_TWO_PI * K / 32.f))); }
		Rim.Colour = UEvoUIStyle::WithAlpha(Style.Quiet, 0.6f);
		Rim.Thickness = 1.f;
		Rim.Dash = Rim.Gap = 3.5f;
	}
	Rims->SetLines(MoveTemp(Dashed));
	SetText(FirstsNumber, FText::Format(LOCTEXT("PageOf", "{0} of {1}"), Come, Firsts.Num()));

	// The first idea that has no case of its own on this page.
	const int32 Next = Firsts.IndexOfByPredicate([this](const FEvoFirstSeen& First)
	{
		const int32 Index = int32(&First - Firsts.GetData());
		return !HasSeen(Index) && !First.What->Hint.IsEmpty() && !Cases.ContainsByPredicate([Index](const FCase& One) { return One.First == Index; });
	});
	SetText(NextText, Next != INDEX_NONE ? FText::Format(LOCTEXT("NextIdea", "Next idea: {0}."), EvoTell::Small(Firsts[Next].What->Hint))
		: Come == Firsts.Num() && Come > 0 && !bAll ? LOCTEXT("AllCome", "All of them have come to this planet.") : FText::GetEmpty());
	const int32 Rows = FMath::DivideAndRoundUp(FMath::Min(Firsts.Num(), MaxFirsts), DiscsPerRow);
	if (auto* Place = Cast<UCanvasPanelSlot>(NextText->Slot)) { Place->SetPosition(FVector2D(DiscLeft, DiscTop + DiscRow * Rows + 12.f)); }
}

bool UEvoCollectionViewWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld()) { return false; }
	if (bPhotos) { return AlbumView->ReadTip(ScreenPoint, OutTip, OutAnchor); }
	for (int32 I = 0; I < Cases.Num(); ++I)
	{
		const FEvoSpecies* S = Simulation->FindSpecies(Cases[I].Species);
		const UWidget* Box = Named<UWidget>(TEXT("CaseBox"), I);
		if (Elsewhere.IsValidIndex(Cases[I].Elsewhere) && IsUnder(Box, ScreenPoint))
		{
			const FElsewhere& Far = Elsewhere[Cases[I].Elsewhere];
			OutAnchor = Box->GetCachedGeometry();
			OutTip.Title = Far.Place;
			OutTip.Body = LOCTEXT("ElsewhereTip", "Another of your planets, as it was last kept.");
			OutTip.Note = LOCTEXT("OpensPlanets", "A click opens “My planets”");
			return true;
		}
		if (!S || !IsUnder(Box, ScreenPoint)) { continue; }
		OutAnchor = Box->GetCachedGeometry();
		OutTip.Title = S->Name;
		OutTip.Body = EvoSpeciesTell::Origin(*Simulation, *S);
		OutTip.Note = LOCTEXT("OpensPage", "A click opens its page");
		return true;
	}
	for (int32 I = 0; I < Heroes.Num() && !bAll; ++I)
	{
		const UWidget* Box = Named<UWidget>(TEXT("HeroBox"), I);
		if (!IsUnder(Box, ScreenPoint)) { continue; }
		const FEvoHero& Hero = Heroes[I];
		const FEvoSpecies* S = Simulation->FindSpecies(Hero.SpeciesId);
		const FText End = Hero.bAlive ? LOCTEXT("StillAlive", "still alive") : EvoTell::Death(*Simulation, Hero.DeathCause);
		OutAnchor = Box->GetCachedGeometry();
		OutTip.Title = Hero.Name;
		OutTip.Body = FText::Format(LOCTEXT("HeroTip", "{0}, generation {1}{2}"), S ? S->Name : FText::GetEmpty(), Hero.Generation, End.IsEmpty() ? End : FText::Format(LOCTEXT("HeroEnd", ", {0}"), End));
		OutTip.Note = LOCTEXT("OpensPage", "A click opens its page");
		return true;
	}
	for (int32 I = 0; I < Firsts.Num() && I < MaxFirsts; ++I)
	{
		const UWidget* Box = Named<UWidget>(TEXT("FirstBox"), I);
		if (!IsUnder(Box, ScreenPoint)) { continue; }
		const FEvoFirstSeen& First = Firsts[I];
		OutAnchor = Box->GetCachedGeometry();
		if (First.HasCome())
		{
			OutTip.Title = EvoTell::Capital(First.What->Title);
			OutTip.Body = First.What->Sentence;
			OutTip.Note = EvoTell::Capital(EvoChronicleTell::When(*Simulation, First.Time));
		}
		else if (HasSeen(I))
		{
			OutTip.Title = EvoTell::Capital(First.What->Title);
			OutTip.Body = First.What->Sentence;
			OutTip.Note = FText::Format(LOCTEXT("SeenOn", "Seen on {0}"), SeenElsewhere[I]);
		}
		else
		{
			// What it would be keeps its secret: a hint, or for a misfortune nothing to look for.
			OutTip.Title = LOCTEXT("NotYet", "Not yet");
			OutTip.Body = First.What->Hint.IsEmpty() ? LOCTEXT("SoMuchTheBetter", "And so much the better.") : First.What->Hint;
		}
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
