// Evolution — checks of the book of the planet, and commands that prepare its captures.

#include "Debug/EvoPageTests.h"

#if !UE_BUILD_SHIPPING
#include "Core/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Research/EvoResearchTree.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdeasPageWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoOpenedPageWidget.h"
#include "UI/EvoResearchTell.h"
#include "UI/EvoResearchViewWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "HAL/IConsoleManager.h"

namespace EvoBookTests
{
	/** Choices given, then spent on the ideas of the moment: a game some way along, for the captures. */
	static FAutoConsoleCommandWithWorldAndArgs ResearchCommand(TEXT("evo.Research"), TEXT("evo.Research <choices> [spent]: gives choices of research, spends some on the ideas that would serve the most"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Sim = UEvoSimulationSubsystem::Get(World);
			if (!Sim || !Sim->HasWorld() || !Sim->IsResearchActive()) { UE_LOG(LogEvolution, Error, TEXT("evo.Research: this game has no tree")); return; }
			const int32 Given = Args.IsEmpty() ? 1 : FCString::Atoi(*Args[0]), Spent = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 0;
			Sim->DevGrantChoices(Given);
			FEvoReasonReader Reader;
			FString Told;
			for (int32 I = 0; I < Spent; ++I)
			{
				const TArray<int32> Ideas = EvoResearchTell::GetIdeas(*Sim, Reader, 1);
				if (Ideas.IsEmpty()) { break; }
				const FName Id = Sim->GetResearchTree()->Nodes[Ideas[0]].Id;
				Sim->ChooseNode(Id);
				Told += Id.ToString() + TEXT(" ");
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.Research: %d choices left, chosen: %s"), Sim->GetResearch().Choices, *Told);
		}));

	static FAutoConsoleCommandWithWorldAndArgs IdeasCommand(TEXT("evo.Ideas"), TEXT("evo.Ideas: the ideas for the choice that waits"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			const auto* Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			if (!Player || !Player->GetHUDWidget() || !Player->GetHUDWidget()->ShowIdeas(true)) { UE_LOG(LogEvolution, Error, TEXT("evo.Ideas: no choice waits, or nothing can be chosen")); }
		}));

	static FString Said(const UUserWidget& Page, const FString& Name)
	{
		const auto* Text = Cast<UTextBlock>(const_cast<UUserWidget&>(Page).GetWidgetFromName(*Name));
		return Text ? Text->GetText().ToString() : FString();
	}

	/** Three ideas at most, each can be chosen, from as many limbs as possible, the strongest in the middle; a reason points at something that is there; asked twice, the same ones. */
	static void CheckIdeas(UEvoSimulationSubsystem& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoIdeasPageWidget& Page = *Hud.GetIdeasPage();
		if (!Page.IsOpen()) { Why = TEXT("no idea on screen"); return; }
		const uint32 Before = Sim.ComputeStateChecksum();
		Page.RefreshNow();
		FEvoReasonReader First, Second;
		const TArray<int32> A = EvoResearchTell::GetIdeas(Sim, First, 3), B = EvoResearchTell::GetIdeas(Sim, Second, 3);
		if (Before != Sim.ComputeStateChecksum()) { Why += TEXT("reading changed the world; "); }
		if (A != B) { Why += TEXT("asked twice, other ideas; "); }
		const TArray<FEvoResearchNode>& Nodes = Sim.GetResearchTree()->Nodes;
		TSet<EEvoResearchLimb> Possible, Told;
		int32 Can = 0;
		for (const FEvoResearchNode& Node : Nodes) { if (Sim.CanChooseNode(Node.Id)) { ++Can; Possible.Add(EvoResearchTell::GetLimb(Node)); } }
		TSet<int32> Seen;
		FString Said_;
		for (int32 I = 0; I < Page.GetIdeas().Num(); ++I)
		{
			const int32 Node = Page.GetIdeas()[I];
			if (Node == INDEX_NONE) { continue; }
			if (Seen.Contains(Node) || !Sim.CanChooseNode(Nodes[Node].Id)) { Why += Nodes[Node].Id.ToString() + TEXT(" cannot be chosen, or stands twice; "); }
			Seen.Add(Node);
			Told.Add(EvoResearchTell::GetLimb(Nodes[Node]));
			const TArray<FEvoReasonReading> Reasons = First.Read(Sim, Nodes[Node]);
			if (Said(Page, FString::Printf(TEXT("CardName%d"), I)) != Nodes[Node].DisplayName.ToString()) { Why += TEXT("a card under another name; "); }
			if (Said(Page, FString::Printf(TEXT("WhyText%d"), I)).IsEmpty() || Said(Page, FString::Printf(TEXT("PriceText%d"), I)).IsEmpty()) { Why += Nodes[Node].Id.ToString() + TEXT(" without a reason or a price; "); }
			if (!Reasons.IsEmpty())
			{
				const FEvoReasonReading& Reason = Reasons[0];
				if (Reason.Creature != INDEX_NONE && !Sim.FindCreature(Reason.Creature)) { Why += TEXT("a reason points at nobody; "); }
				if ((Reason.Creature != INDEX_NONE || Reason.Cell != INDEX_NONE) && !Page.HasPicture(I)) { Why += Nodes[Node].Id.ToString() + TEXT(" has no picture; "); }
				Said_ += FString::Printf(TEXT("%s (%s, %.1f)%s, "), *Nodes[Node].Id.ToString(), *Reason.Text.ToString(), Reason.Weight, Page.HasPicture(I) ? TEXT(" pictured") : TEXT(""));
			}
			else { Said_ += Nodes[Node].Id.ToString() + TEXT(" (no reason today), "); }
		}
		if (Seen.Num() != FMath::Min(3, Can)) { Why += FString::Printf(TEXT("%d ideas, %d nodes can be chosen; "), Seen.Num(), Can); }
		if (Told.Num() != FMath::Min(Possible.Num(), Seen.Num())) { Why += FString::Printf(TEXT("ideas of %d limbs, %d are possible; "), Told.Num(), Possible.Num()); }
		if (!A.IsEmpty() && Page.GetIdeas()[1] != A[0]) { Why += TEXT("the strongest is not in the middle; "); }
		if (Page.IsTaking()) { Why += TEXT("the pictures are not finished; "); }
		UE_LOG(LogEvolution, Display, TEXT("  ideas for \"%s\": %s"), *Said(Page, TEXT("TitleText")), *Said_);
	}

	static void CheckOpened(const UEvoSimulationSubsystem& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoOpenedPageWidget& Page = *Hud.GetOpenedPage();
		const TArray<FEvoResearchNode>& Nodes = Sim.GetResearchTree()->Nodes;
		if (!Page.IsOpen() || !Nodes.IsValidIndex(Page.GetSubject())) { Why = TEXT("nothing says what has just opened"); return; }
		const FEvoResearchNode& Node = Nodes[Page.GetSubject()];
		if (!Sim.GetResearch().Nodes.Contains(Node.Id)) { Why += TEXT("it is not open; "); }
		if (Said(Page, TEXT("TitleText")) != Node.Opened.ToString() || Said(Page, TEXT("StoryText")).IsEmpty()) { Why += TEXT("it does not say what it changes; "); }
		UE_LOG(LogEvolution, Display, TEXT("  opened: %s / %s / %s"), *Said(Page, TEXT("TitleText")), *Said(Page, TEXT("StoryText")), *Said(Page, TEXT("WatchText")));
	}

	/** The first carrier of a trait the player asked about takes the top of the screen, and it is that very newborn. */
	static void CheckAsked(UEvoSimulationSubsystem& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(&Hud);
		const FName Trait = Hud.GetOpenedPage()->GetWatched();
		if (!News || Trait.IsNone() || !News->IsWatched(Trait)) { Why = TEXT("nothing is watched"); return; }
		Hud.ClosePages();
		News->DismissLarge();
		const auto Spread = [&] { return Sim.GetResearch().Traits.FindByPredicate([Trait](const FEvoTraitSpread& T) { return T.Trait == Trait; }); };
		for (int32 I = 0; I < 180 && (!Spread() || Spread()->AppearedTime < 0.f); ++I) { Sim.RunHeadless(10.f); }
		if (!Spread() || Spread()->AppearedTime < 0.f) { Why = Trait.ToString() + TEXT(": nobody in thirty minutes"); return; }
		News->Advance(0.1f, false, false);
		const FEvoNews* Large = News->GetLarge();
		bool bTold = Large && Large->Kicker.EqualTo(NSLOCTEXT("EvoNews", "YouAsked", "You asked to be told"));
		for (int32 I = 0; I < 12 && !bTold; ++I) { News->DismissLarge(); News->Advance(10.f, false, false); Large = News->GetLarge(); bTold = Large && Large->Kicker.EqualTo(NSLOCTEXT("EvoNews", "YouAsked", "You asked to be told")); }
		if (!bTold) { Why = TEXT("the first one is not announced"); return; }
		if (News->IsWatched(Trait)) { Why += TEXT("it would be told again; "); }
		const FEvoCreature* One = Sim.FindCreature(Spread()->FirstCreature);
		if (One && One->bAlive && Large->CreatureId != One->Id) { Why += TEXT("another animal is shown; "); }
		UE_LOG(LogEvolution, Display, TEXT("  asked: \"%s\" / \"%s\" / \"%s\", minute %.0f"), *Large->Kicker.ToString(), *Large->Title.ToString(), *Large->Line.ToString(), Spread()->AppearedTime / 60.f);
	}

	static bool Run(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0];
		UEvoSimulationSubsystem* Sim = UEvoSimulationSubsystem::Get(&Hud);
		if (!Sim || !Sim->HasWorld() || !Sim->GetResearchTree()) { return false; }
		if (Mode == TEXT("ideas")) { CheckIdeas(*Sim, Hud, Why); }
		else if (Mode == TEXT("opened")) { CheckOpened(*Sim, Hud, Why); }
		else if (Mode == TEXT("asked")) { CheckAsked(*Sim, Hud, Why); }
		else if (Mode == TEXT("book"))
		{
			const FString Tab = Args.IsValidIndex(1) ? Args[1] : FString();
			const TCHAR* const Names[] = { TEXT("research"), TEXT("chronicle"), TEXT("collection"), TEXT("planet") };
			if (!Hud.GetBook()->IsOpen()) { Why = TEXT("the book is closed"); }
			else if (!Tab.IsEmpty() && Tab != Names[static_cast<int32>(Hud.GetBook()->GetPage())]) { Why = FString::Printf(TEXT("it is open at %s"), Names[static_cast<int32>(Hud.GetBook()->GetPage())]); }
		}
		else { return false; }
		return true;
	}
}

bool EvoPageTests::RunBook(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why) { return EvoBookTests::Run(Args, Hud, Why); }
#endif
