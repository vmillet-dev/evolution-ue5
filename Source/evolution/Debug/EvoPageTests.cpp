// Evolution — checks of the full pages, and commands that open them for the captures.

#include "Debug/EvoPageTests.h"

#if !UE_BUILD_SHIPPING
#include "Core/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoNames.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTell.h"
#include "UI/EvoTimeline.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "HAL/IConsoleManager.h"

namespace EvoPageTests
{
	static AEvoPlayerController* PlayerOf(const UWorld* World) { return World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr; }

	/** Text of a widget of a page by its name. */
	static FString Said(const UUserWidget& Page, const FString& Name)
	{
		const auto* Text = Cast<UTextBlock>(const_cast<UUserWidget&>(Page).GetWidgetFromName(*Name));
		return Text ? Text->GetText().ToString() : FString();
	}
	static bool IsShown(const UWidget* Widget)
	{
		if (!Widget) { return false; }
		for (const UWidget* Up = Widget; Up; Up = const_cast<UWidget*>(Up)->GetParent()) { if (Up->GetVisibility() == ESlateVisibility::Collapsed || Up->GetVisibility() == ESlateVisibility::Hidden) { return false; } }
		return true;
	}

	/** The sheet open tells the truth about its animal: name, kind, dates, relatives, genes; nothing that is shown is empty, and reading changes nothing. */
	static void CheckSheet(const UEvoSimulationSubsystem& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoAnimalPageWidget& Page = *Hud.GetAnimalPage();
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
		if (!Cast<UEvoFigure>(Page.GetWidgetFromName(TEXT("Figure")))->IsShown()) { Why += TEXT("the animal is not there; "); }
		auto Need = [&](const FString& Name) { if (IsShown(Page.GetWidgetFromName(*Name)) && Said(Page, Name).IsEmpty()) { Why += FString::Printf(TEXT("%s is empty; "), *Name); } };
		auto Must = [&](const FString& Name) { if (!IsShown(Page.GetWidgetFromName(*Name)) || Said(Page, Name).IsEmpty()) { Why += FString::Printf(TEXT("%s says nothing; "), *Name); } };
		switch (Page.GetTab())
		{
		case EEvoAnimalTab::Life:
		{
			Must(TEXT("WantText"));
			Must(TEXT("WhyText"));
			if (C) { for (int32 I = 0; I < 3; ++I) { Must(FString::Printf(TEXT("Need%d"), I)); Must(FString::Printf(TEXT("NeedWord%d"), I)); } }
			const auto* Line = Cast<UEvoTimeline>(Page.GetWidgetFromName(TEXT("LifeLine")));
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
			if (Page.HasNumbers() && (C || !IsShown(Page.GetWidgetFromName(TEXT("LostText")))))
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

	bool Run(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0];
		const UEvoSimulationSubsystem* Sim = UEvoSimulationSubsystem::Get(&Hud);
		if (!Sim || !Sim->HasWorld()) { return false; }
		if (Mode == TEXT("sheet")) { CheckSheet(*Sim, Hud, Why); }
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
		else { return false; }
		return true;
	}

	/** Opens the sheet of an animal (captures). */
	static FAutoConsoleCommandWithWorldAndArgs SheetCommand(TEXT("evo.Sheet"), TEXT("evo.Sheet young|founder|gone|kept|<id>|same [life|body|family|place] [numbers|words]: sheet of an animal; young: the living one with the most relatives; gone: a dead parent; kept: a dead one whose body was kept"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Sim = UEvoSimulationSubsystem::Get(World);
			auto* Player = PlayerOf(World);
			UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			if (!Hud || !Sim || !Sim->HasWorld() || Args.IsEmpty()) { return; }
			const FEvoLifeRegistry& Life = Sim->GetLifeRegistry();
			int32 Subject = Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : Args[0] == TEXT("same") ? Hud->GetAnimalPage()->GetCreature() : INDEX_NONE;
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
			UEvoAnimalPageWidget* Page = Hud->GetAnimalPage();
			for (int32 I = 1; I < Args.Num(); ++I)
			{
				const FString& What = Args[I];
				if (What == TEXT("numbers") || What == TEXT("words")) { Page->SetNumbers(What == TEXT("numbers")); }
				else { Page->ShowTab(What == TEXT("body") ? EEvoAnimalTab::Body : What == TEXT("family") ? EEvoAnimalTab::Family : What == TEXT("place") ? EEvoAnimalTab::Place : EEvoAnimalTab::Life); }
			}
		}));
}
#endif
