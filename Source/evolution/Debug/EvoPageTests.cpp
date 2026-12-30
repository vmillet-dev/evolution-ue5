// Evolution — checks of the full pages, and commands that open them for the captures.

#include "Debug/EvoPageTests.h"
#include "Debug/EvoFormerNames.h"

#if !UE_BUILD_SHIPPING
#include "Game/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulation.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoLineagePageWidget.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoSpeciesPageWidget.h"
#include "UI/EvoSpeciesTell.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTimeline.h"
#include "UI/EvoPagesWidget.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "HAL/IConsoleManager.h"

namespace EvoPageTests
{
	static AEvoPlayerController* PlayerOf(const UWorld* World) { return World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr; }

	/** Text of a widget of a page by its name. */
	static FString Said(const UUserWidget& Page, const FString& Name)
	{
		const auto* Text = Cast<UTextBlock>(EvoFormer::Find(Page, Name));
		return Text ? Text->GetText().ToString() : FString();
	}
	static bool IsShown(const UWidget* Widget)
	{
		if (!Widget) { return false; }
		for (const UWidget* Up = Widget; Up; Up = const_cast<UWidget*>(Up)->GetParent()) { if (Up->GetVisibility() == ESlateVisibility::Collapsed || Up->GetVisibility() == ESlateVisibility::Hidden) { return false; } }
		return true;
	}

	/** The sheet open tells the truth about its animal: name, kind, dates, relatives, genes; nothing that is shown is empty, and reading changes nothing. */
	static void CheckSheet(const UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoAnimalPageWidget& Page = *Hud.GetPages()->Make<UEvoAnimalPageWidget>();
		if (!Page.IsOpen()) { Why = TEXT("no sheet on screen"); return; }
		const uint32 Before = Sim.ComputeStateChecksum();
		Page.RefreshNow();
		if (Before != Sim.ComputeStateChecksum()) { Why += TEXT("reading changed the world; "); }
		const int32 Id = Page.GetCreature();
		const FEvoLifeRegistry& Life = Sim.GetLifeRegistry();
		const int32 Record = Life.Find(Id);
		const FEvoCreature* C = Sim.FindCreature(Id);
		const FEvoSpecies* Species = Sim.FindSpecies(C ? C->SpeciesId : Record != INDEX_NONE ? Life.Species[Record] : INDEX_NONE);
		if (Said(Page, TEXT("NameText")) != EvoNames::Of(Id).ToString()) { Why += TEXT("another name; "); }
		if (!Species || !Said(Page, TEXT("KindText")).Contains(Species->Name.ToString())) { Why += TEXT("its species is not told; "); }
		if (!Page.HasNumbers() && Page.Read().Contains(FString::FromInt(Id)) && Id > 99) { Why += TEXT("its number shows; "); }
		if (!Cast<UEvoFigure>(EvoFormer::Find(Page, TEXT("Figure")))->IsShown()) { Why += TEXT("the animal is not there; "); }
		auto Need = [&](const FString& Name) { if (IsShown(EvoFormer::Find(Page, Name)) && Said(Page, Name).IsEmpty()) { Why += FString::Printf(TEXT("%s is empty; "), *Name); } };
		auto Must = [&](const FString& Name) { if (!IsShown(EvoFormer::Find(Page, Name)) || Said(Page, Name).IsEmpty()) { Why += FString::Printf(TEXT("%s says nothing; "), *Name); } };
		switch (Page.GetTab())
		{
		case EEvoAnimalTab::Life:
		{
			Must(TEXT("WantText"));
			Must(TEXT("WhyText"));
			if (C) { for (int32 I = 0; I < 3; ++I) { Must(FString::Printf(TEXT("Need%d"), I)); Must(FString::Printf(TEXT("NeedWord%d"), I)); } }
			const auto* Line = Cast<UEvoTimeline>(EvoFormer::Find(Page, TEXT("LifeLine")));
			const TArray<FEvoMoment>& Moments = Line->GetMoments();
			if (Moments.Num() < 2) { Why += TEXT("a life without moments; "); }
			else if (Record != INDEX_NONE && FMath::Abs(Moments[0].Time - Life.Born[Record]) > 0.01f) { Why += TEXT("another birth; "); }
			const FEvoFamily Family = Sim.GetFamily(Id);
			int32 Young = 0;
			for (const FEvoMoment& M : Moments) { for (const int32 Child : Family.Children) { if (M.Look == EEvoMoment::Dot && FMath::Abs(M.Time - Life.Born[Child]) < 0.01f) { ++Young; break; } } }
			if (!Family.Children.IsEmpty() && Young == 0) { Why += TEXT("its young are not on the line; "); }
			break;
		}
		case EEvoAnimalTab::Body:
			if (Page.HasNumbers() && (C || !IsShown(EvoFormer::Find(Page, TEXT("LostText")))))
			{
				TArray<FString> Lines;
				Said(Page, TEXT("GeneNames")).ParseIntoArray(Lines, TEXT("\n"), false);
				const int32 All = Sim.GetGenomeConfig()->NumGenes() + Sim.GetGenomeConfig()->NumModules();
				if (Lines.Num() != All) { Why += FString::Printf(TEXT("%d genes and structures of %d; "), Lines.Num(), All); }
				for (const TCHAR* Column : { TEXT("GeneValues"), TEXT("GeneMeans"), TEXT("GeneFrom") }) { TArray<FString> Side; Said(Page, Column).ParseIntoArray(Side, TEXT("\n"), false); if (Side.Num() != All) { Why += FString::Printf(TEXT("%s has %d lines; "), Column, Side.Num()); } }
				Must(TEXT("BodyNumbers"));
			}
			else if (C)
			{
				for (int32 I = 0; I < 5; ++I) { Must(FString::Printf(TEXT("Skill%d"), I)); Must(FString::Printf(TEXT("SkillWord%d"), I)); }
				for (int32 I = 0; I < 3; ++I) { for (const TCHAR* Part : { TEXT("AssetName"), TEXT("AssetGain"), TEXT("AssetPrice") }) { Need(FString::Printf(TEXT("%s%d"), Part, I)); } }
				if (C->Origins.bKnown && !Said(Page, TEXT("OriginText0")).Contains(EvoNames::Of(C->ParentId).ToString())) { Why += TEXT("its mother is not named; "); }
			}
			break;
		case EEvoAnimalTab::Family:
		{
			const FEvoFamily Family = Sim.GetFamily(Id);
			const TArray<int32>& Shown = Page.GetRelatives();
			if (Shown.Num() < 16 || Shown[10] != Id) { Why += TEXT("it is not in its own family; "); break; }
			if (Family.Mother != INDEX_NONE && Shown[4] != Life.Ids[Family.Mother]) { Why += TEXT("its mother is missing; "); }
			if (Family.Father != INDEX_NONE && Shown[5] != Life.Ids[Family.Father]) { Why += TEXT("its father is missing; "); }
			int32 Young = 0;
			for (int32 I = 11; I < 16; ++I) { Young += Shown[I] != INDEX_NONE; }
			if (Young != FMath::Min(Family.Children.Num(), 5)) { Why += TEXT("its young are missing; "); }
			TSet<int32> Seen;
			for (int32 I = 0; I < Shown.Num(); ++I)
			{
				if (Shown[I] == INDEX_NONE) { continue; }
				if (Said(Page, FString::Printf(TEXT("KinName%d"), I)) != EvoNames::Of(Shown[I]).ToString()) { Why += TEXT("a relative under another name; "); }
				Need(FString::Printf(TEXT("KinRole%d"), I));
			}
			Must(TEXT("FamilyText"));
			break;
		}
		default:
			if (!C) { break; }
			for (int32 I = 0; I < 3; ++I) { Must(FString::Printf(TEXT("Factor%d"), I)); Must(FString::Printf(TEXT("FactorValue%d"), I)); }
			for (const TCHAR* Part : { TEXT("LandName0"), TEXT("LandWord0"), TEXT("LandName2") }) { Must(Part); }
			if (C->Diet == EEvoDiet::Herbivore) { Must(TEXT("FoodName0")); Must(TEXT("FoodWord0")); }
			break;
		}
		UE_LOG(LogEvolution, Display, TEXT("  sheet: %s"), *Page.Read().Replace(TEXT("\n"), TEXT(" | ")).Left(700));
	}

	/** The page of a species: its number is that of the line of the species, its curve ends today, every row says something, the numbers list every gene. */
	static void CheckKind(UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoSpeciesPageWidget& Page = *Hud.GetPages()->Make<UEvoSpeciesPageWidget>();
		const FEvoSpecies* S = Sim.FindSpecies(Page.GetSpecies());
		if (!Page.IsOpen() || !S) { Why = TEXT("no page of a species on screen"); return; }
		const uint32 Before = Sim.ComputeStateChecksum();
		Page.RefreshNow();
		if (Before != Sim.ComputeStateChecksum()) { Why += TEXT("reading changed the world; "); }
		auto Must = [&](const FString& Name) { if (!IsShown(EvoFormer::Find(Page, Name)) || Said(Page, Name).IsEmpty()) { Why += FString::Printf(TEXT("%s says nothing; "), *Name); } };
		if (Said(Page, TEXT("NameText")) != S->Name.ToString()) { Why += TEXT("another name; "); }
		const FEvoSpeciesReading* Now = UEvoCensusSubsystem::Get(&Hud)->Find(S->Id);
		if (Said(Page, TEXT("AliveText")) != FText::AsNumber(Now ? Now->Count : 0).ToString()) { Why += TEXT("another number than the line of the species; "); }
		for (const TCHAR* Name : { TEXT("OriginText"), TEXT("AliveWord"), TEXT("DeltaText"), TEXT("BackText") }) { Must(Name); }
		if (!Cast<UEvoFigure>(EvoFormer::Find(Page, TEXT("Figure")))->IsShown()) { Why += TEXT("the animal is not there; "); }
		const auto* History = Cast<UEvoTimeline>(EvoFormer::Find(Page, TEXT("History")));
		const TArray<FVector2f> Curve = EvoSpeciesTell::Curve(Sim, *S);
		const float To = S->bExtinct ? S->ExtinctTime : Sim.GetSimTime();
		// A species of a few seconds has no curve yet.
		if (To - S->FoundedTime > 5.f && (Curve.Num() < 2 || FMath::Abs(Curve[0].X - S->FoundedTime) > 0.1f || FMath::Abs(Curve.Last().X - To) > 0.1f)) { Why += TEXT("the curve does not go from the first day to the last; "); }
		if (EvoSpeciesTell::Years(Sim, S->FoundedTime, To).IsEmpty()) { Why += TEXT("no year under the curve; "); }
		for (const FEvoMoment& M : History->GetMoments()) { if (M.Time < S->FoundedTime - 0.1f || M.Time > FMath::Max(To, S->FoundedTime + 1.f) + 0.1f) { Why += TEXT("a moment out of its time; "); } }
		if (Page.HasNumbers())
		{
			const int32 All = Sim.GetGenomeConfig()->NumGenes() + Sim.GetGenomeConfig()->NumModules();
			for (const TCHAR* Column : { TEXT("GeneNames"), TEXT("GeneBefore"), TEXT("GeneNow"), TEXT("GeneSpread") }) { TArray<FString> Side; Said(Page, Column).ParseIntoArray(Side, TEXT("\n"), false); if (Side.Num() != All) { Why += FString::Printf(TEXT("%s has %d lines of %d; "), Column, Side.Num(), All); } }
			int32 Kept = 0;
			for (const FEvoSpecimenRecord& One : S->Specimens) { Kept += One.CreatureId != INDEX_NONE; }
			if (Page.GetHeroes().Num() != FMath::Min(Kept, 6)) { Why += TEXT("a remarkable animal is missing; "); }
			for (const TCHAR* Name : { TEXT("FactText2"), TEXT("FactText3"), TEXT("FactText4"), TEXT("GeneText") }) { Must(Name); }
		}
		else
		{
			const TArray<FEvoWeight> Weights = EvoSpeciesTell::Weights(Sim, *S);
			const TArray<FEvoMealShare> Meals = EvoSpeciesTell::Meals(Sim, *S);
			float Eaten = 0.f;
			for (const FEvoMealShare& Meal : Meals) { Eaten += Meal.Share; }
			if (Eaten > 1.001f || (!Meals.IsEmpty() && Eaten < 0.9f)) { Why += FString::Printf(TEXT("they eat %.0f %% of what they eat; "), 100.f * Eaten); }
			for (int32 I = 0; I < 3; ++I)
			{
				if (IsShown(EvoFormer::Find(Page, FString::Printf(TEXT("Weight%d"), I))) != Weights.IsValidIndex(I) || IsShown(EvoFormer::Find(Page, FString::Printf(TEXT("Meal%d"), I))) != Meals.IsValidIndex(I)) { Why += TEXT("a row too many or too few; "); }
				if (Weights.IsValidIndex(I)) { Must(FString::Printf(TEXT("WeightName%d"), I)); Must(FString::Printf(TEXT("WeightLine%d"), I)); }
				if (Meals.IsValidIndex(I)) { Must(FString::Printf(TEXT("MealName%d"), I)); Must(FString::Printf(TEXT("MealShare%d"), I)); }
				if (IsShown(EvoFormer::Find(Page, FString::Printf(TEXT("Change%d"), I)))) { Must(FString::Printf(TEXT("ChangeName%d"), I)); Must(FString::Printf(TEXT("ChangeWord%d"), I)); }
			}
		}
		FString Moments;
		for (const FEvoMoment& M : History->GetMoments()) { if (!M.Title.IsEmpty()) { Moments += FString::Printf(TEXT("%s (%.0f s), "), *M.Title.ToString(), M.Time); } }
		UE_LOG(LogEvolution, Display, TEXT("  species: %s"), *Page.Read().Replace(TEXT("\n"), TEXT(" | ")).Left(1400));
		UE_LOG(LogEvolution, Display, TEXT("  species, moments: %s"), *Moments);
	}

	/** A name typed, kept, given back by Escape, and never empty. */
	static void CheckNaming(UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoSpeciesPageWidget& Page = *Hud.GetPages()->Make<UEvoSpeciesPageWidget>();
		auto* Box = Cast<UEditableTextBox>(EvoFormer::Find(Page, TEXT("NameBox")));
		const FEvoSpecies* S = Sim.FindSpecies(Page.GetSpecies());
		if (!Page.IsOpen() || !S || !Box) { Why = TEXT("no page of a species on screen"); return; }
		const FText Real = S->Name;
		auto Press = [&Page]() { Cast<UButton>(EvoFormer::Find(Page, TEXT("RenameButton")))->OnClicked.Broadcast(); };
		Press();
		if (!IsShown(Box) || Box->GetText().ToString() != Real.ToString()) { Why += TEXT("the name does not open with what it is; "); }
		Box->OnTextCommitted.Broadcast(FText::AsCultureInvariant(TEXT("Zoubi")), ETextCommit::OnEnter);
		if (S->Name.ToString() != TEXT("Zoubi") || Said(Page, TEXT("NameText")) != TEXT("Zoubi") || IsShown(Box)) { Why += TEXT("the new name is not kept; "); }
		Press();
		Box->SetText(FText::AsCultureInvariant(TEXT("Nobody")));
		if (!Page.GoBack() || IsShown(Box) || S->Name.ToString() != TEXT("Zoubi")) { Why += TEXT("Escape does not give the name back; "); }
		Press();
		Box->OnTextCommitted.Broadcast(FText::GetEmpty(), ETextCommit::OnEnter);
		if (S->Name.ToString() != TEXT("Zoubi")) { Why += TEXT("a species without a name; "); }
		Press();
		Box->OnTextCommitted.Broadcast(Real, ETextCommit::OnEnter);
		if (S->Name.ToString() != Real.ToString()) { Why += TEXT("its name is lost; "); }
	}

	/** Two hundred trees at random, one to sixty species: every living species has its place, and no branch ever crosses another. */
	static void CheckTreeLayout(FString& Why)
	{
		FRandomStream Draw(20261223);
		int32 Crossings = 0, Species = 0;
		double Slowest = 0.;
		for (int32 Case = 0; Case < 200; ++Case)
		{
			const int32 Num = 1 + Draw.RandHelper(60);
			TArray<FEvoBranch> All;
			for (int32 I = 0; I < Num; ++I)
			{
				// A daughter is born of someone who lives then, and at most eighteen live together.
				const float Born = I == 0 ? 0.f : 3000.f * I / Num + Draw.FRandRange(0.f, 20.f);
				TArray<int32> Living;
				for (int32 K = 0; K < All.Num(); ++K) { if (All[K].End < 0.f || All[K].End > Born) { Living.Add(K); } }
				if (I > 0 && (Living.IsEmpty() || Living.Num() >= 18)) { continue; }
				FEvoBranch& One = All.AddDefaulted_GetRef();
				One.SpeciesId = I;
				One.Parent = I == 0 ? INDEX_NONE : Living[Draw.RandHelper(Living.Num())];
				One.Born = Born;
				One.End = Draw.FRand() < 0.45f ? Born + Draw.FRandRange(30.f, 1500.f) : -1.f;
				if (One.End > 3100.f) { One.End = -1.f; }
			}
			FEvoTreeLayout Layout;
			Layout.From = 0.f;
			Layout.Now = 3200.f;
			const double Before = FPlatformTime::Seconds();
			Layout.Build(All);
			Slowest = FMath::Max(Slowest, FPlatformTime::Seconds() - Before);
			Species += All.Num();
			if (Layout.Order.Num() != All.Num()) { Why += FString::Printf(TEXT("tree %d forgets a species; "), Case); }
			for (float X = Layout.X0; X <= Layout.GetRight(); X += 7.f)
			{
				const float Time = Layout.ToTime(X);
				float Last = -1.e6f;
				for (const int32 I : Layout.Order)
				{
					if (All[I].Born > Time || (All[I].End >= 0.f && All[I].End < Time)) { continue; }
					const float Y = Layout.GetY(I, X);
					Crossings += Y < Last - 0.01f;
					if (Y < Layout.Top - 0.5f || Y > Layout.Top + Layout.Height + 0.5f) { Why += FString::Printf(TEXT("tree %d leaves its frame; "), Case); X = 1.e6f; break; }
					Last = Y;
				}
			}
		}
		if (Crossings > 0) { Why += FString::Printf(TEXT("%d crossings; "), Crossings); }
		UE_LOG(LogEvolution, Display, TEXT("  tree: 200 trees, %d species, %d crossings, %.2f ms at most"), Species, Crossings, 1000. * Slowest);
	}

	/** The tree of life on the screen: every species of the lineage once, its dates, a name for each of the living, forms at one scale, words on nothing else. */
	static void CheckTree(UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoLineagePageWidget& Page = *Hud.GetPages()->Make<UEvoLineagePageWidget>();
		const FEvoSpecies* S = Sim.FindSpecies(Page.GetSpecies());
		if (!Page.IsOpen() || !S) { Why = TEXT("no tree on screen"); return; }
		const uint32 Before = Sim.ComputeStateChecksum();
		Page.RefreshNow();
		if (Before != Sim.ComputeStateChecksum()) { Why += TEXT("reading changed the world; "); }
		const TArray<FEvoBranch>& Branches = Page.GetTree()->GetBranches();
		int32 Expected = 0, Living = 0, Named = 0;
		for (const FEvoSpecies& One : Sim.GetAllSpecies())
		{
			if (One.LineageId != S->LineageId) { continue; }
			++Expected;
			const FEvoBranch* B = Branches.FindByPredicate([&One](const FEvoBranch& Other) { return Other.SpeciesId == One.Id; });
			if (!B) { continue; }
			Living += !One.bExtinct;
			if (FMath::Abs(B->Born - One.FoundedTime) > 0.1f || (B->End < 0.f) == One.bExtinct || (One.bExtinct && FMath::Abs(B->End - One.ExtinctTime) > 0.2f)) { Why += FString::Printf(TEXT("%s has other dates; "), *One.Name.ToString()); }
		}
		if (Branches.Num() != Expected) { Why += FString::Printf(TEXT("%d branches for %d species; "), Branches.Num(), Expected); }
		for (int32 I = 0; I < 18; ++I)
		{
			if (!IsShown(EvoFormer::Find(Page, FString::Printf(TEXT("RowBox%d"), I)))) { continue; }
			++Named;
			if (Said(Page, FString::Printf(TEXT("RowName%d"), I)).IsEmpty()) { Why += TEXT("a branch without a name; "); }
		}
		if (Named != FMath::Min(Living, 18)) { Why += FString::Printf(TEXT("%d names for %d living species; "), Named, Living); }
		if (Page.GetNumForms() < 1 || Page.GetNumForms() > 3) { Why += TEXT("no form of the lineage; "); }
		int32 Shown = 0;
		for (int32 I = 0; I < 3; ++I)
		{
			const auto* Form = Cast<UEvoFigure>(EvoFormer::Find(Page, FString::Printf(TEXT("Form%d"), I)));
			if (!IsShown(Form)) { continue; }
			++Shown;
			if (!Form->IsShown()) { Why += FString::Printf(TEXT("form %d is not there; "), I); }
			if (Said(Page, FString::Printf(TEXT("FormDate%d"), I)).IsEmpty()) { Why += TEXT("a form without a date; "); }
		}
		if (!Page.HasNumbers() && Shown != Page.GetNumForms()) { Why += FString::Printf(TEXT("%d forms shown of %d; "), Shown, Page.GetNumForms()); }
		if (Page.HasNumbers())
		{
			int32 Rows = 0;
			for (int32 Block = 0; Block < 3; ++Block) { TArray<FString> Side; Said(Page, FString::Printf(TEXT("TraitNames%d"), Block)).ParseIntoArray(Side, TEXT("\n"), false); Rows += Side.Num(); }
			if (Rows != Sim.GetGenomeConfig()->NumGenes() + Sim.GetGenomeConfig()->NumModules() + 1) { Why += FString::Printf(TEXT("%d lines of numbers; "), Rows); }
		}
		if (Page.GetTree()->GetNumTriangles() < 20 * Branches.Num()) { Why += FString::Printf(TEXT("the branches are not drawn (%d triangles); "), Page.GetTree()->GetNumTriangles()); }
		const TArray<FSlateRect> Words = Page.GetTree()->GetWords();
		for (int32 I = 0; I < Words.Num(); ++I) { for (int32 K = 0; K < I; ++K) { if (FSlateRect::DoRectanglesIntersect(Words[I], Words[K])) { Why += TEXT("words over words on the tree; "); } } }
		if (Said(Page, TEXT("StoryText")).IsEmpty() || Said(Page, TEXT("HeadingText")).IsEmpty()) { Why += TEXT("nothing is told; "); }
		if ((Branches.Num() == 1) != IsShown(EvoFormer::Find(Page, TEXT("LonelyText")))) { Why += TEXT("a lonely species is not told; "); }
		FString Told;
		for (const FEvoBranch& B : Branches) { Told += FString::Printf(TEXT("%s %.0f-%.0f s (%s / %s%s%s), "), *B.Name.ToString(), B.Born, B.End < 0.f ? Sim.GetSimTime() : B.End, *B.SplitTitle.ToString(), *B.SplitLine.ToString(), B.EndLine.IsEmpty() ? TEXT("") : TEXT(" †"), *B.EndLine.ToString()); }
		UE_LOG(LogEvolution, Display, TEXT("  tree: %d species, %d alive, %d words written, %d forms: %s"), Branches.Num(), Living, Words.Num(), Page.GetNumForms(), *Page.Read().Replace(TEXT("\n"), TEXT(" | ")).Left(700));
		UE_LOG(LogEvolution, Display, TEXT("  tree, branches: %s"), *Told);
	}

	bool Run(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0];
		UEvoSimulation* Sim = UEvoSimulation::Get(&Hud);
		if (!Sim || !Sim->HasWorld()) { return false; }
		if (Mode == TEXT("sheet")) { CheckSheet(*Sim, Hud, Why); }
		else if (Mode == TEXT("kind")) { CheckKind(*Sim, Hud, Why); }
		else if (Mode == TEXT("naming")) { CheckNaming(*Sim, Hud, Why); }
		else if (Mode == TEXT("lifetree")) { CheckTree(*Sim, Hud, Why); }
		else if (Mode == TEXT("treelayout")) { CheckTreeLayout(Why); }
		else if (Mode == TEXT("reference"))
		{
			// Another species on the left: picked in the tree, and given back.
			UEvoLineagePageWidget& Page = *Hud.GetPages()->Make<UEvoLineagePageWidget>();
			const TArray<FEvoBranch>& Branches = Page.GetTree()->GetBranches();
			if (!Page.IsOpen() || Branches.Num() < 2) { Why = TEXT("needs a tree of two species at least"); }
			else
			{
				const int32 Other = Branches[0].SpeciesId == Page.GetSpecies() ? Branches[1].SpeciesId : Branches[0].SpeciesId, Kept = Page.GetSpecies();
				auto Pick = [&Page](int32 Id) { const_cast<UEvoTreeOfLife*>(Page.GetTree())->OnPicked.Broadcast(Id); };
				Page.HandleOther();
				if (!Page.GoBack()) { Why += TEXT("Escape does not give up; "); }
				Page.HandleOther();
				Pick(Other);
				if (Page.GetReference() != Other || Page.GetSpecies() != Kept) { Why += TEXT("the species picked is not on the left; "); }
				if (!Said(Page, TEXT("StoryText")).Contains(Sim->FindSpecies(Other)->Name.ToString())) { Why += TEXT("it is not named; "); }
				Page.HandleOther();
				if (Page.GetReference() != INDEX_NONE) { Why += TEXT("the first ones do not come back; "); }
			}
		}
		else if (Mode == TEXT("back"))
		{
			// Where the way back leads: "back planet", or the name of the page before.
			const FString Leads = Hud.GetPages()->GetBackName().ToString();
			UE_LOG(LogEvolution, Display, TEXT("  back to: %s"), *Leads);
			const bool bPlanet = Args.IsValidIndex(1) && Args[1] == TEXT("planet");
			if (!Hud.IsPageOpen()) { Why = TEXT("no page is open"); }
			else if (bPlanet != (Leads == NSLOCTEXT("EvoUI", "BackPlanet", "The planet").ToString())) { Why = FString::Printf(TEXT("it leads to %s"), *Leads); }
		}
		else if (Mode == TEXT("nopage")) { if (Hud.IsPageOpen()) { Why = TEXT("a page is still open"); } }
		else if (Mode == TEXT("names"))
		{
			// The same name for a number, at any time; names that can be told apart, short, and few that come back among those who live together.
			TMap<FString, int32> All;
			int32 Longest = 0, Short = 0;
			for (int32 Id = 0; Id < 20000; ++Id)
			{
				const FString Name = EvoNames::Of(Id).ToString();
				if (Name != EvoNames::Of(Id).ToString()) { Why = TEXT("a name changes"); }
				++All.FindOrAdd(Name);
				Longest = FMath::Max(Longest, Name.Len());
				Short += Name.Len() < 3;
			}
			int32 Neighbours = 0;
			for (int32 Id = 0; Id + 1 < 20000; ++Id) { Neighbours += EvoNames::Of(Id).ToString().Left(3) == EvoNames::Of(Id + 1).ToString().Left(3); }
			if (All.Num() < 8000) { Why += FString::Printf(TEXT("only %d names for 20 000 animals; "), All.Num()); }
			if (Longest > 9 || Short > 0) { Why += FString::Printf(TEXT("names of %d letters, %d too short; "), Longest, Short); }
			if (Neighbours > 200) { Why += FString::Printf(TEXT("%d animals sound like the next one; "), Neighbours); }
			FString Some;
			for (int32 Id = 1; Id < 40; ++Id) { Some += EvoNames::Of(Id).ToString() + TEXT(" "); }
			UE_LOG(LogEvolution, Display, TEXT("  names: %d different among 20 000, the longest has %d letters: %s"), All.Num(), Longest, *Some);
		}
		else { return RunCompare(Args, Hud, Why) || RunBook(Args, Hud, Why); }
		return true;
	}

	/** Opens the tree of life (captures). */
	static FAutoConsoleCommandWithWorldAndArgs TreeCommand(TEXT("evo.Tree"), TEXT("evo.Tree most|daughter|extinct|root|<id>|same [all|living|gone] [numbers|words]: tree of life on a species"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Sim = UEvoSimulation::Get(World);
			auto* Player = PlayerOf(World);
			UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			if (!Hud || !Sim || !Sim->HasWorld() || Args.IsEmpty()) { return; }
			int32 Subject = Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : Args[0] == TEXT("same") ? Hud->GetPages()->Make<UEvoLineagePageWidget>()->GetSpecies() : INDEX_NONE;
			float Best = -1.f;
			for (const FEvoSpecies& S : Sim->GetAllSpecies())
			{
				const float Score = Args[0] == TEXT("most") && !S.bExtinct ? S.Population : Args[0] == TEXT("daughter") && !S.bExtinct ? 1000.f * S.LineageDepth + S.Population : Args[0] == TEXT("extinct") && S.bExtinct ? S.PeakPopulation : Args[0] == TEXT("root") && S.ParentSpeciesId == INDEX_NONE ? 1.f : -1.f;
				if (Score > Best) { Best = Score; Subject = S.Id; }
			}
			if (!Sim->FindSpecies(Subject)) { UE_LOG(LogEvolution, Error, TEXT("evo.Tree: no species like that")); return; }
			if (Args[0] != TEXT("same")) { Hud->ShowLineage(Subject); }
			for (int32 I = 1; I < Args.Num(); ++I)
			{
				if (Args[I] == TEXT("numbers") || Args[I] == TEXT("words")) { Hud->GetPages()->Make<UEvoLineagePageWidget>()->SetNumbers(Args[I] == TEXT("numbers")); }
				else { Hud->GetPages()->Make<UEvoLineagePageWidget>()->SetFilter(Args[I] == TEXT("living") ? EEvoTreeFilter::Living : Args[I] == TEXT("gone") ? EEvoTreeFilter::Gone : EEvoTreeFilter::All); }
			}
		}));

	/** Opens the page of a species (captures). */
	static FAutoConsoleCommandWithWorldAndArgs KindCommand(TEXT("evo.Kind"), TEXT("evo.Kind most|root|daughter|parent|extinct|hunter|<id>|same [numbers|words] [middle|end]: page of a species; root: the first one of the planet; daughter: the living one with the longest lineage; parent: the one with the most daughters"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Sim = UEvoSimulation::Get(World);
			auto* Player = PlayerOf(World);
			UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			if (!Hud || !Sim || !Sim->HasWorld() || Args.IsEmpty()) { return; }
			int32 Subject = Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : Args[0] == TEXT("same") ? Hud->GetPages()->Make<UEvoSpeciesPageWidget>()->GetSpecies() : INDEX_NONE;
			float Best = -1.f;
			for (const FEvoSpecies& S : Sim->GetAllSpecies())
			{
				const float Score = Args[0] == TEXT("most") && !S.bExtinct ? S.Population : Args[0] == TEXT("root") && S.ParentSpeciesId == INDEX_NONE ? 1e6f - S.FoundedTime : Args[0] == TEXT("daughter") && !S.bExtinct && S.ParentSpeciesId != INDEX_NONE ? 1000.f * S.LineageDepth + S.Population
					: Args[0] == TEXT("parent") && !Sim->GetDaughterSpecies(S.Id).IsEmpty() ? 1000.f * Sim->GetDaughterSpecies(S.Id).Num() + S.Population : Args[0] == TEXT("extinct") && S.bExtinct ? S.PeakPopulation : Args[0] == TEXT("hunter") && !S.bExtinct && S.Diet == EEvoDiet::Carnivore ? S.Population : -1.f;
				if (Score > Best) { Best = Score; Subject = S.Id; }
			}
			if (!Sim->FindSpecies(Subject)) { UE_LOG(LogEvolution, Error, TEXT("evo.Kind: no species like that")); return; }
			Hud->ShowSpecies(Subject);
			for (int32 I = 1; I < Args.Num(); ++I)
			{
				auto* Scroll = Cast<UScrollBox>(Hud->GetPages()->Make<UEvoSpeciesPageWidget>()->GetWidgetFromName(TEXT("NumberPart")));
				if (Args[I] == TEXT("middle")) { Scroll->SetScrollOffset(0.42f * Scroll->GetScrollOffsetOfEnd()); }
				else if (Args[I] == TEXT("end")) { Scroll->ScrollToEnd(); }
				else { Hud->GetPages()->Make<UEvoSpeciesPageWidget>()->SetNumbers(Args[I] == TEXT("numbers")); }
			}
		}));

	/** Opens the sheet of an animal (captures). */
	static FAutoConsoleCommandWithWorldAndArgs SheetCommand(TEXT("evo.Sheet"), TEXT("evo.Sheet young|founder|gone|kept|<id>|same [life|body|family|place] [numbers|words]: sheet of an animal; young: the living one with the most relatives; gone: a dead parent; kept: a dead one whose body was kept"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Sim = UEvoSimulation::Get(World);
			auto* Player = PlayerOf(World);
			UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			if (!Hud || !Sim || !Sim->HasWorld() || Args.IsEmpty()) { return; }
			const FEvoLifeRegistry& Life = Sim->GetLifeRegistry();
			int32 Subject = Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : Args[0] == TEXT("same") ? Hud->GetPages()->Make<UEvoAnimalPageWidget>()->GetCreature() : INDEX_NONE;
			int32 Best = -1;
			if (Args[0] == TEXT("young") || Args[0] == TEXT("founder"))
			{
				for (const FEvoCreature& C : Sim->GetCreatures())
				{
					if (!C.bAlive || (Args[0] == TEXT("founder")) != (C.ParentId <= 0)) { continue; }
					const FEvoFamily Family = Sim->GetFamily(C.Id);
					const int32 Score = (Sim->FindCreature(C.ParentId) ? 40 : 0) + (Sim->FindCreature(C.OtherParentId) ? 40 : 0) + 6 * FMath::Min(Family.Children.Num(), 5) + 4 * FMath::Min(Family.Siblings.Num(), 4) + 3 * Family.Grandparents.Num() + (C.Origins.Mutated != 0 ? 10 : 0);
					if (Score > Best) { Best = Score; Subject = C.Id; }
				}
			}
			else if (Args[0] == TEXT("gone"))
			{
				for (int32 I = 0; I < Life.Num(); ++I)
				{
					if (Life.Died[I] < 0.f) { continue; }
					const FEvoFamily Family = Sim->GetFamily(Life.Ids[I]);
					const int32 Score = FMath::Min(Family.Children.Num(), 5) + FMath::Min(Family.Siblings.Num(), 4) + Family.Grandparents.Num();
					if (Score > Best) { Best = Score; Subject = Life.Ids[I]; }
				}
			}
			else if (Args[0] == TEXT("kept"))
			{
				for (const FEvoSpecies& S : Sim->GetAllSpecies())
				{
					for (const FEvoSpecimenRecord& One : S.Specimens) { if (!Sim->FindCreature(One.CreatureId) && Life.Find(One.CreatureId) != INDEX_NONE) { Subject = One.CreatureId; } }
				}
			}
			if (Subject == INDEX_NONE) { UE_LOG(LogEvolution, Error, TEXT("evo.Sheet: nobody like that")); return; }
			Hud->ShowAnimal(Subject);
			UEvoAnimalPageWidget* Page = Hud->GetPages()->Make<UEvoAnimalPageWidget>();
			for (int32 I = 1; I < Args.Num(); ++I)
			{
				const FString& What = Args[I];
				if (What == TEXT("numbers") || What == TEXT("words")) { Page->SetNumbers(What == TEXT("numbers")); }
				else { Page->ShowTab(What == TEXT("body") ? EEvoAnimalTab::Body : What == TEXT("family") ? EEvoAnimalTab::Family : What == TEXT("place") ? EEvoAnimalTab::Place : EEvoAnimalTab::Life); }
			}
		}));
}
#endif
