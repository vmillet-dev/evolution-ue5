// Evolution — small card of a species.

#include "UI/EvoSpeciesCardWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoTell.h"
#include "Core/EvoPlayerController.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoLine"

void UEvoSpeciesCardWidget::NativeConstruct()
{
	GoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGo);
	SheetButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSheet);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoSpeciesCardWidget::Show(int32 SpeciesId)
{
	if (SpeciesId != Species) { NextHerd = 0; }
	// Fading out, it keeps saying what it said.
	if (SpeciesId != INDEX_NONE)
	{
		Species = SpeciesId;
		Refresh();
	}
	Appear(SpeciesId != INDEX_NONE);
}

void UEvoSpeciesCardWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	const FEvoSpecies* Shown = Simulation ? Simulation->FindSpecies(Species) : nullptr;
	if (!Shown || !Census) { return; }
	SetText(NameText, Shown->Name);
	const FEvoSpeciesReading* Reading = Census->Find(Species);
	GoButton->SetIsEnabled(Reading != nullptr);
	if (!Reading) { SetText(StateText, LOCTEXT("SpeciesGone", "None is left.")); return; }
	const TConstArrayView<FEvoHerd> Herds = UEvoHerdSubsystem::Get(this) ? UEvoHerdSubsystem::Get(this)->GetHerds(Species) : TConstArrayView<FEvoHerd>();
	const FText State = EvoTell::State(*Simulation, *Reading);
	SetText(StateText, Herds.IsEmpty() ? EvoTell::Capital(State) : FText::Format(LOCTEXT("SpeciesPlaceState", "{0}, {1}"), EvoTell::Place(*Simulation, Herds[0].Cell), State));
}

void UEvoSpeciesCardWidget::HandleGo()
{
	const UEvoHerdSubsystem* All = UEvoHerdSubsystem::Get(this);
	const TConstArrayView<FEvoHerd> Herds = All ? All->GetHerds(Species) : TConstArrayView<FEvoHerd>();
	AEvoPlayerController* Controller = GetEvoController();
	if (Herds.IsEmpty() || !Controller) { return; }
	Controller->StopFollowing();
	Controller->FocusCell(Herds[NextHerd++ % Herds.Num()].Cell);
}

void UEvoSpeciesCardWidget::HandleSheet()
{
	const AEvoPlayerController* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowBook(EEvoBookPage::Codex, Species); }
}

#undef LOCTEXT_NAMESPACE
