// Evolution — family tree and comparison of inherited forms.
#include "UI/EvoLineageWidget.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Core/EvoPlayerController.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Rendering/DrawElements.h"

#define LOCTEXT_NAMESPACE "EvoLineage"

void UEvoLineageWidget::NativeConstruct()
{
	CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::CloseGallery);
	PinButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Pin);
	OriginButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Origin);
	OlderButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Older);
	NewerButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Newer);
	Super::NativeConstruct();
}

void UEvoLineageWidget::Show(int32 SpeciesId, bool bNew)
{
	const auto* Sim = GetSimulation();
	const FEvoSpecies* S = Sim ? Sim->FindSpecies(SpeciesId) : nullptr;
	if (!S) { return; }
	Subject = SpeciesId;
	bDiscovery = bNew;
	Reference = bNew ? S->ParentSpeciesId : INDEX_NONE;
	FormIndex = INDEX_NONE;
	SetVisibility(ESlateVisibility::Visible);
	BuildTree();
	Refresh();
}

void UEvoLineageWidget::CloseGallery()
{
	Subject = INDEX_NONE;
	SetVisibility(ESlateVisibility::Collapsed);
}

void UEvoLineageWidget::BuildTree()
{
	TreeList->ClearChildren();
	const auto* Sim = GetSimulation();
	if (!NodeClass || !Sim) { return; }
	// Depth-first order keeps descendants immediately under their parents.
	TArray<int32> Pending;
	TArray<TArray<int32>> Children;
	Children.SetNum(Sim->GetAllSpecies().Num());
	for (const auto& S : Sim->GetAllSpecies())
	{
		if (Children.IsValidIndex(S.ParentSpeciesId) && S.ParentSpeciesId < S.Id) { Children[S.ParentSpeciesId].Add(S.Id); }
		else { Pending.Insert(S.Id, 0); }
	}
	while (!Pending.IsEmpty())
	{
		const int32 Id = Pending.Pop();
		const auto& S = *Sim->FindSpecies(Id);
		auto* Node = CreateWidget<UEvoChoiceButtonWidget>(this, NodeClass);
		Node->OnChosen.AddDynamic(this, &ThisClass::SelectNode);
		const FText Label = S.bExtinct ? FText::Format(LOCTEXT("Lost", "{0} †"), S.Name) : S.Name;
		const auto* Parent = Sim->FindSpecies(S.ParentSpeciesId);
		Node->Setup(Id, Parent ? FText::Format(LOCTEXT("Branch", "↳ {0}"), Label) : Label,
			Parent ? FText::Format(LOCTEXT("From", "{0} → {1}\n{2}"), Parent->Name, S.Name, S.DescribeSplit()) : S.Name);
		Node->SetSelected(Id == Subject);
		Node->SetPadding(FMargin(FMath::Min(6, S.LineageDepth) * 12.f, 2.f, 4.f, 2.f));
		TreeList->AddChild(Node);
		if (Id == Subject) { TreeList->ScrollWidgetIntoView(Node); }
		for (int32 I = Children[Id].Num() - 1; I >= 0; --I) { Pending.Add(Children[Id][I]); }
	}
}

void UEvoLineageWidget::SelectNode(int32 Id)
{
	bDiscovery = false;
	Subject = Id;
	FormIndex = INDEX_NONE;
	if (auto* PC = GetEvoController()) { PC->SetInspectedSpecies(Id); }
	BuildTree();
	Refresh();
}

void UEvoLineageWidget::Pin() { Reference = Subject; Refresh(); }
void UEvoLineageWidget::Origin() { Reference = INDEX_NONE; Refresh(); }
void UEvoLineageWidget::Older() { --FormIndex; Refresh(); }
void UEvoLineageWidget::Newer() { ++FormIndex; Refresh(); }

void UEvoLineageWidget::Refresh()
{
	if (Subject == INDEX_NONE) { return; }
	const auto* Sim = GetSimulation();
	const auto* S = Sim ? Sim->FindSpecies(Subject) : nullptr;
	if (!S || !Sim->GetGenomeConfig()) { CloseGallery(); return; }
	if (TreeList->GetChildrenCount() != Sim->GetAllSpecies().Num()) { BuildTree(); }
	const auto& Config = *Sim->GetGenomeConfig();
	const auto* Compared = Sim->FindSpecies(Reference);
	const auto* Root = Sim->FindSpecies(S->LineageId);
	if (!Root) { Root = S; }

	auto Mean = [](const FEvoSpecies& Species)
	{
		FEvoGenome Result = Species.FounderGenome;
		FMemory::Memcpy(Result.Genes, Species.GeneMean.Values, sizeof(Result.Genes));
		Result.Hue = Species.MeanHue;
		for (int32 I = 0; I < Species.ModuleMean.Num(); ++I) { Result.SetModule(I, FMath::RoundToInt(Species.ModuleMean[I])); }
		return Result;
	};
	Forms[0] = Compared ? Mean(*Compared) : Root->FounderGenome;
	Forms[2] = Mean(*S);
	// A parent's forms after the split belong to its own branch.
	TArray<const FEvoAncestorForm*> History;
	const auto Path = Sim->GetSpeciesAncestry(Subject);
	for (int32 I = Path.Num() - 1; I >= 0; --I)
	{
		const float Until = I ? Sim->FindSpecies(Path[I - 1])->FoundedTime : MAX_flt;
		for (const auto& Form : Sim->FindSpecies(Path[I])->AncestorForms)
		{
			if (Form.Time <= Until) { History.Add(&Form); }
		}
	}
	if (FormIndex == INDEX_NONE) { FormIndex = History.Num() / 2; }
	FormIndex = FMath::Clamp(FormIndex, 0, FMath::Max(0, History.Num() - 1));
	const auto* Middle = History.IsValidIndex(FormIndex) ? History[FormIndex] : nullptr;
	Forms[1] = Middle ? Middle->MeanGenome : S->FounderGenome;
	OlderButton->SetIsEnabled(FormIndex > 0);
	NewerButton->SetIsEnabled(FormIndex + 1 < History.Num());
	SetText(Heading, bDiscovery ? FText::Format(LOCTEXT("New", "New species · suggested name {0}"), S->Name)
		: FText::Format(LOCTEXT("Family", "Lineage of the {0}"), S->Name));
	SetText(Reason, S->SplitKind != EEvoSplitKind::Unknown
		? FText::Format(LOCTEXT("Cause", "{0} Genetic distance at separation {1}."), S->DescribeSplit(), FText::AsPercent(S->SplitDistance))
		: LOCTEXT("Guide", "Pin a reference, then choose another species in the tree. † Extinct"));
	SetText(LeftLabel, Compared ? Compared->Name : FText::Format(LOCTEXT("Root", "Origin · {0}"), Root->Name));
	SetText(MiddleLabel, FText::Format(LOCTEXT("Form", "Generation {0} · {1} min"), FText::AsNumber(Middle ? Middle->Generation : S->FoundedGeneration),
		FText::AsNumber(FMath::RoundToInt((Middle ? Middle->Time : S->FoundedTime) / 60.f))));
	SetText(RightLabel, FText::Format(LOCTEXT("Today", "{0} · G{1}"), S->Name, FText::AsNumber(S->MaxGeneration)));

	TArray<int32> Order;
	for (int32 I = 0; I < Config.NumGenes(); ++I) { Order.Add(I); }
	auto Delta = [&](int32 I) { return FMath::Abs(Forms[2].Get(I) - Forms[0].Get(I)); };
	Order.StableSort([&](int32 A, int32 B) { return Delta(A) > Delta(B); });
	TArray<FText> Names, Values[3];
	for (int32 I : Order)
	{
		Names.Add(Config.Genes[I].DisplayName);
		for (int32 J = 0; J < 3; ++J) { Values[J].Add(FText::AsPercent(Forms[J].Get(I))); }
	}
	for (int32 I = 0; I < Config.NumModules(); ++I)
	{
		Names.Add(Config.Modules[I].DisplayName);
		for (int32 J = 0; J < 3; ++J) { Values[J].Add(FText::AsNumber(Forms[J].GetModule(I))); }
	}
	const FText Break = FText::AsCultureInvariant(TEXT("\n"));
	SetText(Traits, FText::Join(Break, Names));
	SetText(LeftValues, FText::Join(Break, Values[0]));
	SetText(MiddleValues, FText::Join(Break, Values[1]));
	SetText(RightValues, FText::Join(Break, Values[2]));
}

// Scaled side profiles use one common baseline and scale so stature stays comparable.
int32 UEvoLineageWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	int32 Z = Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bEnabled);
	const auto* Sim = GetSimulation();
	if (!Portraits || !Sim || !Sim->GetGenomeConfig()) { return Z; }
	const auto& Config = *Sim->GetGenomeConfig();
	// Cached geometries are in desktop space (they move with the window): keep only the frame's offset
	// inside this widget and draw in this widget's paint space.
	const FGeometry& Frame = Portraits->GetCachedGeometry();
	const FVector2D Size = Frame.GetLocalSize();
	if (Size.Y <= 0.) { return Z; }
	const FVector2D Origin = GetCachedGeometry().AbsoluteToLocal(Frame.GetAbsolutePosition());
	const FPaintGeometry Paint = Geometry.ToPaintGeometry();
	const FLinearColor Ink(0.018f, 0.031f, 0.05f);
	for (int32 I = 0; I < 3; ++I)
	{
		const auto& G = Forms[I];
		auto Gene = [&](FName Id) { return G.Get(Config.FindGene(Id)); };
		auto Level = [&](FName Id) { return Config.GetModuleLevel(G, Id); };
		const float Scale = 0.72f + 0.54f * Config.GetBodySize(G);
		const float Fur = Gene(TEXT("Fur"));
		const auto Coat = FMath::Lerp(FLinearColor(G.Hue * 360, 0.15f + 0.85f * Gene(TEXT("Pigment")), 0.85f).HSVToLinearRGB(), FLinearColor::White, Fur * 0.55f);
		const float Legs = 15.f + Gene(TEXT("Proportions")) * 20.f;
		const FVector2D Centre = Origin + FVector2D((I + 0.5) * Size.X / 3., Size.Y - 12. - (Legs + 14.) * Scale);
		auto Line = [&](FVector2D A, FVector2D B, float Width, FLinearColor Color)
		{
			TArray<FVector2D> Points = { Centre + A * Scale, Centre + B * Scale };
			FSlateDrawElement::MakeLines(Elements, ++Z, Paint, Points, ESlateDrawEffect::None, Color, true, Width * Scale);
		};
		auto Oval = [&](float X, float Y, float RX, float RY, FLinearColor Color)
		{
			// Horizontal strokes approximate an ellipse, including narrow legs and the eye.
			for (int32 Row = -FMath::FloorToInt(RY); Row <= RY; Row += 2)
			{
				const float W = RX * FMath::Sqrt(FMath::Max(0.f, 1.f - FMath::Square(Row / RY)));
				Line({X - W, Y + Row}, {X + W, Y + Row}, 2.5f, Color);
			}
		};
		const int32 Pairs = Config.GetLegPairs(G);
		for (int32 L = 0; L < Pairs; ++L)
		{
			const float X = Pairs == 1 ? 0.f : -18.f + L * 36.f / (Pairs - 1);
			Line({X, 7}, {X - 5, Legs + 14}, 5.f, Coat * 0.48f);
			Line({X + 4, 7}, {X + 8, Legs + 14}, 5.f, Coat * 0.78f);
		}
		if (int32 Tail = Level(TEXT("Tail")))
		{
			Line({-24, 0}, {-34. - Tail * 10, -8. - Tail * 6}, 6.f, Coat);
		}
		Oval(0, 0, 30 + 4 * Fur, 16 + 5 * Fur, Coat);
		if (int32 Shell = Level(TEXT("Shell"))) { Oval(-3, -11, 27, 8 + 4 * Shell, Coat * 0.4f); }
		if (int32 Skin = Level(TEXT("Membrane"))) { Oval(-3, 3, 19 + 3 * Skin, 2 + 2 * Skin, Coat * 1.5f); }
		if (int32 Fins = Level(TEXT("Fins"))) { Line({0, 3}, {-12, 12. + Fins * 4}, 7, Coat * 0.6f); }
		if (int32 Claws = Level(TEXT("Claws")))
		{
			Line({15, 8}, {25. + 3 * Claws, 21}, 4.f, Coat * 1.65f);
			Line({12, 12}, {21. + 3 * Claws, 24}, 3.f, Coat * 1.65f);
		}
		// Diets show on the head: browsers have a long head, insect eaters a thin snout, seed eaters a hard beak.
		const float Browse = Gene(TEXT("Browsing"));
		const float HeadFront = 45.f + 10.f * Browse;
		Oval(29 + 5 * Browse, -12, 16 + 5 * Browse, 14, Coat * 1.2f);
		if (const float Insects = Gene(TEXT("Insectivory")); Insects >= 0.15f)
		{
			Line({HeadFront - 3, -9}, {HeadFront + 4 + 16 * Insects, -4}, 3.5f, Coat * 0.82f);
		}
		if (const float Seeds = Gene(TEXT("Granivory")); Seeds >= 0.15f)
		{
			Line({HeadFront - 4, -5}, {HeadFront + 3 + 6 * Seeds, -1}, 5.f + 4.f * Seeds, FLinearColor(0.80f, 0.66f, 0.34f));
		}
		Oval(21, -25, 4, 4 + Gene(TEXT("HeatTolerance")) * 8, Coat);
		if (int32 Horns = Level(TEXT("Horns"))) { Line({38, -20}, {46. + 5 * Horns, -30}, 4, FLinearColor::White); }
		if (int32 Sensors = Level(TEXT("Sensors"))) { Line({29, -23}, {34, -28. - Sensors * 6}, 2, Coat); }
		Oval(34, -15, 4.5f, 4.5f, FLinearColor::White);
		Oval(35, -15, 2.5f, 2.5f, Ink);
	}
	return Z;
}

#undef LOCTEXT_NAMESPACE
