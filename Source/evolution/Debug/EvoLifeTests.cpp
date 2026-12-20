// Evolution — checks of the life sheet, the codex and the specimens (phase 6E). Test worlds only.

#include "Core/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoHUDWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING
namespace EvoLifeTests
{
	struct FRig
	{
		UWorld* World = nullptr;
		UEvoSimulationSubsystem* Sim = nullptr;
		AEvoPlayerController* Player = nullptr;
		bool bOK = true;

		void Check(bool bCondition, const FString& What)
		{
			if (!bCondition) { bOK = false; UE_LOG(LogEvolution, Warning, TEXT("  life: %s"), *What); }
		}
		void Start(int32 Seed, float Seconds)
		{
			UEvoLevelDefinition* Level = Sim->GetLevel();
			Sim->StartNewGame(Level, Seed);
			UEvoPowerSubsystem::Get(World)->InitializeForLevel(Level);
			Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
			Sim->RunHeadless(Seconds);
		}
		FString Read(EEvoBookPage Page, int32 Subject)
		{
			UEvoHUDWidget* Hud = Player->GetHUDWidget();
			if (!Hud) { return FString(); }
			Hud->ShowBook(Page, Subject);
			return Hud->GetBook()->GetDetailText();
		}
	};

	/** Each gene of the young whose two parents still live must really come from the parent named by the sheet. */
	static void Family(FRig& R)
	{
		R.Start(8919, 900.f);
		const UEvoGenomeConfig& Genome = *R.Sim->GetGenomeConfig();
		int32 Young = 0, Genes = 0, Mutations = 0, Fathers = 0, Subject = INDEX_NONE;
		for (const FEvoCreature& C : R.Sim->GetCreatures())
		{
			const FEvoCreature* Mother = R.Sim->FindCreature(C.ParentId);
			const FEvoCreature* Father = R.Sim->FindCreature(C.OtherParentId);
			if (!C.bAlive || !Mother || !Father || !C.Origins.bKnown) { continue; }
			++Young;
			Subject = C.Id;
			for (int32 G = 0; G < Genome.NumGenes(); ++G)
			{
				++Genes;
				if (C.Origins.IsMutated(G)) { ++Mutations; continue; }
				const float Near = Genome.GetNotableMutation(G) + 1e-4f;
				const bool bFather = C.Origins.IsFather(G);
				Fathers += bFather;
				const FEvoGenome& From = bFather ? Father->Genome : Mother->Genome;
				R.Check(FMath::Abs(C.Genome.Genes[G] - From.Genes[G]) <= Near || (Genome.Genes[G].bDiploid && FMath::Abs(C.Genome.Genes[G] - From.Latent[G]) <= Near),
					FString::Printf(TEXT("gene %s of %d is not that of its %s"), *Genome.Genes[G].Id.ToString(), C.Id, bFather ? TEXT("father") : TEXT("mother")));
			}
			const FEvoFamily Own = R.Sim->GetFamily(C.Id);
			const FEvoFamily Hers = R.Sim->GetFamily(C.ParentId);
			const FEvoLifeRegistry& Life = R.Sim->GetLifeRegistry();
			R.Check(Own.Self != INDEX_NONE && Own.Mother == Life.Find(C.ParentId) && Own.Father == Life.Find(C.OtherParentId) && Hers.Children.Contains(Own.Self) && Hers.LivingDescendants > 0,
				FString::Printf(TEXT("family of %d"), C.Id));
			R.Check(!Own.Siblings.Contains(Own.Self) && !Own.HalfSiblings.Contains(Own.Self), TEXT("its own sibling"));
		}
		R.Check(Young >= 5, FString::Printf(TEXT("only %d young with both parents alive"), Young));
		const float Share = float(Fathers) / FMath::Max(1, Genes - Mutations);
		R.Check(Share > 0.35f && Share < 0.65f, FString::Printf(TEXT("%.0f %% of the genes come from the fathers"), 100.f * Share));
		R.Check(Mutations > 0 && Mutations < Genes / 4, FString::Printf(TEXT("%d of %d genes mutated"), Mutations, Genes));
		// The sheet, at each reading level: the three say more and more, and name the parents.
		const FEvoCreature* C = R.Sim->FindCreature(Subject);
		if (!C) { return; }
		int32 Length = 0;
		UEvoHUDWidget* Hud = R.Player->GetHUDWidget();
		R.Check(Hud && Hud->GetBook(), TEXT("no book"));
		if (!Hud) { return; }
		for (int32 Level = 0; Level < 3; ++Level)
		{
			Hud->ShowBook(EEvoBookPage::Life, Subject);
			Hud->GetBook()->RunAction(TEXT("Level"), Level);
			const FString Text = R.Read(EEvoBookPage::Life, Subject);
			R.Check(Text.Contains(FString::FromInt(C->ParentId)) && Text.Contains(FString::FromInt(C->OtherParentId)), TEXT("the parents are not named"));
			R.Check(Text.Len() > Length, FString::Printf(TEXT("level %d says no more than the one before"), Level));
			Length = Text.Len();
			if (Level == 0) { UE_LOG(LogEvolution, Display, TEXT("  sheet of %d: %s"), Subject, *Text.Replace(TEXT("\n"), TEXT(" | "))); }
		}
		Hud->GetBook()->RunAction(TEXT("Level"), 0);
		FString NeedText;
		for (const FEvoNeed& Need : R.Sim->GetNeeds(Subject)) { NeedText += FString::Printf(TEXT("%s %.2f  "), *Need.Id.ToString(), Need.Urgency); }
		UE_LOG(LogEvolution, Display, TEXT("  %d young, %.0f %% of the genes from the fathers, %.1f %% changed at birth | needs: %s"), Young, 100.f * Share, 100.f * Mutations / Genes, *NeedText);
		// A reload keeps the families and the origins; the registry never outgrows its limit by much.
		const int32 Records = R.Sim->GetLifeRegistry().Num();
		const FEvoGeneOrigins Origins = C->Origins;
		UEvoSaveSubsystem* Saves = R.World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
		R.Check(Saves->SaveWorldToSlot(R.World, TEXT("EvoEditTest")) && Saves->LoadWorldFromSlot(R.World, TEXT("EvoEditTest")), TEXT("save or load"));
		R.Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
		const FEvoCreature* Again = R.Sim->FindCreature(Subject);
		R.Check(Again && Again->Origins.bKnown && Again->Origins.Father == Origins.Father && Again->Origins.Mutated == Origins.Mutated && R.Sim->GetLifeRegistry().Num() == Records, TEXT("the reload forgot the family"));
	}

	/** Species that died out keep their lineage, their last specimen and a page that tells both. */
	static void Codex(FRig& R)
	{
		const FEvoSpecies* Gone = nullptr;
		for (const int32 Seed : { 8919, 16838, 64352, 175218 })
		{
			R.Start(Seed, 1800.f);
			if (R.Sim->GetAllSpecies().ContainsByPredicate([](const FEvoSpecies& S) { return S.bExtinct; })) { break; }
		}
		for (const FEvoSpecies& S : R.Sim->GetAllSpecies())
		{
			auto Find = [&S](EEvoSpecimenKind Kind) { return S.Specimens.FindByPredicate([Kind](const FEvoSpecimenRecord& X) { return X.Kind == Kind; }); };
			const FEvoSpecimenRecord* First = Find(EEvoSpecimenKind::First);
			R.Check(S.TotalBirths == 0 || First != nullptr, FString::Printf(TEXT("%s has no first specimen"), *S.Name.ToString()));
			FString Kinds;
			for (const FEvoSpecimenRecord& X : S.Specimens) { Kinds += FString::Printf(TEXT("%s no. %d (%.2f)  "), *UEnum::GetValueAsString(X.Kind).RightChop(18), X.CreatureId, X.Value); }
			UE_LOG(LogEvolution, Display, TEXT("  %s%s: %s"), *S.Name.ToString(), S.bExtinct ? TEXT(" (extinct)") : TEXT(""), *Kinds);
			if (!S.bExtinct) { continue; }
			Gone = &S;
			const FEvoSpecimenRecord* Last = Find(EEvoSpecimenKind::Last);
			R.Check(Last && Last->DeathCause != INDEX_NONE && Last->Time <= S.ExtinctTime + 1.f, FString::Printf(TEXT("%s has no last specimen"), *S.Name.ToString()));
			R.Check(Last && First && Last->Time > First->Time, TEXT("the last came before the first"));
		}
		R.Check(Gone != nullptr, TEXT("no extinct species on these seeds"));
		if (!Gone) { return; }
		const int32 Id = Gone->Id;
		FString Text = R.Read(EEvoBookPage::Codex, Id);
		const FEvoSpecies* Parent = R.Sim->FindSpecies(Gone->ParentSpeciesId);
		R.Check(Text.Contains(Gone->Name.ToString()) && (!Parent || Text.Contains(Parent->Name.ToString())), TEXT("the page does not tell the lineage"));
		const int32 Index = Gone->Specimens.IndexOfByPredicate([](const FEvoSpecimenRecord& X) { return X.Kind == EEvoSpecimenKind::Last; });
		if (UEvoHUDWidget* Hud = R.Player->GetHUDWidget(); Hud && Index != INDEX_NONE)
		{
			Hud->GetBook()->RunAction(TEXT("Specimen"), Index);
			Hud->GetBook()->HandleAction(-1);
			Hud->ShowBook(EEvoBookPage::Codex);
			Text = Hud->GetBook()->GetDetailText();
			R.Check(Text.Contains(FString::FromInt(Gone->Specimens[Index].CreatureId)), TEXT("the last specimen is not shown"));
		}
		UE_LOG(LogEvolution, Display, TEXT("  page: %s"), *Text.Replace(TEXT("\n"), TEXT(" | ")));
	}

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestLife"), TEXT("evo.TestLife family|codex (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FRig R;
			R.World = World;
			R.Sim = UEvoSimulationSubsystem::Get(World);
			R.Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			const FString Step = Args.IsEmpty() ? TEXT("family") : Args[0];
			R.Check(R.Sim && R.Player, TEXT("no game"));
			if (R.bOK)
			{
				if (Step == TEXT("family")) { Family(R); }
				else if (Step == TEXT("codex")) { Codex(R); }
				else { R.bOK = false; }
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.TestLife %s: %s"), *Step, R.bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));

	/** Opens a page of the book (captures): evo.Book research|chronicle|codex|life|close [subject | last | extinct | specimen n | level n]. */
	static FAutoConsoleCommandWithWorldAndArgs Open(TEXT("evo.Book"), TEXT("evo.Book research|chronicle|codex|life|close [subject|last|extinct|young] [level 0..2 | specimen 0..5]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Sim = UEvoSimulationSubsystem::Get(World);
			auto* Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			if (!Hud || !Sim || Args.IsEmpty()) { return; }
			if (Args[0] == TEXT("close")) { Hud->GetBook()->Close(); return; }
			const EEvoBookPage Page = Args[0] == TEXT("chronicle") ? EEvoBookPage::Chronicle : Args[0] == TEXT("codex") ? EEvoBookPage::Codex : Args[0] == TEXT("life") ? EEvoBookPage::Life : Args[0] == TEXT("game") ? EEvoBookPage::Game : EEvoBookPage::Research;
			int32 Subject = Args.IsValidIndex(1) && Args[1].IsNumeric() ? FCString::Atoi(*Args[1]) : INDEX_NONE;
			if (Args.IsValidIndex(1) && Args[1] == TEXT("extinct"))
			{
				for (const FEvoSpecies& S : Sim->GetAllSpecies()) { if (S.bExtinct) { Subject = S.Id; } }
			}
			else if (Args.IsValidIndex(1) && Args[1] == TEXT("last") && !Sim->GetChronicle().Interventions.IsEmpty()) { Subject = Sim->GetChronicle().Interventions.Last().EventId; }
			else if (Args.IsValidIndex(1) && Args[1] == TEXT("young"))
			{
				// The living animal with the most relatives to show: parents alive first, then children.
				int32 Best = -1;
				for (const FEvoCreature& C : Sim->GetCreatures())
				{
					const int32 Score = (Sim->FindCreature(C.ParentId) ? 40 : 0) + (Sim->FindCreature(C.OtherParentId) ? 40 : 0) + FMath::Min(C.Offspring, 20) + (C.Origins.Mutated != 0 ? 10 : 0);
					if (C.bAlive && Score > Best) { Best = Score; Subject = C.Id; }
				}
			}
			Hud->ShowBook(Page, Subject);
			if (Args.IsValidIndex(2)) { Hud->GetBook()->RunAction(Page == EEvoBookPage::Life ? TEXT("Level") : TEXT("Specimen"), FCString::Atoi(*Args[2])); Hud->ShowBook(Page); }
		}));
}
#endif
