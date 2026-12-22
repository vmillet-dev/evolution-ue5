// Evolution — board of the common pieces.

#include "UI/EvoComponentsWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Simulation/EvoSimulationSubsystem.h"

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
		else if (UTextBlock* Text = Cast<UTextBlock>(Widget); Text && Name.StartsWith(TEXT("Count")))
		{
			SetText(Text, S ? FText::AsNumber(Living[S->Id]) : FText::GetEmpty());
		}
	});
}
