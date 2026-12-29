// Evolution — board of the common pieces.

#include "UI/EvoComponentsWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoGlobeDisc.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoSettings.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoPlanetPreview.h"
#include "Planet/EvoPlanetSliders.h"
#include "Simulation/EvoSimulationSubsystem.h"

// ------------------------------------------------------------------------------------------------ A new planet and its sliders (step 4.1: the risk of the preview, in small)

void UEvoComponentsWidget::NativeConstruct()
{
	for (const TCHAR* Name : { TEXT("MakerWater"), TEXT("MakerWarmth"), TEXT("MakerRelief") }) { if (UEvoTrack* Track = Named<UEvoTrack>(Name)) { Track->OnMoved.AddUniqueDynamic(this, &ThisClass::HandleSlider); } }
	if (UButton* Random = Named<UButton>(TEXT("MakerRandom"))) { Random->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRandom); }
	if (const UEvoLevelDefinition* Level = UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous())
	{
		const FEvoPlanetSliders At = FEvoPlanetSliders::Read(Level->Planet);
		if (UEvoTrack* Track = Named<UEvoTrack>(TEXT("MakerWater"))) { Track->SetValue(At.Water); }
		if (UEvoTrack* Track = Named<UEvoTrack>(TEXT("MakerWarmth"))) { Track->SetValue(At.Warmth); }
		if (UEvoTrack* Track = Named<UEvoTrack>(TEXT("MakerRelief"))) { Track->SetValue(At.Relief); }
	}
	Super::NativeConstruct();
}

bool UEvoComponentsWidget::IsPlanetPage() const { const UWidget* Page = Named<UWidget>(TEXT("Maker")); return Page && Page->IsVisible(); }

FEvoGameSetup UEvoComponentsWidget::GetAskedSetup() const
{
	FEvoGameSetup Setup;
	Setup.Seed = Seed;
	const UEvoLevelDefinition* Level = UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous();
	const UEvoTrack *Water = Named<UEvoTrack>(TEXT("MakerWater")), *Warmth = Named<UEvoTrack>(TEXT("MakerWarmth")), *Relief = Named<UEvoTrack>(TEXT("MakerRelief"));
	if (!Level || !Water || !Warmth || !Relief) { return Setup; }
	const FEvoPlanetSliders Sliders = { Water->GetValue(), Warmth->GetValue(), Relief->GetValue() };
	Setup.bOwnPlanet = Sliders.Apply(Level->Planet, Setup.Planet);
	if (!Setup.bOwnPlanet) { Setup.Planet = FEvoPlanetGenParams(); }
	return Setup;
}

void UEvoComponentsWidget::AskPlanet()
{
	if (!Preview) { Preview = NewObject<UEvoPlanetPreview>(this); }
	const FEvoGameSetup Setup = GetAskedSetup();
	Preview->Ask(UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous(), Setup);
	SetText(Named<UTextBlock>(TEXT("MakerWaterWord")), FEvoPlanetSliders::GetWaterWord(Named<UEvoTrack>(TEXT("MakerWater"))->GetValue()));
	SetText(Named<UTextBlock>(TEXT("MakerWarmthWord")), FEvoPlanetSliders::GetWarmthWord(Named<UEvoTrack>(TEXT("MakerWarmth"))->GetValue()));
	SetText(Named<UTextBlock>(TEXT("MakerReliefWord")), FEvoPlanetSliders::GetReliefWord(Named<UEvoTrack>(TEXT("MakerRelief"))->GetValue()));
	SetText(Named<UTextBlock>(TEXT("MakerName")), EvoNames::OfPlanet(Seed, NAME_None, Setup.GetPrint()));
}

void UEvoComponentsWidget::HandleRandom()
{
	// Out of the clock: a number to share, never the random stream of the simulation.
	Seed = 1 + int32(GetTypeHash(FPlatformTime::Cycles64()) % 99999u);
	AskPlanet();
}

void UEvoComponentsWidget::MoveSliders(float Water, float Warmth, float Relief, int32 InSeed)
{
	if (Water >= 0.f) { Named<UEvoTrack>(TEXT("MakerWater"))->SetValue(Water); }
	if (Warmth >= 0.f) { Named<UEvoTrack>(TEXT("MakerWarmth"))->SetValue(Warmth); }
	if (Relief >= 0.f) { Named<UEvoTrack>(TEXT("MakerRelief"))->SetValue(Relief); }
	if (InSeed > 0) { Seed = InSeed; }
	AskPlanet();
}

void UEvoComponentsWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	UEvoGlobeDisc* Globe = Named<UEvoGlobeDisc>(TEXT("MakerGlobe"));
	if (!Globe || !IsPlanetPage()) { return; }
	if (!Preview) { AskPlanet(); }
	const AEvoPlayerController* Controller = GetEvoController();
	if (Preview->Update(Controller ? Controller->GetPlanet() : nullptr))
	{
		Globe->SetMap(Preview->GetMap());
		SetText(Named<UTextBlock>(TEXT("MakerNote")), FText::AsCultureInvariant(FString::Printf(TEXT("shaped in %.1f ms, painted in %.0f then %.0f ms on other threads"), Preview->GetShapeMs(), Preview->GetQuickMs(), Preview->GetFineMs())));
	}
	Longitude += 5.f * InDeltaTime;
	Globe->SetView(Longitude, 18.f);
}

bool UEvoComponentsWidget::ReadLineage(TArray<FEvoForm>& Out) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	const FEvoSpecies* Deepest = nullptr;
	for (const FEvoSpecies& S : Simulation->GetAllSpecies())
	{
		if (!S.bExtinct && (!Deepest || S.LineageDepth > Deepest->LineageDepth)) { Deepest = &S; }
	}
	FEvoForm Now;
	if (!Deepest || !Portraits->MakeForm(Deepest->Id, Now)) { return false; }
	const FEvoSpecies* First = Deepest;
	const FEvoAncestorForm* Half = nullptr;
	const float Middle = 0.5f * Simulation->GetSimTime();
	TArray<int32> Line = Simulation->GetSpeciesAncestry(Deepest->Id);
	Line.AddUnique(Deepest->Id);
	for (const int32 Id : Line)
	{
		const FEvoSpecies* S = Simulation->FindSpecies(Id);
		if (!S) { continue; }
		if (S->LineageDepth < First->LineageDepth) { First = S; }
		for (const FEvoAncestorForm& Form : S->AncestorForms) { if (!Half || FMath::Abs(Form.Time - Middle) < FMath::Abs(Half->Time - Middle)) { Half = &Form; } }
	}
	Out = { FEvoForm(First->Archetype, First->TypeSpecimen.Genome), Half ? FEvoForm(Deepest->Archetype, Half->MeanGenome) : Now, Now };
	return true;
}

void UEvoComponentsWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld() || !WidgetTree) { return; }
	TArray<const FEvoSpecies*> Species;
	TMap<int32, int32> Living;
	for (const FEvoSpecies& S : Simulation->GetAllSpecies()) { Species.Add(&S); Living.Add(S.Id, 0); }
	for (const FEvoCreature& C : Simulation->GetCreatures()) { if (C.bAlive) { ++Living.FindOrAdd(C.SpeciesId); } }
	Species.StableSort([&Living](const FEvoSpecies& A, const FEvoSpecies& B) { return Living[A.Id] > Living[B.Id]; });
	Shown.Reset();
	for (const FEvoSpecies* S : Species) { Shown.Add(S->Id); }
	auto IsOnScreen = [](const UWidget* Widget)
	{
		for (; Widget; Widget = Widget->GetParent()) { if (Widget->GetVisibility() == ESlateVisibility::Collapsed) { return false; } }
		return true;
	};
	TArray<FEvoForm> Lineage;
	float Scale = 0.f;
	Figures = FiguresShown = 0;
	// Names of the board: a piece, the page it stands on, a number.
	WidgetTree->ForEachWidget([&](UWidget* Widget)
	{
		const FString Name = Widget->GetName();
		int32 Digits = Name.Len();
		while (Digits > 0 && FChar::IsDigit(Name[Digits - 1])) { --Digits; }
		if (Digits == Name.Len()) { return; }
		const int32 Index = FCString::Atoi(*Name.Mid(Digits));
		const FEvoSpecies* S = Species.IsValidIndex(Index) ? Species[Index] : nullptr;
		if (UEvoPortraitDisc* Disc = Cast<UEvoPortraitDisc>(Widget))
		{
			Disc->ShowSpecies(S ? S->Id : INDEX_NONE);
			Disc->SetDanger(S && !S->bExtinct && Living[S->Id] < 12);
		}
		else if (UEvoFigure* Figure = Cast<UEvoFigure>(Widget))
		{
			// Large pictures: only those of the page on screen.
			if (!IsOnScreen(Figure)) { return; }
			if (Name.StartsWith(TEXT("Form")))
			{
				if (Lineage.IsEmpty() && ReadLineage(Lineage))
				{
					for (const FEvoForm& Form : Lineage) { Scale = FMath::Max(Scale, UEvoPortraitSubsystem::Get(this)->MeasureForm(Form)); }
				}
				if (Lineage.IsValidIndex(Index)) { Figure->ShowForm(Lineage[Index], Scale); }
			}
			else { Figure->ShowSpecies(S ? S->Id : INDEX_NONE); }
			++Figures;
			FiguresShown += Figure->IsShown();
		}
		else if (UTextBlock* Text = Cast<UTextBlock>(Widget); Text && Name.StartsWith(TEXT("Count")))
		{
			SetText(Text, S ? FText::AsNumber(Living[S->Id]) : FText::GetEmpty());
		}
	});
}
