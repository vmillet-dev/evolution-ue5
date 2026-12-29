// Evolution — page of the tree of life.

#include "UI/EvoLineagePageWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoPageText.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoSpeciesTell.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoTree"

bool UEvoLineagePageWidget::bNumbers = false;

using namespace EvoPageText;

static int32 CountAlive(const UEvoLineagePageWidget& Page, int32 SpeciesId)
{
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(&Page);
	const FEvoSpeciesReading* Reading = Census ? Census->Find(SpeciesId) : nullptr;
	return Reading ? Reading->Count : 0;
}

void UEvoLineagePageWidget::NativeConstruct()
{
	Tree->OnPicked.AddUniqueDynamic(this, &ThisClass::HandlePicked);
	NumbersButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNumbers);
	OtherButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleOther);
	PageButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePage);
	OlderButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleOlder);
	NewerButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNewer);
	if (UButton* One = Named<UButton>(TEXT("FilterButton"), 0)) { One->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFilter0); }
	if (UButton* One = Named<UButton>(TEXT("FilterButton"), 1)) { One->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFilter1); }
	if (UButton* One = Named<UButton>(TEXT("FilterButton"), 2)) { One->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFilter2); }
	for (int32 I = 0; I < MaxRows; ++I) { if (UEvoIdButton* One = Named<UEvoIdButton>(TEXT("Row"), I)) { One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandlePicked); } }
	for (int32 I = 0; I < MaxRoots; ++I) { if (UEvoIdButton* One = Named<UEvoIdButton>(TEXT("Root"), I)) { One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleRoot); } }
	Super::NativeConstruct();
}

FText UEvoLineagePageWidget::GetPageName() const { return LOCTEXT("TreeName", "The tree of life"); }

void UEvoLineagePageWidget::Show(int32 SpeciesId, bool bInBirth)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoSpecies* S = Simulation ? Simulation->FindSpecies(SpeciesId) : nullptr;
	if (!S) { return; }
	Species = SpeciesId;
	bBirth = bInBirth;
	Reference = bInBirth ? S->ParentSpeciesId : INDEX_NONE;
	MiddleForm = INDEX_NONE;
	bPicking = false;
	TreeClock = FormClock = 0.;
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->SetInspectedSpecies(SpeciesId); }
	Open();
}

bool UEvoLineagePageWidget::GoBack()
{
	if (!bPicking) { return false; }
	bPicking = false;
	RefreshNow();
	return true;
}

void UEvoLineagePageWidget::HandlePicked(int32 SpeciesId)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->FindSpecies(SpeciesId)) { return; }
	if (bPicking)
	{
		bPicking = false;
		if (SpeciesId != Species) { Reference = SpeciesId; }
		FormClock = 0.;
		RefreshNow();
		return;
	}
	// The species chosen again: its page.
	if (SpeciesId == Species) { HandlePage(); return; }
	const int32 Kept = Reference == SpeciesId ? INDEX_NONE : Reference;
	Show(SpeciesId);
	Reference = Kept;
	FormClock = 0.;
	RefreshNow();
}

void UEvoLineagePageWidget::HandleRoot(int32 RootId)
{
	// The most numerous of that lineage, otherwise the last of those who are gone.
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation) { return; }
	int32 Best = RootId;
	float Most = -1.f;
	for (const FEvoSpecies& S : Simulation->GetAllSpecies())
	{
		const float Score = S.LineageId != RootId ? -1.f : S.bExtinct ? 1.e-6f * S.ExtinctTime : 1.f + CountAlive(*this, S.Id);
		if (Score > Most) { Most = Score; Best = S.Id; }
	}
	Show(Best);
}

void UEvoLineagePageWidget::HandlePage()
{
	const AEvoPlayerController* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowSpecies(Species); }
}

void UEvoLineagePageWidget::HandleOther()
{
	if (Reference != INDEX_NONE && !bPicking) { Reference = INDEX_NONE; bBirth = false; }
	else { bPicking = !bPicking; }
	FormClock = 0.;
	RefreshNow();
}

void UEvoLineagePageWidget::Move(int32 Step)
{
	MiddleForm = FMath::Clamp(MiddleForm + Step, 0, FMath::Max(NumKept - 1, 0));
	FormClock = 0.;
	RefreshNow();
}

void UEvoLineagePageWidget::SetFilter(EEvoTreeFilter InFilter)
{
	Filter = InFilter;
	TreeClock = 0.;
	RefreshNow();
}

void UEvoLineagePageWidget::SetNumbers(bool bShown)
{
	bNumbers = bShown;
	FormClock = 0.;
	RefreshNow();
}

// ------------------------------------------------------------------------------------------------ Reading

void UEvoLineagePageWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const FEvoSpecies* S = Simulation && Simulation->HasWorld() ? Simulation->FindSpecies(Species) : nullptr;
	if (!IsOpen() || !S) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	SetText(HeadingText, bBirth ? FText::Format(LOCTEXT("Born", "A species is born: the {0}"), S->Name) : LOCTEXT("TreeName", "The tree of life"));
	for (int32 I = 0; I < 3; ++I)
	{
		const bool bThis = I == int32(Filter);
		if (UWidget* Mark = Named<UWidget>(TEXT("FilterMark"), I)) { Mark->SetVisibility(bThis ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
		if (UTextBlock* Text = Named<UTextBlock>(TEXT("FilterText"), I)) { Text->SetColorAndOpacity(FSlateColor(bThis ? Style.Ivory : Style.Quiet)); }
	}
	SetShown(NumbersMark, bNumbers);
	SetShown(FormPart, !bNumbers);
	SetShown(NumberPart, bNumbers);
	const double Now = FPlatformTime::Seconds();
	if (Now - TreeClock > 2.) { TreeClock = Now; ReadTree(); }
	// A living species changes slowly: its forms are looked at again every ten seconds, and at once when the player asks for others.
	if (Now - FormClock > 10.) { FormClock = Now; ReadForms(); }
	ShowPictures();
	PlaceNames();
	// The buttons of the strip keep their place, whatever the size of the letters: the story takes the rest.
	if (USizeBox* Story = Named<USizeBox>(TEXT("StoryFrame")))
	{
		float Taken = 76.f + 44.f + 24.f + 4.f + 12.f + 24.f;
		for (const UWidget* One : TArray<const UWidget*>{ OtherButton, PageButton, NumbersButton, StoryNote }) { if (One->IsVisible()) { Taken += float(One->GetDesiredSize().X); } }
		if (LastWidth > 1.f) { Story->SetMaxDesiredWidth(FMath::Max(200.f, LastWidth - Taken)); }
	}
	SetText(OtherText, bPicking ? LOCTEXT("Pick", "Choose a species in the tree") : Reference == INDEX_NONE ? LOCTEXT("Other", "Compare with another species") : LOCTEXT("OtherBack", "Back to the first ones"));
}

void UEvoLineagePageWidget::ReadTree()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const TArray<FEvoSpecies>& All = Simulation->GetAllSpecies();
	const FEvoSpecies& S = *Simulation->FindSpecies(Species);
	const int32 Lineage = S.LineageId;

	// "Living": those who live, and the ancestors that lead to them.
	TSet<int32> Shown;
	for (const FEvoSpecies& One : All)
	{
		if (One.LineageId != Lineage || (Filter == EEvoTreeFilter::Living && One.bExtinct && One.Id != Species)) { continue; }
		for (const FEvoSpecies* Up = &One; Up && !Shown.Contains(Up->Id); Up = Simulation->FindSpecies(Up->ParentSpeciesId)) { Shown.Add(Up->Id); }
	}
	TArray<FEvoBranch> Branches;
	TMap<int32, int32> Places;
	Rows.Reset();
	for (const FEvoSpecies& One : All)
	{
		if (!Shown.Contains(One.Id)) { continue; }
		FEvoBranch& B = Branches.AddDefaulted_GetRef();
		Places.Add(One.Id, Branches.Num() - 1);
		B.SpeciesId = One.Id;
		B.Parent = Places.Contains(One.ParentSpeciesId) ? Places[One.ParentSpeciesId] : INDEX_NONE;
		B.Born = One.FoundedTime;
		B.End = One.bExtinct ? FMath::Max(One.ExtinctTime, One.FoundedTime + 0.1f) : -1.f;
		B.Number = EvoSpeciesTell::Curve(*Simulation, One);
		B.Alive = CountAlive(*this, One.Id);
		B.Name = One.Name;
		EvoSpeciesTell::Split(*Simulation, One, B.SplitTitle, B.SplitLine);
		B.EndLine = EvoSpeciesTell::End(*Simulation, One);
		B.Shade = Filter == EEvoTreeFilter::Gone ? (One.bExtinct ? 1.9f : 0.3f) : 1.f;
	}
	const FEvoSpecies* Root = Branches.IsEmpty() ? nullptr : Simulation->FindSpecies(Branches[0].SpeciesId);
	const float From = Root ? Root->FoundedTime : 0.f, To = FMath::Max(Simulation->GetSimTime(), From + 1.f);
	int32 Cell = INDEX_NONE;
	for (const FEvoCreature& C : Simulation->GetCreatures()) { if (C.bAlive && C.SpeciesId == Species) { Cell = C.Cell; break; } }
	SetShown(LonelyText, Branches.Num() == 1);
	Tree->SetTree(MoveTemp(Branches), EvoSpeciesTell::Years(*Simulation, From, To, 8, Cell), To);
	Tree->SetChosen(Species);

	// ---- One portrait for each lineage, the most numerous first
	struct FRoot { int32 Id; int32 Alive; };
	TArray<FRoot> Roots;
	for (const FEvoSpecies& One : All)
	{
		if (One.Id == One.LineageId || One.ParentSpeciesId == INDEX_NONE) { Roots.Add({ One.Id, 0 }); }
		if (FRoot* Of = Roots.FindByPredicate([&One](const FRoot& R) { return R.Id == One.LineageId; })) { Of->Alive += CountAlive(*this, One.Id); }
	}
	Roots.StableSort([](const FRoot& A, const FRoot& B) { return A.Alive > B.Alive; });
	for (int32 I = 0; I < MaxRoots; ++I)
	{
		const bool bThere = Roots.Num() > 1 && Roots.IsValidIndex(I) && !bBirth;
		SetShown(Named<UWidget>(TEXT("RootBox"), I), bThere);
		if (!bThere) { continue; }
		if (UEvoIdButton* Button = Named<UEvoIdButton>(TEXT("Root"), I)) { Button->Id = Roots[I].Id; }
		if (UEvoPortraitDisc* Disc = Named<UEvoPortraitDisc>(TEXT("RootDisc"), I))
		{
			Disc->SetGone(Roots[I].Alive == 0);
			Disc->SetChosen(Roots[I].Id == Lineage);
		}
	}
}

void UEvoLineagePageWidget::ShowPictures()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const TArray<FEvoBranch>& Branches = Tree->GetBranches();
	auto Founder = [](const FEvoSpecies& One) { return FEvoForm(One.Archetype, One.TypeSpecimen.CreatureId != INDEX_NONE ? One.TypeSpecimen.Genome : One.FounderGenome); };
	if (const FEvoSpecies* Root = Branches.IsEmpty() ? nullptr : Simulation->FindSpecies(Branches[0].SpeciesId)) { RootPortrait->ShowForm(Founder(*Root)); }
	for (int32 I = 0; I < MaxRoots; ++I)
	{
		const UEvoIdButton* Button = Named<UEvoIdButton>(TEXT("Root"), I);
		UEvoPortraitDisc* Disc = Named<UEvoPortraitDisc>(TEXT("RootDisc"), I);
		const FEvoSpecies* One = Button && Disc && Named<UWidget>(TEXT("RootBox"), I)->IsVisible() ? Simulation->FindSpecies(Button->Id) : nullptr;
		if (One && One->bExtinct) { Disc->ShowForm(Founder(*One)); }
		else if (One) { Disc->ShowSpecies(One->Id); }
	}
	for (int32 I = 0; I < 3 && !bNumbers; ++I)
	{
		UEvoFigure* Figure = Named<UEvoFigure>(TEXT("Form"), I);
		if (Figure && Forms.IsValidIndex(Spots[I])) { Figure->ShowForm(Forms[Spots[I]].Body, Scale); }
	}
}

void UEvoLineagePageWidget::PlaceNames()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const TArray<FEvoBranch>& Branches = Tree->GetBranches();
	const auto* Frame = Cast<UCanvasPanelSlot>(Tree->Slot);
	if (!Frame || Branches.IsEmpty() || Tree->GetPlace(INDEX_NONE) < 0.f) { LastWidth = 0.f; return; }
	const float Up = float(Frame->GetPosition().Y), Across = float(Frame->GetPosition().X);
	Rows.Reset();
	for (const int32 I : Tree->GetLayout().Order) { if (Branches.IsValidIndex(I) && Branches[I].End < 0.f && Rows.Num() < MaxRows) { Rows.Add(I); } }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const float Gap = Tree->GetLayout().Height / FMath::Max(Rows.Num(), 1);
	// Large with their number under the name, then smaller, then on one line.
	const float Side = Gap >= 84.f ? 70.f : Gap >= 58.f ? 48.f : FMath::Clamp(Gap - 6.f, 20.f, 40.f);
	const bool bOneLine = Gap < 58.f;
	for (int32 I = 0; I < MaxRows; ++I)
	{
		UWidget* Whole = Named<UWidget>(TEXT("RowBox"), I);
		SetShown(Whole, Rows.IsValidIndex(I));
		if (!Whole || !Rows.IsValidIndex(I)) { continue; }
		const FEvoBranch& B = Branches[Rows[I]];
		if (UEvoIdButton* Button = Named<UEvoIdButton>(TEXT("Row"), I)) { Button->Id = B.SpeciesId; }
		if (USizeBox* Box = Named<USizeBox>(TEXT("RowSize"), I)) { Box->SetWidthOverride(Side); Box->SetHeightOverride(Side); }
		if (UEvoPortraitDisc* Disc = Named<UEvoPortraitDisc>(TEXT("RowDisc"), I))
		{
			if (Disc->Diameter != Side) { Disc->Diameter = Side; Disc->SynchronizeProperties(); }
			Disc->SetChosen(B.SpeciesId == Species);
			Disc->ShowSpecies(B.SpeciesId);
		}
		const FText Number = FText::AsNumber(B.Alive);
		SetText(Named<UTextBlock>(TEXT("RowName"), I), bOneLine ? FText::Format(LOCTEXT("NameNumber", "{0} · {1}"), B.Name, Number) : B.Name);
		UTextBlock* Count = Named<UTextBlock>(TEXT("RowCount"), I);
		SetShown(Count, !bOneLine);
		SetText(Count, FText::Format(LOCTEXT("Alive", "{0} {0}|plural(one=alive,other=alive)"), B.Alive));
		if (UTextBlock* Name = Named<UTextBlock>(TEXT("RowName"), I)) { Name->SetColorAndOpacity(FSlateColor(Filter == EEvoTreeFilter::Gone ? Style.Quiet : Style.Ivory)); }
		if (auto* Place = Cast<UCanvasPanelSlot>(Whole->Slot)) { Place->SetPosition(FVector2D(Across + Tree->GetLayout().GetRight() + 24.f, Up + Tree->GetPlace(B.SpeciesId))); }
	}
	if (auto* Place = Cast<UCanvasPanelSlot>(RootPortrait->Slot)) { Place->SetPosition(FVector2D(Across + 114.f, Up + Tree->GetPlace(INDEX_NONE))); }
}

TArray<const FEvoAncestorForm*> UEvoLineagePageWidget::ReadHistory(const FEvoSpecies& S) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	TArray<const FEvoAncestorForm*> Out;
	const TArray<int32> Way = Simulation->GetSpeciesAncestry(S.Id);
	for (int32 I = Way.Num() - 1; I >= 0; --I)
	{
		// What a mother became after the split belongs to her own branch.
		const FEvoSpecies* Next = I > 0 ? Simulation->FindSpecies(Way[I - 1]) : nullptr;
		if (const FEvoSpecies* One = Simulation->FindSpecies(Way[I])) { for (const FEvoAncestorForm& Form : One->AncestorForms) { if (!Next || Form.Time <= Next->FoundedTime) { Out.Add(&Form); } } }
	}
	return Out;
}

void UEvoLineagePageWidget::ReadForms()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoGenomeConfig* Genome = Simulation->GetGenomeConfig();
	const FEvoSpecies& S = *Simulation->FindSpecies(Species);
	const FEvoSpecies& Root = *EvoSpeciesTell::First(*Simulation, S);
	UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	if (!Portraits || !Genome) { return; }
	auto Body = [&](const FEvoSpecies& One)
	{
		// A living species stands for itself by a real animal; one that is gone, by the last the records kept.
		FEvoForm Form(One.Archetype, One.AncestorForms.IsEmpty() ? One.FounderGenome : One.AncestorForms.Last().MeanGenome);
		const FEvoSpecimenRecord* Last = One.bExtinct ? One.Specimens.FindByPredicate([](const FEvoSpecimenRecord& R) { return R.Kind == EEvoSpecimenKind::Last; }) : nullptr;
		if (Last) { Form.Genome = Last->Genome; }
		else if (!One.bExtinct) { Portraits->MakeForm(One.Id, Form); }
		return Form;
	};
	auto Away = [&](const FEvoGenome& A, const FEvoGenome& B)
	{
		float Sum = Genome->GeneticDistance(A, B);
		for (int32 M = 0; M < Genome->NumModules(); ++M) { Sum += 0.06f * FMath::Abs(A.GetModule(M) - B.GetModule(M)); }
		return Sum;
	};

	Forms.Reset();
	const FEvoSpecies* Other = Simulation->FindSpecies(Reference);
	FForm First, Last;
	First.Body = Other ? Body(*Other) : FEvoForm(Root.Archetype, Root.TypeSpecimen.CreatureId != INDEX_NONE ? Root.TypeSpecimen.Genome : Root.FounderGenome);
	First.Time = Other ? Other->FoundedTime : Root.FoundedTime;
	First.Generation = Other ? Other->MaxGeneration : Root.FoundedGeneration;
	First.Date = Other ? Other->Name : Root.FoundedTime < 1.f ? LOCTEXT("FirstDay", "On the first day") : LOCTEXT("Arrival", "When they arrived");
	Last.Body = Body(S);
	Last.Time = S.bExtinct ? S.ExtinctTime : Simulation->GetSimTime();
	Last.Generation = S.MaxGeneration;
	Last.Date = S.bExtinct ? LOCTEXT("AtTheEnd", "At the end") : LOCTEXT("Today", "Today");
	Forms.Add(First);

	// ---- In the middle: the form as far as it can be from both ends, unless the player goes along them
	const TArray<const FEvoAncestorForm*> History = ReadHistory(S);
	NumKept = History.Num();
	const bool bMoved = Away(First.Body.Genome, Last.Body.Genome) >= 0.03f;
	if (MiddleForm == INDEX_NONE && bMoved)
	{
		float Best = 0.02f;
		const float Span = FMath::Max(Last.Time - Root.FoundedTime, 1.f);
		for (int32 I = 0; I < History.Num(); ++I)
		{
			const float Through = (History[I]->Time - Root.FoundedTime) / Span;
			if (Through < 0.1f || Through > 0.9f) { continue; }
			const float Gap = FMath::Min(Away(First.Body.Genome, History[I]->MeanGenome), Away(History[I]->MeanGenome, Last.Body.Genome));
			if (Gap > Best) { Best = Gap; MiddleForm = I; }
		}
	}
	const bool bMiddle = History.IsValidIndex(MiddleForm);
	if (bMiddle)
	{
		FForm& Middle = Forms.AddDefaulted_GetRef();
		Middle.Body = FEvoForm(S.Archetype, History[MiddleForm]->MeanGenome);
		Middle.Time = History[MiddleForm]->Time;
		Middle.Generation = History[MiddleForm]->Generation;
		Middle.Date = EvoSpeciesTell::LongAgo(*Simulation, Middle.Time);
	}
	if (bMoved || bMiddle || Other) { Forms.Add(Last); }

	SetText(StoryText, Other ? FText::Format(LOCTEXT("Beside", "The {0} beside the {1}"), Other->Name, S.Name) : EvoSpeciesTell::Story(*Simulation, S, bMoved));
	const float Apart = Genome->GeneticDistance(First.Body.Genome, Last.Body.Genome);
	SetText(StoryNote, !bNumbers ? FText::Format(LOCTEXT("SameScale", "{0} {0}|plural(one=form,other=forms), at the same scale"), Forms.Num())
		: S.SplitDistance > 0.f ? FText::Format(LOCTEXT("Distances", "genes {0} apart from the first form · {1} from their mother at the split"), FText::AsPercent(Apart), FText::AsPercent(S.SplitDistance)) : FText::Format(LOCTEXT("Distance", "genes {0} apart from the first form"), FText::AsPercent(Apart)));

	// ---- On the screen: two forms stand at both ends, three in their order
	Spots[0] = 0;
	Spots[1] = Forms.Num() == 3 ? 1 : INDEX_NONE;
	Spots[2] = Forms.Num() > 1 ? Forms.Num() - 1 : INDEX_NONE;
	Scale = 0.f;
	if (!bNumbers) { for (const FForm& Form : Forms) { Scale = FMath::Max(Scale, Portraits->MeasureForm(Form.Body)); } }
	for (int32 I = 0; I < 3; ++I)
	{
		const bool bThere = Forms.IsValidIndex(Spots[I]);
		UEvoFigure* Figure = Named<UEvoFigure>(TEXT("Form"), I);
		SetShown(Figure, bThere);
		SetShown(Named<UWidget>(TEXT("DateBox"), I), bThere);
		if (!Figure || !bThere) { continue; }
		const FForm& Form = Forms[Spots[I]];
		Figure->SetGone(I == 0 && Other ? Other->bExtinct : I == 2 && S.bExtinct);
		SetText(Named<UTextBlock>(TEXT("FormDate"), I), Form.Date);
	}
	SetShown(OlderButton->GetParent(), Forms.Num() == 3);
	SetShown(NewerButton->GetParent(), Forms.Num() == 3);
	OlderButton->SetIsEnabled(MiddleForm > 0);
	NewerButton->SetIsEnabled(MiddleForm + 1 < NumKept);
	for (int32 I = 0; I < 2; ++I)
	{
		// With two forms, one change between them, in the middle.
		const bool bThere = Forms.Num() == 3 || (Forms.Num() == 2 && I == 0);
		SetShown(Named<UWidget>(TEXT("ChangeBox"), I), bThere);
		if (!bThere) { continue; }
		SetText(Named<UTextBlock>(TEXT("ChangeText"), I), Lines(EvoSpeciesTell::Steps(*Simulation, S.Archetype, Forms[I].Body.Genome, Forms[I + 1].Body.Genome)));
	}
	LastWidth = 0.f;

	// ---- Every gene of the forms, the furthest apart first
	if (!bNumbers) { return; }
	TArray<int32> Order;
	for (int32 G = 0; G < Genome->NumGenes(); ++G) { Order.Add(G); }
	auto Gap = [&](int32 G) { return FMath::Abs(Forms.Last().Body.Genome.Genes[G] - Forms[0].Body.Genome.Genes[G]); };
	Order.StableSort([&](int32 A, int32 B) { return Gap(A) > Gap(B); });
	const int32 All = Order.Num() + Genome->NumModules(), PerBlock = FMath::DivideAndRoundUp(All + 1, 3);
	for (int32 Block = 0; Block < 3; ++Block)
	{
		TArray<FText> Names, Values[3];
		for (int32 I = Block * PerBlock; I < FMath::Min((Block + 1) * PerBlock, All + 1); ++I)
		{
			const bool bGeneration = I == 0, bGene = !bGeneration && I - 1 < Order.Num();
			const int32 Which = bGeneration ? 0 : bGene ? Order[I - 1] : I - 1 - Order.Num();
			Names.Add(bGeneration ? LOCTEXT("Generation", "Generation") : bGene ? Genome->Genes[Which].DisplayName : Genome->Modules[Which].DisplayName);
			for (int32 F = 0; F < Forms.Num(); ++F) { Values[F].Add(bGeneration ? FText::AsNumber(Forms[F].Generation) : bGene ? FText::AsPercent(Forms[F].Body.Genome.Genes[Which]) : FText::AsNumber(Forms[F].Body.Genome.GetModule(Which))); }
		}
		SetText(Named<UTextBlock>(TEXT("TraitNames"), Block), Lines(Names));
		for (int32 F = 0; F < 3; ++F)
		{
			SetText(Named<UTextBlock>(*FString::Printf(TEXT("TraitValues%d_"), Block), F), Lines(Values[F]));
			SetText(Named<UTextBlock>(*FString::Printf(TEXT("TraitHead%d_"), Block), F), Forms.IsValidIndex(F) ? Forms[F].Date : FText::GetEmpty());
		}
	}
}

void UEvoLineagePageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!IsOpen()) { return; }
	const float Width = float(Geometry.GetLocalSize().X);
	if (Width <= 1.f) { return; }
	if (Width != LastWidth)
	{
		LastWidth = Width;
		// The forms keep their share of the width; the changes stand halfway between them.
		const float Share[3] = { 0.148f, 0.482f, 0.826f }, Wide = FMath::Min(430.f, 0.224f * Width);
		const FIntPoint Shape = UEvoUIStyle::Get().Portrait.FormResolution;
		for (int32 I = 0; I < 3; ++I)
		{
			UEvoFigure* Figure = Named<UEvoFigure>(TEXT("Form"), I);
			if (!Figure) { continue; }
			const float Tall = Wide * Shape.Y / FMath::Max(Shape.X, 1);
			Figure->SetDesiredSizeOverride(FVector2D(Wide, Tall));
			if (auto* Frame = Cast<UCanvasPanelSlot>(Figure->Slot)) { Frame->SetPosition(FVector2D(Share[I] * Width, -32.f)); }
			if (UWidget* Date = Named<UWidget>(TEXT("DateBox"), I)) { if (auto* Frame = Cast<UCanvasPanelSlot>(Date->Slot)) { Frame->SetPosition(FVector2D(Share[I] * Width, Frame->GetPosition().Y)); } }
		}
		for (int32 I = 0; I < 2; ++I)
		{
			UWidget* Change = Named<UWidget>(TEXT("ChangeBox"), I);
			if (auto* Frame = Change ? Cast<UCanvasPanelSlot>(Change->Slot) : nullptr) { Frame->SetPosition(FVector2D((Forms.Num() == 2 ? 0.487f : I == 0 ? 0.317f : 0.653f) * Width, Frame->GetPosition().Y)); }
		}
		SetShown(StoryNote, Width > 1600.f || (bNumbers && Width > 1800.f));
		for (int32 Block = 0; Block < 3; ++Block) { for (int32 Form = 0; Form < 3; ++Form) { if (USizeBox* Column = Named<USizeBox>(*FString::Printf(TEXT("TraitColumn%d_"), Block), Form)) { Column->SetWidthOverride(Width > 1700.f ? 114.f : 84.f); } } }
		PlaceNames();
	}
}

bool UEvoLineagePageWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	FVector2D Place;
	const FEvoSpecies* S = IsOpen() && Simulation ? Simulation->FindSpecies(Tree->GetHot(Place)) : nullptr;
	if (!S) { return false; }
	const FGeometry& Whole = Tree->GetCachedGeometry();
	OutAnchor = Whole.MakeChild(FVector2f(20.f, 20.f), FSlateLayoutTransform(FVector2f(Place) - FVector2f(10.f)));
	OutTip.Title = S->Name;
	TArray<FText> Parts = { EvoSpeciesTell::Origin(*Simulation, *S) };
	const FText Split = S->DescribeSplit();
	if (!Split.IsEmpty()) { Parts.Add(FText::Format(LOCTEXT("TipSplit", "{0} Genes {1} apart that day."), Split, FText::AsPercent(S->SplitDistance))); }
	Parts.Add(S->bExtinct ? FText::Format(LOCTEXT("TipGone", "{0}. {1} at their best."), EvoTell::Capital(EvoSpeciesTell::End(*Simulation, *S)), FText::AsNumber(S->PeakPopulation))
		: FText::Format(LOCTEXT("TipAlive", "{0} {0}|plural(one=alive,other=alive), generation {1}."), CountAlive(*this, S->Id), FText::AsNumber(S->MaxGeneration)));
	OutTip.Body = Lines(Parts);
	OutTip.Note = bPicking ? LOCTEXT("TipPick", "A click puts it on the left") : S->Id == Species ? LOCTEXT("TipPage", "A click opens its page") : LOCTEXT("TipChoose", "A click lights its way");
	return true;
}

#undef LOCTEXT_NAMESPACE
