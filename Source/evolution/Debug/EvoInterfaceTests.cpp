// Evolution — checks of the interface refresh (Docs/INTERFACE.md): keys pressed as the player would, the pause that freezes
// everything, worlds kept before leaving them, announcements, research tree, census. Test worlds and test slots only (interface.txt).

#include "Debug/EvoInterfaceTests.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoTypes.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "UI/EvoPortraitSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Powers/EvoPowerDefinition.h"
#include "Debug/EvoPageTests.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoComponentsWidget.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoAnimalCardWidget.h"
#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoEdgeCardWidget.h"
#include "UI/EvoFindTrayWidget.h"
#include "UI/EvoMarksWidget.h"
#include "UI/EvoProjector.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoLabCardWidget.h"
#include "Game/EvoGameInstance.h"
#include "Core/EvoOptions.h"
#include "UI/EvoBannerWidget.h"
#include "UI/EvoLensLegendWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoNewsThreadWidget.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoSimulationConfig.h"
#include "UI/EvoUIStyle.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "UI/EvoLensTrayWidget.h"
#include "UI/EvoPickWidget.h"
#include "UI/EvoPlaceCardWidget.h"
#include "UI/EvoPlaceReading.h"
#include "Planet/EvoLensSet.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "UI/EvoSettingWidget.h"
#include "UI/EvoStakesCardWidget.h"
#include "UI/EvoToolTrayWidget.h"
#include "UI/EvoYearCardWidget.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoTipWidget.h"
#include "UI/EvoTrack.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoGrove.h"
#include "UI/Kit/EvoIdButton.h"
#include "UI/EvoResearchNodeWidget.h"
#include "UI/EvoResearchTell.h"
#include "UI/EvoResearchViewWidget.h"
#include "UI/EvoMainMenuWidget.h"
#include "UI/EvoPauseMenuWidget.h"
#include "Components/PanelWidget.h"
#include "Components/BackgroundBlur.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Algo/Count.h"
#include "Blueprint/WidgetTree.h"
#include "Containers/Ticker.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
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
		int32 Tool = INDEX_NONE, Map = 0, Undo = 0, Followed = INDEX_NONE, Animal = INDEX_NONE;
		EEvoShelf Shelf = EEvoShelf::None;
		FVector Camera = FVector::ZeroVector;
		FRotator View = FRotator::ZeroRotator;
		float Altitude = 0.f;
		int32 Pictures = 0;
	};
	static FState Recorded;
	/** Cell a click on the small planet or on a news asked for. */
	static int32 Destination = INDEX_NONE;

	/** An event as the simulation writes them, about its most numerous species: for the checks of the news. Nothing is recorded in the history. */
	static FEvoEvent MakeEvent(const UEvoSimulation& Sim, EEvoEventType Type, EEvoEventImportance Importance)
	{
		FEvoEvent Out;
		Out.Type = Type;
		// Its page of the chronicle: that of the last one of this planet.
		if (!Sim.GetEvents().IsEmpty()) { Out.Id = Sim.GetEvents().Last().Id; }
		Out.Importance = Importance;
		Out.Time = FMath::Max(2.f, Sim.GetSimTime());
		const TArray<FEvoSpeciesReading>& Living = UEvoCensusSubsystem::Get(&Sim)->GetLiving();
		const int32 Subject = Living.IsEmpty() ? INDEX_NONE : Living[0].SpeciesId, Other = Living.Num() > 1 ? Living[1].SpeciesId : Subject;
		if (Subject == INDEX_NONE) { return Out; }
		const FEvoCreature* Animal = Sim.GetCreatures().FindByPredicate([Subject](const FEvoCreature& C) { return C.SpeciesId == Subject && C.bAlive; });
		Out.Species = { { Subject, EEvoEventRole::Subject, 14 }, { Other, EEvoEventRole::Parent, 0 } };
		Out.Context.Cell = Animal ? Animal->Cell : INDEX_NONE;
		Out.Context.Generation = 34;
		Out.Cause.Kind = EEvoEventCauseKind::Pressure;
		Out.Cause.Pressure = EEvoSelectionPressure::Food;
		Out.Cause.Value = 15.f;
		FEvoEventConsequence& Result = Out.Consequence;
		Result.Count = 14;
		Result.Before = 72.f;
		Result.After = 24.f;
		Result.Duration = 180.f;
		const UEvoChronicleDefinition* Chronicle = Sim.GetChronicleDefinition();
		switch (Type)
		{
		case EEvoEventType::Innovation: Result.Trait = Sim.GetConfig()->Gliding ? Sim.GetConfig()->Gliding->Id : NAME_None; break;
		case EEvoEventType::NewTrait: case EEvoEventType::TraitSpread: Result.Trait = TEXT("Horns"); Result.Before = 0.f; Result.After = Type == EEvoEventType::NewTrait ? 1.f : 0.12f; break;
		case EEvoEventType::BodyMilestone: Result.Trait = TEXT("Upright"); Result.Count = 0; Out.Cause.Value = Animal ? Animal->Id : INDEX_NONE; break;
		case EEvoEventType::Adaptation: Result.Trait = Sim.GetGenomeConfig()->Genes[0].Id; Result.Before = 0.25f; Result.After = 0.62f; break;
		case EEvoEventType::NewFood: Result.Trait = Sim.GetFood(Sim.GetNumFoods() - 1)->Id; Result.After = 0.12f; break;
		case EEvoEventType::ClimateShift: Out.Species.Reset(); Out.Context.Cell = INDEX_NONE; Result.Before = 0.f; Result.After = -3.f; break;
		case EEvoEventType::Outbreak: case EEvoEventType::PressureShift: Out.Context.Cell = INDEX_NONE; break;
		case EEvoEventType::DivinePower: case EEvoEventType::ResearchMilestone: case EEvoEventType::ResearchNode: Out.Cause.SourceName = NSLOCTEXT("EvoNews", "TestSource", "Meteor"); break;
		case EEvoEventType::HistoricFirst: Out.Cause.Source = TEXT("Desert"); break;
		case EEvoEventType::Era: if (Chronicle && !Chronicle->Eras.IsEmpty()) { Out.Cause.Source = Chronicle->Eras.Last().Id; Result.After = 0.3f; } break;
		case EEvoEventType::Migration:
		{
			// Come from a dozen cells away.
			const FEvoHexGrid& Grid = Sim.GetGrid();
			int32 From = Out.Context.Cell;
			float Gap = 9.f;
			const FVector3f Here = Grid.GetCellCenter(From);
			for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell)
			{
				const float Away = FMath::Abs(FMath::Acos(FMath::Clamp(Grid.GetCellCenter(Cell) | Here, -1.f, 1.f)) - 9.f * Grid.GetMeanCellAngle());
				if (Sim.GetAltitudes()[Cell] > 0.f && Away < Gap) { Gap = Away; From = Cell; }
			}
			Result.Before = From;
			Result.After = Out.Context.Cell;
			break;
		}
		default: break;
		}
		return Out;
	}
	/** Place of every piece of the bottom line when evo.CheckUI bar was first asked for. */
	static TArray<FSlateRect> LinePlaces;
	/** Place of the tray when evo.CheckUI tray was first asked for. */
	static FSlateRect TrayPlace(0.f, 0.f, 0.f, 0.f);

	static const TCHAR* const ShelfNames[] = { TEXT("none"), TEXT("land"), TEXT("climate"), TEXT("plants"), TEXT("animals"), TEXT("wonders"), TEXT("lab"), TEXT("lenses"), TEXT("species") };
	static EEvoShelf ShelfOf(const FString& Name)
	{
		for (int32 I = 0; I < UE_ARRAY_COUNT(ShelfNames); ++I) { if (Name == ShelfNames[I]) { return static_cast<EEvoShelf>(I); } }
		return EEvoShelf::None;
	}
	/** A point of the board (1920 x 1080), in the pixels of the screen. */
	static FVector2D OnScreen(const UEvoHUDWidget& Hud, double X, double Y)
	{
		const FGeometry& Whole = Hud.GetCachedGeometry();
		return Whole.LocalToAbsolute(FVector2D(X / 1920., Y / 1080.) * Whole.GetLocalSize());
	}

	static FState Read(const AEvoPlayerController& Player)
	{
		FState Out;
		if (const auto* Sim = UEvoSimulation::Get(&Player))
		{
			Out.Step = Sim->GetStepCount();
			Out.SimTime = Sim->GetSimTime();
			Out.Speed = UEvoSimulationSubsystem::Get(Sim)->GetTimeSpeed();
		}
		if (const auto* Portraits = UEvoPortraitSubsystem::Get(&Player)) { Out.Pictures = Portraits->GetPicturesTaken(); }
		if (const auto* Powers = UEvoPowerSubsystem::Get(&Player)) { Out.Undo = Powers->GetUndoCount(); }
		Out.WorldTime = Player.GetWorld()->GetTimeSeconds();
		Out.Tool = Player.GetSelectedPowerIndex();
		Out.Map = Player.GetHeatmap();
		if (const auto* Hud = Player.GetHUDWidget()) { Out.Shelf = Hud->GetShelf(); }
		Out.Followed = Player.GetFollowedCreature();
		Out.Animal = Player.GetSelectedCreature();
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
		if (A.Shelf != B.Shelf) { Out.Add(FString::Printf(TEXT("shelf %s > %s"), ShelfNames[static_cast<int32>(A.Shelf)], ShelfNames[static_cast<int32>(B.Shelf)])); }
		if (A.Map != B.Map) { Out.Add(FString::Printf(TEXT("map %d > %d"), A.Map, B.Map)); }
		if (A.Undo != B.Undo) { Out.Add(FString::Printf(TEXT("undo %d > %d"), A.Undo, B.Undo)); }
		if (A.Followed != B.Followed) { Out.Add(FString::Printf(TEXT("followed %d > %d"), A.Followed, B.Followed)); }
		if (A.Animal != B.Animal) { Out.Add(FString::Printf(TEXT("animal %d > %d"), A.Animal, B.Animal)); }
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
		// Several pieces may bear the same name: the one that can be seen, then any that was made.
		auto IsShown = [](const UWidget* Widget)
		{
			for (const UWidget* At = Widget; At;)
			{
				if (At->GetVisibility() == ESlateVisibility::Collapsed || At->GetVisibility() == ESlateVisibility::Hidden) { return false; }
				if (const UPanelWidget* Up = At->GetParent()) { At = Up; continue; }
				const UUserWidget* Owner = At->GetTypedOuter<UUserWidget>();
				if (!Owner) { const UUserWidget* Root = Cast<UUserWidget>(At); return Root && Root->IsInViewport(); }
				At = Owner;
			}
			return false;
		};
		UWidget* Any = nullptr;
		for (TObjectIterator<UUserWidget> It; It; ++It)
		{
			if (It->GetWorld() != World || It->IsTemplate() || !It->IsA(In) || !It->GetCachedWidget().IsValid()) { continue; }
			UWidget* Found = It->GetWidgetFromName(*Name);
			if (!Found || !Found->GetCachedWidget().IsValid()) { continue; }
			if (IsShown(Found)) { return Found; }
			if (!Any) { Any = Found; }
		}
		return Any;
	}

	/** The ground under a point of the HUD (its own pixels), as a click there would find it. */
	static int32 GroundAt(const AEvoPlayerController& Player, const UEvoHUDWidget& Hud, const FVector2D& Point)
	{
		FVector2D Pixels;
		Player.GetWorld()->GetGameViewport()->GetViewportSize(Pixels);
		const FVector2D At = Point / Hud.GetCachedGeometry().GetLocalSize() * Pixels;
		FVector From, Way, Hit;
		int32 Cell = INDEX_NONE;
		if (Player.DeprojectScreenPositionToWorld(At.X, At.Y, From, Way)) { Player.GetPlanet()->TraceCell(From, Way, Cell, Hit); }
		return Cell;
	}

	/** Ground in the middle of the screen, and its angle to a direction (degrees). */
	static double AwayFrom(const AEvoPlayerController& Player, const FVector& Direction)
	{
		const APlayerCameraManager* View = Player.PlayerCameraManager;
		int32 Cell = INDEX_NONE;
		FVector Hit = FVector::ZeroVector;
		if (!Player.GetPlanet()->TraceCell(View->GetCameraLocation(), View->GetCameraRotation().Vector(), Cell, Hit)) { return 180.; }
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((Hit - Player.GetPlanet()->GetPlanetCenter()).GetSafeNormal() | Direction, -1., 1.)));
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
		auto* Sim = UEvoSimulation::Get(&Hud);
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
			Why = UEvoSimulationSubsystem::Get(Sim)->GetTimeSpeed() == Recorded.Speed ? TEXT("") : TEXT("another speed after the menu");
		}
		else if (Mode == TEXT("sametime"))
		{
			// After leaving then coming back: the same minute, a few seconds later at most. Both times are read some seconds after a journey: the length of a frame tells them apart.
			const float Gap = Sim->GetSimTime() - Recorded.SimTime;
			Why = Gap >= -1.f && Gap < 20.f ? FString() : FString::Printf(TEXT("%.1f s instead of %.1f s"), Sim->GetSimTime(), Recorded.SimTime);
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
		else if (Mode == TEXT("figures"))
		{
			// Every whole animal of the page of evo.Components on screen has its picture.
			const UEvoComponentsWidget* Page = nullptr;
			for (TObjectIterator<UEvoComponentsWidget> It; It; ++It) { if (It->GetWorld() == Hud.GetWorld() && !It->IsTemplate() && It->IsInViewport()) { Page = *It; } }
			if (!Page || !Page->GetNumFigures()) { Why = TEXT("no whole animal on screen"); }
			else if (Page->GetNumFiguresShown() < Page->GetNumFigures()) { Why = FString::Printf(TEXT("%d of %d without a picture"), Page->GetNumFigures() - Page->GetNumFiguresShown(), Page->GetNumFigures()); }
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
		else if (Mode == TEXT("menu") || Mode == TEXT("question"))
		{
			// The pause: the column of the menu, whole, each line with its word, one filled button; or a question, with what it promises and two answers.
			const auto* Menu = Cast<UEvoPauseMenuWidget>(FindOnScreen(Hud.GetWorld(), TEXT("Column"), UEvoPauseMenuWidget::StaticClass()) ? FindOnScreen(Hud.GetWorld(), TEXT("Column"), UEvoPauseMenuWidget::StaticClass())->GetTypedOuter<UEvoPauseMenuWidget>() : nullptr);
			const int64 Asked = Mode == TEXT("menu") ? 0 : StaticEnum<EEvoPauseQuestion>()->GetValueByNameString(Args.IsValidIndex(1) ? Args[1] : TEXT("Restart"));
			if (!Player->IsPauseMenuOpen() || !Menu) { Why = TEXT("the menu is closed"); }
			else if (int64(Menu->GetQuestion()) != Asked) { Why = FString::Printf(TEXT("question %lld is asked"), int64(Menu->GetQuestion())); }
			else
			{
				const FSlateRect Screen = Menu->GetCachedGeometry().GetRenderBoundingRect();
				auto Whole = [&](const TCHAR* Name)
				{
					const UWidget* Piece = Menu->GetWidgetFromName(Name);
					if (!Piece || !Piece->IsVisible() || !Piece->GetCachedWidget().IsValid()) { Why += FString::Printf(TEXT("%s is missing; "), Name); return FSlateRect(); }
					const FSlateRect Rect = Piece->GetCachedGeometry().GetRenderBoundingRect();
					if (Rect.Left < Screen.Left || Rect.Top < Screen.Top || Rect.Right > Screen.Right || Rect.Bottom > Screen.Bottom || Rect.Bottom - Rect.Top < 10.f) { Why += FString::Printf(TEXT("%s is cut; "), Name); }
					return Rect;
				};
				if (Asked == 0)
				{
					float Low = 0.f;
					for (const TCHAR* Name : { TEXT("ResumeButton"), TEXT("SaveButton"), TEXT("RestartButton"), TEXT("ObserveButton"), TEXT("OptionsButton"), TEXT("MainMenuButton") }) { Low = FMath::Max(Low, Whole(Name).Bottom); }
					if (Whole(TEXT("KeptText")).Top < Low) { Why += TEXT("the last save is written over the menu; "); }
					UE_LOG(LogEvolution, Display, TEXT("  interface menu: \"%s\""), *TextOf(Menu->GetWidgetFromName(TEXT("KeptText"))));
				}
				else
				{
					for (const TCHAR* Name : { TEXT("QuestionTitle"), TEXT("QuestionText"), TEXT("StayButton"), TEXT("ConfirmButton") }) { Whole(Name); }
					UE_LOG(LogEvolution, Display, TEXT("  interface question: \"%s\" / \"%s\" / \"%s\""), *TextOf(Menu->GetWidgetFromName(TEXT("QuestionTitle"))), *TextOf(Menu->GetWidgetFromName(TEXT("QuestionText"))), *TextOf(Menu->GetWidgetFromName(TEXT("ConfirmText"))));
				}
				if (Hud.IsVisible()) { Why += TEXT("the interface of the game is still there; "); }
			}
		}
		else if (Mode == TEXT("stopped"))
		{
			// Time stopped with Space: said in place of the season and by the line around the screen; everything else answers. Running: neither.
			const bool bStopped = UEvoSimulationSubsystem::Get(Sim)->IsPaused();
			const UWidget* Frame = Hud.GetWidgetFromName(TEXT("StopFrame"));
			if (Frame->IsVisible() != bStopped) { Why += bStopped ? TEXT("no line around the screen; ") : TEXT("the line is still there; "); }
			const bool bSaid = TextOf(FindIn(Hud, TEXT("TimePanel"), TEXT("SeasonText"))) == NSLOCTEXT("EvoTime", "Stopped", "Time is stopped").ToString();
			if (bSaid != bStopped) { Why += bStopped ? TEXT("the season is still written; ") : TEXT("time is said to be stopped; "); }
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
			// An announcement passes in front of every dialog, also when it comes while one is open. While the player is busy it is a strip, which lets the mouse
			// through. Alone, it is large, with the animal in 3D and the way to the place.
			const UEvoBannerWidget* Banner = Hud.GetBanner();
			const auto* Slot = Cast<UCanvasPanelSlot>(Banner->Slot);
			auto* Large = const_cast<UEvoBannerWidget*>(Banner);
			if (!Banner->IsVisible() || Banner->GetRenderOpacity() < 0.9f) { Why = TEXT("no banner on screen"); }
			else
			{
				const bool bDialog = Hud.IsBusy();
				const FSlateRect Place = Banner->GetCachedGeometry().GetRenderBoundingRect();
				const FVector2D Middle((Place.Left + Place.Right) * 0.5, (Place.Top + Place.Bottom) * 0.5);
				if (Banner->IsCompact() != bDialog) { Why += bDialog ? TEXT("large while the player is busy; ") : TEXT("a strip with nothing behind; "); }
				if (Banner->CoversPoint(Middle) == bDialog) { Why += bDialog ? TEXT("the strip stops the mouse; ") : TEXT("a click goes through; "); }
				if (TextOf(Large->GetWidgetFromName(bDialog ? TEXT("StripTitle") : TEXT("TitleText"))).IsEmpty() || TextOf(Large->GetWidgetFromName(bDialog ? TEXT("StripKicker") : TEXT("KickerText"))).IsEmpty()) { Why += TEXT("it says nothing; "); }
				UE_LOG(LogEvolution, Display, TEXT("  interface banner: \"%s\" / \"%s\" / \"%s\""), *TextOf(Large->GetWidgetFromName(TEXT("KickerText"))), *TextOf(Large->GetWidgetFromName(TEXT("TitleText"))), *TextOf(Large->GetWidgetFromName(TEXT("SubtitleText"))));
				const UPanelWidget* Canvas = Banner->GetParent();
				for (const TCHAR* Name : { TEXT("AnimalPage"), TEXT("SpeciesPage"), TEXT("LineagePage"), TEXT("ComparisonPage"), TEXT("Book"), TEXT("IdeasPage"), TEXT("OpenedPage") })
				{
					const auto* Dialog = Hud.GetWidgetFromName(Name);
					const auto* Other = Dialog ? Cast<UCanvasPanelSlot>(Dialog->Slot) : nullptr;
					if (!Other) { continue; }
					const bool bInFront = Slot->GetZOrder() > Other->GetZOrder() || (Slot->GetZOrder() == Other->GetZOrder() && Canvas->GetChildIndex(Banner) > Canvas->GetChildIndex(Dialog));
					if (!bInFront) { Why += FString::Printf(TEXT("behind %s; "), Name); }
				}
			}
		}
		else if (Mode == TEXT("nobanner"))
		{
			if (Hud.GetBanner()->IsVisible()) { Why = TEXT("the announcement is still there"); }
		}
		else if (Mode == TEXT("news"))
		{
			// The thread: so many cards (second argument; two are enough when large letters leave no room for the third), each with its words and either an animal
			// or a pictogram, the newest first.
			const UEvoNewsThreadWidget* Thread = Hud.GetNews();
			const auto* All = UEvoNewsSubsystem::Get(&Hud);
			int32 Shown = 0, Last = MAX_int32;
			for (UEvoNewsCardWidget* Card : Thread->GetCards())
			{
				const FEvoNews* One = Card->IsVisible() && Thread->IsVisible() ? All->Find(Card->GetNews()) : nullptr;
				if (!One) { continue; }
				++Shown;
				const FString Title = TextOf(Card->GetWidgetFromName(TEXT("TitleText")));
				if (Title.IsEmpty()) { Why += TEXT("a card without words; "); }
				if (One->SpeciesId == INDEX_NONE && !UEvoUIStyle::Get().FindSign(One->Sign)) { Why += FString::Printf(TEXT("\"%s\" has neither an animal nor a pictogram; "), *Title); }
				if (One->Id > Last) { Why += TEXT("an older one stands above; "); }
				Last = One->Id;
				UE_LOG(LogEvolution, Display, TEXT("  interface news: \"%s\" / \"%s\" for %.0f s"), *Title, *One->Line.ToString(), One->Age);
			}
			if (!Thread->GetLine().IsEmpty()) { UE_LOG(LogEvolution, Display, TEXT("  interface news: line \"%s\""), *Thread->GetLine().ToString()); }
			const int32 Wanted = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : Shown;
			if (Shown != Wanted && (Shown < 2 || Shown > Wanted || All->GetThread().Num() != Wanted)) { Why += FString::Printf(TEXT("%d cards; "), Shown); }
			if (Args.IsValidIndex(2) && Thread->GetLine().IsEmpty()) { Why += TEXT("no line; "); }
		}
		else if (Mode == TEXT("rush"))
		{
			// At x100 more happens than can be read: three cards and one announcement at most, a short queue, and something told all the same.
			const auto* All = UEvoNewsSubsystem::Get(&Hud);
			const FEvoNewsTiming& Timing = UEvoUIStyle::Get().News;
			const int32 Large = All->GetTold(EEvoNewsSize::Large), Medium = All->GetTold(EEvoNewsSize::Medium), Small = All->GetTold(EEvoNewsSize::Small);
			if (All->GetThread().Num() > Timing.MaxCards) { Why += FString::Printf(TEXT("%d cards; "), All->GetThread().Num()); }
			if (All->GetNumWaiting() > Timing.MaxWaiting + 2 * Timing.MaxCards) { Why += FString::Printf(TEXT("%d news wait; "), All->GetNumWaiting()); }
			if (Large + Medium + Small == 0) { Why += TEXT("nothing was told; "); }
			TSet<int64> Topics;
			for (const FEvoNews& One : All->GetThread()) { if (Topics.Contains(One.Topic)) { Why += FString::Printf(TEXT("\"%s\" is told twice; "), *One.Title.ToString()); } Topics.Add(One.Topic); }
			UE_LOG(LogEvolution, Display, TEXT("  interface rush: %d large, %d cards and %d lines told, %d wait"), Large, Medium, Small, All->GetNumWaiting());
		}
		else if (Mode == TEXT("signs"))
		{
			// The same planted in the world: on the screen, clear of the edges, and a click leads there.
			const TArray<FEvoHerdMark>& Signs = Hud.GetSigns()->GetMarks();
			const int32 Wanted = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 1;
			if (Signs.Num() < Wanted) { Why += FString::Printf(TEXT("%d signs on the planet; "), Signs.Num()); }
			for (const FEvoHerdMark& Sign : Signs)
			{
				const FVector2D On = Hud.GetSigns()->GetCachedGeometry().LocalToAbsolute(Sign.Pill.GetCenter());
				if (Hud.BlocksPlanetAt(On)) { Why += TEXT("a sign is under the interface; "); }
				if (Hud.GetSigns()->GetHerdAt(On) == INDEX_NONE) { Why += TEXT("a sign does not answer; "); }
			}
		}
		else if (Mode == TEXT("words"))
		{
			// Every kind of event has its words, its size and its picture; so do those of the history of this planet. Never a number of cell, never a hole.
			const FString Cell = NSLOCTEXT("EvoNews", "CellWord", "cell").ToString();
			auto Judge = [&](const FEvoEvent& Event, const FEvoNews& One, const TCHAR* From)
			{
				const FString Kind = StaticEnum<EEvoEventType>()->GetNameStringByValue(static_cast<int64>(Event.Type)), Title = One.Title.ToString(), Line = One.Line.ToString(), Said = Title + TEXT(" ") + Line;
				if (Title.IsEmpty()) { Why += FString::Printf(TEXT("%s has no title (%s); "), *Kind, From); }
				if (Said.Contains(TEXT("{")) || Said.Contains(TEXT("?")) || Said.Contains(Cell) || Said.Contains(TEXT("None"))) { Why += FString::Printf(TEXT("%s reads \"%s\" (%s); "), *Kind, *Said, From); }
				if (Title.Len() > 62 || Line.Len() > 110) { Why += FString::Printf(TEXT("%s is too long: \"%s\"; "), *Kind, *Said); }
				if (One.SpeciesId == INDEX_NONE && !UEvoUIStyle::Get().FindSign(One.Sign)) { Why += FString::Printf(TEXT("%s has no picture; "), *Kind); }
				if (One.Size == EEvoNewsSize::Large && One.Kicker.IsEmpty()) { Why += FString::Printf(TEXT("%s does not say what kind of moment it is; "), *Kind); }
			};
			int32 Silent = 0, Told = 0;
			for (int32 I = 0; I <= static_cast<int32>(EEvoEventType::BodyMilestone); ++I)
			{
				const FEvoEvent Event = MakeEvent(*Sim, static_cast<EEvoEventType>(I), EEvoEventImportance::Notable);
				FEvoNews One;
				if (!UEvoNewsSubsystem::Write(*Sim, Event, One)) { ++Silent; continue; }
				Judge(Event, One, TEXT("made up"));
				const TCHAR* const Sizes[] = { TEXT("small"), TEXT("medium"), TEXT("large") };
				UE_LOG(LogEvolution, Display, TEXT("  interface words: %s, %s: \"%s\" / \"%s\""), *StaticEnum<EEvoEventType>()->GetNameStringByValue(I), Sizes[static_cast<int32>(One.Size)], *One.Title.ToString(), *One.Line.ToString());
			}
			// Gestures are the chronicle's.
			if (Silent != 1) { Why += FString::Printf(TEXT("%d kinds of events are not told; "), Silent); }
			for (const FEvoEvent& Event : Sim->GetEvents()) { FEvoNews One; if (UEvoNewsSubsystem::Write(*Sim, Event, One)) { ++Told; Judge(Event, One, TEXT("history")); } }
			UE_LOG(LogEvolution, Display, TEXT("  interface words: %d events of the history told out of %d"), Told, Sim->GetEvents().Num());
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
			// Every node is on the screen at once, each on its own place, with its pictogram; a node can be chosen as the player does.
			UEvoResearchViewWidget* View = Hud.GetBook()->GetResearch();
			const UEvoResearchTree* Tree = Sim->GetResearchTree();
			if (!Tree || !Hud.GetBook()->IsOpen() || Hud.GetBook()->GetPage() != EEvoBookPage::Research) { Why = TEXT("open the research page of a game with a tree"); }
			else
			{
				const FGeometry& Page = Hud.GetBook()->GetCachedGeometry();
				const TArray<TObjectPtr<UEvoResearchNodeWidget>>& All = View->GetNodes();
				if (All.Num() != Tree->Nodes.Num()) { Why += FString::Printf(TEXT("%d nodes drawn of %d; "), All.Num(), Tree->Nodes.Num()); }
				int32 Hidden = 0;
				for (int32 I = 0; I < All.Num(); ++I)
				{
					const FEvoResearchNode& Node = Tree->Nodes[I];
					if (All[I]->GetVisibility() == ESlateVisibility::Hidden) { ++Hidden; continue; }
					const FGeometry& Place = All[I]->GetCachedGeometry();
					const FVector2D Corner(Page.AbsoluteToLocal(Place.GetAbsolutePosition())), Size(Place.GetLocalSize());
					if (Size.X < 20. || Corner.X < -0.5 || Corner.Y < 92. || Corner.X + Size.X > Page.GetLocalSize().X + 0.5 || Corner.Y + Size.Y > Page.GetLocalSize().Y + 0.5) { Why += Node.Id.ToString() + TEXT(" is not whole on the screen; "); }
					if (!UEvoUIStyle::Get().FindSign(Node.Sign)) { Why += Node.Id.ToString() + TEXT(" has no pictogram; "); }
					if (Node.Opened.IsEmpty()) { Why += Node.Id.ToString() + TEXT(" does not say what it opens; "); }
					if (Node.Branch == EEvoResearchBranch::Biological && (Node.Reasons.IsEmpty() || EvoResearchTell::GetPrice(*Sim, Node).IsEmpty())) { Why += Node.Id.ToString() + TEXT(" has no reason or no price; "); }
					for (const FEvoResearchReason& Reason : Node.Reasons)
					{
						if (!UEvoUIStyle::Get().FindSign(Reason.Sign)) { Why += Node.Id.ToString() + TEXT(": a reason without pictogram; "); }
						if (Reason.Measure == EEvoReasonMeasure::FoodPlaces && Sim->FindFood(Reason.Subject) == INDEX_NONE) { Why += Reason.Subject.ToString() + TEXT(" is no food; "); }
						if (Reason.Measure == EEvoReasonMeasure::PlantPlaces && !Sim->FindPlanting(Reason.Subject)) { Why += Reason.Subject.ToString() + TEXT(" is no planting; "); }
					}
				}
				if (Hidden > 0 && !View->HasCard()) { Why += FString::Printf(TEXT("%d nodes hidden without a card; "), Hidden); }
				if (View->GetGrove()->GetNumFibres() < 22 || View->GetGrove()->GetNumTriangles() < 100) { Why += TEXT("the trunk or the horizon is not drawn; "); }
				if (!Sim->IsResearchActive()) { UE_LOG(LogEvolution, Display, TEXT("  interface tree: free evolution, %d nodes"), All.Num()); }
				else if (Args.IsValidIndex(1) && Args[1] == TEXT("path"))
				{
				// The nodes it needs first, each one chosen as the player does: a click on the node, then on its button.
				TArray<FName> Path = { TEXT("Limbs") };
				for (int32 I = 0; I < Path.Num(); ++I) { for (const FName Needed : Tree->FindNode(Path[I])->Requires) { Path.AddUnique(Needed); } }
				FEvoSimulationLab(*Sim).GrantChoices(Path.Num());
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
							FEvoSimulationLab(*Sim).SetGenome(Sim->GetCreatures()[I].Id, Genome);
						}
					}
				}
				for (int32 I = Path.Num() - 1; I >= 0; --I)
				{
					const int32 Node = Tree->Nodes.IndexOfByPredicate([&](const FEvoResearchNode& N) { return N.Id == Path[I]; });
					if (Sim->GetResearch().Nodes.Contains(Path[I])) { continue; }
					// By real clicks: the node, then the button of its card.
					Cast<UEvoIdButton>(All[Node]->GetWidgetFromName(TEXT("Press")))->OnClicked.Broadcast();
					const auto* Open = Cast<UButton>(View->GetWidgetFromName(TEXT("ChooseButton")));
					if (View->GetEntry() != Node || !Open->IsVisible() || !Open->GetIsEnabled()) { Why += Path[I].ToString() + TEXT(" cannot be chosen; "); continue; }
					Open->OnClicked.Broadcast();
					if (!Sim->GetResearch().Nodes.Contains(Path[I])) { Why += Path[I].ToString() + TEXT(" was not chosen; "); }
				}
				UE_LOG(LogEvolution, Display, TEXT("  interface tree: %d nodes, path of %d to Limbs"), All.Num(), Path.Num());
				}
				UE_LOG(LogEvolution, Display, TEXT("  tree: %s"), *Hud.GetBook()->Read().Replace(TEXT("\n"), TEXT(" | ")).Left(900));
			}
		}
		else if (Mode == TEXT("inspector"))
		{
			// Animals live: the inspector shows one of their species, whatever was looked at before the restart.
			FEvoSpecies Shown;
			if (Sim->GetTotalPopulation() == 0) { Why = TEXT("no animal to look at"); }
			else if (!Sim->GetSpecies(Player->GetInspectedSpecies(), Shown)) { Why = FString::Printf(TEXT("species %d does not exist here"), Player->GetInspectedSpecies()); }
			else if (Hud.GetChosenSpecies() != INDEX_NONE || Hud.GetShelf() != EEvoShelf::None) { Why = TEXT("something of the previous world is still open"); }
			else
			{
				for (const int32 Id : Hud.GetLine()->GetSpecies()->GetShown())
				{
					if (!Sim->GetCreatures().ContainsByPredicate([Id](const FEvoCreature& C) { return C.SpeciesId == Id; })) { Why += FString::Printf(TEXT("species %d is shown and has no animal; "), Id); }
				}
				if (Hud.GetLine()->GetSpecies()->GetShown().IsEmpty()) { Why = TEXT("no species on the line"); }
			}
		}
		else if (Mode == TEXT("species"))
		{
			// The line of the species: five at most and the count of the others, their living number, those in danger in ember, none of them lost.
			UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(&Hud);
			const UEvoSpeciesStripWidget* Row = Hud.GetLine()->GetSpecies();
			const TArray<FEvoSpeciesReading> Living = Census->GetLiving();
			const TArray<int32>& Shown = Row->GetShown();
			int32 Danger = 0, DangerShown = 0;
			for (const FEvoSpeciesReading& Reading : Living) { Danger += Reading.bDanger; }
			for (int32 I = 0; I < Shown.Num(); ++I)
			{
				const FEvoSpeciesReading* Reading = Living.FindByPredicate([&](const FEvoSpeciesReading& One) { return One.SpeciesId == Shown[I]; });
				const UEvoSpeciesCellWidget* Cell = Row->GetCell(I);
				if (!Reading || !Cell || Cell->GetSpecies() != Shown[I]) { Why += FString::Printf(TEXT("place %d is wrong; "), I); continue; }
				DangerShown += Reading->bDanger;
				if (UEvoSimulationSubsystem::Get(Sim)->IsPaused() && Cell->GetNumber() != FText::AsNumber(Reading->Count).ToString()) { Why += FString::Printf(TEXT("species %d says %s for %d animals; "), Shown[I], *Cell->GetNumber(), Reading->Count); }
				if (UEvoSimulationSubsystem::Get(Sim)->IsPaused() && Cell->IsInDanger() != Reading->bDanger) { Why += FString::Printf(TEXT("species %d has the wrong colour; "), Shown[I]); }
				if (I > 0 && UEvoSimulationSubsystem::Get(Sim)->IsPaused() && Reading->Count > Living.FindByPredicate([&](const FEvoSpeciesReading& One) { return One.SpeciesId == Shown[I - 1]; })->Count * 1.2f + 1.f) { Why += TEXT("the order is wrong; "); }
			}
			if (Shown.Num() != Row->GetPlaces(Living.Num()) || Shown.Num() < FMath::Min(Living.Num(), 2)) { Why += FString::Printf(TEXT("%d species shown out of %d; "), Shown.Num(), Living.Num()); }
			if (Living.Num() > Shown.Num() && DangerShown < FMath::Min(Danger, Shown.Num() * 2 / 5)) { Why += TEXT("species in danger are left out; "); }
			UE_LOG(LogEvolution, Display, TEXT("  interface species: %d living, %d shown, %d in danger of which %d shown"), Living.Num(), Shown.Num(), Danger, DangerShown);
		}
		else if (Mode == TEXT("arrange"))
		{
			// Which species are shown, on made up numbers: no place changes for a few animals more, and a species in danger comes before a more numerous one.
			auto Of = [](std::initializer_list<TPair<int32, int32>> Counts, std::initializer_list<int32> Danger)
			{
				TArray<FEvoSpeciesReading> Out;
				for (const TPair<int32, int32>& Item : Counts) { FEvoSpeciesReading& Reading = Out.AddDefaulted_GetRef(); Reading.SpeciesId = Item.Key; Reading.Count = Item.Value; }
				for (FEvoSpeciesReading& Reading : Out) { for (const int32 Id : Danger) { Reading.bDanger |= Reading.SpeciesId == Id; } }
				Out.StableSort([](const FEvoSpeciesReading& A, const FEvoSpeciesReading& B) { return A.Count > B.Count; });
				return Out;
			};
			struct FCase { const TCHAR* What; TArray<FEvoSpeciesReading> Living; TArray<int32> Before; TArray<int32> Wanted; };
			const FCase Cases[] = {
				{ TEXT("by number"), Of({ { 0, 20 }, { 1, 90 }, { 2, 50 } }, {}), {}, { 1, 2, 0 } },
				{ TEXT("a few more change nothing"), Of({ { 0, 100 }, { 1, 104 } }, {}), { 0, 1 }, { 0, 1 } },
				{ TEXT("clearly more do"), Of({ { 0, 100 }, { 1, 130 } }, {}), { 0, 1 }, { 1, 0 } },
				{ TEXT("danger comes in"), Of({ { 0, 90 }, { 1, 80 }, { 2, 70 }, { 3, 60 }, { 4, 50 }, { 5, 7 } }, { 5 }), {}, { 0, 1, 2, 3, 5 } },
				{ TEXT("three places stay to the most numerous"), Of({ { 0, 90 }, { 1, 80 }, { 2, 70 }, { 3, 6 }, { 4, 5 }, { 5, 4 }, { 6, 3 } }, { 3, 4, 5, 6 }), {}, { 0, 1, 2, 3, 4 } },
				{ TEXT("a new one takes its place"), Of({ { 0, 90 }, { 1, 40 }, { 2, 60 } }, {}), { 0, 1 }, { 0, 2, 1 } } };
			for (const FCase& Case : Cases)
			{
				const TArray<int32> Got = UEvoSpeciesStripWidget::Arrange(Case.Living, Case.Before, 5);
				if (Got != Case.Wanted) { Why += FString::Printf(TEXT("%s: %s; "), Case.What, *FString::JoinBy(Got, TEXT(" "), [](int32 Id) { return FString::FromInt(Id); })); }
			}
		}
		else if (Mode == TEXT("bar"))
		{
			// The line and each of its buttons keep their place and their size, whatever is open or in hand. The first call takes the reference.
			TArray<FSlateRect> Places = { Hud.GetLine()->GetCachedGeometry().GetRenderBoundingRect() };
			for (const UEvoShelfButtonWidget* Button : Hud.GetLine()->GetButtons()) { Places.Add(Button->GetCachedGeometry().GetRenderBoundingRect()); }
			if (LinePlaces.Num() != Places.Num() || (Args.IsValidIndex(1) && Args[1] == TEXT("start"))) { LinePlaces = Places; }
			for (int32 I = 0; I < Places.Num(); ++I)
			{
				if (!FMath::IsNearlyEqual(Places[I].Left, LinePlaces[I].Left, 0.5f) || !FMath::IsNearlyEqual(Places[I].Right, LinePlaces[I].Right, 0.5f)
					|| !FMath::IsNearlyEqual(Places[I].Top, LinePlaces[I].Top, 0.5f) || !FMath::IsNearlyEqual(Places[I].Bottom, LinePlaces[I].Bottom, 0.5f)) { Why += FString::Printf(TEXT("piece %d moved; "), I); }
			}
			if (Places.Num() != 8) { Why += FString::Printf(TEXT("%d pieces instead of 8"), Places.Num()); }
		}
		else if (Mode == TEXT("tray"))
		{
			// The tray never changes size nor place: list, settings, any family, any tool. Everything it shows stays inside, side by side.
			UEvoToolTrayWidget* Tray = Hud.GetTray();
			const FSlateRect Place = Tray->GetCachedGeometry().GetRenderBoundingRect();
			if (TrayPlace.GetArea() < 1.f || (Args.IsValidIndex(1) && Args[1] == TEXT("start"))) { TrayPlace = Place; }
			auto Same = [](const FSlateRect& A, const FSlateRect& B) { return FMath::Abs(A.Left - B.Left) < 0.6f && FMath::Abs(A.Top - B.Top) < 0.6f && FMath::Abs(A.Right - B.Right) < 0.6f && FMath::Abs(A.Bottom - B.Bottom) < 0.6f; };
			const FSlateRect Line = Hud.GetLine()->GetCachedGeometry().GetRenderBoundingRect();
			if (!Tray->HasAppeared() || !Tray->IsVisible()) { Why = TEXT("no tray on screen"); }
			else if (!Same(Place, TrayPlace)) { Why = FString::Printf(TEXT("the tray stands at %.0f %.0f, %.0f x %.0f instead of %.0f %.0f, %.0f x %.0f"), Place.Left, Place.Top, Place.Right - Place.Left, Place.Bottom - Place.Top, TrayPlace.Left, TrayPlace.Top, TrayPlace.Right - TrayPlace.Left, TrayPlace.Bottom - TrayPlace.Top); }
			else if (FMath::Abs(Place.Bottom - Line.Top) > 2.f) { Why = FString::Printf(TEXT("%.0f pixels between the tray and the line"), Line.Top - Place.Bottom); }
			TArray<TPair<FString, FSlateRect>> Parts;
			auto Look = [&](const UWidget* Widget) { if (Widget && Widget->IsVisible() && Widget->GetCachedGeometry().GetLocalSize().X > 1.) { Parts.Emplace(Widget->GetName(), Widget->GetCachedGeometry().GetRenderBoundingRect()); } };
			if (Player->GetSelectedPower())
			{
				for (const TCHAR* Name : { TEXT("BackButton"), TEXT("Head"), TEXT("WordsPart"), TEXT("PlateauPart"), TEXT("UndoPart"), TEXT("PricePart"), TEXT("GlobalPart") }) { Look(Tray->GetWidgetFromName(Name)); }
				for (const UEvoSettingWidget* Setting : Tray->GetSettings()) { Look(Setting); }
			}
			else { for (const UEvoToolTileWidget* Tile : Tray->GetTiles()) { Look(Tile); } }
			for (int32 I = 0; I < Parts.Num(); ++I)
			{
				const FSlateRect& A = Parts[I].Value;
				if (A.Left < Place.Left - 1.f || A.Right > Place.Right + 1.f || A.Top < Place.Top - 1.f || A.Bottom > Place.Bottom + 1.f) { Why += FString::Printf(TEXT("%s leaves the tray; "), *Parts[I].Key); }
				for (int32 J = 0; J < I; ++J)
				{
					const FSlateRect& B = Parts[J].Value;
					if (FMath::Min(A.Right, B.Right) - FMath::Max(A.Left, B.Left) > 1.5f && FMath::Min(A.Bottom, B.Bottom) - FMath::Max(A.Top, B.Top) > 1.5f) { Why += FString::Printf(TEXT("%s covers %s; "), *Parts[I].Key, *Parts[J].Key); }
				}
			}
			if (Parts.IsEmpty()) { Why += TEXT("the tray is empty; "); }
		}
		else if (Mode == TEXT("stakes"))
		{
			// The card stands beside the zone aimed at, whole on the screen, away from the two edges; it says what the stakes say.
			auto* Card = Cast<UEvoStakesCardWidget>(Hud.GetWidgetFromName(TEXT("StakesCard")));
			const FSlateRect Screen = Hud.GetCachedGeometry().GetRenderBoundingRect(), Place = Card->GetCachedGeometry().GetRenderBoundingRect(), Tray = Hud.GetTray()->GetCachedGeometry().GetRenderBoundingRect();
			const FEvoStakes& Stakes = Player->GetStakes();
			const bool bGlobal = Player->GetSelectedPower() && Player->GetSelectedPower()->IsGlobalTool();
			if (!Card->HasAppeared() || Card->GetRenderOpacity() < 0.9f || !Player->HasStakes()) { Why = TEXT("no card of the stakes"); }
			else if (Place.Left < Screen.Left || Place.Right > Screen.Right || Place.Top < Screen.Top || Place.Bottom > Tray.Top) { Why = FString::Printf(TEXT("the card stands at %.0f %.0f, %.0f x %.0f"), Place.Left, Place.Top, Place.Right - Place.Left, Place.Bottom - Place.Top); }
			else if (Stakes.Title.IsEmpty() && Stakes.Changes.IsEmpty()) { Why = TEXT("the tool has no headline"); }
			else if (!bGlobal)
			{
				// The middle of the zone stays in sight, and a line goes round it.
				const auto& Lines = Cast<UEvoAimWidget>(Hud.GetWidgetFromName(TEXT("Aim")))->GetLines();
				FBox2D Ring(ForceInit);
				for (const FEvoAimLine& Line : Lines) { if (Line.Points.Num() > 4) { for (const FVector2f& Point : Line.Points) { Ring += FVector2D(Point); } } }
				const FVector2D Middle = Ring.bIsValid ? Hud.GetCachedGeometry().LocalToAbsolute(Ring.GetCenter()) : FVector2D::ZeroVector;
				if (!Ring.bIsValid) { Why = TEXT("no ring around the zone"); }
				else if (Place.ContainsPoint(FVector2f(Middle))) { Why = TEXT("the card hides the zone"); }
			}
			int32 Counted = 0, Strained = 0;
			for (const FEvoStakesGroup& Group : Stakes.Groups) { Counted += Group.Count; Strained += Group.Strained; if (Group.Strained > Group.Count || (Group.Strained > 0) == Group.Strain.IsEmpty()) { Why += TEXT("a species is badly counted; "); } }
			if (Counted != Stakes.Animals) { Why += FString::Printf(TEXT("%d animals in the species, %d in the zone; "), Counted, Stakes.Animals); }
			UE_LOG(LogEvolution, Display, TEXT("  interface stakes: \"%s\" %s > %s, %d cells, %d animals of which %d strained"), *Stakes.Title.ToString(), Stakes.Changes.IsEmpty() ? TEXT("") : *Stakes.Changes[0].Before.ToString(),
				Stakes.Changes.IsEmpty() ? TEXT("") : *Stakes.Changes[0].After.ToString(), Stakes.Cells.Num(), Stakes.Animals, Strained);
		}
		else if (Mode == TEXT("lens"))
		{
			// Map shown now, by its name whatever the language.
			const TArray<FEvoHeatmapLayer> Maps = Sim->GetHeatmapLayers();
			const FString Shown = Maps.IsValidIndex(Player->GetHeatmap()) ? Maps[Player->GetHeatmap()].Id.ToString() : FString();
			TSet<FName> Names;
			for (const FEvoHeatmapLayer& Map : Maps) { Names.Add(Map.Id); }
			if (Names.Num() != Maps.Num()) { Why = FString::Printf(TEXT("%d names for %d maps; "), Names.Num(), Maps.Num()); }
			if (Shown != (Args.IsValidIndex(1) ? Args[1] : TEXT("Biomes"))) { Why += FString::Printf(TEXT("the map is %s"), *Shown); }
			// Each tool asks for a map that exists.
			for (const UEvoPowerDefinition* Tool : UEvoPowerSubsystem::Get(&Hud)->GetAvailablePowers()) { if (!Tool->GetLens().IsNone() && !Names.Contains(Tool->GetLens())) { Why += FString::Printf(TEXT("%s asks for the map %s; "), *Tool->GetName(), *Tool->GetLens().ToString()); } }
		}
		else if (Mode == TEXT("axis"))
		{
			// The axis is turned with the mouse: the tilt follows, the year ahead too, and nothing changes on the planet before it is applied.
			UEvoPowerDefinition* Tool = Player->GetSelectedPower();
			const auto* Sky = Tool ? Tool->FindAction<UEvoAction_SetSky>() : nullptr;
			auto* Handle = Cast<UEvoHandle>(Hud.GetWidgetFromName(TEXT("AxisHandle")));
			if (!Sky || !Handle->IsVisible() || !Cast<UUserWidget>(Hud.GetWidgetFromName(TEXT("YearCard")))->IsVisible()) { Why = TEXT("no axis to hold"); }
			else
			{
				const FGeometry& Whole = Hud.GetCachedGeometry();
				const auto& Lines = Cast<UEvoAimWidget>(Hud.GetWidgetFromName(TEXT("Aim")))->GetLines();
				// First line: straight up, away from the middle of the planet.
				const FVector2D Up = (FVector2D(Lines[0].Points[1]) - FVector2D(Lines[0].Points[0])).GetSafeNormal();
				const FVector2D Middle = FVector2D(Lines[0].Points[0]) - Up * (FVector2D::Distance(FVector2D(Lines[0].Points[0]), FVector2D(Lines[0].Points[1])) / 0.32 * 0.92);
				const float Now = Sim->GetSeasonTilt();
				for (const float Wanted : { 0.f, 33.f, 60.f })
				{
					Handle->OnDragged.Broadcast(Whole.LocalToAbsolute(Middle + Up.GetRotated(Wanted) * 420.));
					float Tilt = 0.f, Day = 0.f, Year = 0.f;
					Sky->GetTargets(*Sim, Tilt, Day, Year);
					if (FMath::Abs(Tilt - FMath::Min(Wanted, Sky->MaxTilt)) > 1.01f) { Why += FString::Printf(TEXT("turned to %.0f, it reads %.0f; "), Wanted, Tilt); }
				}
				Handle->OnDragged.Broadcast(Whole.LocalToAbsolute(Middle + Up.GetRotated(33.) * 420.));
				if (Sim->GetSeasonTilt() != Now) { Why += TEXT("the planet changed before being asked; "); }
				// Same yearly supply whatever the tilt, a deeper winter with it, and nothing at the equator.
				float Sum = 0.f;
				for (int32 Month = 0; Month < 12; ++Month) { Sum += UEvoYearCardWidget::GetGrowth(*Sim, Month, 0.95f, 33.f); }
				if (!FMath::IsNearlyEqual(Sum, 12.f, 0.01f) || UEvoYearCardWidget::GetGrowth(*Sim, 0, 0.95f, 33.f) >= UEvoYearCardWidget::GetGrowth(*Sim, 0, 0.95f, 10.f) || UEvoYearCardWidget::GetGrowth(*Sim, 0, 0.95f, 33.f) >= UEvoYearCardWidget::GetGrowth(*Sim, 6, 0.95f, 33.f)
					|| !FMath::IsNearlyEqual(UEvoYearCardWidget::GetGrowth(*Sim, 0, 0.f, 33.f), 1.f)) { Why += FString::Printf(TEXT("the year ahead is wrong (%.2f); "), Sum); }
			}
		}
		else if (Mode == TEXT("lab"))
		{
			// A zone placed: its card asks a question, each answer sets the conditions, and the experiment runs with those of the last one.
			auto* Card = Cast<UEvoLabCardWidget>(Hud.GetWidgetFromName(TEXT("LabCard")));
			const auto* Zone = Player->GetSelectedPower() ? Player->GetSelectedPower()->FindAction<UEvoAction_ExperimentZone>() : nullptr;
			const FSlateRect Screen = Hud.GetCachedGeometry().GetRenderBoundingRect(), Place = Card->GetCachedGeometry().GetRenderBoundingRect(), Tray = Hud.GetTray()->GetCachedGeometry().GetRenderBoundingRect();
			if (!Zone || Player->GetPlacedCell() == INDEX_NONE || !Card->HasAppeared()) { Why = TEXT("no zone placed"); }
			else if (Place.Left < Screen.Left || Place.Right > Screen.Right || Place.Top < Screen.Top || Place.Bottom > Tray.Top) { Why = FString::Printf(TEXT("the card stands at %.0f %.0f, %.0f x %.0f"), Place.Left, Place.Top, Place.Right - Place.Left, Place.Bottom - Place.Top); }
			else if (Card->GetQuestions().Num() != Zone->Questions.Num() + 1 || Zone->Questions.Num() < 3) { Why = TEXT("questions are missing"); }
			else
			{
				for (int32 I = 0; I < Zone->Questions.Num(); ++I)
				{
					Cast<UButton>(Card->GetQuestions()[I]->GetWidgetFromName(TEXT("Button")))->OnClicked.Broadcast();
					if (!Zone->Asks(Zone->Questions[I]) || !Card->GetQuestions()[I]->IsChosen()) { Why += FString::Printf(TEXT("question %d does not set its conditions; "), I); }
				}
				Cast<UButton>(Card->GetQuestions()[1]->GetWidgetFromName(TEXT("Button")))->OnClicked.Broadcast();
				const int32 Zones = Sim->GetExperimentZones().Num();
				const int32 Cell = Player->GetPlacedCell();
				UEvoPowerSubsystem::Get(&Hud)->AddEnergy(100.f);
				Player->RunPlacedTool();
				if (Sim->GetExperimentZones().Num() != Zones + 1 || Sim->GetExperimentZones().Last().CenterCell != Cell || Sim->GetExperimentZones().Last().HuntingFactor != 0.f || !Sim->GetExperimentZones().Last().bExperiment) { Why += TEXT("the experiment that runs is not the one asked; "); }
				if (Player->GetSelectedPower() || Player->GetPlacedCell() != INDEX_NONE) { Why += TEXT("the tool stays in hand; "); }
			}
		}
		else if (Mode == TEXT("centre"))
		{
			// At rest every point between the two edges belongs to the planet, veils included; the edges do not. An announcement answers a click for the time it is there.
			int32 Closed = 0, Points = 0;
			// The goal, on the left, takes a line or two more with a large text.
			const FSlateRect Goal = Hud.GetWidgetFromName(TEXT("ObjectivePanel"))->GetCachedGeometry().GetRenderBoundingRect();
			for (int32 X = 40; X < 1920; X += 40)
			{
				for (int32 Y = X < 400 ? 220 : 140; Y < 820; Y += 40)
				{
					if (Y < 300 && Goal.ContainsPoint(OnScreen(Hud, X, Y))) { continue; }
					// The news keep to the right edge; a click on one leads to it.
					if (Hud.GetNews()->CoversPoint(OnScreen(Hud, X, Y))) { continue; }
					if (Hud.GetBanner()->IsVisible() && Hud.GetBanner()->CoversPoint(OnScreen(Hud, X, Y))) { continue; }
					++Points;
					Closed += Hud.BlocksPlanetAt(OnScreen(Hud, X, Y));
				}
			}
			if (Closed > 0) { Why = FString::Printf(TEXT("%d points out of %d do not answer; "), Closed, Points); }
			const float NewsLeft = Hud.GetNews()->GetCachedGeometry().GetRenderBoundingRect().Left, Whole = Hud.GetCachedGeometry().GetRenderBoundingRect().Right;
			if (Hud.GetNews()->IsVisible() && NewsLeft < Whole - 440.f * Hud.GetCachedGeometry().Scale) { Why += TEXT("the news leave the right edge; "); }
			for (const FVector2D& Edge : { FVector2D(100, 60), FVector2D(960, 85), FVector2D(1860, 50), FVector2D(300, 1020), FVector2D(1400, 1020), FVector2D(1780, 900) })
			{
				if (!Hud.BlocksPlanetAt(OnScreen(Hud, Edge.X, Edge.Y))) { Why += FString::Printf(TEXT("a click at %.0f, %.0f goes through the interface; "), Edge.X, Edge.Y); }
			}
		}
		else if (Mode == TEXT("shelf"))
		{
			// What is open is what was asked for, alone, and its button says so.
			const EEvoShelf Wanted = ShelfOf(Args.IsValidIndex(1) ? Args[1] : TEXT("none"));
			if (Hud.GetShelf() != Wanted) { Why = FString::Printf(TEXT("%s is open; "), ShelfNames[static_cast<int32>(Hud.GetShelf())]); }
			for (const UEvoShelfButtonWidget* Button : Hud.GetLine()->GetButtons())
			{
				if (Button->IsOpen() != (Button->Shelf == Wanted || (Button->Shelf == EEvoShelf::Lenses && Player->GetHeatmap() != 0))) { Why += FString::Printf(TEXT("button %s is wrong; "), ShelfNames[static_cast<int32>(Button->Shelf)]); }
			}
			if (Hud.GetFindTray()->HasAppeared() != (Wanted == EEvoShelf::Species)) { Why += TEXT("the tray that finds animals is wrong; "); }
			if (Wanted == EEvoShelf::Species)
			{
				const FEvoSpecies* Chosen = Sim->FindSpecies(Hud.GetChosenSpecies());
				TArray<FString> Said;
				for (const TCHAR* Name : { TEXT("NameText"), TEXT("PlaceText"), TEXT("StateText") }) { Said.Add(TextOf(FindIn(Hud, TEXT("FindTray"), Name))); }
				if (!Chosen || !Said[0].Contains(Chosen->Name.ToString()) || Said[1].IsEmpty() || Said[2].IsEmpty()) { Why += TEXT("the tray says nothing; "); }
				else { UE_LOG(LogEvolution, Display, TEXT("  interface find: \"%s\" / \"%s\" / \"%s\""), *Said[0], *Said[1], *Said[2]); }
			}
		}
		else if (Mode == TEXT("marks"))
		{
			// A species is lit: each of its herds has its mark over the ground where it lives, or is counted at the edge of the screen. No pill covers another.
			const TConstArrayView<FEvoHerd> Herds = UEvoHerdSubsystem::Get(&Hud)->GetHerds(Hud.GetChosenSpecies());
			const FEvoHexGrid& Grid = Sim->GetGrid();
			const FVector2D Screen = Hud.GetCachedGeometry().GetLocalSize();
			const TArray<FEvoHerdMark>& Marks = Hud.GetMarks()->GetMarks();
			int32 All = 0, Told = 0, Chosen = 0;
			for (const FEvoHerd& Herd : Herds) { All += Herd.Count; }
			// Every herd stands among its animals, and nearly all of them are in a herd: what fills the screen is never told out of sight.
			int32 Living = 0;
			for (const FEvoCreature& C : Sim->GetCreatures()) { Living += C.SpeciesId == Hud.GetChosenSpecies(); }
			for (const FEvoHerd& Herd : Herds)
			{
				const int32 Close = Algo::CountIf(Sim->GetCreatures(), [&](const FEvoCreature& C) { return C.SpeciesId == Herd.SpeciesId && (Grid.GetCellCenter(C.Cell) | Herd.Middle) >= FMath::Cos(2.2f * Grid.GetMeanCellAngle()); });
				if (UEvoSimulationSubsystem::Get(Sim)->IsPaused() && Close == 0) { Why += FString::Printf(TEXT("nobody around the middle of a herd of %d; "), Herd.Count); }
			}
			if (UEvoSimulationSubsystem::Get(Sim)->IsPaused() && (All > Living || All < 0.7f * Living)) { Why += FString::Printf(TEXT("%d animals in herds out of %d; "), All, Living); }
			for (int32 I = 0; I < Marks.Num(); ++I)
			{
				const FEvoHerdMark& Mark = Marks[I];
				if (!Herds.IsValidIndex(Mark.Herd)) { Why += TEXT("a mark has no herd; "); continue; }
				Told += Herds[Mark.Herd].Count;
				Chosen += Mark.bChosen;
				// While time runs, the herds have been counted again since the marks were drawn.
				if (UEvoSimulationSubsystem::Get(Sim)->IsPaused() && Mark.Number.ToString() != FText::AsNumber(Herds[Mark.Herd].Count).ToString()) { Why += FString::Printf(TEXT("a mark says %s for %d; "), *Mark.Number.ToString(), Herds[Mark.Herd].Count); }
				const int32 Under = GroundAt(*Player, Hud, Mark.Foot);
				double Away = 99.;
				for (int32 J = 0; J < Herds.Num() && Under != INDEX_NONE; ++J)
				{
					if (J == Mark.Herd || !UEvoSimulationSubsystem::Get(Sim)->IsPaused()) { Away = FMath::Min(Away, FMath::Acos(FMath::Clamp(double(Grid.GetCellCenter(Under) | Herds[J].Middle), -1., 1.)) / Grid.GetMeanCellAngle()); }
				}
				if (Away > (UEvoSimulationSubsystem::Get(Sim)->IsPaused() ? 1.6 : 3.)) { Why += FString::Printf(TEXT("a mark stands %.1f cells away from its herd; "), Away); }
				if (Mark.Pill.Min.X < 0. || Mark.Pill.Max.X > Screen.X || Mark.Pill.Min.Y < 0. || Mark.Pill.Max.Y > Mark.Foot.Y) { Why += TEXT("a pill is cut; "); }
				for (int32 J = 0; J < I; ++J) { if (Marks[J].Pill.Intersect(Mark.Pill)) { Why += FString::Printf(TEXT("the pills of %s and %s overlap; "), *Mark.Number.ToString(), *Marks[J].Number.ToString()); } }
			}
			const auto* Edge = Cast<UEvoUserWidget>(Hud.GetWidgetFromName(TEXT("EdgeCard")));
			const int32 Hidden = Edge->HasAppeared() ? FCString::Atoi(*TextOf(FindIn(Hud, TEXT("EdgeCard"), TEXT("CountText"))).Replace(TEXT("\u202F"), TEXT("")).Replace(TEXT("\u00A0"), TEXT("")).Replace(TEXT(","), TEXT(""))) : 0;
			if (Herds.IsEmpty()) { Why += TEXT("no herd; "); }
			if (UEvoSimulationSubsystem::Get(Sim)->IsPaused() && Told + Hidden != All) { Why += FString::Printf(TEXT("%d on marks and %d at the edge out of %d; "), Told, Hidden, All); }
			if (Chosen > 1 || (Marks.Num() == Herds.Num() && Chosen != 1)) { Why += FString::Printf(TEXT("%d marks chosen; "), Chosen); }
			UE_LOG(LogEvolution, Display, TEXT("  interface marks: %d herds (largest %d), %d marks, %d animals out of sight of %d in herds, %d living (%s)"), Herds.Num(), Herds.IsEmpty() ? 0 : Herds[0].Count, Marks.Num(), Hidden, All, Living, *TextOf(FindIn(Hud, TEXT("EdgeCard"), TEXT("WhereText"))));
		}
		else if (Mode == TEXT("herd"))
		{
			// The herd the tray speaks of (second argument: its place) stands in the middle of the screen.
			const TConstArrayView<FEvoHerd> Herds = UEvoHerdSubsystem::Get(&Hud)->GetHerds(Hud.GetChosenSpecies());
			const int32 Now = Hud.GetFindTray()->GetHerd(), Wanted = Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) - 1 : Now;
			if (!Herds.IsValidIndex(Now)) { Why = TEXT("no herd is chosen"); }
			else
			{
				const double Away = AwayFrom(*Player, FVector(Herds[Now].Middle)) / FMath::RadiansToDegrees(Sim->GetGrid().GetMeanCellAngle());
				if (Now != Wanted % Herds.Num()) { Why = FString::Printf(TEXT("herd %d of %d instead of %d; "), Now + 1, Herds.Num(), Wanted + 1); }
				if (Away > 2.5) { Why += FString::Printf(TEXT("the camera looks %.1f cells away; "), Away); }
			}
		}
		else if (Mode == TEXT("search"))
		{
			// The last search led to an animal that answers it, and its card is open.
			const FString Kind = Args.IsValidIndex(1) ? Args[1] : TEXT("random");
			const EEvoSearch Search = Kind == TEXT("hungry") ? EEvoSearch::Hungry : Kind == TEXT("young") ? EEvoSearch::Young : Kind == TEXT("hunters") ? EEvoSearch::Hunters : EEvoSearch::Random;
			const TArray<int32> Ids = UEvoFindTrayWidget::Find(*Sim, Search);
			const FEvoCreature* Animal = Sim->FindCreature(Player->GetSelectedCreature());
			if (!Animal) { Why = TEXT("no animal is shown"); }
			else if (!Ids.Contains(Animal->Id)) { Why = TEXT("this animal does not answer the search"); }
			else if (Hud.GetShelf() == EEvoShelf::Species && Hud.GetChosenSpecies() != Animal->SpeciesId) { Why = TEXT("the tray speaks of another species"); }
			UE_LOG(LogEvolution, Display, TEXT("  interface search: %d animals for %s"), Ids.Num(), *Kind);
		}
		else if (Mode == TEXT("card"))
		{
			// The card of the animal met: whole on the screen, tied to it, never over it, and it says who, what it wants and what it lacks.
			auto* Card = Cast<UEvoAnimalCardWidget>(Hud.GetWidgetFromName(TEXT("AnimalCard")));
			const FSlateRect Screen = Hud.GetCachedGeometry().GetRenderBoundingRect(), Place = Card->GetCachedGeometry().GetRenderBoundingRect(), Tray = Hud.GetFindTray()->GetCachedGeometry().GetRenderBoundingRect(), Line = Hud.GetLine()->GetCachedGeometry().GetRenderBoundingRect();
			const FEvoCreature* Animal = Sim->FindCreature(Player->GetSelectedCreature());
			FVector2D Body;
			float Reach = 0.f;
			const FEvoProjector View(*Player, Hud.GetCachedGeometry());
			if (!Animal || !Card->HasAppeared() || Card->GetRenderOpacity() < 0.9f)
			{
				Why = TEXT("no card on screen");
				FVector Where;
				const AEvoOrbitCameraPawn* Camera = Player->GetCameraPawn();
				const AEvoPlanet* Planet = Player->GetPlanet();
				if (Animal && Camera && Planet && Planet->GetCreatureLocation(Animal->Id, Where))
				{
					const double Gap = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Camera->GetFocusDirection() | (Where - Planet->GetPlanetCenter()).GetSafeNormal(), -1., 1.)));
					Why += FString::Printf(TEXT(": the camera %s, %.1f degrees from the animal"), Camera->IsFlying() ? TEXT("is still flying") : TEXT("has stopped"), Gap);
				}
			}
			else if (Card->GetCreature() != Animal->Id || (Args.IsValidIndex(1) && Args[1] == TEXT("followed") && Player->GetFollowedCreature() != Animal->Id)) { Why = TEXT("the card speaks of another animal"); }
			else if (!Hud.LocateAnimal(View, Animal->Id, Body, Reach)) { Why = TEXT("the animal is out of sight"); }
			else
			{
				const FVector2D On = Hud.GetCachedGeometry().LocalToAbsolute(Body);
				const float Low = Hud.GetShelf() == EEvoShelf::Species ? Tray.Top : Line.Top;
				if (Place.Left < Screen.Left || Place.Right > Screen.Right || Place.Top < Screen.Top || Place.Bottom > Low) { Why += FString::Printf(TEXT("the card stands at %.0f %.0f, %.0f x %.0f; "), Place.Left, Place.Top, Place.Right - Place.Left, Place.Bottom - Place.Top); }
				if (Place.ExtendBy(FMargin(4.f)).ContainsPoint(FVector2f(On))) { Why += TEXT("the card hides the animal; "); }
				for (const TCHAR* Name : { TEXT("WhoText"), TEXT("PlaceText"), TEXT("WantText"), TEXT("Need0"), TEXT("NeedWord0"), TEXT("Need1"), TEXT("Need2"), TEXT("KinText") }) { if (TextOf(Card->GetWidgetFromName(Name)).IsEmpty()) { Why += FString::Printf(TEXT("%s is empty; "), Name); } }
				// Read again now: it may just have grown up.
				const_cast<UEvoAnimalCardWidget*>(Card)->RefreshNow();
				if (Card->GetWho().ToString() != EvoNames::Of(Animal->Id).ToString() || TextOf(Card->GetWidgetFromName(TEXT("WhoText"))) != EvoTell::Who(*Sim, *Animal).ToString()) { Why += TEXT("another name; "); }
				// A ring closed around its feet, and a line that reaches the card.
				bool bRing = false, bThread = false;
				for (const FEvoAimLine& One : Cast<UEvoAimWidget>(Hud.GetWidgetFromName(TEXT("Aim")))->GetLines())
				{
					bRing |= One.Points.Num() == 57 && One.Points[0].Equals(One.Points.Last(), 0.5f);
					const float End = One.Points.IsEmpty() ? 0.f : float(Hud.GetCachedGeometry().LocalToAbsolute(FVector2D(One.Points.Last())).X);
					bThread |= One.Points.Num() == 3 && (FMath::Abs(End - Place.Left) < 3.f || FMath::Abs(End - Place.Right) < 3.f);
				}
				if (!bRing) { Why += TEXT("no ring at its feet; "); }
				if (!bThread) { Why += TEXT("no thread to the card; "); }
				UE_LOG(LogEvolution, Display, TEXT("  interface card: \"%s\" / \"%s\" / \"%s\" / \"%s\""), *TextOf(Card->GetWidgetFromName(TEXT("WhoText"))), *TextOf(Card->GetWidgetFromName(TEXT("PlaceText"))), *TextOf(Card->GetWidgetFromName(TEXT("WantText"))), *TextOf(Card->GetWidgetFromName(TEXT("KinText"))));
			}
		}
		else if (Mode == TEXT("edge"))
		{
			// It has walked out of the frame, on this side of the planet: its card waits at the edge, whole, with a thread that leads out of the screen.
			const auto* Card = Cast<UEvoAnimalCardWidget>(Hud.GetWidgetFromName(TEXT("AnimalCard")));
			const FVector2D Screen = Hud.GetCachedGeometry().GetLocalSize();
			const FSlateRect Whole = Hud.GetCachedGeometry().GetRenderBoundingRect(), Place = Card->GetCachedGeometry().GetRenderBoundingRect();
			FVector2D Body = FVector2D::ZeroVector;
			float Reach = 0.f;
			const bool bFront = Hud.LocateAnimal(FEvoProjector(*Player, Hud.GetCachedGeometry()), Player->GetSelectedCreature(), Body, Reach);
			const TArray<FEvoAimLine>& Lines = Cast<UEvoAimWidget>(Hud.GetWidgetFromName(TEXT("Aim")))->GetLines();
			const FEvoAimLine* Thread = Lines.FindByPredicate([](const FEvoAimLine& One) { return One.Points.Num() == 3; });
			if (!bFront || (Body.X > 0. && Body.X < Screen.X && Body.Y > 0. && Body.Y < Screen.Y - 124.)) { Why = TEXT("the animal is not out of the frame"); }
			else if (!Card->HasAppeared()) { Why = TEXT("the card is closed"); }
			else if (Place.Left < Whole.Left || Place.Right > Whole.Right || Place.Top < Whole.Top || Place.Bottom > Whole.Bottom) { Why = TEXT("the card is cut"); }
			else if (!Thread) { Why = TEXT("no thread to the edge"); }
		}
		else if (Mode == TEXT("nocard"))
		{
			// Closed, nothing left of it over the world. After a death (second argument): the game says why.
			const auto* Card = Cast<UEvoAnimalCardWidget>(Hud.GetWidgetFromName(TEXT("AnimalCard")));
			const int32 Lines = Cast<UEvoAimWidget>(Hud.GetWidgetFromName(TEXT("Aim")))->GetLines().Num();
			if (Card->IsVisible() || Player->GetSelectedCreature() != INDEX_NONE || Player->GetFollowedCreature() != INDEX_NONE) { Why = TEXT("the card is still there"); }
			else if (Lines > 0) { Why = FString::Printf(TEXT("%d lines are left"), Lines); }
			if (Args.IsValidIndex(1) && Args[1] == TEXT("dead"))
			{
				const FString Said = Player->GetStatusMessage().ToString();
				if (Said.IsEmpty()) { Why += TEXT("nothing is said; "); }
				UE_LOG(LogEvolution, Display, TEXT("  interface death: \"%s\""), *Said);
			}
		}
		else if (Mode == TEXT("legend"))
		{
			// Every map in turn: its legend gives its name, its sentence, and either its scale with two bounds or its kinds; those the animals stand or not
			// place the species on the scale. The large card with the tray, the small one without (second argument: small).
			const bool bSmall = Args.IsValidIndex(1) && Args[1] == TEXT("small");
			auto* Card = Cast<UEvoLensLegendWidget>(Hud.GetWidgetFromName(bSmall ? TEXT("LensKey") : TEXT("Legend")));
			const TArray<FEvoHeatmapLayer> Maps = Sim->GetHeatmapLayers();
			const int32 Original = Player->GetHeatmap();
			int32 Scales = 0, ByKind = 0, Placed = 0;
			for (int32 I = 1; I < Maps.Num(); ++I)
			{
				Player->SetHeatmap(I);
				Card->RefreshNow();
				const FString Id = Maps[I].Id.ToString();
				if (TextOf(Card->GetWidgetFromName(TEXT("NameText"))).IsEmpty() || (!bSmall && TextOf(Card->GetWidgetFromName(TEXT("NoteText"))).IsEmpty())) { Why += Id + TEXT(" has no name or no sentence; "); }
				if (Card->GetWidgetFromName(TEXT("ScalePart"))->GetVisibility() != ESlateVisibility::Collapsed)
				{
					++Scales;
					const FString Low = TextOf(Card->GetWidgetFromName(TEXT("LowText"))), High = TextOf(Card->GetWidgetFromName(TEXT("HighText")));
					if (Low.IsEmpty() || High.IsEmpty() || Low == High) { Why += FString::Printf(TEXT("%s goes from \"%s\" to \"%s\"; "), *Id, *Low, *High); }
				}
				else
				{
					++ByKind;
					if (Card->GetWidgetFromName(TEXT("Kind0"))->GetVisibility() == ESlateVisibility::Collapsed || Card->GetWidgetFromName(TEXT("Kind1"))->GetVisibility() == ESlateVisibility::Collapsed) { Why += Id + TEXT(" tells no kind; "); }
				}
				if (Card->GetRows() > 0) { ++Placed; }
				if (!bSmall && Maps[I].Source == EEvoHeatmapSource::Factor && Card->GetRows() != FMath::Min(5, Hud.GetLine()->GetSpecies()->GetShown().Num())) { Why += FString::Printf(TEXT("%s places %d species; "), *Id, Card->GetRows()); }
			}
			Player->SetHeatmap(Original);
			Card->RefreshNow();
			if (ByKind != 3 || Scales != Maps.Num() - 4) { Why += FString::Printf(TEXT("%d scales and %d maps by kinds; "), Scales, ByKind); }
			if (!bSmall && Placed != 4) { Why += FString::Printf(TEXT("%d maps with species on their scale; "), Placed); }
			// Ranges are read on the animals themselves: a wider body of tolerance gives a wider bar.
			for (const FEvoStandingRange& Range : UEvoLensLegendWidget::MeasureRanges(*Sim, Sim->FindFactor(TEXT("Temperature")), Hud.GetLine()->GetSpecies()->GetShown())) { if (Range.High - Range.Low < 1.f) { Why += FString::Printf(TEXT("species %d stands from %.0f to %.0f; "), Range.SpeciesId, Range.Low, Range.High); } }
			UE_LOG(LogEvolution, Display, TEXT("  interface legend: %d scales, %d maps by kinds, %d with the species"), Scales, ByKind, Placed);
		}
		else if (Mode == TEXT("place"))
		{
			// The place under the mouse: a card tied to it, whole, beside it, that never stops a click; a sentence first, three gauges with their word.
			const UEvoPlaceCardWidget* Card = Hud.GetPlaceCard();
			const FSlateRect Screen = Hud.GetCachedGeometry().GetRenderBoundingRect(), Place = Card->GetCachedGeometry().GetRenderBoundingRect(), Line = Hud.GetLine()->GetCachedGeometry().GetRenderBoundingRect();
			auto Said = [Card](const TCHAR* Name) { return TextOf(const_cast<UEvoPlaceCardWidget*>(Card)->GetWidgetFromName(Name)); };
			if (!Card->HasAppeared() || Card->GetRenderOpacity() < 0.9f || Card->GetCell() != Player->GetHoveredCell()) { Why = TEXT("no reading of this place"); }
			else
			{
				if (Place.Left < Screen.Left || Place.Right > Screen.Right || Place.Top < Screen.Top || Place.Bottom > Line.Top) { Why += FString::Printf(TEXT("the card stands at %.0f %.0f, %.0f x %.0f; "), Place.Left, Place.Top, Place.Right - Place.Left, Place.Bottom - Place.Top); }
				if (Hud.BlocksPlanetAt(FVector2D((Place.Left + Place.Right) * 0.5, (Place.Top + Place.Bottom) * 0.5))) { Why += TEXT("the card stops the clicks; "); }
				for (const TCHAR* Name : { TEXT("TitleText"), TEXT("WhereText"), TEXT("GaugeValue0"), TEXT("GaugeWord0"), TEXT("GaugeValue1"), TEXT("GaugeWord1"), TEXT("GaugeValue2"), TEXT("GaugeWord2") }) { if (Said(Name).IsEmpty()) { Why += FString::Printf(TEXT("%s is empty; "), Name); } }
				bool bCircle = false;
				for (const FEvoAimLine& One : Cast<UEvoAimWidget>(Hud.GetWidgetFromName(TEXT("Aim")))->GetLines())
				{
					bCircle |= One.Points.Num() == 41;
					for (const FVector2f& Point : One.Points) { if (One.Points.Num() == 41 && Place.ContainsPoint(FVector2f(Hud.GetCachedGeometry().LocalToAbsolute(FVector2D(Point))))) { Why += TEXT("the card hides the place; "); break; } }
				}
				if (!bCircle) { Why += TEXT("no circle around the place; "); }
				UE_LOG(LogEvolution, Display, TEXT("  interface place: cell %d \"%s\" / \"%s\" / %s %s, %s %s, %s %s / \"%s\" / %d species could live there"), Card->GetCell(), *Said(TEXT("TitleText")), *Said(TEXT("WhereText")), *Said(TEXT("GaugeValue0")), *Said(TEXT("GaugeWord0")),
					*Said(TEXT("GaugeValue1")), *Said(TEXT("GaugeWord1")), *Said(TEXT("GaugeValue2")), *Said(TEXT("GaugeWord2")), *Said(TEXT("LensText")).Replace(TEXT("\n"), TEXT(" | ")), Card->GetSpecies().Num());
			}
		}
		else if (Mode == TEXT("places"))
		{
			// The whole planet read cell by cell, under every map: each place gets a sentence, and the sentences tell the places apart. Nothing changes.
			const uint32 Before = Sim->ComputeStateChecksum();
			const TArray<FEvoHeatmapLayer> Maps = Sim->GetHeatmapLayers();
			TMap<FString, int32> Titles;
			int32 Empty = 0, Lived = 0, Livable = 0, Told = 0;
			const double Start = FPlatformTime::Seconds();
			TArray<const FEvoCreature*> Models;
			for (const FEvoSpeciesReading& One : UEvoCensusSubsystem::Get(&Hud)->GetLiving()) { if (const FEvoCreature* Model = UEvoCensusSubsystem::Get(&Hud)->FindModel(One.SpeciesId)) { Models.Add(Model); } }
			for (int32 Cell = 0; Cell < Sim->GetNumCells(); Cell += 3)
			{
				const FEvoPlaceReading Reading = EvoPlace::Read(*Sim, Cell, &Maps[Cell % Maps.Num()]);
				++Titles.FindOrAdd(Reading.Title.ToString());
				Empty += Reading.Title.IsEmpty() || Reading.Where.IsEmpty() || Reading.Gauges.Num() != 3;
				Told += !Reading.Lens.IsEmpty();
			}
			const double Each = 1000. * (FPlatformTime::Seconds() - Start) / FMath::Max(1, Sim->GetNumCells() / 3);
			// Where the animals are, most of the time their own species could live: the reading and the simulation agree.
			for (const FEvoCreature* Model : Models)
			{
				for (const FEvoCreature& C : Sim->GetCreatures()) { if (C.SpeciesId == Model->SpeciesId) { ++Lived; Livable += Sim->CouldLive(*Model, C.Cell); } }
			}
			FString List;
			for (const TPair<FString, int32>& Item : Titles) { List += FString::Printf(TEXT(" \"%s\" %d,"), *Item.Key, Item.Value); }
			if (Empty > 0) { Why += FString::Printf(TEXT("%d places say nothing; "), Empty); }
			if (Titles.Num() < 6) { Why += TEXT("the sentences do not tell the places apart; "); }
			if (Lived > 0 && Livable < 0.5f * Lived) { Why += FString::Printf(TEXT("%d animals of %d live where the card says they could not; "), Lived - Livable, Lived); }
			if (Before != Sim->ComputeStateChecksum()) { Why += TEXT("reading changed the world; "); }
			UE_LOG(LogEvolution, Display, TEXT("  interface places: %.3f ms each, %d told by a map, %d animals of %d where their species could live;%s"), Each, Told, Livable, Lived, *List);
		}
		else if (Mode == TEXT("noplace"))
		{
			if (Hud.GetPlaceCard()->IsVisible()) { Why = TEXT("the card is still there"); }
		}
		else if (Mode == TEXT("life"))
		{
			// "Know more": the sheet of the animal of the card, under the same name.
			if (!Hud.GetAnimalPage()->IsOpen() || Hud.GetAnimalPage()->GetCreature() != Player->GetSelectedCreature()) { Why = TEXT("the sheet is not open on this animal"); }
		}
		else if (Mode == TEXT("pick"))
		{
			// The mouse on each animal in sight finds it, or another one drawn closer to the mouse. Then on bare ground: none.
			const FEvoProjector View(*Player, Hud.GetCachedGeometry());
			int32 Tried = 0, Others = 0, Missed = 0;
			double Seconds = 0.;
			for (const FEvoCreature& C : Sim->GetCreatures())
			{
				FVector2D Body, Other;
				float Reach = 0.f, Reach2 = 0.f;
				if (!Hud.LocateAnimal(View, C.Id, Body, Reach) || Tried >= 60) { continue; }
				const FVector2D On = Hud.GetCachedGeometry().LocalToAbsolute(Body);
				const int32 Ground = GroundAt(*Player, Hud, Body);
				if (Ground == INDEX_NONE || !Hud.GetCachedGeometry().IsUnderLocation(On) || Hud.BlocksPlanetAt(On)) { continue; }
				Hud.SetTestMouse(On);
				const double Start = FPlatformTime::Seconds();
				const int32 Found = Hud.FindAnimal(Ground);
				Seconds += FPlatformTime::Seconds() - Start;
				++Tried;
				if (Found == C.Id) { continue; }
				if (Found != INDEX_NONE && Hud.LocateAnimal(View, Found, Other, Reach2) && FVector2D::Distance(Other, Body) <= FMath::Max(Reach2 * 1.1f, 18.f)) { ++Others; }
				else { ++Missed; }
			}
			Hud.SetTestMouse({});
			if (Tried < 2) { Why = FString::Printf(TEXT("only %d animals in sight"), Tried); }
			if (Missed > 0) { Why += FString::Printf(TEXT("%d animals are missed; "), Missed); }
			if (Others * 2 > Tried) { Why += FString::Printf(TEXT("%d animals hidden by others; "), Others); }
			UE_LOG(LogEvolution, Display, TEXT("  interface pick: %d animals tried, %d behind another, %d missed, %.3f ms each"), Tried, Others, Missed, 1000. * Seconds / FMath::Max(Tried, 1));
		}
		else if (Mode == TEXT("tip"))
		{
			// The piece under the mouse is explained, whole on the screen, and the card never stands over it.
			const FSlateRect Screen = Hud.GetCachedGeometry().GetRenderBoundingRect(), Card = Hud.GetTip()->GetCachedGeometry().GetRenderBoundingRect();
			if (!Hud.GetTip()->HasAppeared() || Hud.GetTip()->GetTitle().IsEmpty()) { Why = TEXT("nothing is explained: ") + Hud.DescribeHover(); }
			else if (Card.Left < Screen.Left || Card.Top < Screen.Top || Card.Right > Screen.Right || Card.Bottom > Screen.Bottom) { Why = TEXT("the card is cut"); }
			else { UE_LOG(LogEvolution, Display, TEXT("  interface tip: \"%s\""), *Hud.GetTip()->GetTitle()); }
		}
		else if (Mode == TEXT("season"))
		{
			// Twelve parts of a year in their order, the other side half a year away, and a year that goes on when its length changes.
			const TArray<float>& Sides = Sim->GetWorldFields().SeasonLatitude;
			const int32 North = Sides.IndexOfByKey(FMath::Max(Sides)), South = Sides.IndexOfByKey(FMath::Min(Sides));
			TArray<FString> Names;
			const int32 YearBefore = Sim->GetYear();
			const FString SeasonBefore = Sim->DescribeSeason(North).ToString();
			Sim->SetSky(20.f, 0.f, 60.f);
			if (Sim->GetYear() != YearBefore || Sim->DescribeSeason(North).ToString() != SeasonBefore) { Why += FString::Printf(TEXT("a new length of the year jumps from year %d to %d; "), YearBefore, Sim->GetYear()); }
			for (int32 I = 0; I < 24; ++I)
			{
				Sim->RunFor(5.f);
				Names.Add(Sim->DescribeSeason(North).ToString());
				if (I >= 6 && Sim->DescribeSeason(South).ToString() != Names[I - 6]) { Why += FString::Printf(TEXT("the south reads \"%s\" half a year after \"%s\"; "), *Sim->DescribeSeason(South).ToString(), *Names[I - 6]); }
			}
			for (int32 I = 0; I < 12; ++I)
			{
				if (Names[I] != Names[I + 12] || (I > 0 && Names[I] == Names[I - 1])) { Why += FString::Printf(TEXT("month %d is wrong; "), I); }
			}
			if (TSet<FString>(Names).Num() != 12) { Why += FString::Printf(TEXT("%d names in a year; "), TSet<FString>(Names).Num()); }
			if (Sim->GetYear() != YearBefore + 2) { Why += FString::Printf(TEXT("two years later it is year %d after year %d; "), Sim->GetYear(), YearBefore); }
			UE_LOG(LogEvolution, Display, TEXT("  interface season: %s"), *FString::Join(TArrayView<FString>(Names).Left(12), TEXT(", ")));
			Sim->SetSky(0.f, 0.f, 0.f);
			if (!Sim->DescribeSeason(North).IsEmpty()) { Why += TEXT("a planet without tilt has seasons; "); }
			Sim->SetSky(-1.f, 0.f, 0.f);
		}
		else if (Mode == TEXT("objective"))
		{
			// One species: the goal and the line of the species give the same number, and the gauge its share.
			const FString Goal = TextOf(FindIn(Hud, TEXT("ObjectivePanel"), TEXT("ValueText")));
			const UEvoSpeciesCellWidget* First = Hud.GetLine()->GetSpecies()->GetCell(0);
			const FString Count = First ? First->GetNumber() : FString();
			const auto* Gauge = Cast<UEvoTrack>(FindIn(Hud, TEXT("ObjectivePanel"), TEXT("Gauge")));
			int32 Species = 0;
			for (const FEvoSpecies& S : Sim->GetAllSpecies()) { Species += S.bExtinct ? 0 : 1; }
			if (Species != 1) { Why = TEXT("needs a single species"); }
			else if (Count.IsEmpty() || Goal != Count) { Why = FString::Printf(TEXT("goal \"%s\", species \"%s\""), *Goal, *Count); }
			else if (!Gauge || Gauge->GetValue() <= 0.f || Gauge->GetValue() > 1.f) { Why = TEXT("the gauge is empty"); }
		}
		else if (Mode == TEXT("dead"))
		{
			// Nothing lives any more: said in place of the species.
			const auto* Said = Cast<UTextBlock>(Hud.GetLine()->GetSpecies()->GetWidgetFromName(TEXT("EmptyText")));
			if (Sim->GetTotalPopulation() != 0) { Why = TEXT("something still lives"); }
			else if (!Said || !Said->IsVisible() || !Said->GetText().EqualTo(NSLOCTEXT("EvoLine", "NothingLives", "Nothing lives any more. What now?"))) { Why = FString::Printf(TEXT("the line says \"%s\""), *TextOf(Said)); }
		}
		else if (!EvoPageTests::Run(Args, Hud, Why)) { return false; }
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
			const auto* Sim = UEvoSimulation::Get(World);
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
	static FAutoConsoleCommandWithWorldAndArgs ClickCommand(TEXT("evo.Click"), TEXT("evo.Click <button> or <piece of the HUD>.<piece>.<button>: clicks a button shown on screen, by the name it has in its Widget Blueprint"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			TArray<FString> Path;
			if (!Args.IsEmpty()) { Args[0].ParseIntoArray(Path, TEXT(".")); }
			const auto* Player = PlayerOf(World);
			UWidget* At = Path.Num() > 1 && Player ? Player->GetHUDWidget() : nullptr;
			for (const FString& Step : Path)
			{
				if (Path.Num() == 1) { At = FindOnScreen(World, Step); break; }
				const auto* Inside = Cast<UUserWidget>(At);
				At = Inside && Inside->IsVisible() ? Inside->GetWidgetFromName(*Step) : nullptr;
			}
			auto* Button = Cast<UButton>(At);
			if (Button && Button->GetIsEnabled()) { Button->OnClicked.Broadcast(); }
			else { UE_LOG(LogEvolution, Error, TEXT("evo.Click: no button %s on screen"), Args.IsEmpty() ? TEXT("") : *Args[0]); }
		}));

	/** What the player clicks on the bottom line: a family, the lenses, a portrait. */
	static FAutoConsoleCommandWithWorldAndArgs ShelfCommand(TEXT("evo.Shelf"), TEXT("evo.Shelf land|climate|plants|animals|wonders|lab|lenses: clicks a button of the bottom line; evo.Shelf species <place>: clicks a portrait (0: the first)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Player = PlayerOf(World);
			UEvoBottomLineWidget* Line = Player && Player->GetHUDWidget() ? Player->GetHUDWidget()->GetLine() : nullptr;
			if (!Line || Args.IsEmpty()) { return; }
			const EEvoShelf Shelf = ShelfOf(Args[0]);
			UButton* Button = nullptr;
			if (Shelf == EEvoShelf::Species)
			{
				const UEvoSpeciesCellWidget* Cell = Line->GetSpecies()->GetCell(Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : 0);
				Button = Cell ? Cast<UButton>(Cell->GetWidgetFromName(TEXT("Button"))) : nullptr;
			}
			for (const UEvoShelfButtonWidget* One : Line->GetButtons()) { if (One->Shelf == Shelf) { Button = Cast<UButton>(One->GetWidgetFromName(TEXT("Button"))); } }
			if (Button) { Button->OnClicked.Broadcast(); }
			else { UE_LOG(LogEvolution, Error, TEXT("evo.Shelf: no button %s"), *Args[0]); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs LensCommand(TEXT("evo.Lens"), TEXT("evo.Lens <Id>: shows a map by its name (Temperature, Scent.Prey, Biomes...); without a name, lists them in the order of the tray"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Player = PlayerOf(World);
			const auto* Sim = UEvoSimulation::Get(World);
			if (!Player || !Sim || !Sim->HasWorld()) { return; }
			const TArray<FEvoHeatmapLayer> Maps = Sim->GetHeatmapLayers();
			if (Args.IsEmpty()) { for (const FEvoLens& Lens : UEvoLensSet::Get().Arrange(Maps)) { UE_LOG(LogEvolution, Display, TEXT("  %s / %s / %s"), *UEvoLensSet::GetFamilyName(Lens.Family).ToString(), *Maps[Lens.Map].Id.ToString(), *Lens.Word.ToString()); } return; }
			const int32 Map = Maps.IndexOfByPredicate([&Args](const FEvoHeatmapLayer& One) { return One.Id == FName(*Args[0]); });
			if (Map == INDEX_NONE) { UE_LOG(LogEvolution, Error, TEXT("evo.Lens: no map %s"), *Args[0]); return; }
			Player->SetHeatmap(Map);
		}));

	/** Clicks the planet with the tool in hand, where the checks aim (evo.TestUI aim). */
	static FAutoConsoleCommandWithWorldAndArgs UseCommand(TEXT("evo.UseTool"), TEXT("evo.UseTool: one click of the tool in hand on the cell aimed at by evo.TestUI aim"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Player = PlayerOf(World);
			if (Player && Player->GetHoveredCell() != INDEX_NONE) { const int32 Cell = Player->GetHoveredCell(); Player->TestStroke({ Cell }); Player->SetTestCell(Cell); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs HoverCommand(TEXT("evo.Hover"), TEXT("evo.Hover <x> <y>: the mouse of the checks rests there, on a screen of 1920 x 1080; evo.Hover on <Widget>: on a piece of the interface; evo.Hover animal|ground|mark: on the animal closest to the middle, on bare ground, on the mark of a herd; evo.Hover sign: on a news planted in the world; evo.Hover off: nowhere"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Player = PlayerOf(World);
			UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			if (!Hud) { return; }
			const FString Kind = Args.IsEmpty() ? FString() : Args[0];
			const FGeometry& Whole = Hud->GetCachedGeometry();
			const auto* Sim = UEvoSimulation::Get(World);
			if (Kind == TEXT("on"))
			{
				// The middle of a piece of the interface, wherever the shape of the screen puts it.
				const UWidget* Piece = Args.IsValidIndex(1) ? FindOnScreen(World, Args[1]) : nullptr;
				if (!Piece) { UE_LOG(LogEvolution, Warning, TEXT("evo.Hover: no %s on the screen"), Args.IsValidIndex(1) ? *Args[1] : TEXT("name")); return; }
				const FGeometry& Place = Piece->GetCachedGeometry();
				Hud->SetTestMouse(FVector2D(Place.LocalToAbsolute(Place.GetLocalSize() * 0.5f)));
				return;
			}
			if (Kind == TEXT("animal") || Kind == TEXT("ground"))
			{
				// The animal closest to the middle of the screen, or a point of the planet with no animal around.
				const FEvoProjector View(*Player, Whole);
				FVector2D Best(-1., -1.);
				double Nearest = MAX_dbl;
				auto Free = [&](const FVector2D& Point) { return Whole.IsUnderLocation(Whole.LocalToAbsolute(Point)) && Hud->GetSigns()->GetHerdAt(FVector2D(Whole.LocalToAbsolute(Point))) == INDEX_NONE && !Hud->BlocksPlanetAt(Whole.LocalToAbsolute(Point)) && GroundAt(*Player, *Hud, Point) != INDEX_NONE; };
				if (Kind == TEXT("animal"))
				{
					for (const FEvoCreature& C : Sim->GetCreatures())
					{
						FVector2D Body;
						float Reach = 0.f;
						const double Away = Hud->LocateAnimal(View, C.Id, Body, Reach) && Free(Body) ? FVector2D::Distance(Body, View.GetSize() * 0.5) : MAX_dbl;
						if (Away < Nearest) { Nearest = Away; Best = Body; }
					}
				}
				else
				{
					for (double Y = 200.; Y < 760. && Best.X < 0.; Y += 40.)
					{
						for (double X = 420.; X < View.GetSize().X - 420. && Best.X < 0.; X += 40.)
						{
							Hud->SetTestMouse(FVector2D(Whole.LocalToAbsolute(FVector2D(X, Y))));
							if (Free(FVector2D(X, Y)) && Hud->FindAnimal(GroundAt(*Player, *Hud, FVector2D(X, Y))) == INDEX_NONE) { Best = FVector2D(X, Y); }
						}
					}
				}
				if (Best.X < 0.) { UE_LOG(LogEvolution, Error, TEXT("evo.Hover: no %s in sight"), *Kind); Hud->SetTestMouse({}); }
				else { Hud->SetTestMouse(FVector2D(Whole.LocalToAbsolute(Best))); }
			}
			else if (Kind == TEXT("sign"))
			{
				const TArray<FEvoHerdMark>& Signs = Hud->GetSigns()->GetMarks();
				if (Signs.IsEmpty()) { UE_LOG(LogEvolution, Error, TEXT("evo.Hover: no sign in sight")); }
				else { Hud->SetTestMouse(FVector2D(Hud->GetSigns()->GetCachedGeometry().LocalToAbsolute(Signs[0].Pill.GetCenter()))); }
			}
			else if (Kind == TEXT("mark"))
			{
				const TArray<FEvoHerdMark>& Marks = Hud->GetMarks()->GetMarks();
				const FEvoHerdMark* Mark = Marks.FindByPredicate([](const FEvoHerdMark& One) { return !One.bChosen; });
				if (Mark) { Hud->SetTestMouse(FVector2D(Whole.LocalToAbsolute(Mark->Pill.GetCenter()))); }
				else { UE_LOG(LogEvolution, Error, TEXT("evo.Hover: no other mark")); }
			}
			else if (Args.Num() < 2) { Hud->SetTestMouse({}); }
			else { Hud->SetTestMouse(OnScreen(*Hud, FCString::Atod(*Args[0]), FCString::Atod(*Args[1]))); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs BookCommand(TEXT("evo.BookAction"), TEXT("evo.BookAction <command> [value]: an order of the open page of the book (Restart, Model, Milestones...)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Player = PlayerOf(World);
			if (Player && Player->GetHUDWidget() && !Args.IsEmpty()) { Player->GetHUDWidget()->GetBook()->RunAction(*Args[0], Args.IsValidIndex(1) ? FCString::Atoi(*Args[1]) : INDEX_NONE); }
		}));

	/** Pieces of the interface side by side with their board, every sign, or panes over the world. */
	static FAutoConsoleCommandWithWorldAndArgs ComponentsCommand(TEXT("evo.Components"), TEXT("evo.Components board|signs|portraits|animal|bodies|forms|planet|place|panes|none|close [noblur]: page of the common pieces of the interface (WBP_Components); place: over the game without its HUD; none: no interface at all"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			static TWeakObjectPtr<UUserWidget> Shown;
			if (Shown.IsValid()) { Shown->RemoveFromParent(); }
			auto* Player = PlayerOf(World);
			UClass* Class = LoadObject<UClass>(nullptr, TEXT("/Game/UI/Widgets/WBP_Components.WBP_Components_C"));
			if (Player && Player->GetHUDWidget()) { Player->GetHUDWidget()->SetVisibility(!Args.IsEmpty() && (Args[0] == TEXT("place") || Args[0] == TEXT("none") || Args[0] == TEXT("animal")) ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible); }
			if (!Player || !Class || Args.IsEmpty() || Args[0] == TEXT("close")) { return; }
			Shown = CreateWidget<UUserWidget>(Player, Class);
			for (const TPair<FString, FName>& Page : { TPair<FString, FName>(TEXT("board"), TEXT("Board")), TPair<FString, FName>(TEXT("signs"), TEXT("Signs")), TPair<FString, FName>(TEXT("panes"), TEXT("Panes")),
				TPair<FString, FName>(TEXT("portraits"), TEXT("Portraits")), TPair<FString, FName>(TEXT("place"), TEXT("Place")),
				TPair<FString, FName>(TEXT("animal"), TEXT("Animal")), TPair<FString, FName>(TEXT("bodies"), TEXT("Bodies")), TPair<FString, FName>(TEXT("forms"), TEXT("Forms")), TPair<FString, FName>(TEXT("planet"), TEXT("Maker")) })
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
			auto* Sim = UEvoSimulation::Get(World);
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
			auto* Sim = UEvoSimulation::Get(World);
			const int32 Gene = Sim && Sim->HasWorld() && Args.Num() > 1 ? Sim->GetGenomeConfig()->FindGene(*Args[0]) : INDEX_NONE;
			if (Gene == INDEX_NONE) { UE_LOG(LogEvolution, Error, TEXT("evo.ShiftLooks: no such gene")); return; }
			TMap<int32, int32> Living;
			for (const FEvoCreature& C : Sim->GetCreatures()) { ++Living.FindOrAdd(C.SpeciesId); }
			Living.ValueSort(TGreater<int32>());
			if (Living.IsEmpty()) { return; }
			FEvoSimulationLab(*Sim).ShiftGene(Living.CreateConstIterator().Key(), Gene, FCString::Atof(*Args[1]));
			Sim->RunFor(2.f);
		}));

	/** A full or protected disk, for the checks that nothing is left without a save. */
	static FAutoConsoleCommandWithWorldAndArgs LockCommand(TEXT("evo.LockSaves"), TEXT("evo.LockSaves 1|0: the saved games of the script can no longer be written, or can again"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
			const bool bLock = Args.IsEmpty() || Args[0] != TEXT("0");
			if (!Planets) { return; }
			// Something to come back to first: a moment, and a world of before. Then the disk says no (scripted runs only).
			if (bLock) { Planets->KeepNow(World, EEvoMomentKind::BeforeChange); Planets->KeepNow(World, EEvoMomentKind::Kept); }
			EvoStore::Fault = bLock ? TFunction<EEvoDiskFault(EEvoDiskStep, const FString&, int64)>([](EEvoDiskStep, const FString&, int64) { return EEvoDiskFault::Refuse; }) : nullptr;
		}));

	static FAutoConsoleCommandWithWorldAndArgs AnnounceCommand(TEXT("evo.Announce"), TEXT("evo.Announce: a major message in the journal, as a lost challenge writes one"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (auto* Journal = UEvoJournalSubsystem::Get(World)) { Journal->AddEntry(FText::AsCultureInvariant(TEXT("Test")), EEvoJournalCategory::Danger, INDEX_NONE, INDEX_NONE, true); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs NewsCommand(TEXT("evo.News"), TEXT("evo.News <kind of event> [major]: tells an event made up about the most numerous species, not recorded in the history; evo.News goal | calm: a message without an event; evo.News clear: forgets the news"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Sim = UEvoSimulation::Get(World);
			auto* News = UEvoNewsSubsystem::Get(World);
			auto* Journal = UEvoJournalSubsystem::Get(World);
			if (!Sim || !Sim->HasWorld() || !News || !Journal || Args.IsEmpty()) { return; }
			if (Args[0] == TEXT("clear")) { News->Clear(); return; }
			if (Args[0] == TEXT("goal") || Args[0] == TEXT("calm"))
			{
				const bool bGoal = Args[0] == TEXT("goal");
				FEvoJournalEntry Entry;
				Entry.Category = bGoal ? EEvoJournalCategory::Objective : EEvoJournalCategory::Info;
				Entry.Title = bGoal ? FText::GetEmpty() : NSLOCTEXT("EvoDirector", "StableTitle", "A long calm");
				Entry.Brief = bGoal ? NSLOCTEXT("EvoNews", "TestGoal", "Reach 300 individuals of one species") : FText::Format(NSLOCTEXT("EvoDirector", "StableBrief", "{0} min without anything new"), 12);
				Entry.Message = Entry.Brief;
				Entry.Sign = bGoal ? NAME_None : FName(TEXT("Steady"));
				Entry.bMajor = bGoal;
				Journal->AddWritten(MoveTemp(Entry));
				return;
			}
			const int64 Type = StaticEnum<EEvoEventType>()->GetValueByNameString(Args[0]);
			if (Type == INDEX_NONE) { UE_LOG(LogEvolution, Error, TEXT("evo.News: no kind of event %s"), *Args[0]); return; }
			const FEvoEvent Event = MakeEvent(*Sim, static_cast<EEvoEventType>(Type), Args.Contains(TEXT("major")) ? EEvoEventImportance::Major : Args.Contains(TEXT("minor")) ? EEvoEventImportance::Minor : EEvoEventImportance::Notable);
			Destination = Event.Type == EEvoEventType::Migration ? FMath::RoundToInt(Event.Consequence.After) : Event.Context.Cell;
			News->TellEvent(Event);
		}));

	static FAutoConsoleCommandWithWorldAndArgs AutoPauseCommand(TEXT("evo.AutoPause"), TEXT("evo.AutoPause 0|1: whether major events stop the time, for this run only (the setting of the player is not written)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!Args.IsEmpty()) { UEvoOptions::Get().Change([&Args](FEvoOptionValues& V) { V.bStopTime = FCString::Atoi(*Args[0]) != 0; }); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs ViewHerdsCommand(TEXT("evo.ViewHerds"), TEXT("evo.ViewHerds <altitude>: over the side of the planet where the species chosen has the most herds"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Player = PlayerOf(World);
			const UEvoHUDWidget* Hud = Player ? Player->GetHUDWidget() : nullptr;
			AEvoOrbitCameraPawn* Camera = Player ? Player->GetCameraPawn() : nullptr;
			if (!Hud || !Camera) { return; }
			const TConstArrayView<FEvoHerd> Herds = UEvoHerdSubsystem::Get(World)->GetHerds(Hud->GetChosenSpecies());
			FVector3f Best = FVector3f::ForwardVector;
			int32 Most = -1;
			for (const FEvoHerd& Middle : Herds)
			{
				int32 Near = 0;
				for (const FEvoHerd& Herd : Herds) { Near += (Herd.Middle | Middle.Middle) > 0.75f; }
				if (Near > Most) { Most = Near; Best = Middle.Middle; }
			}
			Camera->JumpTo(Player->GetPlanet()->GetActorTransform().TransformVectorNoScale(FVector(Best)), Args.IsEmpty() ? 1.4f : FCString::Atof(*Args[0]));
			UE_LOG(LogEvolution, Display, TEXT("evo.ViewHerds: %d herds of %d on this side"), Most, Herds.Num());
		}));

	static FAutoConsoleCommandWithWorldAndArgs ViewAwayCommand(TEXT("evo.ViewAway"), TEXT("evo.ViewAway <degrees> [altitude]: turns the camera that far from the animal whose card is open"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const auto* Player = PlayerOf(World);
			AEvoOrbitCameraPawn* Camera = Player ? Player->GetCameraPawn() : nullptr;
			FVector Place;
			if (!Camera || !Player->GetPlanet()->GetCreatureLocation(Player->GetSelectedCreature(), Place)) { UE_LOG(LogEvolution, Error, TEXT("evo.ViewAway: no animal")); return; }
			const FVector Up = (Place - Player->GetPlanet()->GetPlanetCenter()).GetSafeNormal();
			const FVector Turn = FVector::CrossProduct(Up, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			Camera->JumpTo(Up.RotateAngleAxis(Args.IsEmpty() ? 180.f : FCString::Atof(*Args[0]), FVector::CrossProduct(Turn, Up).GetSafeNormal()), Args.IsValidIndex(1) ? FCString::Atof(*Args[1]) : 1.4f);
		}));

	/** The animal whose card is open dies, as any other. */
	static FAutoConsoleCommandWithWorldAndArgs KillCommand(TEXT("evo.KillSelected"), TEXT("evo.KillSelected: the animal whose card is open dies (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Sim = UEvoSimulation::Get(World);
			const auto* Player = PlayerOf(World);
			if (Sim && Player && Player->GetSelectedCreature() != INDEX_NONE) { FEvoSimulationLab(*Sim).Kill(Player->GetSelectedCreature()); Sim->RunFor(Sim->GetStepDuration()); }
		}));

	/** A key sent through the windows of the engine, which keep some of them for themselves (Tab, the arrows). */
	static FAutoConsoleCommandWithWorldAndArgs TypeCommand(TEXT("evo.Type"), TEXT("evo.Type <key> [here]: the key goes through the windows of the engine first, as from the keyboard (here: to the widget that has the focus)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FKey Key = Args.IsEmpty() ? EKeys::Invalid : FKey(*Args[0]);
			if (!Key.IsValid() || !FSlateApplication::IsInitialized()) { return; }
			FSlateApplication& App = FSlateApplication::Get();
			if (!Args.IsValidIndex(1)) { App.SetAllUserFocusToGameViewport(); }
			const TSharedPtr<SWidget> To = App.GetKeyboardFocusedWidget();
			const FKeyEvent Event(Key, FModifierKeysState(), App.GetUserIndexForKeyboard(), false, 0, 0);
			const bool bTaken = App.ProcessKeyDownEvent(Event);
			App.ProcessKeyUpEvent(Event);
			UE_LOG(LogEvolution, Display, TEXT("evo.Type %s: %s (keyboard: %s)"), *Key.ToString(), bTaken ? TEXT("taken") : TEXT("left"), To.IsValid() ? *To->ToString() : TEXT("nobody"));
		}));

	static FAutoConsoleCommandWithWorldAndArgs ExtinctCommand(TEXT("evo.Extinct"), TEXT("evo.Extinct: every animal dies (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Sim = UEvoSimulation::Get(World);
			if (!Sim) { return; }
			TArray<int32> Ids;
			for (const FEvoCreature& C : Sim->GetCreatures()) { Ids.Add(C.Id); }
			for (const int32 Id : Ids) { FEvoSimulationLab(*Sim).Kill(Id); }
			Sim->RunFor(2.f);
		}));
}
#endif
