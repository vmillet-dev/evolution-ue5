// Evolution — checks of the book of the planet, and commands that prepare its captures.

#include "Debug/EvoFormerNames.h"
#include "Debug/EvoPageTests.h"

#if !UE_BUILD_SHIPPING
#include "Game/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "UI/EvoPortraitSubsystem.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveSubsystem.h"
#include "Save/EvoPlanetSubsystem.h"
#include "UI/EvoFaceSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoChronicleTell.h"
#include "UI/EvoChronicleViewWidget.h"
#include "UI/EvoCollectionViewWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoCensusSubsystem.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoPlanetViewWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdeasPageWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoOpenedPageWidget.h"
#include "UI/EvoResearchTell.h"
#include "UI/EvoResearchViewWidget.h"
#include "UI/EvoTimeline.h"
#include "UI/EvoUIStyle.h"
#include "UI/EvoPagesWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "HAL/IConsoleManager.h"

namespace EvoBookTests
{
	/** Choices given, then spent on the ideas of the moment: a game some way along, for the captures. */
	static FAutoConsoleCommandWithWorldAndArgs ResearchCommand(TEXT("evo.Research"), TEXT("evo.Research <choices> [spent]: gives choices of research, spends some on the ideas that would serve the most; evo.Research =<n>: that many wait, no more"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Sim = UEvoSimulation::Get(World);
			if (!Sim || !Sim->HasWorld() || !Sim->IsResearchActive()) { UE_LOG(LogEvolution, Error, TEXT("evo.Research: this game has no tree")); return; }
			const bool bExactly = !Args.IsEmpty() && Args[0].StartsWith(TEXT("="));
			const int32 Given = Args.IsEmpty() ? 1 : bExactly ? FCString::Atoi(*Args[0].RightChop(1)) - Sim->GetResearch().Choices : FCString::Atoi(*Args[0]), Spent = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 0;
			FEvoSimulationLab(*Sim).GrantChoices(Given);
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
		const auto* Text = Cast<UTextBlock>(EvoFormer::Find(Page, Name));
		return Text ? Text->GetText().ToString() : FString();
	}

	/** Three ideas at most, each can be chosen, from as many limbs as possible, the strongest in the middle; a reason points at something that is there; asked twice, the same ones. */
	static void CheckIdeas(UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoIdeasPageWidget& Page = *Hud.GetPages()->Make<UEvoIdeasPageWidget>();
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

	static void CheckOpened(const UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoOpenedPageWidget& Page = *Hud.GetPages()->Make<UEvoOpenedPageWidget>();
		const TArray<FEvoResearchNode>& Nodes = Sim.GetResearchTree()->Nodes;
		if (!Page.IsOpen() || !Nodes.IsValidIndex(Page.GetSubject())) { Why = TEXT("nothing says what has just opened"); return; }
		const FEvoResearchNode& Node = Nodes[Page.GetSubject()];
		if (!Sim.GetResearch().Nodes.Contains(Node.Id)) { Why += TEXT("it is not open; "); }
		if (Said(Page, TEXT("TitleText")) != Node.Opened.ToString() || Said(Page, TEXT("StoryText")).IsEmpty()) { Why += TEXT("it does not say what it changes; "); }
		UE_LOG(LogEvolution, Display, TEXT("  opened: %s / %s / %s"), *Said(Page, TEXT("TitleText")), *Said(Page, TEXT("StoryText")), *Said(Page, TEXT("WatchText")));
	}

	/** The first carrier of a trait the player asked about takes the top of the screen, and it is that very newborn. */
	static void CheckAsked(UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(&Hud);
		const FName Trait = Hud.GetPages()->Make<UEvoOpenedPageWidget>()->GetWatched();
		if (!News || Trait.IsNone() || !News->IsWatched(Trait)) { Why = TEXT("nothing is watched"); return; }
		Hud.ClosePages();
		News->DismissLarge();
		const auto Spread = [&] { return Sim.GetResearch().Traits.FindByPredicate([Trait](const FEvoTraitSpread& T) { return T.Trait == Trait; }); };
		for (int32 I = 0; I < 180 && (!Spread() || Spread()->AppearedTime < 0.f); ++I) { Sim.RunFor(10.f); }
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

	static FAutoConsoleCommandWithWorldAndArgs ChronicleCommand(TEXT("evo.Chronicle"), TEXT("evo.Chronicle gesture|first|birth|end|life|<event id> [all|gestures|history|life]: the chronicle, on the last moment of a kind; a gesture: the one with the most to tell"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Sim = UEvoSimulation::Get(World);
			auto* Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			if (!Hud || !Sim || !Sim->HasWorld() || Args.IsEmpty()) { return; }
			int32 Id = Args[0].IsNumeric() ? FCString::Atoi(*Args[0]) : INDEX_NONE, Best = -1;
			for (const FEvoStoryMoment& M : EvoChronicleTell::GetMoments(Hud, *Sim, EEvoStoryFilter::All))
			{
				const FEvoChronicleState& State = Sim->GetChronicle();
				const bool bFirst = State.Firsts.ContainsByPredicate([&M](const FEvoFirstRecord& F) { return F.EventId == M.Id; }), bEnd = M.Id <= -10 && (-M.Id - 10) % 2 == 1, bBirth = M.Id <= -10 && !bEnd;
				const bool bThis = Args[0] == TEXT("gesture") ? M.bGesture : Args[0] == TEXT("first") ? bFirst : Args[0] == TEXT("birth") ? bBirth : Args[0] == TEXT("end") ? bEnd : Args[0] == TEXT("life") && M.Id >= 0 && !bFirst && !M.bGesture;
				const int32 Score = Args[0] == TEXT("gesture") ? M.Weight : 0;
				if (bThis && Score >= Best) { Best = Score; Id = M.Id; }
			}
			if (Id == INDEX_NONE) { UE_LOG(LogEvolution, Error, TEXT("evo.Chronicle: no moment like that")); return; }
			if (Args.IsValidIndex(1)) { Hud->ShowBook(EEvoBookPage::Chronicle); Hud->GetPages()->Make<UEvoBookWidget>()->RunAction(TEXT("Filter"), Args[1] == TEXT("gestures") ? 1 : Args[1] == TEXT("history") ? 2 : Args[1] == TEXT("life") ? 3 : 0); }
			Hud->ShowBook(EEvoBookPage::Chronicle, Id);
		}));

	/** The hills are the populations, the moments are in the order of time and each can be told, a card is as sure as the simulation says; reading changes nothing. */
	static void CheckChronicle(UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		if (!Hud.GetPages()->Make<UEvoBookWidget>()->IsOpen() || Hud.GetPages()->Make<UEvoBookWidget>()->GetPage() != EEvoBookPage::Chronicle) { Why = TEXT("the chronicle is not open"); return; }
		const UEvoChronicleViewWidget& View = *Hud.GetPages()->Make<UEvoBookWidget>()->GetChronicle();
		const uint32 Before = Sim.ComputeStateChecksum();
		Hud.GetPages()->Make<UEvoBookWidget>()->RefreshNow();
		const TArray<FEvoStoryMoment>& Moments = View.GetMoments();
		float Told = 0.f;
		for (const FEvoHill& Hill : View.GetHills()) { Told += Hill.Numbers.Last(); if (Hill.Numbers.Num() != UEvoChronicleViewWidget::HillSteps) { Why += TEXT("a hill without its steps; "); } }
		int32 Living = 0, Unread = 0;
		for (const FEvoSpecies& S : Sim.GetAllSpecies()) { Living += S.bExtinct || S.PopulationHistory.IsEmpty() ? 0 : S.PopulationHistory.Last(); }
		if (!View.IsZoomed() && FMath::Abs(Told - Living) > FMath::Max(3.f, 0.08f * Living)) { Why += FString::Printf(TEXT("the hills end at %.0f animals, %d live; "), Told, Living); }
		for (int32 I = 0; I < Moments.Num(); ++I)
		{
			if (I > 0 && Moments[I].Time < Moments[I - 1].Time) { Why += TEXT("moments out of order; "); break; }
			FEvoStory One;
			if (!EvoChronicleTell::Read(&Hud, Sim, Moments[I].Id, One) || One.Title.IsEmpty() || One.Facts.IsEmpty() || One.Kicker.IsEmpty()) { ++Unread; }
			if (Moments[I].Title.IsEmpty()) { Why += TEXT("a moment without a title; "); }
		}
		if (Unread) { Why += FString::Printf(TEXT("%d moments say nothing; "), Unread); }
		if (Before != Sim.ComputeStateChecksum()) { Why += TEXT("reading changed the world; "); }
		const FEvoStory& Story = View.GetStory();
		if (!Moments.IsEmpty() && !Story.IsValid()) { Why += TEXT("nothing is told; "); }
		if (Story.IsValid() && Said(View, TEXT("TitleText")) != Story.Title.ToString()) { Why += TEXT("another title; "); }
		int32 Blank = 0, Faces = 0;
		for (int32 I = 0; I < View.GetLine()->GetMoments().Num() && I < Moments.Num(); ++I)
		{
			FVector2D Centre;
			float Size;
			if (View.GetLine()->GetDisc(I, Centre, Size) && !Moments[I].Sign) { ++Blank; }
		}
		for (int32 I = 0; I < UEvoChronicleViewWidget::MaxFaces; ++I)
		{
			const auto* Face = Cast<UEvoPortraitDisc>(EvoFormer::Find(View, FString::Printf(TEXT("Face%d"), I)));
			Faces += Face && Face->IsVisible() && Face->IsShown();
		}
		if (Blank != Faces) { Why += FString::Printf(TEXT("%d discs without a pictogram, %d portraits; "), Blank, Faces); }
		int32 Discs = 0, Shown = INDEX_NONE;
		for (int32 I = 0; I < View.GetLine()->GetMoments().Num(); ++I)
		{
			FVector2D Centre;
			float Size;
			if (!View.GetLine()->GetDisc(I, Centre, Size)) { continue; }
			++Discs;
			if (View.GetLine()->GetMoments()[I].Id == View.GetLine()->GetChosen()) { Shown = I; }
		}
		if (!View.IsZoomed() && Moments.ContainsByPredicate([&](const FEvoStoryMoment& M) { return M.Id == Story.Id; }) && Shown == INDEX_NONE) { Why += TEXT("the moment told is not on the hills; "); }
		if (const FEvoIntervention* Gesture = Sim.GetChronicle().Interventions.FindByPredicate([&](const FEvoIntervention& G) { return G.EventId == Story.Id; }))
		{
			int32 Sure[3] = { 0, 0, 0 }, Said_[3] = { 0, 0, 0 };
			for (const FEvoFollowUp& F : Gesture->FollowUps) { if (F.Quantity != EEvoTracked::Event || Sim.FindEvent(F.EventId)) { ++Sure[static_cast<int32>(F.Certainty)]; } }
			for (const FEvoStoryCard& Card : Story.Cards) { ++Said_[static_cast<int32>(Card.Certainty)]; }
			// What came out of a consequence adds sure links, never a doubt less.
			if (Said_[0] < Sure[0] || Said_[1] != Sure[1] || Said_[2] != Sure[2]) { Why += FString::Printf(TEXT("%d sure, %d likely, %d by chance instead of %d, %d, %d; "), Said_[0], Said_[1], Said_[2], Sure[0], Sure[1], Sure[2]); }
		}
		// What a gesture did to the air is told, then what the air became: one without the other would say that a drought brings moisture.
		for (const FEvoIntervention& G : Sim.GetChronicle().Interventions)
		{
			FEvoStory One;
			if (!EvoChronicleTell::Read(&Hud, Sim, G.EventId, One)) { Why += TEXT("a gesture is not told; "); continue; }
			// A card hangs from what the gesture did itself, or from the event the simulation says it came out of: never from a mere coincidence.
			for (const FEvoStoryCard& Card : One.Cards)
			{
				const FEvoStoryCard* Parent = One.Cards.IsValidIndex(Card.From) ? &One.Cards[Card.From] : nullptr;
				if (Parent && (Parent->Moment == INDEX_NONE ? Parent->Certainty : Card.Certainty) != EEvoLinkCertainty::Established)
				{
					Why += FString::Printf(TEXT("%s: \"%s\" would come out of \"%s\"; "), *G.Label.ToString(), *Card.Title.ToString(), *Parent->Title.ToString());
				}
			}
			const float Dried = (G.After.Humidity - G.Before.Humidity) / FMath::Max(1, G.After.Cells);
			const UTexture2D* Drop = UEvoUIStyle::Get().FindSign(TEXT("Drop"));
			int32 AtOnce = 0, Later = 0;
			for (const FEvoStoryCard& Card : One.Cards) { if (Drop && Card.Sign == Drop) { ++(Card.Column == 0 && AtOnce == 0 ? AtOnce : Later); } }
			const bool bLater = G.FollowUps.ContainsByPredicate([](const FEvoFollowUp& F) { return F.Quantity == EEvoTracked::Humidity; });
			if (AtOnce + Later != (FMath::Abs(Dried) >= 0.06f ? 1 : 0) + (bLater ? 1 : 0)) { Why += FString::Printf(TEXT("%s moved the moisture by %.2f and %d cards say it; "), *G.Label.ToString(), Dried, AtOnce + Later); }
		}
		for (const FEvoStoryCard& Card : Story.Cards)
		{
			if (Card.Title.IsEmpty() || Card.Tip.IsEmpty()) { Why += TEXT("a card says nothing; "); }
			// Two things that followed do not have the same words.
			for (const FEvoStoryCard& Other : Story.Cards) { if (&Other != &Card && Other.Title.EqualTo(Card.Title) && Other.Line.EqualTo(Card.Line)) { Why += FString::Printf(TEXT("\"%s\" is said twice; "), *Card.Title.ToString()); break; } }
		}
		UE_LOG(LogEvolution, Display, TEXT("  chronicle: %d moments, %d discs, %d layers, %d cards (%d on screen): %s / %s / %s"), Moments.Num(), Discs, View.GetHills().Num(), Story.Cards.Num(), View.GetNumCards(), *Story.Kicker.ToString(), *Story.Title.ToString(), *Story.Facts.ToString());
		FString Cards;
		for (const FEvoStoryCard& Card : Story.Cards) { Cards += FString::Printf(TEXT("[%d%s %s: %s] "), Card.Column, Card.Certainty == EEvoLinkCertainty::Established ? TEXT("") : Card.Certainty == EEvoLinkCertainty::Hypothesis ? TEXT("~") : TEXT("?"), *Card.Title.ToString(), *Card.Line.ToString()); }
		if (!Cards.IsEmpty()) { UE_LOG(LogEvolution, Display, TEXT("  chronicle, what followed: %s"), *Cards); }
	}

	/** Every species has its case, once, the living first; an empty case holds a hint of what has not come; a hero is the best of the whole planet; reading changes nothing. */
	/** All the planets at once: the living of this one, those the others were kept with, each under the name of its planet; the firsts of all of them. */
	static void CheckCollectionOfAll(UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		if (!Hud.GetPages()->Make<UEvoBookWidget>()->IsOpen() || Hud.GetPages()->Make<UEvoBookWidget>()->GetPage() != EEvoBookPage::Collection) { Why = TEXT("the collection is not open"); return; }
		UEvoCollectionViewWidget& View = *Hud.GetPages()->Make<UEvoBookWidget>()->GetCollection();
		UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(&Hud);
		UEvoFaceSubsystem* Faces = UEvoFaceSubsystem::Get(&Hud);
		if (!View.ShowsAll()) { Why = TEXT("it only shows this planet"); return; }
		int32 Expected = 0, Living = 0;
		TSet<FName> Known;
		for (const FEvoSpecies& S : Sim.GetAllSpecies()) { Living += EvoCollectionTell::Alive(&Hud, S) > 0; }
		for (const FEvoFirstRecord& First : Sim.GetChronicle().Firsts) { Known.Add(First.Id); }
		for (const FEvoPlanetEntry* Entry : Planets->GetPlanets())
		{
			if (Entry == Planets->GetCurrent()) { continue; }
			Expected += FMath::Min(5, Entry->GetNewest()->Species);
			if (const TSharedPtr<const FEvoPlanetFace> Face = Faces->GetFace(Entry->Id, Entry->GetNewest()->Number)) { Known.Append(Face->Firsts); }
		}
		if (View.GetElsewhere().Num() != Expected || View.GetSpeciesHere().Num() != Living) { Why += FString::Printf(TEXT("%d and %d cases for %d species elsewhere and %d here; "), View.GetElsewhere().Num(), View.GetSpeciesHere().Num(), Expected, Living); }
		for (int32 I = 0; I < View.GetCases().Num(); ++I)
		{
			const auto* Figure = Cast<UEvoFigure>(EvoFormer::Find(View, FString::Printf(TEXT("CaseFigure%d"), I)));
			if (View.GetCases()[I].First != INDEX_NONE) { continue; }
			if (!Figure || !Figure->IsVisible() || !Figure->IsShown()) { Why += FString::Printf(TEXT("case %d without its animal; "), I); }
			const int32 Far = View.GetCases()[I].Elsewhere;
			if (Far != INDEX_NONE && !Said(View, FString::Printf(TEXT("CaseLine%d"), I)).Contains(View.GetElsewhere()[Far].Place.ToString())) { Why += FString::Printf(TEXT("case %d does not say where it lives; "), I); }
		}
		int32 Seen = 0;
		for (int32 I = 0; I < View.GetFirsts().Num(); ++I) { Seen += View.HasSeen(I); }
		if (Seen != Known.Num()) { Why += FString::Printf(TEXT("%d firsts shown, %d known; "), Seen, Known.Num()); }
		if (View.GetPlanetRows().Num() != Planets->GetPlanets().Num() || Said(View, TEXT("HeroName0")).IsEmpty()) { Why += TEXT("the planets are not all named; "); }
		UE_LOG(LogEvolution, Display, TEXT("  interface everywhere: %d species here, %d elsewhere, %d planets, %d firsts of %d, \"%s\", \"%s\""), Living, Expected, View.GetPlanetRows().Num(), Seen, View.GetFirsts().Num(), *Said(View, TEXT("CaseLine1")), *View.GetSummary().ToString());
	}

	static void CheckCollection(UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		if (!Hud.GetPages()->Make<UEvoBookWidget>()->IsOpen() || Hud.GetPages()->Make<UEvoBookWidget>()->GetPage() != EEvoBookPage::Collection) { Why = TEXT("the collection is not open"); return; }
		UEvoCollectionViewWidget& View = *Hud.GetPages()->Make<UEvoBookWidget>()->GetCollection();
		const uint32 Before = Sim.ComputeStateChecksum();
		Hud.GetPages()->Make<UEvoBookWidget>()->RefreshNow();
		int32 Blank = 0, Signs = 0;
		for (int32 I = 0; I < View.GetCases().Num(); ++I)
		{
			const UEvoCollectionViewWidget::FCase& Case = View.GetCases()[I];
			const auto* Figure = Cast<UEvoFigure>(EvoFormer::Find(View, FString::Printf(TEXT("CaseFigure%d"), I)));
			if (Case.Species != INDEX_NONE) { Blank += !Figure || !Figure->IsShown() || !Figure->IsVisible(); }
			else
			{
				++Signs;
				if (Said(View, FString::Printf(TEXT("CaseHint%d"), I)).IsEmpty() || (Figure && Figure->IsVisible())) { Why += TEXT("an empty case without a hint, or with a body; "); }
			}
		}
		if (Blank) { Why += FString::Printf(TEXT("%d cases without their animal; "), Blank); }

		// Page after page: everyone, once.
		const int32 Kept = View.GetEntry(), Pages = View.GetNumPages();
		TArray<int32> Seen;
		for (int32 P = 0; P < Pages; ++P)
		{
			View.ShowEntry(P);
			Hud.GetPages()->Make<UEvoBookWidget>()->RefreshNow();
			for (const UEvoCollectionViewWidget::FCase& Case : View.GetCases())
			{
				if (Case.Species != INDEX_NONE) { Seen.Add(Case.Species); }
				else if (View.GetFirsts()[Case.First].HasCome()) { Why += TEXT("a hint for what has already come; "); }
			}
		}
		View.ShowEntry(Kept);
		Hud.GetPages()->Make<UEvoBookWidget>()->RefreshNow();
		if (Seen.Num() != Sim.GetAllSpecies().Num() || TSet<int32>(Seen).Num() != Seen.Num()) { Why += FString::Printf(TEXT("%d cases for %d species; "), Seen.Num(), Sim.GetAllSpecies().Num()); }
		for (int32 I = 1; I < Seen.Num(); ++I)
		{
			const FEvoSpecies &A = *Sim.FindSpecies(Seen[I - 1]), &B = *Sim.FindSpecies(Seen[I]);
			const int32 Here = EvoCollectionTell::Alive(&Hud, A), After = EvoCollectionTell::Alive(&Hud, B);
			if (Here < After || (Here == 0 && A.bExtinct && B.bExtinct && A.ExtinctTime < B.ExtinctTime)) { Why += TEXT("the gone before the living, or out of order; "); break; }
		}

		// The firsts are those the chronicle holds.
		int32 Come = 0;
		for (const FEvoFirstSeen& First : View.GetFirsts()) { Come += First.HasCome(); }
		int32 Living = 0;
		for (const FEvoSpecies& S : Sim.GetAllSpecies()) { Living += EvoCollectionTell::Alive(&Hud, S) > 0; }
		const FEvoFirstSeen* Trio = View.GetFirsts().FindByPredicate([](const FEvoFirstSeen& F) { return F.What->Id == FName(TEXT("Trio")); });
		if (Trio && !Trio->HasCome() && Living >= 3 && Sim.GetSimTime() > 10.f) { Why += FString::Printf(TEXT("%d species live here, and three together would still be to come; "), Living); }
		if (Come != Sim.GetChronicle().Firsts.Num()) { Why += FString::Printf(TEXT("%d firsts shown, %d in the chronicle; "), Come, Sim.GetChronicle().Firsts.Num()); }

		// Nobody did better than a hero.
		float Dawn = MAX_flt;
		for (const FEvoSpecies& S : Sim.GetAllSpecies()) { for (const FEvoSpecimenRecord& R : S.Specimens) { if (R.Kind == EEvoSpecimenKind::First && R.CreatureId != INDEX_NONE) { Dawn = FMath::Min(Dawn, R.BirthTime); } } }
		for (const FEvoHero& Hero : View.GetHeroes())
		{
			if (Hero.Name.IsEmpty() || Hero.Line.IsEmpty() || Hero.CreatureId == INDEX_NONE) { Why += TEXT("a hero without a name; "); }
			if (Hero.bAlive != (Sim.FindCreature(Hero.CreatureId) != nullptr)) { Why += TEXT("a hero neither dead nor alive; "); }
			bool bBeaten = false;
			for (const FEvoSpecies& S : Sim.GetAllSpecies())
			{
				for (const FEvoSpecimenRecord& R : S.Specimens)
				{
					if (R.Kind != Hero.Kind || R.CreatureId == INDEX_NONE) { continue; }
					bBeaten |= Hero.Kind == EEvoSpecimenKind::First ? R.CreatureId == Hero.CreatureId && R.BirthTime > Dawn : Hero.Kind != EEvoSpecimenKind::Last && R.Value > Hero.Value + KINDA_SMALL_NUMBER;
				}
			}
			for (const FEvoCreature& C : Sim.GetCreatures())
			{
				bBeaten |= C.bAlive && ((Hero.Kind == EEvoSpecimenKind::Oldest && C.Age > Hero.Value + KINDA_SMALL_NUMBER) || (Hero.Kind == EEvoSpecimenKind::Prolific && C.Offspring > Hero.Value));
			}
			if (bBeaten) { Why += FString::Printf(TEXT("someone did better than %s (%s); "), *Hero.Name.ToString(), *Hero.Line.ToString()); }
		}
		if (Before != Sim.ComputeStateChecksum()) { Why += TEXT("reading changed the world; "); }
		FString Heroes, Cases;
		for (const FEvoHero& Hero : View.GetHeroes()) { Heroes += FString::Printf(TEXT("[%s%s: %s] "), *Hero.Name.ToString(), Hero.bAlive ? TEXT("") : TEXT(" (gone)"), *Hero.Line.ToString()); }
		for (int32 I = 0; I < View.GetCases().Num(); ++I)
		{
			Cases += FString::Printf(TEXT("[%s%s %s] "), *Said(View, FString::Printf(TEXT("CaseName%d"), I)), *Said(View, FString::Printf(TEXT("CaseHint%d"), I)), *Said(View, FString::Printf(TEXT("CaseLine%d"), I)));
		}
		UE_LOG(LogEvolution, Display, TEXT("  collection: %s; page %d of %d, %d cases, %d hints: %s"), *View.GetSummary().ToString(), Kept + 1, Pages, View.GetCases().Num(), Signs, *Cases);
		UE_LOG(LogEvolution, Display, TEXT("  collection, heroes: %s; %s"), *Heroes, *Said(View, TEXT("NextText")));
	}

	static FAutoConsoleCommandWithWorld KeepGameCommand(TEXT("evo.KeepGame"), TEXT("evo.KeepGame: writes the game of now in the records of its planet, as leaving it does"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			UEvoSaveSubsystem* Saves = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
			if (Saves) { Saves->RecordGame(World); }
		}));

	/** The page names the planet as everyone else would, says the numbers of the simulation, compares games of this very planet; reading changes nothing. */
	static void CheckPlanet(UEvoSimulation& Sim, UEvoHUDWidget& Hud, FString& Why)
	{
		if (!Hud.GetPages()->Make<UEvoBookWidget>()->ShowsPlanet()) { Why = TEXT("the page of the planet is not open"); return; }
		const UEvoPlanetViewWidget& View = *Hud.GetPages()->Make<UEvoBookWidget>()->GetPlanetView();
		const uint32 Before = Sim.ComputeStateChecksum();
		if (UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(&Hud)) { Census->Recount(); }
		Hud.GetPages()->Make<UEvoBookWidget>()->RefreshNow();
		const FString Name = Said(View, TEXT("NameText"));
		if (Name.IsEmpty() || Name != EvoNames::OfPlanet(Sim.GetSeed(), Sim.GetSetup().World, Sim.GetSetup().GetPrint()).ToString()) { Why += FString::Printf(TEXT("the planet is called \"%s\"; "), *Name); }
		if (Said(View, TEXT("Count1")) != FText::AsNumber(Sim.GetLivingSpeciesCount(1)).ToString() || Said(View, TEXT("Count2")) != FText::AsNumber(Sim.GetTotalPopulation()).ToString())
		{
			Why += FString::Printf(TEXT("%s species and %s animals instead of %d and %d; "), *Said(View, TEXT("Count1")), *Said(View, TEXT("Count2")), Sim.GetLivingSpeciesCount(1), Sim.GetTotalPopulation());
		}

		// The goals of the level, all of them, in their order; one under way, or missed if the challenge is lost.
		const UEvoObjectiveSubsystem* Objectives = UEvoObjectiveSubsystem::Get(&Hud);
		const UEvoLevelDefinition* Level = Sim.GetLevel();
		int32 Reached = 0, Now = 0, Missed = 0, Asked = 0;
		for (const FEvoGoalLine& Goal : View.GetGoals())
		{
			Reached += Goal.State == EEvoGoalState::Reached;
			Now += Goal.State == EEvoGoalState::Now;
			Missed += Goal.State == EEvoGoalState::Missed;
			if (Goal.State == EEvoGoalState::Bonus) { continue; }
			if (!Level->Objectives.IsValidIndex(Asked) || !Goal.Title.EqualTo(Level->Objectives[Asked]->Description)) { Why += TEXT("a goal out of its place; "); }
			++Asked;
		}
		const bool bLost = Sim.GetSetup().Outcome == EEvoGameOutcome::Lost;
		if (Asked != Level->Objectives.Num() || Reached != Objectives->GetCurrentObjectiveIndex() || Now + Missed != (Objectives->IsLevelComplete() ? 0 : 1) || (Missed > 0) != bLost)
		{
			Why += FString::Printf(TEXT("%d goals out of %d, %d reached, %d under way, %d missed; "), Asked, Level->Objectives.Num(), Reached, Now, Missed);
		}
		if ((Sim.GetSetup().Outcome != EEvoGameOutcome::Running) != !Said(View, TEXT("OutcomeTitle")).IsEmpty()) { Why += TEXT("the outcome is not told; "); }

		// This game first, then others that started exactly the same.
		TSet<int64> Seen;
		for (int32 I = 0; I < View.GetGames().Num(); ++I)
		{
			const FEvoGameLine& Game = View.GetGames()[I];
			bool bKnown = false;
			Seen.Add(Game.Record.GameId, &bKnown);
			if (Game.bNow != (I == 0) || bKnown || !Game.Record.SameStart(View.GetGames()[0].Record) || Game.Share > 1.f || Game.Name.IsEmpty() || Game.Line.IsEmpty()) { Why += TEXT("a game that is not of this planet, or said twice; "); }
		}
		int32 Signs = 0;
		for (int32 I = 0; I < UEvoPlanetViewWidget::MaxSigns; ++I) { const UWidget* Box = EvoFormer::Find(View, FString::Printf(TEXT("PathBox%d"), I)); Signs += Box && Box->IsVisible(); }
		if (Signs != FMath::Min(View.GetGames()[FMath::Max(View.GetEntry(), 0)].Record.Choices.Num(), UEvoPlanetViewWidget::MaxSigns)) { Why += FString::Printf(TEXT("%d signs on the path; "), Signs); }
		if (Before != Sim.ComputeStateChecksum()) { Why += TEXT("reading changed the world; "); }
		FString Told;
		for (const FEvoGoalLine& Goal : View.GetGoals()) { Told += FString::Printf(TEXT("[%d %s: %s] "), int32(Goal.State), *Goal.Title.ToString(), *Goal.Line.ToString()); }
		UE_LOG(LogEvolution, Display, TEXT("  planet: %s, %s %s, %s %s, %s %s; %s"), *Name, *Said(View, TEXT("Count0")), *Said(View, TEXT("Word0")), *Said(View, TEXT("Count1")), *Said(View, TEXT("Word1")), *Said(View, TEXT("Count2")), *Said(View, TEXT("Word2")), *Told);
		Told.Reset();
		for (const FEvoGameLine& Game : View.GetGames()) { Told += FString::Printf(TEXT("[%s: %s, %.2f] "), *Game.Name.ToString(), *Game.Line.ToString(), Game.Share); }
		for (int32 I = 0; I < UEvoPlanetViewWidget::MaxNumbers; ++I) { Told += Said(View, FString::Printf(TEXT("Number%d"), I)) + TEXT(" | "); }
		UE_LOG(LogEvolution, Display, TEXT("  planet, games: %s%d signs; %s"), *Told, Signs, *Said(View, TEXT("AnswerText")));
	}

	/** Twenty thousand planets: a name each, short, never a real word, the same every time. */
	static void CheckNames(FString& Why)
	{
		TSet<FString> Different;
		for (int32 Seed = 1; Seed <= 20000; ++Seed)
		{
			const FString Name = EvoNames::OfPlanet(Seed).ToString();
			Different.Add(Name);
			const FString Low = Name.ToLower();
			bool bPlain = Name.Len() >= 5 && Name.Len() <= 10;
			for (const TCHAR* Word : { TEXT("urine"), TEXT("marine"), TEXT("sardine"), TEXT("aurore"), TEXT("argile"), TEXT("isère"), TEXT("elelle"), TEXT("omgaine") }) { bPlain &= Low != Word; }
			if (!bPlain || Name != EvoNames::OfPlanet(Seed).ToString()) { Why = FString::Printf(TEXT("%d is called %s"), Seed, *Name); return; }
		}
		if (Different.Num() < 2500) { Why = FString::Printf(TEXT("only %d names"), Different.Num()); return; }
		int32 Same = 0;
		for (int32 Seed = 1; Seed <= 200; ++Seed) { Same += EvoNames::OfPlanet(Seed, TEXT("Islands")).EqualTo(EvoNames::OfPlanet(Seed)) || EvoNames::OfPlanet(Seed, NAME_None, 12345).EqualTo(EvoNames::OfPlanet(Seed)); }
		if (Same > 5) { Why = FString::Printf(TEXT("%d worlds out of 200 have the name of another"), Same); }
		UE_LOG(LogEvolution, Display, TEXT("  planets: %d names; 64352 %s, 1000 %s, 8919 %s"), Different.Num(), *EvoNames::OfPlanet(64352).ToString(), *EvoNames::OfPlanet(1000).ToString(), *EvoNames::OfPlanet(8919).ToString());
	}

	/** keep: where the camera is. far: it shows the whole planet. back: it is where it was, with the animal it followed. */
	static void CheckWhole(const FString& What, const UEvoHUDWidget& Hud, FString& Why)
	{
		static AEvoOrbitCameraPawn::FPlace Kept;
		const auto* Player = Cast<AEvoPlayerController>(Hud.GetOwningPlayer());
		const AEvoOrbitCameraPawn* Camera = Player ? Player->GetCameraPawn() : nullptr;
		if (!Camera) { Why = TEXT("no camera"); return; }
		const AEvoOrbitCameraPawn::FPlace Here = Camera->GetPlace();
		if (What == TEXT("keep")) { Kept = Here; return; }
		if (What == TEXT("far")) { if (FMath::Abs(Here.Altitude - Hud.GetPages()->Make<UEvoBookWidget>()->GetPlanetView()->WholeAltitude) > 0.1f) { Why = FString::Printf(TEXT("the camera is at %.2f"), Here.Altitude); } return; }
		const float Turned = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(Here.Orientation.GetAxisX() | Kept.Orientation.GetAxisX()), -1.f, 1.f)));
		if (Here.Followed != Kept.Followed || FMath::Abs(Here.TargetAltitude - Kept.TargetAltitude) > 0.02f * Kept.TargetAltitude || (Kept.Followed == INDEX_NONE && Turned > 3.f))
		{
			Why = FString::Printf(TEXT("back at altitude %.3f instead of %.3f, %.1f degrees away, following %d instead of %d"), Here.TargetAltitude, Kept.TargetAltitude, Turned, Here.Followed, Kept.Followed);
		}
	}

	/** While nothing moves, a page does not take its pictures again and again. */
	static void CheckPictures(const FString& What, const UEvoHUDWidget& Hud, FString& Why)
	{
		static int32 Taken = 0;
		const UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(&Hud);
		if (!Portraits) { Why = TEXT("no photographer"); return; }
		if (What != TEXT("same")) { Taken = Portraits->GetPicturesTaken(); return; }
		if (Portraits->GetPicturesTaken() != Taken) { Why = FString::Printf(TEXT("%d pictures taken again"), Portraits->GetPicturesTaken() - Taken); }
		UE_LOG(LogEvolution, Display, TEXT("  pictures: %d taken, %.0f MB, longest for a case %.1f ms"), Portraits->GetPicturesTaken(), Portraits->GetMemoryMb(), Portraits->GetLongestPictureMs(EEvoPicture::Case));
	}

	static bool Run(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0];
		UEvoSimulation* Sim = UEvoSimulation::Get(&Hud);
		if (!Sim || !Sim->HasWorld() || !Sim->GetResearchTree()) { return false; }
		if (Mode == TEXT("ideas")) { CheckIdeas(*Sim, Hud, Why); }
		else if (Mode == TEXT("opened")) { CheckOpened(*Sim, Hud, Why); }
		else if (Mode == TEXT("asked")) { CheckAsked(*Sim, Hud, Why); }
		else if (Mode == TEXT("history")) { CheckChronicle(*Sim, Hud, Why); }
		else if (Mode == TEXT("collection")) { CheckCollection(*Sim, Hud, Why); }
		else if (Mode == TEXT("everywhere")) { CheckCollectionOfAll(*Sim, Hud, Why); }
		else if (Mode == TEXT("planet")) { CheckPlanet(*Sim, Hud, Why); }
		else if (Mode == TEXT("planetnames")) { CheckNames(Why); }
		else if (Mode == TEXT("whole")) { CheckWhole(Args.IsValidIndex(1) ? Args[1] : FString(), Hud, Why); }
		else if (Mode == TEXT("answered")) { if (!Hud.GetPages()->Make<UEvoBookWidget>()->ShowsPlanet() || Hud.GetPages()->Make<UEvoBookWidget>()->GetPlanetView()->GetAnswer().IsEmpty()) { Why = TEXT("no answer"); } }
		else if (Mode == TEXT("pictures")) { CheckPictures(Args.IsValidIndex(1) ? Args[1] : FString(), Hud, Why); }
		else if (Mode == TEXT("book"))
		{
			const FString Tab = Args.IsValidIndex(1) ? Args[1] : FString();
			const TCHAR* const Names[] = { TEXT("research"), TEXT("chronicle"), TEXT("collection"), TEXT("planet") };
			if (!Hud.GetPages()->Make<UEvoBookWidget>()->IsOpen()) { Why = TEXT("the book is closed"); }
			else if (!Tab.IsEmpty() && Tab != Names[static_cast<int32>(Hud.GetPages()->Make<UEvoBookWidget>()->GetPage())]) { Why = FString::Printf(TEXT("it is open at %s"), Names[static_cast<int32>(Hud.GetPages()->Make<UEvoBookWidget>()->GetPage())]); }
		}
		else { return false; }
		return true;
	}
}

bool EvoPageTests::RunBook(const TArray<FString>& Args, UEvoHUDWidget& Hud, FString& Why) { return EvoBookTests::Run(Args, Hud, Why); }
#endif
