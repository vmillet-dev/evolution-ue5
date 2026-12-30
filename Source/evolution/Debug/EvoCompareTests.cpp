// Evolution — checks of the comparison of two populations, and commands that make one for the captures.

#include "Debug/EvoFormerNames.h"
#include "Debug/EvoPageTests.h"

#if !UE_BUILD_SHIPPING
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPhotoSubsystem.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoHexGrid.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoComparisonPageWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoTrack.h"
#include "UI/EvoPagesWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "HAL/IConsoleManager.h"

namespace EvoCompareTests
{
	static AEvoOrbitCameraPawn::FPlace Spot;

	static FString Said(const UUserWidget& Page, const FString& Name)
	{
		const auto* Text = Cast<UTextBlock>(EvoFormer::Find(Page, Name));
		return Text ? Text->GetText().ToString() : FString();
	}

	/** Who wins, on cases worked out by hand. */
	static void CheckJudge(FString& Why)
	{
		struct FCase { int32 A, B, Events; float Seconds; int32 Winner; float Times; };
		const FCase Cases[] = { { 2, 9, 22, 120.f, 1, 4.5f }, { 0, 18, 42, 120.f, 1, 0.f }, { 14, 23, 60, 120.f, 1, 23.f / 14.f }, { 7, 0, 20, 65.f, 0, 0.f }, { 10, 10, 0, 6.f, INDEX_NONE, 1.f }, { 12, 14, 40, 200.f, INDEX_NONE, 14.f / 12.f },
			{ 0, 0, 40, 200.f, INDEX_NONE, 1.f }, { 3, 5, 40, 200.f, INDEX_NONE, 5.f / 3.f }, { 30, 9, 5, 200.f, INDEX_NONE, 30.f / 9.f }, { 40, 4, 90, 300.f, 0, 10.f } };
		for (const FCase& One : Cases)
		{
			float Times = -1.f;
			const int32 Winner = EvoCompareTell::Judge(One.A, One.B, One.Events, One.Seconds, Times);
			if (Winner != One.Winner || !FMath::IsNearlyEqual(Times, One.Times, 0.01f)) { Why += FString::Printf(TEXT("%d against %d: %d wins, %.2f times; "), One.A, One.B, Winner, Times); }
		}
	}

	/** The page says what the simulation measured: its two numbers, every line of the former panel, sorted, one bar on the side it favours; reading changes nothing. */
	static void CheckPage(UEvoSimulation& Sim, UEvoHUDWidget& Hud, const FString& Wanted, FString& Why)
	{
		UEvoComparisonPageWidget& Page = *Hud.GetPages()->Make<UEvoComparisonPageWidget>();
		if (!Page.IsOpen()) { Why = TEXT("no comparison on screen"); return; }
		const uint32 Before = Sim.ComputeStateChecksum();
		Page.RefreshNow();
		if (Before != Sim.ComputeStateChecksum()) { Why += TEXT("reading changed the world; "); }
		if (Said(Page, TEXT("HeadlineText")).IsEmpty() || Said(Page, TEXT("StoryText")).IsEmpty()) { Why += TEXT("nothing is told; "); }
		if (Page.IsReady() != (Wanted != TEXT("empty"))) { Why += Page.IsReady() ? TEXT("there are two populations; ") : TEXT("nothing to compare; "); return; }
		if (!Page.IsReady())
		{
			const auto* Settle = Cast<UButton>(EvoFormer::Find(Page, TEXT("SettleButton")));
			if (Said(Page, TEXT("SettleNote")).IsEmpty() || !Settle || !Settle->IsVisible()) { Why += TEXT("the experiment is not offered; "); }
			UE_LOG(LogEvolution, Display, TEXT("  compare, empty: %s"), *Page.Read().Replace(TEXT("\n"), TEXT(" | ")));
			return;
		}
		const FEvoGapReading& R = Page.GetReading();
		FEvoPopulationComparison Now;
		Sim.ComparePopulations(Page.GetSpecies(), Now);
		if (UEvoSimulationSubsystem::Get(&Sim)->IsPaused() && (Now.A.Count != R.Pair.A.Count || Now.B.Count != R.Pair.B.Count)) { Why += TEXT("other numbers than the simulation; "); }
		const int32 Counts[2] = { R.Pair.A.Count, R.Pair.B.Count };
		if (R.Winner != INDEX_NONE && Counts[R.Winner] <= Counts[1 - R.Winner]) { Why += TEXT("the smaller one wins; "); }
		if (R.Winner != INDEX_NONE && !R.Headline.ToString().Contains(R.Names[R.Winner].ToString())) { Why += TEXT("the winner is not named; "); }
		for (int32 K = 0; K < 2; ++K) { if (Counts[K] > 0 && !R.Under[K].ToString().Contains(FText::AsNumber(Counts[K]).ToString())) { Why += TEXT("the living are not told; "); } }
		if (R.Names[0].EqualTo(R.Names[1]) && R.Pair.By == EEvoComparedBy::Colonies) { Why += TEXT("two places with the same name; "); }

		// ---- Every line of the former panel, plus its genes and its foods
		TArray<FString> Need;
		if (R.Pair.By == EEvoComparedBy::Colonies) { Need = { TEXT("Births"), TEXT("Deaths"), TEXT("Founders"), TEXT("Warmth"), TEXT("Moisture"), TEXT("Found"), TEXT("Lived") }; }
		else { Need = { TEXT("Alive"), TEXT("Warmth"), TEXT("Moisture") }; }
		if (Counts[0] && Counts[1]) { Need.Append({ TEXT("Reserves"), TEXT("Ill"), TEXT("Young"), TEXT("Age"), TEXT("Generation") }); }
		for (const FName Gene : R.Pair.TopGenes) { Need.Add(TEXT("Gene.") + Gene.ToString()); }
		for (const FString& Id : Need) { if (!R.Lines.ContainsByPredicate([&](const FEvoGapLine& L) { return L.Id == FName(*Id); })) { Why += FString::Printf(TEXT("the line %s is lost; "), *Id); } }
		FString Told;
		for (int32 I = 0; I < R.Lines.Num(); ++I)
		{
			const FEvoGapLine& L = R.Lines[I];
			if (I > 0 && L.Gap > R.Lines[I - 1].Gap) { Why += TEXT("the lines are not sorted; "); }
			if (L.Name.IsEmpty() || L.Tip.IsEmpty() || L.Texts[0].IsEmpty() || L.Texts[1].IsEmpty()) { Why += FString::Printf(TEXT("%s says nothing; "), *L.Id.ToString()); }
			if ((L.Gap > 0.f) != (L.Side != INDEX_NONE)) { Why += FString::Printf(TEXT("%s leans to nobody; "), *L.Id.ToString()); }
			const bool bLess = L.Id == TEXT("Deaths") || L.Id == TEXT("Ill");
			if (L.Side != INDEX_NONE && (L.Values[L.Side] > L.Values[1 - L.Side]) == bLess) { Why += FString::Printf(TEXT("%s leans to the wrong side; "), *L.Id.ToString()); }
			Told += FString::Printf(TEXT("%s %s|%s %s%.0f%%, "), *L.Name.ToString(), *L.Texts[0].ToString(), *L.Texts[1].ToString(), L.Side == 0 ? TEXT("A ") : L.Side == 1 ? TEXT("B ") : TEXT(""), 100.f * L.Gap);
			if (I >= Page.GetNumShown()) { continue; }
			const auto* A = Cast<UEvoTrack>(EvoFormer::Find(Page, FString::Printf(TEXT("BarA%d"), I)));
			const auto* B = Cast<UEvoTrack>(EvoFormer::Find(Page, FString::Printf(TEXT("BarB%d"), I)));
			const float Left = A->Value - A->Origin, Right = B->Value - B->Origin;
			if (Left > 0.001f && Right > 0.001f) { Why += TEXT("both bars are filled; "); }
			if (!FMath::IsNearlyEqual(L.Side == 0 ? Left : L.Side == 1 ? Right : 0.f, L.Gap, 0.01f)) { Why += FString::Printf(TEXT("the bar of %s is not its gap; "), *L.Id.ToString()); }
			if (Said(Page, FString::Printf(TEXT("LineName%d"), I)) != L.Name.ToString()) { Why += TEXT("a line under another name; "); }
		}
		if (Page.IsUnfolded() && Page.GetNumShown() != R.Lines.Num()) { Why += FString::Printf(TEXT("%d lines of %d; "), Page.GetNumShown(), R.Lines.Num()); }
		if (!Page.IsUnfolded() && (Page.GetNumShown() > 6 || Page.GetNumShown() < 3)) { Why += FString::Printf(TEXT("%d lines before the fold; "), Page.GetNumShown()); }
		// ---- The two places, photographed in the light
		const UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(&Hud);
		if (!Page.HasPicture(0) || !Page.HasPicture(1) || Photos->IsBusy()) { Why += TEXT("the places are not there; "); }
		if (Photos->GetLight() < 0.05f || Photos->GetLight() > 0.95f) { Why += FString::Printf(TEXT("a picture of light %.2f; "), Photos->GetLight()); }
		UE_LOG(LogEvolution, Display, TEXT("  compare: %s / %s / %s (%s) against %s (%s), after %.0f s"), *R.Headline.ToString(), *R.Story.ToString(), *R.Names[0].ToString(), *R.Under[0].ToString(), *R.Names[1].ToString(), *R.Under[1].ToString(), R.Seconds);
		UE_LOG(LogEvolution, Display, TEXT("  compare, %d lines (%d before the fold): %s"), R.Lines.Num(), Page.GetNumShown(), *Told);
	}

	static bool Run(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0], What = Args.IsValidIndex(1) ? Args[1] : FString();
		UEvoSimulation* Sim = UEvoSimulation::Get(&Hud);
		AEvoPlayerController* Player = Cast<AEvoPlayerController>(Hud.GetOwningPlayer());
		AEvoOrbitCameraPawn* Camera = Player ? Player->GetCameraPawn() : nullptr;
		if (!Sim || !Player || !Camera) { return false; }
		if (Mode == TEXT("judge")) { CheckJudge(Why); }
		else if (Mode == TEXT("compare")) { CheckPage(*Sim, Hud, What, Why); }
		else if (Mode == TEXT("spot"))
		{
			// The camera of the player is where it was: the pictures were taken behind its back.
			if (What == TEXT("keep")) { Spot = Camera->GetPlace(); return true; }
			const AEvoOrbitCameraPawn::FPlace Here = Camera->GetPlace();
			const float Turned = FMath::RadiansToDegrees(Here.Orientation.AngularDistance(Spot.Orientation));
			if (Turned > 0.05f || FMath::Abs(Here.Altitude - Spot.Altitude) > 0.01f * Spot.Altitude) { Why = FString::Printf(TEXT("the camera has moved: %.2f degrees, altitude %.3f instead of %.3f"), Turned, Here.Altitude, Spot.Altitude); }
		}
		else if (Mode == TEXT("result"))
		{
			// The result kept is told by the chronicle, once.
			UEvoComparisonPageWidget& Page = *Hud.GetPages()->Make<UEvoComparisonPageWidget>();
			const int32 Before = Sim->GetEvents().Num();
			Page.HandleKeep();
			Page.HandleKeep();
			const FEvoEvent* Event = Sim->GetEvents().IsEmpty() ? nullptr : &Sim->GetEvents().Last();
			if (Sim->GetEvents().Num() != Before + 1 || !Event || Event->Type != EEvoEventType::Custom) { Why = TEXT("it is not kept once"); }
			else if (!UEvoJournalSubsystem::DescribeSimulationEvent(*Sim, *Event).ToString().Contains(Page.GetReading().Headline.ToString()) || Event->Context.Cell == INDEX_NONE || !Event->Involves(Page.GetSpecies())) { Why = TEXT("the chronicle tells something else"); }
			else if (const auto* Button = Cast<UButton>(EvoFormer::Find(Page, TEXT("KeepButton"))); Button->GetIsEnabled()) { Why = TEXT("it can be kept again"); }
		}
		else if (Mode == TEXT("twins"))
		{
			// The button of the empty page: the tool is in hand, for this species.
			const UEvoPowerDefinition* Tool = Player->GetSelectedPower();
			if (Hud.IsPageOpen()) { Why += TEXT("the page is still open; "); }
			if (!Tool || !Tool->FindAction<UEvoAction_PairedRelease>()) { Why += TEXT("the tool is not in hand; "); }
			if (Player->GetInspectedSpecies() != Hud.GetPages()->Make<UEvoComparisonPageWidget>()->GetSpecies()) { Why += TEXT("for another species; "); }
		}
		else { return false; }
		return true;
	}

	/** A pair of colonies far from each other, and what became of them. */
	static FAutoConsoleCommandWithWorldAndArgs TwinsCommand(TEXT("evo.Twins"), TEXT("evo.Twins <minutes> [biome A|any] [biome B|any] [second]: settles twin colonies of the most numerous species (or of the second one) on two lands far apart, then simulates"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Sim = UEvoSimulation::Get(World);
			if (!Sim || !Sim->HasWorld()) { return; }
			TArray<const FEvoSpecies*> Living;
			for (const FEvoSpecies& S : Sim->GetAllSpecies()) { if (!S.bExtinct) { Living.Add(&S); } }
			Living.StableSort([](const FEvoSpecies& A, const FEvoSpecies& B) { return A.Population > B.Population; });
			const int32 Rank = Args.IsValidIndex(3) && Args[3] == TEXT("second") ? 1 : 0;
			const FEvoSpecies* Most = Living.IsValidIndex(Rank) ? Living[Rank] : nullptr;
			auto Ground = [&](int32 I) { const int64 Value = Args.IsValidIndex(I) ? StaticEnum<EEvoBiome>()->GetValueByNameString(Args[I]) : INDEX_NONE; return int32(Value); };
			const int32 Kinds[2] = { Ground(1), Ground(2) };
			int32 Sites[2] = { INDEX_NONE, INDEX_NONE };
			for (int32 K = 0; K < 2 && Most; ++K)
			{
				float Best = -1.f;
				for (int32 Cell = 0; Cell < Sim->GetNumCells(); ++Cell)
				{
					if (!Sim->IsCellLayerOpen(Cell, 0) || (Kinds[K] != INDEX_NONE && Sim->GetBiomes()[Cell] != Kinds[K])) { continue; }
					if (K && (Sim->GetGrid().GetCellCenter(Sites[0]) | Sim->GetGrid().GetCellCenter(Cell)) > 0.6f) { continue; }
					const float Score = Sim->GetBiomass()[Cell] + 0.001f * (Cell % 97) + (K && Sim->GetLandId(Cell) != Sim->GetLandId(Sites[0]) ? 100.f : 0.f);
					if (Score > Best) { Best = Score; Sites[K] = Cell; }
				}
				if (Sites[K] == INDEX_NONE) { UE_LOG(LogEvolution, Error, TEXT("evo.Twins: no place like that")); return; }
			}
			if (!Most) { UE_LOG(LogEvolution, Error, TEXT("evo.Twins: nobody is alive")); return; }
			Sim->ReleasePair(Most->Id, Sites[0], Sites[1], 10);
			const float Minutes = Args.IsEmpty() ? 2.f : FCString::Atof(*Args[0]);
			if (Minutes > 0.f) { Sim->RunFor(60.f * Minutes); }
			UE_LOG(LogEvolution, Display, TEXT("evo.Twins: %s at cells %d and %d, %.1f minutes"), *Most->Name.ToString(), Sites[0], Sites[1], Minutes);
		}));

	static FAutoConsoleCommandWithWorldAndArgs CompareCommand(TEXT("evo.Compare"), TEXT("evo.Compare most|root|lands|<id>|same [fold|unfold]: the comparison of a species; lands: one that lives on two lands"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Sim = UEvoSimulation::Get(World);
			auto* Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			if (!Hud || !Sim || !Sim->HasWorld() || Args.IsEmpty()) { return; }
			int32 Subject = Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : Args[0] == TEXT("same") ? Hud->GetPages()->Make<UEvoComparisonPageWidget>()->GetSpecies() : INDEX_NONE, Best = -1;
			if (Args[0] == TEXT("most") || Args[0] == TEXT("lands"))
			{
				for (const FEvoSpecies& S : Sim->GetAllSpecies())
				{
					FEvoPopulationComparison Pair;
					if (S.bExtinct || (Args[0] == TEXT("lands") && (!Sim->ComparePopulations(S.Id, Pair) || Pair.By != EEvoComparedBy::Lands))) { continue; }
					if (S.Population > Best) { Best = S.Population; Subject = S.Id; }
				}
			}
			else if (Args[0] == TEXT("root")) { Subject = 0; }
			if (!Sim->FindSpecies(Subject)) { UE_LOG(LogEvolution, Error, TEXT("evo.Compare: no species like that")); return; }
			if (Args[0] != TEXT("same")) { Hud->ShowComparison(Subject); }
			if (Args.IsValidIndex(1) && (Args[1] == TEXT("unfold")) != Hud->GetPages()->Make<UEvoComparisonPageWidget>()->IsUnfolded()) { Hud->GetPages()->Make<UEvoComparisonPageWidget>()->HandleFold(); }
		}));
}

bool EvoPageTests::RunCompare(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why) { return EvoCompareTests::Run(Args, Hud, Why); }
#endif
