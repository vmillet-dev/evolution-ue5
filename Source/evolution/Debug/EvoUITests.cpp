// Evolution — scripted checks on the live UMG tree, without moving the system cursor.
#include "UI/EvoHUDWidget.h"
#include "Debug/EvoInterfaceTests.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoSettingWidget.h"
#include "UI/EvoToolTrayWidget.h"
#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoLensTrayWidget.h"
#include "UI/EvoPickWidget.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Components/EditableTextBox.h"
#include "Powers/EvoPowerDefinition.h"
#include "Core/EvoPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "Components/WrapBox.h"
#include "Components/ScrollBox.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Widgets/SWidget.h"

#if !UE_BUILD_SHIPPING
namespace EvoUITests
{
	/** A page: the edges gave it the screen, and none of its words is cut, out of the screen, or over other words. */
	static bool CheckPage(UEvoHUDWidget& Hud)
	{
		bool bOK = true;
		const FSlateRect Screen = Hud.GetCachedGeometry().GetRenderBoundingRect();
		for (const TCHAR* Name : { TEXT("TimePanel"), TEXT("ObjectivePanel"), TEXT("TopRight"), TEXT("Line"), TEXT("MiniPlanet") })
		{
			if (Hud.GetWidgetFromName(Name)->IsVisible()) { UE_LOG(LogEvolution, Warning, TEXT("%s is still there behind the page"), Name); bOK = false; }
		}
		struct FWords { FString Name, Text; FSlateRect Rect; };
		TArray<FWords> All;
		auto IsShown = [](UWidget* Widget) { for (UWidget* Up = Widget; Up; Up = Up->GetParent()) { if (Up->GetVisibility() == ESlateVisibility::Collapsed || Up->GetVisibility() == ESlateVisibility::Hidden) { return false; } } return true; };
		TFunction<void(const UUserWidget&)> Walk = [&](const UUserWidget& Page)
		{
			if (!Page.WidgetTree) { return; }
			Page.WidgetTree->ForEachWidget([&](UWidget* Widget)
			{
				if (!IsShown(Widget)) { return; }
				if (const UUserWidget* Inside = Cast<UUserWidget>(Widget)) { Walk(*Inside); return; }
				const UTextBlock* Text = Cast<UTextBlock>(Widget);
				if (!Text || Text->GetText().IsEmpty()) { return; }
				// What scrolls may leave the screen.
				for (UWidget* Up = Widget; Up; Up = Up->GetParent()) { if (Up->IsA<UScrollBox>()) { return; } }
				const FGeometry& Place = Text->GetCachedGeometry();
				const FSlateRect Rect = Place.GetRenderBoundingRect();
				const FVector2D Wanted = Text->GetDesiredSize();
				const FString Said = Text->GetText().ToString().Left(40);
				if (Wanted.X > Place.GetLocalSize().X + 2. || Wanted.Y > Place.GetLocalSize().Y + 2.) { UE_LOG(LogEvolution, Warning, TEXT("Cut: %s \"%s\" wants %.0f x %.0f, has %.0f x %.0f"), *Text->GetName(), *Said, Wanted.X, Wanted.Y, Place.GetLocalSize().X, Place.GetLocalSize().Y); bOK = false; }
				if (Rect.Left < Screen.Left - 1 || Rect.Top < Screen.Top - 1 || Rect.Right > Screen.Right + 1 || Rect.Bottom > Screen.Bottom + 1) { UE_LOG(LogEvolution, Warning, TEXT("Out of the screen: %s \"%s\""), *Text->GetName(), *Said); bOK = false; }
				for (const FWords& Other : All)
				{
					const float W = FMath::Min(Rect.Right, Other.Rect.Right) - FMath::Max(Rect.Left, Other.Rect.Left), H = FMath::Min(Rect.Bottom, Other.Rect.Bottom) - FMath::Max(Rect.Top, Other.Rect.Top);
					// The line of a font is taller than its letters, the more so the larger they are: that much of it may touch.
					const float Air = 5.f * Place.Scale + 0.06f * FMath::Max(Rect.Bottom - Rect.Top, Other.Rect.Bottom - Other.Rect.Top);
					if (W > 3.f && H > Air) { UE_LOG(LogEvolution, Warning, TEXT("Words over words: %s \"%s\" + %s \"%s\" (%.0f x %.0f)"), *Text->GetName(), *Said, *Other.Name, *Other.Text, W, H); bOK = false; }
				}
				All.Add({ Text->GetName(), Said, Rect });
			});
		};
		for (const UEvoPageWidget* Page : Hud.GetPages()) { if (Page->IsOpen()) { Walk(*Page); } }
		if (All.Num() < 4) { UE_LOG(LogEvolution, Warning, TEXT("The page says nothing")); bOK = false; }
		return bOK;
	}

	/** Nothing out of the screen, nothing over anything else, and the two edges in place. Observation: the season, the way back, the animal. */
	static bool CheckGeometry(UEvoHUDWidget& Hud, bool bObservation = false)
	{
		auto* Canvas = Cast<UCanvasPanel>(Hud.GetRootWidget());
		if (!Canvas) { return false; }
		const FSlateRect Screen = Hud.GetCachedGeometry().GetRenderBoundingRect();
		// A tray covers the thin line on top of the one below it: a pixel of the boards, more on a larger screen.
		const float Touch = 1.5f * Hud.GetCachedGeometry().Scale;
		TArray<UWidget*> Visible;
		bool bOK = true;
		auto Named = [&Hud](const TCHAR* Name) { return Hud.GetWidgetFromName(Name); };
		const UWidget *Veil = Named(TEXT("TopVeil")), *Line = Named(TEXT("Line")), *Planet = Named(TEXT("MiniPlanet")), *Banner = Named(TEXT("Banner")), *Tip = Named(TEXT("Tip")), *Aim = Named(TEXT("Aim")), *Marks = Named(TEXT("Marks")), *Signs = Named(TEXT("Signs")), *Frame = Named(TEXT("StopFrame"));
		if (Hud.IsPageOpen()) { return CheckPage(Hud); }
		bool bDialog = false;
		for (const TCHAR* Name : { TEXT("Lineage"), TEXT("ComparisonPanel"), TEXT("Book") }) { bDialog |= Named(Name) && Named(Name)->IsVisible(); }
		// Made to stand over something: the veil under the words, the small planet on the end of the line, an announcement in front of a dialog, an explanation,
		// the lines and the marks drawn over the world.
		auto MayCover = [&](const UWidget* A, const UWidget* B)
		{
			return A == Veil || B == Veil || A == Tip || B == Tip || A == Aim || B == Aim || A == Marks || B == Marks || A == Signs || B == Signs || A == Frame || B == Frame || (A == Line && B == Planet) || (A == Planet && B == Line) || (bDialog && (A == Banner || B == Banner));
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
				if (W > Touch && H > Touch)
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
			// What is drawn over the world and an announcement stay; no other piece does.
			const int32 Pieces = Visible.FilterByPredicate([&](const UWidget* One) { return One != Aim && One != Marks && One != Signs && One != Banner; }).Num();
			return bOK && Visible.Contains(Named(TEXT("AnimalCard"))) && Visible.Contains(Named(TEXT("ObservePill"))) && Pieces <= 5;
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

	/**
	 * Every map of the world has one place on the tray of the lenses: four families of ten at most, all inside the tray, each with its word, its sentence,
	 * its pictogram and colours that tell the least from the most. Browsing changes nothing on the planet, a tile does, and H goes through all of them.
	 */
	static bool CheckMaps(UEvoHUDWidget& Hud)
	{
		auto* Sim = UEvoSimulationSubsystem::Get(&Hud);
		auto* PC = Cast<AEvoPlayerController>(Hud.GetOwningPlayer());
		UEvoLensTrayWidget* Tray = Hud.GetLensTray();
		if (!Sim || !PC || !Tray || !PC->GetPlanet()) { return false; }
		bool bOK = true;
		auto Fail = [&bOK](const FString& What) { bOK = false; UE_LOG(LogEvolution, Warning, TEXT("  maps: %s"), *What); };
		const UEvoLensSet& Lenses = UEvoLensSet::Get();
		const TArray<FEvoHeatmapLayer> Maps = Sim->GetHeatmapLayers();
		const int32 Original = PC->GetHeatmap();
		TSet<int32> Seen;
		int32 Fullest = 0;
		float Widest = 0.f;
		for (int32 F = 0; F < 4; ++F)
		{
			Tray->ShowFamily(static_cast<EEvoLensFamily>(F));
			Tray->ForceLayoutPrepass();
			if (PC->GetHeatmap() != Original) { Fail(TEXT("browsing a family changes the map")); }
			float Wide = 0.f;
			for (const UEvoPickWidget* Tile : Tray->GetTiles())
			{
				if (Seen.Contains(Tile->GetIndex())) { Fail(FString::Printf(TEXT("%s has two places"), *Maps[Tile->GetIndex()].Id.ToString())); }
				Seen.Add(Tile->GetIndex());
				Wide += Tile->GetDesiredSize().X;
			}
			Fullest = FMath::Max(Fullest, Tray->GetTiles().Num());
			Widest = FMath::Max(Widest, Wide);
			if (Tray->GetTiles().IsEmpty() || Tray->GetTiles().Num() > 10 || Wide > Tray->TileRoom + 1.f) { Fail(FString::Printf(TEXT("family %d: %d tiles, %.0f pixels of %.0f"), F, Tray->GetTiles().Num(), Wide, Tray->TileRoom)); }
		}
		if (Seen.Num() != Maps.Num()) { Fail(FString::Printf(TEXT("%d maps on the tray out of %d"), Seen.Num(), Maps.Num())); }
		for (const FEvoLens& Lens : Lenses.Arrange(Maps))
		{
			const FEvoHeatmapLayer& Map = Maps[Lens.Map];
			if (!Lenses.Find(Map.Id)) { Fail(FString::Printf(TEXT("%s is not described"), *Map.Id.ToString())); }
			if (!Lens.Picture || Lens.Picture == Lenses.OtherPicture || Lens.Word.IsEmpty() || Lens.Note.IsEmpty()) { Fail(FString::Printf(TEXT("%s misses its pictogram, its word or its sentence"), *Map.Id.ToString())); }
			FEvoColorRamp Ramp;
			bool bOver = false;
			if (!PC->GetPlanet()->GetTerrain()->GetRamp(Map, Ramp, bOver)) { continue; }
			const FLinearColor Least = bOver ? Lenses.GetRelief(0.2f) : Ramp.Evaluate(Ramp.Min), Most = Ramp.Evaluate(Ramp.Max);
			if (FVector3f(Least.R - Most.R, Least.G - Most.G, Least.B - Most.B).Size() < 0.2f) { Fail(FString::Printf(TEXT("%s: the least and the most look alike"), *Map.Id.ToString())); }
		}
		// Through all the maps with H, from the planet as it is and back to it; then a tile, and the same again.
		PC->SetHeatmap(0);
		TSet<int32> Walked;
		for (int32 I = 0; I < Maps.Num(); ++I) { PC->SetHeatmap(Lenses.GetNext(Maps, PC->GetHeatmap())); Walked.Add(PC->GetHeatmap()); }
		if (Walked.Num() != Maps.Num() || PC->GetHeatmap() != 0) { Fail(FString::Printf(TEXT("H goes through %d maps of %d"), Walked.Num(), Maps.Num())); }
		Tray->ShowFamily(EEvoLensFamily::Air);
		UEvoPickWidget* Tile = Tray->GetTiles()[0];
		const int32 Lit = Tile->GetIndex();
		Tile->OnPicked.Broadcast(Lit);
		if (PC->GetHeatmap() != Lit || !Tray->GetTiles()[0]->IsChosen()) { Fail(TEXT("a tile does not light its map")); }
		Tray->GetTiles()[0]->OnPicked.Broadcast(Lit);
		if (PC->GetHeatmap() != 0) { Fail(TEXT("the same tile again does not give the planet back")); }
		PC->SetHeatmap(Original);
		Tray->RefreshNow();
		UE_LOG(LogEvolution, Display, TEXT("  maps: %d maps, %d at most in a family, the widest row takes %.0f of %.0f pixels"), Maps.Num(), Fullest, Widest, Tray->TileRoom);
		return bOK;
	}

	/**
	 * Every tool of the level has one place, reached by two digits from anywhere. In hand, its settings fit the tray, whatever the tool; each of them
	 * can be moved, and the world keeps nothing of it. Then a stroke undone from the tray.
	 */
	static bool CheckTools(UEvoHUDWidget& Hud)
	{
		auto* Sim = UEvoSimulationSubsystem::Get(&Hud);
		auto* Powers = UEvoPowerSubsystem::Get(&Hud);
		auto* PC = Cast<AEvoPlayerController>(Hud.GetOwningPlayer());
		UEvoToolTrayWidget* Tray = Hud.GetTray();
		if (!Sim || !Powers || !PC || !Tray || Sim->GetCreatures().IsEmpty()) { return false; }
		const auto& Available = Powers->GetAvailablePowers();
		bool bOK = Available.Num() >= 20;
		auto Fail = [&bOK](const FString& What) { bOK = false; UE_LOG(LogEvolution, Warning, TEXT("  tools: %s"), *What); };
		const uint32 World = Sim->ComputeStateChecksum();
		TArray<int32> Seen;
		int32 Fullest = 0, Settings = 0;
		float Widest = 0.f;
		for (int32 F = 0; F < EvoShelf::Families; ++F)
		{
			const EEvoShelf Family = static_cast<EEvoShelf>(static_cast<int32>(EEvoShelf::Land) + F);
			const TArray<int32> Tools = UEvoToolTrayWidget::GetTools(*Powers, Family);
			Fullest = FMath::Max(Fullest, Tools.Num());
			if (Tools.Num() > EvoShelf::MaxTools) { Fail(FString::Printf(TEXT("%d tools in family %d"), Tools.Num(), F + 1)); }
			for (int32 Place = 0; Place < Tools.Num(); ++Place)
			{
				const UEvoPowerDefinition* Tool = Available[Tools[Place]];
				Seen.Add(Tools[Place]);
				// From the tool before, still in hand: its family, then its place.
				Hud.PressDigit(F);
				if (Hud.GetShelf() != Family || PC->GetSelectedPower()) { Fail(FString::Printf(TEXT("digit %d does not open its family before %s"), F + 1, *Tool->GetName())); }
				if (Tray->GetTiles().Num() != Tools.Num() || Tray->GetTiles()[Place]->GetTool() != Tools[Place]) { Fail(FString::Printf(TEXT("%s has no tile"), *Tool->GetName())); }
				Hud.PressDigit(Place);
				if (Powers->IsToolLocked(Tool))
				{
					if (PC->GetSelectedPower()) { Fail(FString::Printf(TEXT("%s is locked and in hand"), *Tool->GetName())); }
					Hud.CloseShelf();
					continue;
				}
				if (PC->GetSelectedPower() != Tool) { Fail(FString::Printf(TEXT("keys %d %d do not take %s"), F + 1, (Place + 1) % 10, *Tool->GetName())); continue; }
				Tray->RefreshNow();
				Tray->ForceLayoutPrepass();
				// What stands in the row of the settings, and what stands on its right.
				float Used = 0.f;
				for (const TCHAR* Name : { TEXT("SettingBox"), TEXT("WordsPart"), TEXT("PlateauPart"), TEXT("UndoPart"), TEXT("PricePart"), TEXT("GlobalPart") })
				{
					const UWidget* Part = Tray->GetWidgetFromName(Name);
					if (Part && Part->IsVisible()) { Used += Part->GetDesiredSize().X + (Used > 0.f ? 20.f : 0.f); }
				}
				Widest = FMath::Max(Widest, Used);
				if (Used > Tray->SettingsRoom + 0.5f) { Fail(FString::Printf(TEXT("%s asks for %.0f pixels of %.0f"), *Tool->GetName(), Used, Tray->SettingsRoom)); }
				for (int32 I = 0; I < Tray->GetSettings().Num(); ++I)
				{
					// To one end, to the other, then back: the words follow, the handle too.
					UEvoSettingWidget* Setting = Tray->GetSettings()[I];
					const FEvoToolSetting Before = Setting->GetSetting();
					++Settings;
					if (Before.Name.IsEmpty() || (Before.Choices.IsEmpty() && Before.Reading.IsEmpty())) { Fail(FString::Printf(TEXT("%s: setting %d says nothing"), *Tool->GetName(), I)); }
					for (const float Value : { Before.Min, Before.Max })
					{
						if (Tray->GetSettings().IsValidIndex(I)) { Tray->GetSettings()[I]->MoveTo(Value); }
						if (!Tray->GetSettings().IsValidIndex(I) || !FMath::IsNearlyEqual(Tray->GetSettings()[I]->GetSetting().Value, Value, 0.02f)) { Fail(FString::Printf(TEXT("%s: %s does not go to %.2f"), *Tool->GetName(), *Before.Name.ToString(), Value)); }
					}
					if (Tray->GetSettings().IsValidIndex(I)) { Tray->GetSettings()[I]->MoveTo(Before.Value); }
				}
			}
		}
		for (int32 I = 0; I < Available.Num(); ++I)
		{
			int32 Places = 0;
			for (const int32 One : Seen) { Places += One == I; }
			if (Places != 1) { Fail(FString::Printf(TEXT("%s shown in %d places"), *Available[I]->GetName(), Places)); }
		}
		PC->ClearPower();
		Powers->ResetBrush();
		if (World != Sim->ComputeStateChecksum()) { Fail(TEXT("setting the tools changed the world")); }
		// A stroke, undone with the button of the tray.
		const int32 Raise = Available.IndexOfByPredicate([](const UEvoPowerDefinition* P) { return P->bUndoable && P->FindAction<UEvoAction_ModifyAltitude>() && P->FindAction<UEvoAction_ModifyAltitude>()->Delta > 0.f; });
		if (Raise == INDEX_NONE) { Fail(TEXT("no tool raises the ground")); return false; }
		PC->SelectPower(Raise);
		const auto Original = Sim->GetAltitudes();
		const float Energy = Powers->GetEnergy();
		FText Error;
		Powers->BeginStroke();
		const bool bApplied = Powers->ExecutePower(Available[Raise], Sim->GetCreatures()[0].Cell, Error);
		Powers->EndStroke();
		Tray->RefreshNow();
		auto* Undo = Cast<UButton>(Tray->GetWidgetFromName(TEXT("UndoButton")));
		if (!bApplied || Original == Sim->GetAltitudes() || !Undo || !Undo->GetIsEnabled()) { Fail(TEXT("nothing to undo after a stroke")); return false; }
		Undo->OnClicked.Broadcast();
		if (!Powers->CanRedo() || Original != Sim->GetAltitudes() || !FMath::IsNearlyEqual(Energy, Powers->GetEnergy())) { Fail(TEXT("the tray does not undo the stroke")); }
		PC->ClearPower();
		UE_LOG(LogEvolution, Display, TEXT("  tools: %d tools, %d at most in a family, %d settings, the widest row takes %.0f of %.0f pixels"), Seen.Num(), Fullest, Settings, Widest, Tray->SettingsRoom);
		return bOK;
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
