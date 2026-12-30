// Evolution — checks of the chronicle (phase 6D). Test worlds only.

#include "Game/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoPagesWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoChronicleTests
{
	struct FRig
	{
		UWorld* World = nullptr;
		UEvoSimulation* Sim = nullptr;
		UEvoPowerSubsystem* Powers = nullptr;
		AEvoPlayerController* Player = nullptr;
		const TCHAR* Step = TEXT("");
		bool bOK = true;

		void Check(bool bCondition, const FString& What)
		{
			if (!bCondition)
			{
				bOK = false;
				UE_LOG(LogEvolution, Warning, TEXT("  %s: %s"), Step, *What);
			}
		}
		void Start(int32 Seed)
		{
			UEvoLevelDefinition* Level = Sim->GetLevel();
			Sim->StartNewGame(Level, Seed);
			Powers->InitializeForLevel(Level);
			UEvoSimulationSubsystem::Get(Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		}
		bool Use(const TCHAR* Asset, int32 Cell, float Radius, float Strength, int32 Passes)
		{
			FEvoBrush Brush;
			Brush.Radius = Radius;
			Brush.Strength = Strength;
			Powers->SetBrush(Brush);
			FText Error;
			bool bDone = false;
			Powers->BeginStroke();
			for (int32 I = 0; I < Powers->GetAvailablePowers().Num(); ++I)
			{
				if (!Powers->GetToolKey(I).Contains(Asset)) { continue; }
				for (int32 Pass = 0; Pass < Passes; ++Pass) { bDone = Powers->ExecutePower(Powers->GetAvailablePowers()[I], Cell, Error); }
			}
			Powers->EndStroke();
			return bDone;
		}
		/** The page of the book says it too: what the player reads is what was measured. */
		FString Read(int32 EventId)
		{
			UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			if (!Hud) { return FString(); }
			Hud->ShowBook(EEvoBookPage::Chronicle, EventId);
			const FString Text = Hud->GetPages()->Make<UEvoBookWidget>()->GetDetailText();
			Hud->ClosePages();
			return Text;
		}
	};

	static const FEvoFollowUp* Find(const FEvoIntervention& G, EEvoTracked Quantity, bool bLater)
	{
		return G.FollowUps.FindByPredicate([&](const FEvoFollowUp& F) { return F.Quantity == Quantity && (F.Time > G.Time) == bLater; });
	}

	static void Strait(FRig& R)
	{
		R.Start(1000);
		R.Sim->RunFor(60.f);
		// The narrowest place: a land cell between two seas whose flooding adds a land.
		const FEvoHexGrid& Grid = R.Sim->GetGrid();
		int32 Cell = INDEX_NONE;
		for (int32 I = 0; I < Grid.Num() && Cell == INDEX_NONE; ++I)
		{
			if (R.Sim->GetAltitudes()[I] < 0.f || R.Sim->GetAltitudes()[I] > 0.3f) { continue; }
			TArray<float> Cut = R.Sim->GetAltitudes();
			TArray<int32> Cells;
			TArray<float> Weights;
			Grid.GatherCellsInRadius(I, 1.f, Cells, Weights);
			for (const int32 C : Cells) { Cut[C] = -0.1f; }
			if (R.Sim->CountLands(Cut) > R.Sim->GetLandCount()) { Cell = I; }
		}
		if (Cell == INDEX_NONE) { R.Check(false, TEXT("no isthmus on this planet")); return; }
		const int32 SpeciesBefore = R.Sim->GetAllSpecies().Num();
		R.Check(R.Use(TEXT("DA_Power_Water"), Cell, 1.f, 3.f, 3), TEXT("the strait was refused"));
		R.Check(R.Sim->GetChronicle().Interventions.Num() == 1, FString::Printf(TEXT("%d gestures for one stroke"), R.Sim->GetChronicle().Interventions.Num()));
		if (!R.bOK) { return; }
		R.Sim->RunFor(430.f);
		const FEvoIntervention& G = R.Sim->GetChronicle().Interventions[0];
		const FEvoFollowUp* Water = Find(G, EEvoTracked::Water, false);
		const FEvoFollowUp* Lands = Find(G, EEvoTracked::Lands, false);
		R.Check(Water && Water->Certainty == EEvoLinkCertainty::Established && Water->After > Water->Before, TEXT("the flooded cells are not told"));
		R.Check(Lands && Lands->After > Lands->Before, TEXT("the land cut in two is not told"));
		R.Check(G.Looks >= 3, TEXT("the place was not looked at again"));
		const FString Page = R.Read(G.EventId);
		R.Check(Page.Len() > 80, TEXT("the page of the gesture is empty"));
		UE_LOG(LogEvolution, Display, TEXT("  strait at cell %d, new species %d | %s"), Cell, R.Sim->GetAllSpecies().Num() - SpeciesBefore, *Page.Replace(TEXT("\n"), TEXT(" | ")));
	}

	static void Forest(FRig& R)
	{
		R.Start(8919);
		R.Sim->RunFor(900.f);
		const FEvoHexGrid& Grid = R.Sim->GetGrid();
		// Open grassland with a herd, in a climate that keeps trees.
		int32 Best = INDEX_NONE;
		float BestScore = 0.f;
		for (int32 I = 0; I < Grid.Num(); ++I)
		{
			TArray<int32> Cells;
			TArray<float> Weights;
			Grid.GatherCellsInRadius(I, 3.f, Cells, Weights);
			const FEvoZoneSample S = R.Sim->SampleZone(Cells);
			float Keeps = 0.f;
			for (const int32 C : Cells) { Keeps += R.Sim->GetTreeCapacity(C) / Cells.Num(); }
			const float Score = S.Water > 4 || S.Trees / S.Cells > 0.35f ? 0.f : S.Grazers * (S.Grass / S.Cells) * Keeps;
			if (Score > BestScore) { BestScore = Score; Best = I; }
		}
		if (Best == INDEX_NONE) { R.Check(false, TEXT("no herd on open grassland")); return; }
		R.Check(R.Use(TEXT("DA_Power_Forest"), Best, 3.f, 1.f, 2), TEXT("the forest was refused"));
		R.Sim->RunFor(430.f);
		const FEvoIntervention& G = R.Sim->GetChronicle().Interventions.Last();
		const FEvoFollowUp* Trees = Find(G, EEvoTracked::Trees, false);
		const FEvoFollowUp* Grass = Find(G, EEvoTracked::Grass, true);
		R.Check(Trees && Trees->After > Trees->Before && Trees->Certainty == EEvoLinkCertainty::Established, TEXT("the planted trees are not told"));
		R.Check(Grass && Grass->After < Grass->Before, TEXT("the grass that recedes is not told"));
		const FEvoFollowUp* Grazers = Find(G, EEvoTracked::Grazers, true);
		R.Check(!Grazers || Grazers->Certainty != EEvoLinkCertainty::Established, TEXT("the herd is linked more surely than measured"));
		UE_LOG(LogEvolution, Display, TEXT("  forest at cell %d: grazers %d -> %d"), Best, G.After.Grazers, R.Sim->SampleZone(G.Cells).Grazers);
		UE_LOG(LogEvolution, Display, TEXT("  %s"), *R.Read(G.EventId).Replace(TEXT("\n"), TEXT(" | ")));
	}

	static void Firsts(FRig& R)
	{
		R.Start(8919);
		R.Sim->RunFor(1500.f);
		const TArray<FEvoFirstRecord> Before = R.Sim->GetChronicle().Firsts;
		const int32 Eras = R.Sim->GetChronicle().Eras.Num();
		R.Check(Before.Num() >= 2 && Eras >= 2, FString::Printf(TEXT("%d firsts and %d eras in twenty-five minutes"), Before.Num(), Eras));
		UEvoSaveSubsystem* Saves = R.World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
		const uint32 Sum = R.Sim->ComputeStateChecksum();
		R.Check(Saves->SaveWorldToSlot(R.World, TEXT("EvoEditTest")) && Saves->LoadWorldFromSlot(R.World, TEXT("EvoEditTest")), TEXT("save or load"));
		UEvoSimulationSubsystem::Get(R.Sim)->SetTimeSpeed(EEvoTimeSpeed::Paused);
		R.Check(R.Sim->ComputeStateChecksum() == Sum && R.Sim->GetChronicle().Firsts.Num() == Before.Num() && R.Sim->GetChronicle().Eras.Num() == Eras, TEXT("the chronicle changed after loading"));
		R.Sim->RunFor(300.f);
		TSet<FName> Unique;
		for (const FEvoFirstRecord& F : R.Sim->GetChronicle().Firsts) { bool bKnown = false; Unique.Add(F.Id, &bKnown); R.Check(!bKnown, FString::Printf(TEXT("%s written twice"), *F.Id.ToString())); }
		for (const FEvoFirstRecord& F : Before) { R.Check(Unique.Contains(F.Id), FString::Printf(TEXT("%s lost"), *F.Id.ToString())); }
		const UEvoChronicleDefinition* Definition = R.Sim->GetChronicleDefinition();
		for (const FEvoFirstRecord& F : R.Sim->GetChronicle().Firsts) { UE_LOG(LogEvolution, Display, TEXT("  first %6.0f s  %s"), F.Time, *Definition->FindFirst(F.Id)->Title.ToString()); }
		for (const FEvoEraRecord& E : R.Sim->GetChronicle().Eras)
		{
			const FEvoEvent* Event = R.Sim->FindEvent(E.EventId);
			UE_LOG(LogEvolution, Display, TEXT("  era   %6.0f s  %s"), E.StartTime, Event ? *UEvoJournalSubsystem::DescribeSimulationEvent(*R.Sim, *Event).ToString() : TEXT("?"));
		}
		for (const FEvoSpecies& S : R.Sim->GetAllSpecies())
		{
			for (const TPair<int32, float>& T : R.Sim->GetSpeciesTitles(S.Id)) { UE_LOG(LogEvolution, Display, TEXT("  title %s: %s (%.0f)"), *S.Name.ToString(), *Definition->Titles[T.Key].Title.ToString(), T.Value); }
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestChronicle"), TEXT("evo.TestChronicle strait|forest|firsts (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			R.World = World;
			R.Sim = UEvoSimulation::Get(World);
			R.Powers = UEvoPowerSubsystem::Get(World);
			R.Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			const FString Step = Args.IsEmpty() ? TEXT("strait") : Args[0];
			R.Step = *Step;
			R.Check(R.Sim && R.Powers && R.Player && R.Sim->GetChronicleDefinition(), TEXT("no chronicle in this level"));
			if (R.bOK)
			{
				if (Step == TEXT("strait")) { Strait(R); }
				else if (Step == TEXT("forest")) { Forest(R); }
				else if (Step == TEXT("firsts")) { Firsts(R); }
				else { R.bOK = false; }
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.TestChronicle %s: %s"), *Step, R.bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));
}
#endif
