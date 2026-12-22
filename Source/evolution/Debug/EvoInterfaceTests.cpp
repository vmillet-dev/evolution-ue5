// Evolution — checks of the interface refresh (Docs/INTERFACE.md): keys pressed as the player would, the pause that freezes
// everything, worlds kept before leaving them, announcements, research tree, census. Test worlds and test slots only (interface.txt).

#include "Debug/EvoInterfaceTests.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoMainMenuWidget.h"
#include "Components/BackgroundBlur.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Containers/Ticker.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Paths.h"
#include "InputKeyEventArgs.h"
#include "UObject/UObjectIterator.h"

#if !UE_BUILD_SHIPPING
namespace EvoInterfaceTests
{
	/** What the player sees and holds at a moment. Escape must keep all of it still. */
	struct FState
	{
		int64 Step = 0;
		float SimTime = 0.f;
		double WorldTime = 0.;
		EEvoTimeSpeed Speed = EEvoTimeSpeed::Paused;
		int32 Tool = INDEX_NONE, Map = 0, Undo = 0, Followed = INDEX_NONE;
		FVector Camera = FVector::ZeroVector;
		FRotator View = FRotator::ZeroRotator;
		float Altitude = 0.f;
		int32 Pictures = 0;
	};
	static FState Recorded;
	/** Cell a click on the small planet asked for. */
	static int32 Destination = INDEX_NONE;

	static FState Read(const AEvoPlayerController& Player)
	{
		FState Out;
		if (const auto* Sim = UEvoSimulationSubsystem::Get(&Player))
		{
			Out.Step = Sim->GetStepCount();
			Out.SimTime = Sim->GetSimTime();
			Out.Speed = Sim->GetTimeSpeed();
		}
		if (const auto* Portraits = UEvoPortraitSubsystem::Get(&Player)) { Out.Pictures = Portraits->GetPicturesTaken(); }
		if (const auto* Powers = UEvoPowerSubsystem::Get(&Player)) { Out.Undo = Powers->GetUndoCount(); }
		Out.WorldTime = Player.GetWorld()->GetTimeSeconds();
		Out.Tool = Player.GetSelectedPowerIndex();
		Out.Map = Player.GetHeatmap();
		Out.Followed = Player.GetFollowedCreature();
		if (const auto* Camera = Cast<AEvoOrbitCameraPawn>(Player.GetPawn()))
		{
			Out.Camera = Camera->GetActorLocation();
			Out.View = Camera->GetActorRotation();
			Out.Altitude = Camera->GetAltitudeRatio();
		}
		return Out;
	}

	/** Lists what differs (empty: nothing moved). */
	static FString Compare(const FState& A, const FState& B)
	{
		TArray<FString> Out;
		if (A.Step != B.Step) { Out.Add(FString::Printf(TEXT("steps %lld > %lld"), A.Step, B.Step)); }
		if (A.WorldTime != B.WorldTime) { Out.Add(FString::Printf(TEXT("clock of the world %.3f > %.3f"), A.WorldTime, B.WorldTime)); }
		if (A.Speed != B.Speed) { Out.Add(FString::Printf(TEXT("speed %d > %d"), static_cast<int32>(A.Speed), static_cast<int32>(B.Speed))); }
		if (A.Tool != B.Tool) { Out.Add(FString::Printf(TEXT("tool %d > %d"), A.Tool, B.Tool)); }
		if (A.Map != B.Map) { Out.Add(FString::Printf(TEXT("map %d > %d"), A.Map, B.Map)); }
		if (A.Undo != B.Undo) { Out.Add(FString::Printf(TEXT("undo %d > %d"), A.Undo, B.Undo)); }
		if (A.Followed != B.Followed) { Out.Add(FString::Printf(TEXT("followed %d > %d"), A.Followed, B.Followed)); }
		if (!A.Camera.Equals(B.Camera, 0.01) || !A.View.Equals(B.View, 0.001)) { Out.Add(FString::Printf(TEXT("camera moved by %.1f"), FVector::Dist(A.Camera, B.Camera))); }
		return FString::Join(Out, TEXT(", "));
	}

	static const UWidget* FindIn(const UEvoHUDWidget& Hud, const TCHAR* Panel, const TCHAR* Name)
	{
		const auto* Parent = Cast<UUserWidget>(const_cast<UEvoHUDWidget&>(Hud).GetWidgetFromName(Panel));
		return Parent ? const_cast<UUserWidget*>(Parent)->GetWidgetFromName(Name) : nullptr;
	}

	/** A widget on screen by its name, in any user widget or in one class (the menus stand outside the HUD). */
	static UWidget* FindOnScreen(const UWorld* World, const FString& Name, const UClass* In = UUserWidget::StaticClass())
	{
		for (TObjectIterator<UUserWidget> It; It; ++It)
		{
			if (It->GetWorld() != World || It->IsTemplate() || !It->IsA(In) || !It->GetCachedWidget().IsValid()) { continue; }
			UWidget* Found = It->GetWidgetFromName(*Name);
			if (Found && Found->GetCachedWidget().IsValid()) { return Found; }
		}
		return nullptr;
	}

	static FString TextOf(const UWidget* Widget)
	{
		const auto* Text = Cast<UTextBlock>(Widget);
		return Text ? Text->GetText().ToString() : FString();
	}

	bool Run(const TArray<FString>& Args, UEvoHUDWidget& Hud, bool& bPassed)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0];
		auto* Player = Cast<AEvoPlayerController>(Hud.GetOwningPlayer());
		auto* Sim = UEvoSimulationSubsystem::Get(&Hud);
		if (!Player || !Sim) { return false; }
		FString Why;
		if (Mode == TEXT("frozen"))
		{
			// Menu open: whatever was pressed since the last evo.UIState, nothing moved.
			Why = Player->IsPauseMenuOpen() ? Compare(Recorded, Read(*Player)) : FString(TEXT("the menu is closed"));
		}
		else if (Mode == TEXT("answers"))
		{
			// Control: menu closed, the same keys do act (second argument: on what, as written by Compare).
			const FString Moved = Compare(Recorded, Read(*Player)), Part = Args.IsValidIndex(1) ? Args[1] : TEXT("");
			if (Player->IsPauseMenuOpen()) { Why = TEXT("the menu is still open"); }
			else if (Moved.IsEmpty() || !Moved.Contains(Part)) { Why = FString::Printf(TEXT("no answer on %s, only: %s"), *Part, *Moved); }
		}
		else if (Mode == TEXT("running"))
		{
			// A restart or another world: the pause of the engine did not stay behind.
			Why = Player->IsPauseMenuOpen() ? TEXT("the menu is still open") : Hud.GetWorld()->IsPaused() ? TEXT("the world is still paused") : TEXT("");
		}
		else if (Mode == TEXT("speed"))
		{
			Why = Sim->GetTimeSpeed() == Recorded.Speed ? TEXT("") : TEXT("another speed after the menu");
		}
		else if (Mode == TEXT("sametime"))
		{
			// After leaving then coming back: the same minute, a few seconds later at most.
			const float Gap = Sim->GetSimTime() - Recorded.SimTime;
			Why = Gap >= -0.2f && Gap < 20.f ? FString() : FString::Printf(TEXT("%.1f s instead of %.1f s"), Sim->GetSimTime(), Recorded.SimTime);
		}
		else if (Mode == TEXT("portraits"))
		{
			// Every living species has its picture, all of them different. Asked at each refresh by the interface: run it with portraits on screen.
			auto* Portraits = UEvoPortraitSubsystem::Get(&Hud);
			TSet<const UTexture*> Seen;
			int32 Living = 0;
			for (const FEvoSpecies& S : Sim->GetAllSpecies())
			{
				if (S.bExtinct || !Sim->GetCreatures().ContainsByPredicate([&S](const FEvoCreature& C) { return C.SpeciesId == S.Id; })) { continue; }
				++Living;
				const UTexture* Picture = Portraits->GetSpeciesPortrait(S.Id);
				if (!Picture) { Why += FString::Printf(TEXT("species %d has no picture; "), S.Id); }
				else if (Seen.Contains(Picture)) { Why += FString::Printf(TEXT("species %d shows the picture of another; "), S.Id); }
				Seen.Add(Picture);
			}
			if (Living == 0) { Why = TEXT("nothing lives"); }
		}
		else if (Mode == TEXT("animal"))
		{
			// The picture of one animal, asked for by the last evo.UIState.
			auto* Portraits = UEvoPortraitSubsystem::Get(&Hud);
			if (Sim->GetCreatures().IsEmpty() || !Portraits->GetCreaturePortrait(Sim->GetCreatures()[0].Id)) { Why = TEXT("no picture of this animal yet"); }
		}
		else if (Mode == TEXT("kept") || Mode == TEXT("retaken"))
		{
			// Nothing changed: no picture taken since the last evo.UIState. A species changed: some were.
			const int32 Taken = UEvoPortraitSubsystem::Get(&Hud)->GetPicturesTaken() - Recorded.Pictures;
			if ((Taken > 0) != (Mode == TEXT("retaken"))) { Why = FString::Printf(TEXT("%d pictures taken since"), Taken); }
		}
		else if (Mode == TEXT("globe"))
		{
			// The small planet: each cell of the side shown is where a click finds it again, and the herds are where their animals are. Then clicks one.
			UEvoMiniPlanetWidget* Globe = nullptr;
			for (TObjectIterator<UEvoMiniPlanetWidget> It; It; ++It) { if (It->GetWorld() == Hud.GetWorld() && !It->IsTemplate() && It->GetCachedWidget().IsValid() && It->IsVisible() && It->IsReady()) { Globe = *It; } }
			const FEvoHexGrid& Grid = Sim->GetGrid();
			int32 Tested = 0, Missed = 0, Herds = 0, Lost = 0;
			for (int32 Cell = 0; Globe && Cell < Grid.Num(); Cell += 13)
			{
				bool bFront = false;
				const FVector2D Point = Globe->Project(Grid.GetCellCenter(Cell), bFront);
				FVector3f Back;
				// Near the rim a pixel covers several cells.
				if (!bFront || !Globe->Unproject(Point, Back) || FVector2D::Distance(Point, FVector2D(109.)) > 85.) { continue; }
				++Tested;
				Missed += Grid.FindNearestCell(Back) != Cell;
				if (Destination == INDEX_NONE || FVector2D::Distance(Point, FVector2D(150., 70.)) < FVector2D::Distance(Globe->Project(Grid.GetCellCenter(Destination), bFront), FVector2D(150., 70.))) { Destination = Cell; }
			}
			for (const TPair<int32, TArray<FEvoHerd>>& Item : UEvoHerdSubsystem::Get(&Hud)->GetAll())
			{
				for (const FEvoHerd& Herd : Item.Value)
				{
					++Herds;
					Lost += !Sim->GetCreatures().ContainsByPredicate([&](const FEvoCreature& C) { return C.SpeciesId == Herd.SpeciesId && (Grid.GetCellCenter(C.Cell) | Grid.GetCellCenter(Herd.Cell)) > FMath::Cos(3.f * Grid.GetMeanCellAngle()); });
				}
			}
			UE_LOG(LogEvolution, Display, TEXT("  interface globe: %d cells tried, %d missed; %d herds, %d without animals"), Tested, Missed, Herds, Lost);
			if (!Globe) { Why = TEXT("no small planet on screen"); }
			else if (Tested < 40 || Missed > 0) { Why = TEXT("clicks miss their cell"); }
			else if (Herds == 0 || Lost > 0) { Why = TEXT("herds are not where the animals are"); }
			else
			{
				bool bFront = false;
				const FGeometry& Place = Globe->GetCachedGeometry();
				const FVector2D At = Place.LocalToAbsolute(Globe->Project(Grid.GetCellCenter(Destination), bFront));
				Destination = Globe->GetCellAt(Globe->Project(Grid.GetCellCenter(Destination), bFront));
				const TSet<FKey> Held = { EKeys::LeftMouseButton };
				if (!Globe->GetCachedWidget()->OnMouseButtonDown(Place, FPointerEvent(0, At, At, Held, EKeys::LeftMouseButton, 0, FModifierKeysState())).IsEventHandled()) { Why = TEXT("the click was not taken"); }
			}
		}
		else if (Mode == TEXT("there"))
		{
			// After the click on the small planet: the cell stands in the middle of the screen, met by the ray that goes through it.
			const auto* Planet = Player->GetPlanet();
			const APlayerCameraManager* View = Player->PlayerCameraManager;
			int32 Cell = INDEX_NONE;
			FVector Hit = FVector::ZeroVector;
			const bool bHit = Planet->TraceCell(View->GetCameraLocation(), View->GetCameraRotation().Vector(), Cell, Hit);
			const double Away = !bHit ? 180. : FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((Hit - Planet->GetPlanetCenter()).GetSafeNormal() | FVector(Sim->GetGrid().GetCellCenter(FMath::Max(Destination, 0))), -1., 1.)));
			if (Destination == INDEX_NONE || Away > 3.) { Why = FString::Printf(TEXT("%.1f degrees away from cell %d"), Away, Destination); }
			Destination = INDEX_NONE;
		}
		else if (Mode == TEXT("restarted"))
		{
			Why = Sim->GetSimTime() < 10.f && Recorded.SimTime > 20.f ? FString() : FString::Printf(TEXT("%.1f s after a restart from %.1f s"), Sim->GetSimTime(), Recorded.SimTime);
		}
		else if (Mode == TEXT("refused"))
		{
			// The save could not be written: still here, same world, and the menu says why.
			const FString Said = TextOf(FindOnScreen(Hud.GetWorld(), TEXT("StatusText"), UEvoPauseMenuWidget::StaticClass()));
			if (!Player->IsPauseMenuOpen()) { Why = TEXT("the menu was left"); }
			else if (!Compare(Recorded, Read(*Player)).IsEmpty()) { Why = TEXT("the world changed"); }
			else if (Said.IsEmpty()) { Why = TEXT("nothing is said"); }
			UE_LOG(LogEvolution, Display, TEXT("  interface refused: \"%s\""), *Said);
		}
		else if (Mode == TEXT("banner"))
		{
			// An announcement passes in front of every dialog, also when it comes while one is open.
			const auto* Banner = Hud.GetWidgetFromName(TEXT("Banner"));
			const auto* Slot = Banner ? Cast<UCanvasPanelSlot>(Banner->Slot) : nullptr;
			if (!Slot || !Banner->IsVisible() || Banner->GetRenderOpacity() <= 0.f) { Why = TEXT("no banner on screen"); }
			else
			{
				const UPanelWidget* Canvas = Banner->GetParent();
				for (const TCHAR* Name : { TEXT("Lineage"), TEXT("ComparisonPanel"), TEXT("Book") })
				{
					const auto* Dialog = Hud.GetWidgetFromName(Name);
					const auto* Other = Dialog ? Cast<UCanvasPanelSlot>(Dialog->Slot) : nullptr;
					if (!Other) { continue; }
					const bool bInFront = Slot->GetZOrder() > Other->GetZOrder() || (Slot->GetZOrder() == Other->GetZOrder() && Canvas->GetChildIndex(Banner) > Canvas->GetChildIndex(Dialog));
					if (!bInFront) { Why += FString::Printf(TEXT("behind %s; "), Name); }
				}
			}
		}
		else if (Mode == TEXT("titles"))
		{
			// What is announced follows what happened: one title per kind of event, never the danger of a lineage for something else.
			const FString Endangered = [&Sim] { FEvoEvent E; E.Type = EEvoEventType::PopulationCrash; E.Importance = EEvoEventImportance::Major; return UEvoJournalSubsystem::GetEventTitle(*Sim, E).ToString(); }();
			TMap<FString, EEvoEventType> Seen;
			for (const EEvoEventType Type : { EEvoEventType::Speciation, EEvoEventType::Extinction, EEvoEventType::ClimateShift, EEvoEventType::Outbreak, EEvoEventType::Migration, EEvoEventType::Colonization,
				EEvoEventType::PressureShift, EEvoEventType::NewFood, EEvoEventType::PopulationBoom, EEvoEventType::ResearchMilestone, EEvoEventType::ResearchNode, EEvoEventType::Era })
			{
				FEvoEvent Event;
				Event.Type = Type;
				Event.Importance = EEvoEventImportance::Major;
				const FString Title = UEvoJournalSubsystem::GetEventTitle(*Sim, Event).ToString();
				if (Title == Endangered || Title.IsEmpty() || Seen.Contains(Title)) { Why += FString::Printf(TEXT("event %d is announced \"%s\"; "), static_cast<int32>(Type), *Title); }
				Seen.Add(Title, Type);
			}
			// The last extinction and the others do not read the same. Run this check on a dead planet, then on a living one.
			FEvoEvent Last;
			Last.Type = EEvoEventType::Extinction;
			const FString Title = UEvoJournalSubsystem::GetEventTitle(*Sim, Last).ToString();
			const bool bSilence = Title == NSLOCTEXT("EvoJournal", "TitleSilence", "Nothing lives on the planet any more").ToString();
			if (bSilence != (Sim->GetTotalPopulation() == 0)) { Why += FString::Printf(TEXT("%d animals and an extinction reads \"%s\""), Sim->GetTotalPopulation(), *Title); }
			// What the journal really wrote.
			if (const auto* Journal = UEvoJournalSubsystem::Get(&Hud))
			{
				for (const FEvoJournalEntry& Entry : Journal->GetEntries())
				{
					if (Entry.bMajor) { UE_LOG(LogEvolution, Display, TEXT("  announced: \"%s\" / %s"), *UEvoJournalSubsystem::GetEntryTitle(Entry).ToString(), *Entry.Message.ToString()); }
				}
			}
		}
		else if (Mode == TEXT("tree"))
		{
			// Every node can be brought whole into the frame, and the one that stood outside it can be chosen from the page.
			UEvoBookWidget* Book = Hud.GetBook();
			const UEvoResearchTree* Tree = Sim->GetResearchTree();
			if (!Tree || !Sim->IsResearchActive() || !Book->IsOpen() || Book->GetPage() != EEvoBookPage::Research) { Why = TEXT("open the research page of a game played with the tree"); }
			else
			{
				int32 Outside = 0;
				for (int32 I = 0; I < Tree->Nodes.Num(); ++I) { Outside += !Book->IsNodeInFrame(I); }
				for (int32 I = 0; I < Tree->Nodes.Num(); ++I)
				{
					Book->RevealNode(I);
					if (!Book->IsNodeInFrame(I)) { Why += Tree->Nodes[I].Id.ToString() + TEXT(" stays out of the frame; "); }
				}
				// The nodes it needs first, each one chosen as the player does: a click on the node, then on its button.
				TArray<FName> Path = { TEXT("Limbs") };
				for (int32 I = 0; I < Path.Num(); ++I) { for (const FName Needed : Tree->FindNode(Path[I])->Requires) { Path.AddUnique(Needed); } }
				Sim->DevGrantChoices(Path.Num());
				// Some nodes wait for animals that carry a trait.
				for (const FName Id : Path)
				{
					for (const FEvoTraitRequirement& Need : Tree->FindNode(Id)->Traits)
					{
						const int32 Gene = Sim->GetGenomeConfig()->FindGene(Need.Trait);
						for (int32 I = 0; Gene != INDEX_NONE && I < FMath::Min(Need.Individuals, Sim->GetCreatures().Num()); ++I)
						{
							FEvoGenome Genome = Sim->GetCreatures()[I].Genome;
							Genome.Genes[Gene] = FMath::Max(Genome.Genes[Gene], Need.Minimum + 0.05f);
							Sim->DevSetGenome(Sim->GetCreatures()[I].Id, Genome);
						}
					}
				}
				for (int32 I = Path.Num() - 1; I >= 0; --I)
				{
					const int32 Node = Tree->Nodes.IndexOfByPredicate([&](const FEvoResearchNode& N) { return N.Id == Path[I]; });
					if (Sim->GetResearch().Nodes.Contains(Path[I])) { continue; }
					if (Book->GetSubject() != Node) { Book->HandleEntry(Node); }
					if (!Book->IsNodeInFrame(Node)) { Why += Path[I].ToString() + TEXT(" is chosen out of the frame; "); }
					Book->HandleAction(0);
					if (!Sim->GetResearch().Nodes.Contains(Path[I])) { Why += Path[I].ToString() + TEXT(" was not chosen; "); }
				}
				UE_LOG(LogEvolution, Display, TEXT("  interface tree: %d of %d nodes out of the frame at first, path of %d nodes to Limbs"), Outside, Tree->Nodes.Num(), Path.Num());
			}
		}
		else if (Mode == TEXT("inspector"))
		{
			// Animals live: the inspector shows one of their species, whatever was looked at before the restart.
			FEvoSpecies Shown;
			if (Sim->GetTotalPopulation() == 0) { Why = TEXT("no animal to look at"); }
			else if (!Sim->GetSpecies(Player->GetInspectedSpecies(), Shown)) { Why = FString::Printf(TEXT("species %d does not exist here"), Player->GetInspectedSpecies()); }
			else if (TextOf(FindIn(Hud, TEXT("Inspector"), TEXT("SpeciesName"))).IsEmpty()) { Why = TEXT("the inspector is empty: ") + TextOf(FindIn(Hud, TEXT("Inspector"), TEXT("PopulationText"))); }
		}
		else if (Mode == TEXT("objective"))
		{
			// One species: the goal and the census give the same number.
			const FString Goal = TextOf(FindIn(Hud, TEXT("ObjectivePanel"), TEXT("ProgressText")));
			const FString Count = TextOf(Hud.GetWidgetFromName(TEXT("IndividualCount")));
			int32 Species = 0;
			for (const FEvoSpecies& S : Sim->GetAllSpecies()) { Species += S.bExtinct ? 0 : 1; }
			if (Species != 1) { Why = TEXT("needs a single species"); }
			else if (Count.IsEmpty() || !Goal.StartsWith(Count + TEXT(" "))) { Why = FString::Printf(TEXT("goal \"%s\", census \"%s\""), *Goal, *Count); }
		}
		else if (Mode == TEXT("dead"))
		{
			// Nothing lives any more: the census does not call it stable.
			const FString Trend = TextOf(Hud.GetWidgetFromName(TEXT("IndividualTrend")));
			if (Sim->GetTotalPopulation() != 0) { Why = TEXT("something still lives"); }
			else if (Trend.IsEmpty() || Trend == NSLOCTEXT("EvoUI", "Unchanged", "Stable").ToString()) { Why = FString::Printf(TEXT("the census says \"%s\""), *Trend); }
		}
		else { return false; }
		bPassed = Why.IsEmpty();
		if (!bPassed) { UE_LOG(LogEvolution, Warning, TEXT("  interface %s: %s"), *Mode, *Why); }
		return true;
	}

	// ------------------------------------------------------------------------------------------------ Commands

	static AEvoPlayerController* PlayerOf(UWorld* World) { return World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr; }

	static FAutoConsoleCommandWithWorldAndArgs StateCommand(TEXT("evo.UIState"), TEXT("evo.UIState: remembers what evo.CheckUI frozen | answers | speed | sametime compare with"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (const auto* Player = PlayerOf(World)) { Recorded = Read(*Player); }
			// The picture of an animal takes a few frames: asked for now, looked at by evo.CheckUI animal.
			auto* Portraits = UEvoPortraitSubsystem::Get(World);
			const auto* Sim = UEvoSimulationSubsystem::Get(World);
			if (Portraits && Sim && !Sim->GetCreatures().IsEmpty()) { Portraits->GetCreaturePortrait(Sim->GetCreatures()[0].Id); }
		}));

	/** Keys and mouse as the viewport sends them, held for a few frames. */
	static FAutoConsoleCommandWithWorldAndArgs PressCommand(TEXT("evo.Press"), TEXT("evo.Press <key> [held key]: presses a key as the player would (evo.Press Z LeftControl, evo.Press MouseWheelAxis, evo.Press MouseX RightMouseButton)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
			const FKey Key = Args.IsEmpty() ? EKeys::Invalid : FKey(*Args[0]), With = Args.IsValidIndex(1) ? FKey(*Args[1]) : EKeys::Invalid;
			if (!Player || !Key.IsValid()) { UE_LOG(LogEvolution, Error, TEXT("evo.Press: unknown key")); return; }
			const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
			TWeakObjectPtr<APlayerController> Target = Player;
			auto Send = [Target, Device](const FKey& K, EInputEvent Event)
			{
				if (!Target.IsValid()) { return; }
				if (K.IsAnalog()) { if (Event != IE_Released) { Target->InputKey(FInputKeyEventArgs(nullptr, Device, K, K == EKeys::MouseWheelAxis ? 1.f : 25.f, 0.016f, 1, 0)); } }
				else { Target->InputKey(FInputKeyEventArgs(nullptr, Device, K, Event, 0)); }
			};
			if (With.IsValid()) { Send(With, IE_Pressed); }
			// The held key first, the key on the next frame, both let go a few frames later.
			TSharedRef<int32> Frame = MakeShared<int32>(0);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Send, Key, With, Frame](float)
			{
				const int32 Now = (*Frame)++;
				if (Now == 0 || (Key.IsAnalog() && Now < 4)) { Send(Key, IE_Pressed); return true; }
				if (Now < 4) { return true; }
				Send(Key, IE_Released);
				if (With.IsValid()) { Send(With, IE_Released); }
				return false;
			}));
		}));

	/** Clicks a button of any widget on screen by its name (pause menu, main menu, HUD). */
	static FAutoConsoleCommandWithWorldAndArgs ClickCommand(TEXT("evo.Click"), TEXT("evo.Click <button>: clicks a button shown on screen, by the name it has in its Widget Blueprint"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Button = Args.IsEmpty() ? nullptr : Cast<UButton>(FindOnScreen(World, Args[0]));
			if (Button && Button->GetIsEnabled()) { Button->OnClicked.Broadcast(); }
			else { UE_LOG(LogEvolution, Error, TEXT("evo.Click: no button %s on screen"), Args.IsEmpty() ? TEXT("") : *Args[0]); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs BookCommand(TEXT("evo.BookAction"), TEXT("evo.BookAction <command> [value]: an order of the open page of the book (Restart, Model, Milestones...)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Player = PlayerOf(World);
			if (Player && Player->GetHUDWidget() && !Args.IsEmpty()) { Player->GetHUDWidget()->GetBook()->RunAction(*Args[0], Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : INDEX_NONE); }
		}));

	/** Pieces of the interface side by side with their board, every sign, or panes over the world. */
	static FAutoConsoleCommandWithWorldAndArgs ComponentsCommand(TEXT("evo.Components"), TEXT("evo.Components board|signs|portraits|place|panes|none|close [noblur]: page of the common pieces of the interface (WBP_Components); place: over the game without its HUD; none: no interface at all"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			static TWeakObjectPtr<UUserWidget> Shown;
			if (Shown.IsValid()) { Shown->RemoveFromParent(); }
			auto* Player = PlayerOf(World);
			UClass* Class = LoadObject<UClass>(nullptr, TEXT("/Game/UI/Widgets/WBP_Components.WBP_Components_C"));
			if (Player && Player->GetHUDWidget()) { Player->GetHUDWidget()->SetVisibility(!Args.IsEmpty() && (Args[0] == TEXT("place") || Args[0] == TEXT("none")) ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible); }
			if (!Player || !Class || Args.IsEmpty() || Args[0] == TEXT("close")) { return; }
			Shown = CreateWidget<UUserWidget>(Player, Class);
			for (const TPair<FString, FName>& Page : { TPair<FString, FName>(TEXT("board"), TEXT("Board")), TPair<FString, FName>(TEXT("signs"), TEXT("Signs")), TPair<FString, FName>(TEXT("panes"), TEXT("Panes")),
				TPair<FString, FName>(TEXT("portraits"), TEXT("Portraits")), TPair<FString, FName>(TEXT("place"), TEXT("Place")) })
			{
				if (UWidget* Part = Shown->GetWidgetFromName(Page.Value)) { Part->SetVisibility(Page.Key == Args[0] ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed); }
			}
			if (Args.Contains(TEXT("noblur")))
			{
				Shown->WidgetTree->ForEachWidget([](UWidget* Widget) { if (Widget->IsA<UBackgroundBlur>()) { Widget->SetVisibility(ESlateVisibility::Collapsed); } });
			}
			Shown->AddToViewport(50);
		}));

	/** Many species at once, far apart in colour and in shape: what the portraits, the marks and the list of species must cope with. */
	static FAutoConsoleCommandWithWorldAndArgs MenagerieCommand(TEXT("evo.Menagerie"), TEXT("evo.Menagerie <species> [animals of the first one] [seed]: releases species with random bodies on dry land, each less numerous than the one before (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Sim = UEvoSimulationSubsystem::Get(World);
			const UEvoGenomeConfig* Config = Sim && Sim->HasWorld() ? Sim->GetGenomeConfig() : nullptr;
			if (!Config) { return; }
			const int32 Count = Args.IsEmpty() ? 10 : FCString::Atoi(*Args[0]), First = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 60;
			FRandomStream Rng(Args.IsValidIndex(2) ? FCString::Atoi(*Args[2]) : 5);
			TArray<int32> Land;
			for (int32 Cell = 0; Cell < Sim->GetNumCells(); ++Cell) { if (Sim->GetAltitudes()[Cell] > 0.03f && Sim->GetAltitudes()[Cell] < 0.5f) { Land.Add(Cell); } }
			for (int32 I = 0; I < Count && !Land.IsEmpty(); ++I)
			{
				const int32 Archetype = I % 4 == 3 && Sim->GetNumArchetypes() > 1 ? 1 : 0;
				FEvoGenome Genome = Sim->MakeFounderGenome(Archetype);
				Genome.Hue = FMath::Frac(0.92f + 0.618f * I);
				for (int32 Gene = 0; Gene < Config->NumGenes(); ++Gene) { if (Rng.FRand() < 0.5f) { Genome.Genes[Gene] = FMath::Clamp(Genome.Genes[Gene] + Rng.FRandRange(-0.6f, 0.6f), 0.f, 1.f); } }
				for (int32 Module = 0; Module < Config->NumModules(); ++Module) { if (Rng.FRand() < 0.35f) { Genome.SetModule(Module, Rng.RandRange(0, Config->Modules[Module].MaxLevel)); } }
				const int32 Species = Sim->CreateSpecies(FText::GetEmpty(), Genome, Archetype);
				Sim->SpawnCreatures(Species, Genome, Land[Rng.RandHelper(Land.Num())], FMath::Max(3, FMath::RoundToInt(First * FMath::Pow(0.78f, float(I)))), 3.f);
			}
			UE_LOG(LogEvolution, Display, TEXT("evo.Menagerie: %d species, %d animals"), Sim->GetAllSpecies().Num(), Sim->GetTotalPopulation());
		}));

	static FAutoConsoleCommandWithWorldAndArgs ShiftCommand(TEXT("evo.ShiftLooks"), TEXT("evo.ShiftLooks <gene> <delta>: moves a gene of the most numerous species in all its members, then measures the species again (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Sim = UEvoSimulationSubsystem::Get(World);
			const int32 Gene = Sim && Sim->HasWorld() && Args.Num() > 1 ? Sim->GetGenomeConfig()->FindGene(*Args[0]) : INDEX_NONE;
			if (Gene == INDEX_NONE) { UE_LOG(LogEvolution, Error, TEXT("evo.ShiftLooks: no such gene")); return; }
			TMap<int32, int32> Living;
			for (const FEvoCreature& C : Sim->GetCreatures()) { ++Living.FindOrAdd(C.SpeciesId); }
			Living.ValueSort(TGreater<int32>());
			if (Living.IsEmpty()) { return; }
			Sim->DevShiftGene(Living.CreateConstIterator().Key(), Gene, FCString::Atof(*Args[1]));
			Sim->RunHeadless(2.f);
		}));

	/** A full or protected disk, for the checks that nothing is left without a save. */
	static FAutoConsoleCommandWithWorldAndArgs LockCommand(TEXT("evo.LockSaves"), TEXT("evo.LockSaves 1|0: the saved games of the script can no longer be written, or can again"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Saves = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
			const auto* Sim = UEvoSimulationSubsystem::Get(World);
			const bool bLock = Args.IsEmpty() || Args[0] != TEXT("0");
			if (!Saves || !Sim) { return; }
			if (bLock) { Saves->SaveWorld(World); Saves->SaveWorldToSlot(World, Saves->BeforeChangeSlot); }
			for (const FString& Slot : { Saves->GetSlotFor(Sim->GetLevel()), Saves->BeforeChangeSlot })
			{
				// Only the slots of scripts.
				if (Slot.StartsWith(TEXT("EvoScript"))) { FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*(FPaths::ProjectSavedDir() / TEXT("SaveGames") / Slot + TEXT(".sav")), bLock); }
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs AnnounceCommand(TEXT("evo.Announce"), TEXT("evo.Announce: a major message in the journal, as a lost challenge writes one"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (auto* Journal = UEvoJournalSubsystem::Get(World)) { Journal->AddEntry(FText::AsCultureInvariant(TEXT("Test")), EEvoJournalCategory::Danger, INDEX_NONE, INDEX_NONE, true); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs ExtinctCommand(TEXT("evo.Extinct"), TEXT("evo.Extinct: every animal dies (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Sim = UEvoSimulationSubsystem::Get(World);
			if (!Sim) { return; }
			TArray<int32> Ids;
			for (const FEvoCreature& C : Sim->GetCreatures()) { Ids.Add(C.Id); }
			for (const int32 Id : Ids) { Sim->DevKill(Id); }
			Sim->RunHeadless(2.f);
		}));
}
#endif
