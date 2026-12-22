// Evolution — card of what is at stake.

#include "UI/EvoStakesCardWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoTray"

void UEvoStakesCardWidget::NativeConstruct()
{
	for (int32 I = 0; I < MaxGroups; ++I)
	{
		Rows[I] = GetWidgetFromName(*FString::Printf(TEXT("Group%d"), I));
		Portraits[I] = Cast<UEvoPortraitDisc>(GetWidgetFromName(*FString::Printf(TEXT("Portrait%d"), I)));
		Names[I] = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("GroupText%d"), I)));
	}
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoStakesCardWidget::Tell(const FEvoStakes& Stakes, const FText& Warning)
{
	auto Say = [](UTextBlock* Block, const FText& Text)
	{
		SetText(Block, Text);
		Block->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	};
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const UEvoPowerSubsystem* Powers = GetPowers();
	// ---- Headline
	const bool bWords = !Stakes.Title.IsEmpty() || Stakes.Changes.IsEmpty();
	const FEvoStakesChange* Main = Stakes.Changes.IsEmpty() ? nullptr : &Stakes.Changes[0];
	Say(TitleText, bWords ? Stakes.Title : FText::GetEmpty());
	ValuePart->SetVisibility(bWords ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	// Degrees and metres speak for themselves; a share needs to say of what.
	const bool bPlain = Main && (Main->Scale == EEvoReadingScale::Heat || Main->Scale == EEvoReadingScale::Relief);
	Say(KindText, bWords || bPlain ? FText::GetEmpty() : Main->Name);
	if (Main)
	{
		// The centre may stay as it is while the rest of the zone changes (a plateau).
		const bool bMoves = !Main->Before.EqualTo(Main->After);
		Say(BeforeText, bMoves ? Main->Before : FText::GetEmpty());
		ArrowSign->SetVisibility(bMoves ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		SetText(AfterText, Main->After);
	}
	SetText(CellsText, FText::Format(LOCTEXT("CardCells", "{0} {0}|plural(one=cell,other=cells)"), Stakes.Cells.Num()));
	// ---- The first value that has a scale is drawn on it
	const FEvoStakesChange* Drawn = Stakes.Changes.FindByPredicate([](const FEvoStakesChange& One) { return One.Scale != EEvoReadingScale::None; });
	Scale->SetVisibility(Drawn ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (Drawn)
	{
		Scale->SetScale(Style.GetScale(Drawn->Scale));
		Scale->SetBefore(Drawn->From);
		Scale->SetValue(Drawn->To);
	}
	// ---- The rest of what changes, then the facts
	TArray<FText> Lines;
	for (int32 I = bWords ? 0 : 1; I < Stakes.Changes.Num(); ++I) { Lines.Add(FText::Format(LOCTEXT("CardChange", "{0} {1} → {2}"), Stakes.Changes[I].Name, Stakes.Changes[I].Before, Stakes.Changes[I].After)); }
	Lines.Append(UEvoPowerSubsystem::DescribeShores(Stakes));
	Say(ChangesText, FText::Join(FText::FromString(TEXT("\n")), Lines));
	Say(FactsText, FText::Join(FText::FromString(TEXT("\n")), Stakes.Facts));
	// ---- Who lives there: the most numerous first, but never a species asked too much left out
	TArray<const FEvoStakesGroup*> Groups;
	for (const FEvoStakesGroup& Group : Stakes.Groups) { Groups.Add(&Group); }
	Groups.StableSort([](const FEvoStakesGroup& A, const FEvoStakesGroup& B) { return (A.Strained > 0) && !(B.Strained > 0); });
	for (int32 I = 0; I < MaxGroups; ++I)
	{
		if (!Rows[I] || !Portraits[I] || !Names[I]) { continue; }
		const bool bShown = Groups.IsValidIndex(I) && Powers;
		Rows[I]->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (!bShown) { continue; }
		const bool bStrained = Groups[I]->Strained > 0;
		Portraits[I]->ShowSpecies(Groups[I]->SpeciesId);
		Portraits[I]->SetDanger(bStrained);
		SetText(Names[I], Powers->DescribeGroup(*Groups[I], Stakes));
		Names[I]->SetColorAndOpacity(FSlateColor(bStrained ? Style.Ember : Style.Ivory));
	}
	int32 Others = 0;
	for (int32 I = MaxGroups; I < Groups.Num(); ++I) { Others += Groups[I]->Count; }
	Say(OthersText, Groups.IsEmpty() ? LOCTEXT("CardNobody", "No animal here for now") : Others > 0 ? FText::Format(LOCTEXT("CardOthers", "and {0} {0}|plural(one=animal,other=animals) of other species"), Others) : FText::GetEmpty());
	// ---- What may follow
	PossiblePart->SetVisibility(Stakes.Possible.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	SetText(PossibleText, FText::Join(LOCTEXT("CardSpace", " "), Stakes.Possible));
	Say(WarningText, Warning);
}

#undef LOCTEXT_NAMESPACE
