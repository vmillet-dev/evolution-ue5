// Evolution — scripted checks on the live UMG tree, without moving the system cursor.
#include "UI/EvoHUDWidget.h"
#include "Debug/EvoInterfaceTests.h"
#include "UI/EvoPowerButtonWidget.h"
#include "UI/EvoPowerBarWidget.h"
#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Components/EditableTextBox.h"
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
	/** Nothing out of the screen, nothing over anything else, and the two edges in place. Observation: the season, the way back, the animal. */
	static bool CheckGeometry(UEvoHUDWidget& Hud, bool bObservation = false)
	{
		auto* Canvas = Cast<UCanvasPanel>(Hud.GetRootWidget());
		if (!Canvas) { return false; }
		const FSlateRect Screen = Hud.GetCachedGeometry().GetRenderBoundingRect();
		TArray<UWidget*> Visible;
		bool bOK = true;
		auto Named = [&Hud](const TCHAR* Name) { return Hud.GetWidgetFromName(Name); };
		const UWidget *Veil = Named(TEXT("TopVeil")), *Line = Named(TEXT("Line")), *Planet = Named(TEXT("MiniPlanet")), *Banner = Named(TEXT("Banner")), *Tip = Named(TEXT("Tip"));
		bool bDialog = false;
		for (const TCHAR* Name : { TEXT("Lineage"), TEXT("ComparisonPanel"), TEXT("Book") }) { bDialog |= Named(Name) && Named(Name)->IsVisible(); }
		// Made to stand over something: the veil under the words, the small planet on the end of the line, an announcement in front of a dialog, an explanation.
		auto MayCover = [&](const UWidget* A, const UWidget* B)
		{
			return A == Veil || B == Veil || A == Tip || B == Tip || (A == Line && B == Planet) || (A == Planet && B == Line) || (bDialog && (A == Banner || B == Banner));
		};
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
				if (MayCover(Panel, Earlier)) { continue; }
				const FSlateRect Other = Earlier->GetCachedGeometry().GetRenderBoundingRect();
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
		for (const TCHAR* Name : { TEXT("TopVeil"), TEXT("TimePanel"), TEXT("ObjectivePanel"), TEXT("TopRight"), TEXT("Line"), TEXT("MiniPlanet") })
		{
			const bool bStays = !bObservation || FCString::Stricmp(Name, TEXT("TopVeil")) == 0 || FCString::Stricmp(Name, TEXT("TimePanel")) == 0;
			if (Visible.Contains(Named(Name)) != bStays) { UE_LOG(LogEvolution, Warning, TEXT("%s is %s"), Name, bStays ? TEXT("missing") : TEXT("still there")); bOK = false; }
		}
		if (bObservation)
		{
			return bOK && Visible.Contains(Named(TEXT("FollowBadge"))) && Visible.Contains(Named(TEXT("ObservePill"))) && Visible.Num() <= 5;
		}
		return bOK;
	}

	// The island fixture pauses just after the first birth, before the next statistics tick.
	static bool CheckCensus(UEvoHUDWidget& Hud)
	{
		const auto* Sim = UEvoSimulationSubsystem::Get(&Hud);
		const auto* Cell = Hud.GetLine()->GetSpecies()->GetCell(0);
		return Sim && Sim->IsPaused() && Sim->GetAllSpecies().Num() == 1 && Cell && Cell->GetSpecies() == 0 && Cell->GetNumber() == FText::AsNumber(Sim->GetTotalPopulation()).ToString();
	}

	/** Page of a species, scrolled to its genes: a bar for each, its curve, and a name that can be changed. */
	static bool CheckGenes(UEvoHUDWidget& Hud)
	{
		auto* Sim = UEvoSimulationSubsystem::Get(&Hud);
		UEvoBookWidget* Book = Hud.GetBook();
		auto* Scroll = Cast<UScrollBox>(Book->GetWidgetFromName(TEXT("DetailScroll")));
		auto* Genes = Book->GetWidgetFromName(TEXT("GenePart"));
		auto* Bars = Cast<UWrapBox>(Book->GetWidgetFromName(TEXT("GeneBox")));
		auto* Name = Cast<UEditableTextBox>(Book->GetWidgetFromName(TEXT("NameBox")));
		const int32 Id = Book->GetSubject();
		if (!Sim || !Book->IsOpen() || Book->GetPage() != EEvoBookPage::Codex || !Scroll || !Genes || !Bars || !Name || !Sim->FindSpecies(Id)) { return false; }
		const auto View = Scroll->GetCachedGeometry().GetRenderBoundingRect(), Part = Genes->GetCachedGeometry().GetRenderBoundingRect();
		bool bOK = Scroll->GetScrollOffset() > 0.f && Genes->IsVisible() && Part.Top >= View.Top - 1 && Part.Top < View.Bottom && Bars->GetChildrenCount() == Sim->GetGenomeConfig()->NumGenes();
		bOK &= Name->GetText().EqualTo(Sim->FindSpecies(Id)->Name);
		const FText Before = Sim->FindSpecies(Id)->Name;
		Name->OnTextCommitted.Broadcast(FText::AsCultureInvariant(TEXT("Zoubi")), ETextCommit::OnEnter);
		bOK &= Sim->FindSpecies(Id)->Name.ToString() == TEXT("Zoubi");
		Name->OnTextCommitted.Broadcast(Before, ETextCommit::OnEnter);
		return bOK;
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

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.CheckUI"), TEXT("evo.CheckUI geometry|observe|genes|census|maps|tools, or one of those of EvoInterfaceTests.cpp (test worlds only)"),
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
				: Mode == TEXT("census") ? CheckCensus(*Hud) : Mode == TEXT("tools") && CheckTools(*Hud));
			UE_LOG(LogEvolution, Display, TEXT("evo.CheckUI %s: %s"), *Mode, bPassed ? TEXT("PASSED") : TEXT("FAILED"));
		}));
}
#endif
