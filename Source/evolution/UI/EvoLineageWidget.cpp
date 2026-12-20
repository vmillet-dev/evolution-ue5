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
		const float Indent = FMath::Min(6, S.LineageDepth) * 12.f;
		Node->WrapLabel(182.f - Indent);
		Node->SetPadding(FMargin(Indent, 2.f, 4.f, 2.f));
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
	// The body plan of each form gives its silhouette: trunk, neck, tail, legs (none to four pairs), a biped upright.
	FEvoBodyPlan Plans[3];
	float Fit = 1.e6f;
	for (int32 I = 0; I < 3; ++I)
	{
		Plans[I] = Config.ComputeBodyPlan(Forms[I]);
		const float SizeScale = 0.72f + 0.54f * Config.GetBodySize(Forms[I]);
		const float Width = (Plans[I].TotalLength + 0.6f) * SizeScale, Height = (Plans[I].HeadHeight + Plans[I].HeadLength + 0.4f) * SizeScale;
		Fit = FMath::Min(Fit, FMath::Min(static_cast<float>(Size.X / 3. - 16.) / FMath::Max(Width, 0.1f), static_cast<float>(Size.Y - 24.) / FMath::Max(Height, 0.1f)));
	}
	for (int32 I = 0; I < 3; ++I)
	{
		const auto& G = Forms[I];
		const FEvoBodyPlan& B = Plans[I];
		auto Gene = [&](FName Id) { return G.Get(Config.FindGene(Id)); };
		auto Level = [&](FName Id) { return Config.GetModuleLevel(G, Id); };
		// One girth in pixels, common to the three forms so their sizes compare; 1 old unit = 1/36 girth.
		const float U = FMath::Clamp(Fit, 4.f, 40.f) * (0.72f + 0.54f * Config.GetBodySize(G));
		const float Scale = U / 36.f;
		const float Fur = Gene(TEXT("Fur"));
		const auto Coat = FMath::Lerp(FLinearColor(G.Hue * 360, 0.15f + 0.85f * Gene(TEXT("Pigment")), 0.85f).HSVToLinearRGB(), FLinearColor::White, Fur * 0.55f);
		const FVector2D Base = Origin + FVector2D((I + 0.5) * Size.X / 3., Size.Y - 12.);
		auto Line = [&](FVector2D A, FVector2D C, float Width, FLinearColor Color)
		{
			TArray<FVector2D> Points = { A, C };
			FSlateDrawElement::MakeLines(Elements, ++Z, Paint, Points, ESlateDrawEffect::None, Color, true, FMath::Max(1.f, Width));
		};
		auto Oval = [&](FVector2D C, float RX, float RY, FLinearColor Color)
		{
			// Horizontal strokes approximate an ellipse.
			const float Step = FMath::Max(1.5f, 2.f * Scale);
			for (float Row = -RY; Row <= RY; Row += Step)
			{
				const float W = RX * FMath::Sqrt(FMath::Max(0.f, 1.f - FMath::Square(Row / FMath::Max(RY, 0.1f))));
				Line(C + FVector2D(-W, Row), C + FVector2D(W, Row), Step + 0.5f, Color);
			}
		};
		// Side view in girths (X forward, Y up), then pixels from the common baseline.
		auto At = [&](float X, float Y) { return Base + FVector2D(X * U, -Y * U); };
		const float Radius = 0.5f * B.Girth;
		const bool bLegless = B.LegPairs == 0, bBiped = B.LegPairs == 1;
		const float Pitch = bBiped ? FMath::DegreesToRadians(26.f) * (3.f * B.Balance - 2.f) : 0.f;
		const FVector2D Axis(FMath::Cos(Pitch), FMath::Sin(Pitch));
		const float Height = bLegless ? Radius : B.LegLength * 0.8f + Radius * 0.45f;
		const FVector2D Centre(bBiped ? 0.15f * B.TrunkLength * Axis.X : 0.f, Height + (bBiped ? 0.15f * B.TrunkLength * Axis.Y : 0.f));
		const FVector2D Back = Centre - Axis * (0.5f * B.TrunkLength), Front = Centre + Axis * (0.5f * B.TrunkLength);
		// Legs behind the body (darker), then the tail, trunk beads, neck and head.
		for (int32 L = 0; L < B.LegPairs; ++L)
		{
			const FVector2D Hip = bBiped ? FVector2D(0.f, Height) : Centre + Axis * (B.TrunkLength * FMath::Lerp(0.34f, -0.34f, B.LegPairs == 1 ? 0.5f : float(L) / (B.LegPairs - 1)));
			const float Thick = 0.22f * U;
			Line(At(Hip.X, Hip.Y), At(Hip.X - 0.12f * B.LegLength, 0.f), Thick, Coat * 0.48f);
			Line(At(Hip.X + 0.1f, Hip.Y), At(Hip.X + 0.12f * B.LegLength, 0.f), Thick, Coat * 0.78f);
		}
		if (B.TailLength > 0.f)
		{
			const float Droop = bBiped ? -0.1f : -0.35f;
			const FVector2D Tip = Back - FVector2D(FMath::Cos(Droop), -FMath::Sin(Droop)) * B.TailLength * (bLegless ? 1.f : 0.9f);
			const int32 Steps = FMath::Clamp(FMath::CeilToInt(B.TailLength / 0.3f), 2, 12);
			for (int32 K = 0; K <= Steps; ++K)
			{
				const float T = float(K) / Steps;
				const FVector2D P = FMath::Lerp(Back, bLegless ? FVector2D(Back.X - B.TailLength, Radius * 0.6f) : Tip, T);
				Oval(At(P.X, FMath::Max(P.Y, Radius * 0.3f)), Radius * 0.55f * (1.f - 0.8f * T) * U, Radius * 0.55f * (1.f - 0.8f * T) * U, Coat * 0.9f);
			}
		}
		const int32 TrunkSteps = FMath::Clamp(FMath::CeilToInt(B.TrunkLength / 0.25f), 3, 24);
		for (int32 K = 0; K <= TrunkSteps; ++K)
		{
			const FVector2D P = FMath::Lerp(Back, Front, float(K) / TrunkSteps);
			Oval(At(P.X, P.Y), (Radius + 0.04f * Fur) * U, (Radius + 0.06f * Fur) * U, Coat);
		}
		const float NeckAngle = bLegless ? 0.35f : 0.62f + 0.25f * FMath::Min(1.f, B.NeckLength / 1.5f);
		const FVector2D NeckBase = Front - Axis * (0.2f * Radius);
		const FVector2D NeckTip = NeckBase + FVector2D(FMath::Cos(NeckAngle), FMath::Sin(NeckAngle)) * B.NeckLength;
		const int32 NeckSteps = FMath::Clamp(FMath::CeilToInt(B.NeckLength / 0.25f), 1, 12);
		for (int32 K = 0; K <= NeckSteps; ++K)
		{
			const float T = float(K) / NeckSteps;
			const FVector2D P = FMath::Lerp(NeckBase, NeckTip, T);
			Oval(At(P.X, P.Y), Radius * FMath::Lerp(0.62f, 0.42f, T) * U, Radius * FMath::Lerp(0.62f, 0.42f, T) * U, Coat);
		}
		// Organs on the trunk and the head, placed with the old unit (36 per girth) around their bone.
		const FVector2D Body = At(Centre.X, Centre.Y);
		auto OnBody = [&](float X, float Y) { return Body + FVector2D(X, Y) * Scale; };
		if (int32 Shell = Level(TEXT("Shell"))) { Oval(OnBody(-3, -11), 0.75f * B.TrunkLength * 18.f * Scale, (8 + 4 * Shell) * Scale, Coat * 0.4f); }
		if (int32 Skin = Level(TEXT("Membrane"))) { Oval(OnBody(-3, 3), (19 + 3 * Skin) * Scale * B.TrunkLength / 1.8f, (2 + 2 * Skin) * Scale, Coat * 1.5f); }
		if (int32 Fins = Level(TEXT("Fins"))) { Line(OnBody(0, 3), OnBody(-12, 12. + Fins * 4), 7 * Scale, Coat * 0.6f); }
		if (int32 Claws = Level(TEXT("Claws")); Claws && !bLegless)
		{
			Line(OnBody(15, 8), OnBody(25. + 3 * Claws, 21), 4.f * Scale, Coat * 1.65f);
		}
		// Diets show on the head: browsers have a long head, insect eaters a thin snout, seed eaters a hard beak.
		const float Browse = Gene(TEXT("Browsing"));
		const FVector2D HeadCentre = At(NeckTip.X, NeckTip.Y) + FVector2D(10.f + 5.f * Browse, -2.f) * Scale;
		auto OnHead = [&](float X, float Y) { return HeadCentre + FVector2D(X - 29.f - 5.f * Browse, Y + 12.f) * Scale; };
		const float HeadFront = 45.f + 10.f * Browse;
		Oval(HeadCentre, (16 + 5 * Browse) * Scale, 14 * Scale, Coat * 1.2f);
		if (const float Insects = Gene(TEXT("Insectivory")); Insects >= 0.15f)
		{
			Line(OnHead(HeadFront - 3, -9), OnHead(HeadFront + 4 + 16 * Insects, -4), 3.5f * Scale, Coat * 0.82f);
		}
		if (const float Seeds = Gene(TEXT("Granivory")); Seeds >= 0.15f)
		{
			Line(OnHead(HeadFront - 4, -5), OnHead(HeadFront + 3 + 6 * Seeds, -1), (5.f + 4.f * Seeds) * Scale, FLinearColor(0.80f, 0.66f, 0.34f));
		}
		Oval(OnHead(21, -25), 4 * Scale, (4 + Gene(TEXT("HeatTolerance")) * 8) * Scale, Coat);
		if (int32 Horns = Level(TEXT("Horns"))) { Line(OnHead(38, -20), OnHead(46. + 5 * Horns, -30), 4 * Scale, FLinearColor::White); }
		if (int32 Sensors = Level(TEXT("Sensors"))) { Line(OnHead(29, -23), OnHead(34, -28. - Sensors * 6), 2 * Scale, Coat); }
		Oval(OnHead(34, -15), 4.5f * Scale, 4.5f * Scale, FLinearColor::White);
		Oval(OnHead(35, -15), 2.5f * Scale, 2.5f * Scale, Ink);
	}
	return Z;
}

#undef LOCTEXT_NAMESPACE
