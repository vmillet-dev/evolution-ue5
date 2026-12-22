// Evolution — board of the common pieces.

#include "UI/EvoComponentsWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoPortraitDisc.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Simulation/EvoSimulationSubsystem.h"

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
