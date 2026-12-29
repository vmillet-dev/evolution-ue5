// Evolution — the tray that finds animals.

#include "UI/EvoFindTrayWidget.h"
#include "UI/EvoKeys.h"
#include "Core/EvoOptions.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoSpeciesTell.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoGameInstance.h"
#include "Game/EvoPlayerController.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoFind"

namespace
{
	/** Below this share of its reserve an animal is hungry. */
	constexpr float HungryReserve = 0.35f;
}

void UEvoFindTrayWidget::NativeConstruct()
{
	PreviousButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePrevious);
	NextButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNext);
	GoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGo);
	SheetButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSheet);
	HungryButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleHungry);
	YoungButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleYoung);
	HuntersButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleHunters);
	RandomButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRandom);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

TConstArrayView<FEvoHerd> UEvoFindTrayWidget::GetHerds() const
{
	const UEvoHerdSubsystem* All = UEvoHerdSubsystem::Get(this);
	return All ? All->GetHerds(Species) : TConstArrayView<FEvoHerd>();
}

void UEvoFindTrayWidget::Show(int32 SpeciesId)
{
	if (SpeciesId != INDEX_NONE && SpeciesId != Species)
	{
		Species = SpeciesId;
		Herd = INDEX_NONE;
		ChooseHerd(0);
	}
	// Fading out, it keeps saying what it said.
	Appear(SpeciesId != INDEX_NONE);
	if (SpeciesId != INDEX_NONE) { RefreshNow(); }
	else { Species = INDEX_NONE; }
}

void UEvoFindTrayWidget::ChooseHerd(int32 Index)
{
	const TConstArrayView<FEvoHerd> Herds = GetHerds();
	bVisited = false;
	Herd = Herds.IsEmpty() ? INDEX_NONE : (Index % Herds.Num() + Herds.Num()) % Herds.Num();
	if (Herd != INDEX_NONE) { Middle = Herds[Herd].Middle; }
}

void UEvoFindTrayWidget::StandAt(int32 Cell)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const TConstArrayView<FEvoHerd> Herds = GetHerds();
	if (!Simulation || !Simulation->HasWorld() || Herds.IsEmpty() || !Simulation->GetGrid().IsValidCell(Cell)) { return; }
	const FVector3f Here = Simulation->GetGrid().GetCellCenter(Cell);
	int32 Best = 0;
	for (int32 I = 1; I < Herds.Num(); ++I) { if ((Herds[I].Middle | Here) > (Herds[Best].Middle | Here)) { Best = I; } }
	ChooseHerd(Best);
	bVisited = true;
	RefreshNow();
}

void UEvoFindTrayWidget::Go()
{
	const TConstArrayView<FEvoHerd> Herds = GetHerds();
	AEvoPlayerController* Controller = GetEvoController();
	if (!Controller || !Herds.IsValidIndex(Herd)) { return; }
	bVisited = true;
	Controller->FocusCell(Herds[Herd].Cell);
}

void UEvoFindTrayWidget::GoTo(int32 Index)
{
	ChooseHerd(Index);
	Go();
	RefreshNow();
}

void UEvoFindTrayWidget::GoOn()
{
	if (bVisited) { ChooseHerd(Herd + 1); }
	Go();
	RefreshNow();
}

void UEvoFindTrayWidget::HandlePrevious() { ChooseHerd(Herd - 1); RefreshNow(); }
void UEvoFindTrayWidget::HandleNext() { ChooseHerd(Herd + 1); RefreshNow(); }

void UEvoFindTrayWidget::HandleSheet()
{
	const AEvoPlayerController* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowSpecies(Species); }
}

void UEvoFindTrayWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	const FEvoSpecies* Shown = Simulation ? Simulation->FindSpecies(Species) : nullptr;
	if (!Shown || !Census) { return; }
	const TConstArrayView<FEvoHerd> Herds = GetHerds();
	// The herd spoken of is the one that stands where it stood.
	if (!Herds.IsEmpty())
	{
		int32 Best = 0;
		for (int32 I = 1; I < Herds.Num(); ++I) { if ((Herds[I].Middle | Middle) > (Herds[Best].Middle | Middle)) { Best = I; } }
		Herd = Herd == INDEX_NONE ? 0 : Best;
		Middle = Herds[Herd].Middle;
	}
	else { Herd = INDEX_NONE; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FEvoSpeciesReading* Reading = Census->Find(Species);
	SetText(NameText, Herds.Num() > 1 ? FText::Format(LOCTEXT("FindHerd", "{0}, {1} of {2}"), Shown->Name, Herd + 1, Herds.Num()) : Shown->Name);
	SetText(PlaceText, Herds.IsValidIndex(Herd) ? FText::Format(LOCTEXT("FindPlace", "{0}, {1}"), FText::AsNumber(Herds[Herd].Count), EvoTell::Small(EvoTell::Place(*Simulation, Herds[Herd].Cell))) : LOCTEXT("SpeciesGone", "None is left"));
	SetText(StateText, Reading ? EvoTell::Capital(EvoSpeciesTell::State(*Simulation, *Reading)) : FText::GetEmpty());
	StateText->SetColorAndOpacity(FSlateColor(Reading && Reading->bDanger ? Style.Ember : Style.Quiet));
	for (UButton* Step : { PreviousButton.Get(), NextButton.Get() }) { Step->SetVisibility(Herds.Num() > 1 ? ESlateVisibility::Visible : ESlateVisibility::Hidden); }
	GoButton->SetIsEnabled(!Herds.IsEmpty());
	// With a large text the pictograms of the searches give their room to the words.
	for (const TCHAR* Name : { TEXT("HungrySign"), TEXT("YoungSign"), TEXT("HuntersSign"), TEXT("RandomSign") })
	{
		if (UWidget* Sign = GetWidgetFromName(Name)) { Sign->SetVisibility(UEvoOptions::Values().bLargeText ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible); }
	}
	UButton* const Buttons[] = { HungryButton, YoungButton, HuntersButton, RandomButton };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Buttons); ++I)
	{
		Found[I] = Find(*Simulation, static_cast<EEvoSearch>(I)).Num();
		Buttons[I]->SetIsEnabled(Found[I] > 0);
	}
}

TArray<int32> UEvoFindTrayWidget::Find(const UEvoSimulationSubsystem& Simulation, EEvoSearch Search)
{
	TArray<const FEvoCreature*> All;
	auto Reserve = [](const FEvoCreature& C) { return C.Energy / FMath::Max(C.Phenotype.MaxEnergy, 1.f); };
	for (const FEvoCreature& C : Simulation.GetCreatures())
	{
		const bool bWanted = Search == EEvoSearch::Hungry ? Reserve(C) < HungryReserve : Search == EEvoSearch::Young ? C.Age < C.Phenotype.MaturityAge : Search == EEvoSearch::Hunters ? C.Diet != EEvoDiet::Herbivore : true;
		if (C.bAlive && bWanted) { All.Add(&C); }
	}
	// The hungriest and the youngest first; the others as they come.
	if (Search == EEvoSearch::Hungry) { All.StableSort([&Reserve](const FEvoCreature& A, const FEvoCreature& B) { return Reserve(A) < Reserve(B); }); }
	if (Search == EEvoSearch::Young) { All.StableSort([](const FEvoCreature& A, const FEvoCreature& B) { return A.Age < B.Age; }); }
	TArray<int32> Out;
	for (const FEvoCreature* C : All) { Out.Add(C->Id); }
	return Out;
}

bool UEvoFindTrayWidget::Visit(EEvoSearch Search)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	AEvoPlayerController* Controller = GetEvoController();
	const TArray<int32> Ids = Simulation ? Find(*Simulation, Search) : TArray<int32>();
	if (Ids.IsEmpty() || !Controller) { return false; }
	// One after the other, then from the start again. At random: anyone but the last one (chance of the interface, never of the simulation).
	int32& Before = Last[static_cast<int32>(Search)];
	int32 Next = Search == EEvoSearch::Random ? FMath::RandHelper(Ids.Num()) : (Ids.IndexOfByKey(Before) + 1) % Ids.Num();
	if (Ids[Next] == Before && Ids.Num() > 1) { Next = (Next + 1) % Ids.Num(); }
	Before = Ids[Next];
	Controller->VisitCreature(Before);
	return true;
}

bool UEvoFindTrayWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	if (!IsUnder(this, ScreenPoint)) { return false; }
	struct FHelp { const UButton* Button; FText Title; FText Body; };
	const FHelp Helps[] = {
		{ HungryButton, LOCTEXT("HungryTip", "Hungry animals"), FText::Format(LOCTEXT("HungryBody", "{0} {0}|plural(one=animal has,other=animals have) less than a third of a full reserve left. Each click goes to the next one, the hungriest first."), Found[0]) },
		{ YoungButton, LOCTEXT("YoungTip", "The young"), FText::Format(LOCTEXT("YoungBody", "{0} {0}|plural(one=animal is,other=animals are) still growing. Each click goes to the next one, the youngest first."), Found[1]) },
		{ HuntersButton, LOCTEXT("HuntersTip", "The hunters"), FText::Format(LOCTEXT("HuntersBody", "{0} {0}|plural(one=animal lives,other=animals live) by hunting."), Found[2]) },
		{ RandomButton, LOCTEXT("RandomTip", "Anyone"), LOCTEXT("RandomBody", "An animal of the planet, at random.") },
		{ SheetButton, LOCTEXT("SheetTip", "Its page in the book"), LOCTEXT("SheetBody", "Needs, food, genes, relatives and the curve of its number.") } };
	for (const FHelp& Help : Helps)
	{
		if (!IsUnder(Help.Button, ScreenPoint)) { continue; }
		OutAnchor = Help.Button->GetCachedGeometry();
		OutTip.Title = Help.Title;
		OutTip.Body = Help.Body;
		return true;
	}
	if (IsUnder(NextButton, ScreenPoint))
	{
		OutAnchor = NextButton->GetCachedGeometry();
		OutTip.Title = LOCTEXT("NextTip", "Next herd");
		OutTip.Keys = { EvoKeys::Word(TEXT("NextHerd")) };
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
