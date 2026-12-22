// Evolution — scripted checks on the live UMG tree, without moving the system cursor.
#include "UI/EvoHUDWidget.h"
#include "Debug/EvoInterfaceTests.h"
#include "UI/EvoPowerButtonWidget.h"
#include "UI/EvoPowerBarWidget.h"
#include "Powers/EvoPowerDefinition.h"
#include "Core/EvoPlayerController.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "Components/WrapBox.h"
#include "Components/ScrollBox.h"
#include "Components/HorizontalBox.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Widgets/SWidget.h"

#if !UE_BUILD_SHIPPING
namespace EvoUITests
{
	static bool CheckGeometry(UEvoHUDWidget& Hud, bool bObservation = false)
	{
		auto* Canvas = Cast<UCanvasPanel>(Hud.GetRootWidget());
		if (!Canvas) { return false; }
		const FSlateRect Screen = Hud.GetCachedGeometry().GetRenderBoundingRect();
		TArray<UWidget*> Visible;
		bool bOK = true;
		// The banner passes in front of an open dialog, whatever it covers for a moment. Without a dialog it has its own lane.
		const UWidget* Banner = Hud.GetWidgetFromName(TEXT("Banner"));
		bool bDialog = false;
		for (const TCHAR* Name : { TEXT("Lineage"), TEXT("ComparisonPanel"), TEXT("Book") })
		{
			const UWidget* Dialog = Hud.GetWidgetFromName(Name);
			bDialog |= Dialog && Dialog->IsVisible();
		}
		for (auto* Panel : Canvas->GetAllChildren())
		{
			if (!Panel->IsVisible() || Panel->GetRenderOpacity() <= 0.f) { continue; }
			const FSlateRect Rect = Panel->GetCachedGeometry().GetRenderBoundingRect();
			if (Rect.Left < Screen.Left - 1 || Rect.Top < Screen.Top - 1 || Rect.Right > Screen.Right + 1 || Rect.Bottom > Screen.Bottom + 1)
			{
				UE_LOG(LogEvolution, Warning, TEXT("Outside viewport: %s"), *Panel->GetName());
				bOK = false;
			}
			for (auto* Earlier : Visible)
			{
				const FSlateRect Other = Earlier->GetCachedGeometry().GetRenderBoundingRect();
				if (bDialog && (Panel == Banner || Earlier == Banner)) { continue; }
				const float W = FMath::Min(Rect.Right, Other.Right) - FMath::Max(Rect.Left, Other.Left);
				const float H = FMath::Min(Rect.Bottom, Other.Bottom) - FMath::Max(Rect.Top, Other.Top);
				if (W > 1 && H > 1)
				{
					UE_LOG(LogEvolution, Warning, TEXT("Overlap: %s + %s (%.0f x %.0f)"), *Panel->GetName(), *Earlier->GetName(), W, H);
					bOK = false;
				}
			}
			Visible.Add(Panel);
		}
		if (bObservation)
		{
			auto* Badge = Hud.GetWidgetFromName(TEXT("FollowBadge"));
			return bOK && Badge && Visible.Contains(Badge) && Visible.Num() <= 6;
		}
		return bOK && Visible.Num() >= 9;
	}

	// The island fixture pauses just after the first birth, before the next statistics tick.
	static bool CheckCensus(UEvoHUDWidget& Hud)
	{
		auto* Sim = UEvoSimulationSubsystem::Get(&Hud);
		auto* Inspector = Cast<UUserWidget>(Hud.GetWidgetFromName(TEXT("Inspector")));
		auto* Species = Inspector ? Cast<UTextBlock>(Inspector->GetWidgetFromName(TEXT("PopulationText"))) : nullptr;
		auto* Total = Cast<UTextBlock>(Hud.GetWidgetFromName(TEXT("IndividualCount")));
		if (!Sim || !Sim->IsPaused() || Sim->GetAllSpecies().Num() != 1 || !Species || !Total) { return false; }
		const FString Expected = FText::AsNumber(Sim->GetTotalPopulation()).ToString() + TEXT(" ");
		return Species->GetText().ToString().StartsWith(Expected) && Total->GetText().EqualTo(FText::AsNumber(Sim->GetTotalPopulation()));
	}

	static bool CheckGenes(UEvoHUDWidget& Hud)
	{
		auto* Panel = Cast<UUserWidget>(Hud.GetWidgetFromName(TEXT("Inspector")));
		auto* Scroll = Panel ? Cast<UScrollBox>(Panel->GetWidgetFromName(TEXT("InspectorScroll"))) : nullptr;
		auto* Heading = Panel ? Panel->GetWidgetFromName(TEXT("GeneHeading")) : nullptr;
		if (!Scroll || !Heading || Scroll->GetScrollOffset() <= 0.f) { return false; }
		const auto View = Scroll->GetCachedGeometry().GetRenderBoundingRect();
		const auto Title = Heading->GetCachedGeometry().GetRenderBoundingRect();
		return Title.Top >= View.Top - 1 && Title.Bottom <= View.Bottom + 1;
	}

	static bool CheckMaps(UEvoHUDWidget& Hud)
	{
		auto* Maps = Cast<UUserWidget>(Hud.GetWidgetFromName(TEXT("HeatmapPanel")));
		auto* Groups = Maps ? Cast<UWrapBox>(Maps->GetWidgetFromName(TEXT("MapGroups"))) : nullptr;
		auto* Layers = Maps ? Cast<UWrapBox>(Maps->GetWidgetFromName(TEXT("ModeList"))) : nullptr;
		auto* PC = Cast<AEvoPlayerController>(Hud.GetOwningPlayer());
		if (!Groups || !Layers || !PC || Groups->GetChildrenCount() != 4 || Layers->GetChildrenCount() < 21) { return false; }
		const int32 Original = PC->GetHeatmap();
		TSet<int32> Seen;
		for (int32 I : { 1, 2, 3, 0 })
		{
			auto* Tab = Cast<UEvoChoiceButtonWidget>(Groups->GetChildAt(I));
			if (!Tab) { return false; }
			Tab->OnChosen.Broadcast(I);
			if (PC->GetHeatmap() != Original) { return false; }
			const int32 Before = Seen.Num();
			for (auto* Widget : Layers->GetAllChildren())
			{
				if (!Widget->IsVisible()) { continue; }
				auto* Layer = Cast<UEvoChoiceButtonWidget>(Widget);
				if (!Layer || Seen.Contains(Layer->GetIndex())) { return false; }
				Seen.Add(Layer->GetIndex());
			}
			if (Seen.Num() == Before) { return false; }
		}
		return Seen.Num() == Layers->GetChildrenCount();
	}

	static bool CheckLayout(UEvoHUDWidget& Hud)
	{
		auto* Layout = Cast<UButton>(Hud.GetWidgetFromName(TEXT("LayoutButton")));
		auto* Reset = Cast<UButton>(Hud.GetWidgetFromName(TEXT("ResetButton")));
		auto* Panel = Hud.GetWidgetFromName(TEXT("TimePanel"));
		auto Slate = Hud.GetCachedWidget();
		if (!Layout || !Reset || !Panel || !Slate) { return false; }
		Layout->OnClicked.Broadcast();
		bool bOK = Hud.BlocksPlanetInput();
		const auto& Geometry = Hud.GetCachedGeometry();
		const auto& Box = Panel->GetCachedGeometry();
		const FVector2D Start = Box.LocalToAbsolute(Box.GetLocalSize() * 0.5);
		const FVector2D End = Start + FVector2D(-48, 16);
		auto Gesture = [&](FKey Key, bool bShift)
		{
			const TSet<FKey> Held = { Key };
			const FModifierKeysState Mods(bShift, false, false, false, false, false, false, false, false);
			Slate->OnPreviewMouseButtonDown(Geometry, FPointerEvent(0, Start, Start, Held, Key, 0, Mods));
			if (Key == EKeys::LeftMouseButton)
			{
				Slate->OnMouseMove(Geometry, FPointerEvent(0, End, Start, Held, Key, 0, Mods));
				Slate->OnMouseButtonUp(Geometry, FPointerEvent(0, End, End, {}, Key, 0, Mods));
			}
		};
		Gesture(EKeys::RightMouseButton, false);
		Gesture(EKeys::LeftMouseButton, false);
		bOK &= Panel->GetRenderTransform().Translation.IsNearlyZero();
		Gesture(EKeys::RightMouseButton, false);
		Gesture(EKeys::LeftMouseButton, false);
		bOK &= Panel->GetRenderTransform().Translation.X < -10;
		Reset->OnClicked.Broadcast();
		Gesture(EKeys::LeftMouseButton, true);
		bOK &= Panel->GetRenderTransform().Scale.X < 1.f;
		Reset->OnClicked.Broadcast();
		Layout->OnClicked.Broadcast();
		return bOK && Panel->GetRenderTransform().Translation.IsNearlyZero() && Panel->GetRenderTransform().Scale.X == 1.f;
	}

	static bool CheckTools(UEvoHUDWidget& Hud)
	{
		auto* Sim = UEvoSimulationSubsystem::Get(&Hud);
		auto* Powers = UEvoPowerSubsystem::Get(&Hud);
		auto* Bar = Cast<UUserWidget>(Hud.GetWidgetFromName(TEXT("PowerBar")));
		auto* Tools = Bar ? Cast<UWrapBox>(Bar->GetWidgetFromName(TEXT("PowerBox"))) : nullptr;
		auto* Undo = Bar ? Cast<UButton>(Bar->GetWidgetFromName(TEXT("UndoButton"))) : nullptr;
		if (!Sim || !Powers || !Tools || !Undo || Sim->GetCreatures().IsEmpty()) { return false; }
		const auto& Available = Powers->GetAvailablePowers();
		if (Available.Num() < 20) { return false; }
		// Use isolated preferences in capture runs. Exercise the same button delegates as the player.
		if (!FParse::Param(FCommandLine::Get(), TEXT("EvoTestUI"))) { return false; }
		auto* Tabs = Cast<UHorizontalBox>(Bar->GetWidgetFromName(TEXT("Pages")));
		auto* Families = Cast<UHorizontalBox>(Bar->GetWidgetFromName(TEXT("Families")));
		auto* Pin = Cast<UButton>(Bar->GetWidgetFromName(TEXT("PinButton")));
		auto* PC = Cast<AEvoPlayerController>(Hud.GetOwningPlayer());
		if (!PC || PC->GetSelectedPower() != Available[1] || !Pin || !Pin->GetIsEnabled() || !Tabs || !Families || Tabs->GetChildrenCount() != 4) { return false; }
		Pin->OnClicked.Broadcast();
		auto Choose = [](UHorizontalBox* Row, int32 Index)
		{
			auto* Tab = Cast<UEvoChoiceButtonWidget>(Row->GetChildAt(Index));
			if (Tab) { Tab->OnChosen.Broadcast(Index); }
			return Tab != nullptr;
		};
		// Every tool has one place: walk through the pages and their families.
		TArray<const UEvoPowerDefinition*> Seen;
		auto Collect = [&]()
		{
			for (auto* Widget : Tools->GetAllChildren())
			{
				auto* Tile = Cast<UEvoPowerButtonWidget>(Widget);
				if (Tile) { Seen.Add(Tile->GetPower()); }
			}
		};
		for (int32 Page : { 1, 2, 0 })
		{
			if (!Choose(Tabs, Page)) { return false; }
			const int32 Count = UEvoPowerBarWidget::GetFamilies(Page).Num();
			if (Count == 0) { Collect(); }
			for (int32 Family = Count - 1; Family >= 0; --Family)
			{
				if (!Choose(Families, Family)) { return false; }
				Collect();
			}
		}
		for (const UEvoPowerDefinition* Tool : Available)
		{
			int32 Places = 0;
			for (const UEvoPowerDefinition* Found : Seen) { Places += Found == Tool; }
			if (Places != 1) { UE_LOG(LogEvolution, Warning, TEXT("%s shown in %d places"), *Tool->GetName(), Places); return false; }
		}
		// The ten number keys bring their tool into view, wherever it lives.
		for (int32 I = 9; I >= 0; --I)
		{
			PC->ClearPower();
			PC->SelectPower(I);
			auto* BarWidget = Cast<UEvoPowerBarWidget>(Bar);
			BarWidget->SetHoveredPower(nullptr);
			bool bShown = false;
			for (auto* Widget : Tools->GetAllChildren())
			{
				auto* Tile = Cast<UEvoPowerButtonWidget>(Widget);
				bShown |= Tile && Tile->GetPower() == Available[I];
			}
			if (!bShown) { UE_LOG(LogEvolution, Warning, TEXT("Key %d does not show its tool"), I + 1); return false; }
		}
		// The pinned tool is alone among the favourites, works from there and can be unpinned.
		if (!Choose(Tabs, 3) || Tools->GetChildrenCount() != 1) { return false; }
		auto* Favorite = Cast<UEvoPowerButtonWidget>(Tools->GetChildAt(0));
		auto* Pick = Favorite && Favorite->GetPower() == Available[1] ? Cast<UButton>(Favorite->GetWidgetFromName(TEXT("Button"))) : nullptr;
		if (!Pick) { return false; }
		Pick->OnClicked.Broadcast();
		if (PC->GetSelectedPower() != Available[1]) { return false; }
		Pin->OnClicked.Broadcast();
		if (Tools->GetChildrenCount() != 0 || !Choose(Tabs, 0)) { return false; }
		const auto Original = Sim->GetAltitudes();
		const float Energy = Powers->GetEnergy();
		FText Error;
		const int32 Cell = Sim->GetCreatures()[0].Cell;
		Powers->BeginStroke();
		const bool bApplied = Powers->ExecutePower(Available[1], Cell, Error);
		Powers->EndStroke();
		const bool bChanged = bApplied && Powers->CanUndo() && Original != Sim->GetAltitudes();
		Undo->OnClicked.Broadcast();
		return bChanged && Powers->CanRedo() && Original == Sim->GetAltitudes() && FMath::IsNearlyEqual(Energy, Powers->GetEnergy());
	}

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.CheckUI"), TEXT("evo.CheckUI geometry|observe|genes|census|maps|layout|tools, frozen|answers|running|speed|sametime|restarted|refused|banner|titles|tree|inspector|objective|dead|portraits|animal|kept|retaken|globe|there (test worlds only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* PC = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Hud = PC ? PC->GetHUDWidget() : nullptr;
			const FString Mode = Args.IsEmpty() ? TEXT("geometry") : Args[0];
			bool bInterface = false;
			const bool bPassed = Hud && EvoInterfaceTests::Run(Args, *Hud, bInterface) ? bInterface : Hud && (Mode == TEXT("geometry") ? CheckGeometry(*Hud)
				: Mode == TEXT("observe") ? CheckGeometry(*Hud, true)
				: Mode == TEXT("genes") ? CheckGenes(*Hud)
				: Mode == TEXT("maps") ? CheckMaps(*Hud)
				: Mode == TEXT("census") ? CheckCensus(*Hud)
				: Mode == TEXT("layout") ? CheckLayout(*Hud) : Mode == TEXT("tools") && CheckTools(*Hud));
			UE_LOG(LogEvolution, Display, TEXT("evo.CheckUI %s: %s"), *Mode, bPassed ? TEXT("PASSED") : TEXT("FAILED"));
		}));
}
#endif
