// Evolution — the species of the bottom line.

#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoPortraitDisc.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoLine"

void UEvoSpeciesCellWidget::NativeConstruct()
{
	Button->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	Super::NativeConstruct();
}

FString UEvoSpeciesCellWidget::GetNumber() const { return CountText->GetText().ToString(); }

void UEvoSpeciesCellWidget::ShowSpecies(const FEvoSpeciesReading& Reading, bool bChosen)
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	Species = Reading.SpeciesId;
	Count = Reading.Count;
	Change = Reading.Change;
	SpeciesPart->SetVisibility(ESlateVisibility::HitTestInvisible);
	OthersText->SetVisibility(ESlateVisibility::Collapsed);
	Portrait->ShowSpecies(Species);
	Portrait->SetDanger(Reading.bDanger);
	Portrait->SetChosen(bChosen);
	SetText(CountText, FText::AsNumber(Reading.Count));
	ChosenPart->SetVisibility(bChosen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (ShownTrend != Reading.Trend || bDanger != Reading.bDanger)
	{
		ShownTrend = Reading.Trend;
		bDanger = Reading.bDanger;
		TrendSign->SetBrushResourceObject(ShownTrend > 0 ? Rising : ShownTrend < 0 ? Falling : Steady);
		TrendSign->SetColorAndOpacity(bDanger ? Style.Ember : Style.Quiet);
		CountText->SetColorAndOpacity(FSlateColor(bDanger ? Style.Ember : Style.Ivory));
	}
}

void UEvoSpeciesCellWidget::ShowOthers(int32 Others)
{
	Species = INDEX_NONE;
	bDanger = false;
	ShownTrend = MIN_int32;
	SpeciesPart->SetVisibility(ESlateVisibility::Collapsed);
	ChosenPart->SetVisibility(ESlateVisibility::Collapsed);
	OthersText->SetVisibility(ESlateVisibility::HitTestInvisible);
	SetText(OthersText, FText::Format(LOCTEXT("OtherSpecies", "+ {0}"), Others));
}

bool UEvoSpeciesCellWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	if (!IsUnder(this, ScreenPoint)) { return false; }
	OutAnchor = GetCachedGeometry();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (Species == INDEX_NONE) { OutTip.Title = LOCTEXT("OthersTip", "The other species"); return true; }
	const FEvoSpecies* Shown = Simulation ? Simulation->FindSpecies(Species) : nullptr;
	if (!Shown) { return false; }
	FNumberFormattingOptions Signed;
	Signed.AlwaysSign = true;
	OutTip.Title = Shown->Name;
	OutTip.Body = Change == 0 ? FText::Format(LOCTEXT("SpeciesTip", "{0} {0}|plural(one=animal,other=animals), as many as a minute ago."), Count)
		: FText::Format(LOCTEXT("SpeciesTipChange", "{0} {0}|plural(one=animal,other=animals), {1} in a minute."), Count, FText::AsNumber(Change, &Signed));
	return true;
}

// ------------------------------------------------------------------------------------------------

void UEvoSpeciesStripWidget::NativeConstruct()
{
	CellBox->ClearChildren();
	Cells.Reset();
	for (int32 I = 0; I <= MaxSpecies && CellClass; ++I)
	{
		auto* Cell = CreateWidget<UEvoSpeciesCellWidget>(this, CellClass);
		Cell->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleCell);
		Cell->SetVisibility(ESlateVisibility::Collapsed);
		CellBox->AddChildToHorizontalBox(Cell);
		Cells.Add(Cell);
	}
	EmptyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleEmpty);
	Super::NativeConstruct();
}

TArray<int32> UEvoSpeciesStripWidget::Arrange(const TArray<FEvoSpeciesReading>& Living, const TArray<int32>& Before, int32 Places)
{
	// Two places out of five at most go to a species in danger before a more numerous one.
	Places = FMath::Min(Places, Living.Num());
	const int32 Sure = Places - Places * 2 / 5;
	TArray<const FEvoSpeciesReading*> Wanted;
	for (int32 I = 0; I < Sure; ++I) { Wanted.Add(&Living[I]); }
	for (const bool bDanger : { true, false })
	{
		for (int32 I = Sure; I < Living.Num() && Wanted.Num() < Places; ++I) { if (Living[I].bDanger == bDanger) { Wanted.Add(&Living[I]); } }
	}
	// Those shown until now keep their order, the new ones come in by their number.
	TArray<const FEvoSpeciesReading*> Row;
	for (const int32 Id : Before)
	{
		if (const auto* Kept = Wanted.FindByPredicate([Id](const FEvoSpeciesReading* W) { return W->SpeciesId == Id; })) { Row.Add(*Kept); }
	}
	for (const FEvoSpeciesReading* Reading : Wanted)
	{
		if (Row.Contains(Reading)) { continue; }
		int32 At = 0;
		while (At < Row.Num() && Row[At]->Count >= Reading->Count) { ++At; }
		Row.Insert(Reading, At);
	}
	// Two neighbours only change places when one is clearly more numerous.
	for (int32 Pass = 0; Pass < Row.Num(); ++Pass)
	{
		for (int32 I = 0; I + 1 < Row.Num(); ++I) { if (Row[I + 1]->Count > Row[I]->Count * 1.2f + 1.f) { Row.Swap(I, I + 1); } }
	}
	TArray<int32> Out;
	for (const FEvoSpeciesReading* Reading : Row) { Out.Add(Reading->SpeciesId); }
	return Out;
}

int32 UEvoSpeciesStripWidget::GetPlaces(int32 Living) const
{
	const int32 Fit = FMath::Clamp(Room, 1, FMath::Max(1, Cells.Num()));
	return Living <= FMath::Min(Fit, MaxSpecies) ? Living : FMath::Min(Fit - 1, MaxSpecies);
}

void UEvoSpeciesStripWidget::Refresh()
{
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Census || !Simulation) { return; }
	const TArray<FEvoSpeciesReading>& Living = Census->GetLiving();
	if (ShownWorld != Simulation->GetWorldGeneration())
	{
		ShownWorld = Simulation->GetWorldGeneration();
		Shown.Reset();
	}
	if (!bUnderMouse || Shown.IsEmpty()) { Shown = Arrange(Living, Shown, GetPlaces(Living.Num())); }
	int32 Counted = 0;
	for (int32 I = 0; I < Cells.Num(); ++I)
	{
		UEvoSpeciesCellWidget* Cell = Cells[I];
		if (Shown.IsValidIndex(I))
		{
			// Under the mouse, a species that has just died out keeps its place at zero.
			FEvoSpeciesReading Reading;
			Reading.SpeciesId = Shown[I];
			Reading.bDanger = true;
			Reading.Trend = -1;
			if (const FEvoSpeciesReading* Found = Living.FindByPredicate([&](const FEvoSpeciesReading& R) { return R.SpeciesId == Shown[I]; })) { Reading = *Found; ++Counted; }
			Cell->ShowSpecies(Reading, Shown[I] == Chosen);
			Cell->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		else if (I == Shown.Num() && Living.Num() > Counted)
		{
			Cell->ShowOthers(Living.Num() - Counted);
			Cell->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		else { Cell->SetVisibility(ESlateVisibility::Collapsed); }
	}
	const bool bEmpty = Living.IsEmpty() && Simulation->HasWorld();
	EmptyText->SetVisibility(bEmpty ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	EmptyButton->SetVisibility(!bEmpty ? ESlateVisibility::Collapsed : Simulation->GetAllSpecies().IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible);
	if (bEmpty)
	{
		// The gravest state of a planet is not a calm one.
		const bool bLived = !Simulation->GetAllSpecies().IsEmpty();
		SetText(EmptyText, bLived ? LOCTEXT("NothingLives", "Nothing lives any more. What now?") : LOCTEXT("NoLifeYet", "No life yet"));
		EmptyText->SetColorAndOpacity(FSlateColor(bLived ? UEvoUIStyle::Get().Ember : UEvoUIStyle::Get().Quiet));
	}
}

bool UEvoSpeciesStripWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	for (const UEvoSpeciesCellWidget* Cell : Cells) { if (Cell->ReadTip(ScreenPoint, OutTip, OutAnchor)) { return true; } }
	return false;
}

#undef LOCTEXT_NAMESPACE
