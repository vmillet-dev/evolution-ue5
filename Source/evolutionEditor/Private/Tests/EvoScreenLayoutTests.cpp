// Evolution — every screen, in several languages, sizes and shapes: no word cut, lost or written over another, nothing out of the window, and each page says something.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Core/EvoOptions.h"
#include "Core/EvoSettings.h"
#include "Engine/GameViewportClient.h"
#include "Game/EvoGameInstance.h"
#include "Game/EvoPlayerController.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Research/EvoResearchTree.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoLineagePageWidget.h"
#include "UI/EvoPagesWidget.h"
#include "UI/EvoSpeciesPageWidget.h"
#include "UI/EvoWorldLayerWidget.h"
#include "Widgets/SViewport.h"

namespace
{
	FSlateRect GetWindow() { return FEvoScreen::GetWorld()->GetGameViewport()->GetGameViewportWidget()->GetCachedGeometry().GetRenderBoundingRect(); }

	bool IsWhole(const FSlateRect& Rect, const FSlateRect& Around) { return Rect.Left > Around.Left - 1.f && Rect.Top > Around.Top - 1.f && Rect.Right < Around.Right + 1.f && Rect.Bottom < Around.Bottom + 1.f; }

	struct FWords { FString Text; FSlateRect Rect; };

	/** The words of a screen that can be seen, and what is wrong with them. */
	void ReadWords(const UUserWidget& Screen, TArray<FWords>& OutWords, TArray<FString>& OutFaults)
	{
		if (!Screen.WidgetTree) { return; }
		const FSlateRect Window = GetWindow();
		auto IsHidden = [](const UWidget* Widget) { for (; Widget; Widget = Widget->GetParent()) { if (!Widget->IsVisible() || Widget->GetRenderOpacity() <= 0.f) { return true; } } return false; };
		// What scrolls may leave the screen.
		auto Scrolls = [](const UWidget* Widget) { for (; Widget; Widget = Widget->GetParent()) { if (Widget->IsA<UScrollBox>()) { return true; } } return false; };
		Screen.WidgetTree->ForEachWidget([&](UWidget* Widget)
		{
			if (IsHidden(Widget) || Scrolls(Widget)) { return; }
			if (const UUserWidget* Inside = Cast<UUserWidget>(Widget)) { ReadWords(*Inside, OutWords, OutFaults); return; }
			const UTextBlock* Text = Cast<UTextBlock>(Widget);
			if (!Text || Text->GetText().IsEmpty()) { return; }
			const FGeometry& Place = Text->GetCachedGeometry();
			const FSlateRect Rect = Place.GetRenderBoundingRect();
			const FVector2D Wanted = Text->GetDesiredSize(), Given(Place.GetLocalSize());
			const FString Words = FString::Printf(TEXT("« %s » (%s)"), *Text->GetText().ToString().Left(40), *Text->GetName());
			// A text that goes on to the next line counts the space at the end of each one: only its height tells whether something is missing.
			if ((Wanted.X > Given.X + 2. && !Text->GetAutoWrapText() && Text->GetWrapTextAt() <= 0.f) || Wanted.Y > Given.Y + 2.) { OutFaults.Add(FString::Printf(TEXT("%s est coupé : il lui faut %.0f x %.0f, il a %.0f x %.0f"), *Words, Wanted.X, Wanted.Y, Given.X, Given.Y)); }
			if (!IsWhole(Rect, Window)) { OutFaults.Add(Words + TEXT(" sort de la fenêtre")); }
			for (const FWords& Other : OutWords)
			{
				const float W = FMath::Min(Rect.Right, Other.Rect.Right) - FMath::Max(Rect.Left, Other.Rect.Left), H = FMath::Min(Rect.Bottom, Other.Rect.Bottom) - FMath::Max(Rect.Top, Other.Rect.Top);
				// The line of a font is taller than its letters, the more so the larger they are: that much of it may touch.
				const float Air = 5.f * Place.Scale + 0.06f * FMath::Max(Rect.Bottom - Rect.Top, Other.Rect.Bottom - Other.Rect.Top);
				if (W > 3.f && H > Air) { OutFaults.Add(FString::Printf(TEXT("%s est écrit sur %s"), *Words, *Other.Text)); }
			}
			OutWords.Add({ Words, Rect });
		});
	}

	/** The pieces of the HUD: each whole in the window, none over another unless it is made for it. */
	TArray<FString> ReadHUD()
	{
		TArray<FString> Out;
		const UEvoHUDWidget& Hud = *FEvoScreen::GetHUD();
		// Made to stand over something: the veil under the words, an explanation, an announcement, the frame of a stopped time, what is drawn over the world.
		static const TSet<FName> Over = { TEXT("TopVeil"), TEXT("Tip"), TEXT("Banner"), TEXT("StopFrame"), TEXT("Aim"), TEXT("Marks"), TEXT("Signs") };
		TArray<UWidget*> Pieces = CastChecked<UCanvasPanel>(Hud.GetRootWidget())->GetAllChildren(), Seen;
		Pieces.RemoveAll([&Hud](const UWidget* Piece) { return Piece == Hud.GetLayer() || Piece == Hud.GetPages(); });
		Pieces.Append(CastChecked<UCanvasPanel>(Hud.GetLayer()->GetRootWidget())->GetAllChildren());
		// A tray covers the thin line on top of the one below it.
		const float Touch = 1.5f * Hud.GetCachedGeometry().Scale;
		for (UWidget* Piece : Pieces)
		{
			if (!Piece->IsVisible() || Piece->GetRenderOpacity() <= 0.f) { continue; }
			const FSlateRect Rect = Piece->GetCachedGeometry().GetRenderBoundingRect();
			if (!IsWhole(Rect, GetWindow())) { Out.Add(Piece->GetName() + TEXT(" sort de la fenêtre")); }
			for (const UWidget* Other : Seen)
			{
				const TSet<FName> Both = { Piece->GetFName(), Other->GetFName() };
				if (Over.Contains(Piece->GetFName()) || Over.Contains(Other->GetFName()) || (Both.Contains(TEXT("Line")) && Both.Contains(TEXT("MiniPlanet")))) { continue; }
				const FSlateRect With = Other->GetCachedGeometry().GetRenderBoundingRect();
				const float W = FMath::Min(Rect.Right, With.Right) - FMath::Max(Rect.Left, With.Left), H = FMath::Min(Rect.Bottom, With.Bottom) - FMath::Max(Rect.Top, With.Top);
				if (W > Touch && H > Touch) { Out.Add(FString::Printf(TEXT("%s couvre %s sur %.0f x %.0f"), *Piece->GetName(), *Other->GetName(), W, H)); }
			}
			Seen.Add(Piece);
		}
		return Out;
	}
}

BEGIN_DEFINE_SPEC(FEvoLayoutSpec, "Evolution.Interface.MiseEnPage", EvoScreen::Flags)
	struct FVariant { const TCHAR* Name; const TCHAR* Culture; FIntPoint Size; bool bLargeText; int32 Scale; };
	TUniquePtr<FEvoScreen> Screen;

	/** Reads a screen once it has finished opening. */
	void Look(const TCHAR* Path, const TCHAR* Case = TEXT(""), int32 FewestWords = 3)
	{
		if (!Screen->ExpectShown(Path)) { return; }
		// Some pages take their time to say everything, and slide into place: read once nothing moves any more.
		const FString Name = Path;
		FString Last;
		bool bSaysEnough = false;
		int32 Still = 0;
		Screen->WaitUntil([&]()
		{
			TArray<FString> Ignored;
			TArray<FWords> Words;
			if (const UUserWidget* Page = Cast<UUserWidget>(FEvoScreen::Find(Name))) { ReadWords(*Page, Words, Ignored); }
			const FString Now = FString::JoinBy(Words, TEXT("|"), [](const FWords& One) { return One.Text + One.Rect.ToString(); });
			bSaysEnough = Words.Num() >= FewestWords;
			Still = Now == Last ? Still + 1 : 0;
			Last = Now;
			return bSaysEnough && Still >= 8;
		}, 20.);
		if (!TestTrue(FString::Printf(TEXT("%s %s a au moins %d textes"), Path, Case, FewestWords), bSaysEnough)) { return; }
		TArray<FString> Faults = FEvoScreen::InGame([Path]()
		{
			TArray<FString> Out;
			TArray<FWords> Words;
			const UUserWidget* Page = Cast<UUserWidget>(FEvoScreen::Find(Path));
			if (Page) { ReadWords(*Page, Words, Out); }
			return Out;
		});
		for (const FString& One : Faults) { AddError(FString::Printf(TEXT("%s %s : %s"), Path, Case, *One)); }
	}
	void LookAtHUD(const TCHAR* Case)
	{
		Screen->Wait(0.45);
		for (const FString& One : FEvoScreen::InGame(&ReadHUD)) { AddError(FString::Printf(TEXT("HUD, %s : %s"), Case, *One)); }
	}
	void InHUD(TFunctionRef<void(UEvoHUDWidget&)> Work) { FEvoScreen::InGame([&Work]() { Work(*FEvoScreen::GetHUD()); }); }

	void LookAtMenus();
	void LookAtPlanet();
	void LookAtPages();
	void LookAtPause();
END_DEFINE_SPEC(FEvoLayoutSpec)

void FEvoLayoutSpec::LookAtMenus()
{
	FEvoScreen& S = *Screen;
	Look(TEXT("WBP_MainMenu"));
	S.Click(TEXT("WBP_MainMenu/ChallengesButton"));
	Look(TEXT("WBP_ChallengesPage"));
	S.Press(EKeys::Escape);
	S.ExpectHidden(TEXT("WBP_ChallengesPage"));
	S.Click(TEXT("WBP_MainMenu/FirstButton"));
	Look(TEXT("WBP_NewWorld"));
	S.Press(EKeys::Escape);
	S.ExpectHidden(TEXT("WBP_NewWorld"));
}

void FEvoLayoutSpec::LookAtPlanet()
{
	LookAtHUD(TEXT("au repos"));
	for (const EEvoShelf Shelf : { EEvoShelf::Land, EEvoShelf::Climate, EEvoShelf::Plants, EEvoShelf::Animals, EEvoShelf::Wonders, EEvoShelf::Lab, EEvoShelf::Lenses })
	{
		InHUD([Shelf](UEvoHUDWidget& Hud) { Hud.OpenShelf(Shelf); });
		LookAtHUD(*FString::Printf(TEXT("tiroir %d"), static_cast<int32>(Shelf)));
		InHUD([](UEvoHUDWidget& Hud) { Hud.CloseShelf(); });
	}
	InHUD([](UEvoHUDWidget& Hud) { Hud.ChooseSpecies(FEvoScreen::GetSimulation()->GetCreatures()[0].SpeciesId); });
	LookAtHUD(TEXT("une espèce choisie"));
	InHUD([](UEvoHUDWidget& Hud) { Hud.CloseShelf(); Hud.ToggleObservation(); });
	Look(TEXT("WBP_Observe"), TEXT(""), 6);
	InHUD([](UEvoHUDWidget& Hud) { Hud.LeaveObservation(); });
}

void FEvoLayoutSpec::LookAtPages()
{
	struct FTab { EEvoAnimalTab Tab; const TCHAR* Name; };
	for (const FTab& One : { FTab{ EEvoAnimalTab::Life, TEXT("vie") }, FTab{ EEvoAnimalTab::Body, TEXT("corps") }, FTab{ EEvoAnimalTab::Family, TEXT("famille") }, FTab{ EEvoAnimalTab::Place, TEXT("milieu") } })
	{
		for (const bool bNumbers : { false, true })
		{
			InHUD([&One, bNumbers](UEvoHUDWidget& Hud)
			{
				Hud.ShowAnimal(FEvoScreen::GetSimulation()->GetCreatures().Last().Id);
				UEvoAnimalPageWidget& Page = *Hud.GetPages()->Make<UEvoAnimalPageWidget>();
				Page.ShowTab(One.Tab);
				Page.SetNumbers(bNumbers);
			});
			Look(TEXT("WBP_AnimalPage"), *FString::Printf(TEXT("(%s%s)"), One.Name, bNumbers ? TEXT(", chiffres") : TEXT("")));
		}
	}
	for (const bool bNumbers : { false, true })
	{
		const TCHAR* Case = bNumbers ? TEXT("(chiffres)") : TEXT("(mots)");
		InHUD([bNumbers](UEvoHUDWidget& Hud) { Hud.ShowSpecies(0); Hud.GetPages()->Make<UEvoSpeciesPageWidget>()->SetNumbers(bNumbers); });
		Look(TEXT("WBP_SpeciesPage"), Case);
		InHUD([bNumbers](UEvoHUDWidget& Hud) { Hud.ShowLineage(0); Hud.GetPages()->Make<UEvoLineagePageWidget>()->SetNumbers(bNumbers); });
		Look(TEXT("WBP_LineagePage"), Case);
	}
	InHUD([](UEvoHUDWidget& Hud) { Hud.ShowComparison(0); });
	Look(TEXT("WBP_ComparisonPage"));
	for (const EEvoBookPage Page : { EEvoBookPage::Research, EEvoBookPage::Chronicle, EEvoBookPage::Collection, EEvoBookPage::Planet })
	{
		InHUD([Page](UEvoHUDWidget& Hud) { Hud.ShowBook(Page); });
		Look(TEXT("WBP_Book"), *FString::Printf(TEXT("(page %d)"), static_cast<int32>(Page)));
	}
	InHUD([](UEvoHUDWidget& Hud) { Hud.ShowPhotos(); });
	Look(TEXT("WBP_Book"), TEXT("(album)"));
	InHUD([](UEvoHUDWidget& Hud) { FEvoSimulationLab(*FEvoScreen::GetSimulation()).GrantChoices(2); Hud.ShowIdeas(true); });
	Look(TEXT("WBP_IdeasPage"));
	InHUD([](UEvoHUDWidget& Hud)
	{
		UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
		const int32 Node = Sim.GetResearchTree()->Nodes.IndexOfByPredicate([&Sim](const FEvoResearchNode& One) { return Sim.CanChooseNode(One.Id); });
		Sim.ChooseNode(Sim.GetResearchTree()->Nodes[Node].Id);
		Hud.ShowOpened(Node);
	});
	Look(TEXT("WBP_OpenedPage"));
	InHUD([](UEvoHUDWidget& Hud) { Hud.ClosePages(); Hud.ShowBirth(1, FEvoScreen::GetSimulation()->GetCreatures()[0].Cell); });
	Look(TEXT("WBP_BirthPage"));
	InHUD([](UEvoHUDWidget& Hud) { Hud.ClosePages(); });
}

void FEvoLayoutSpec::LookAtPause()
{
	FEvoScreen& S = *Screen;
	S.Press(EKeys::Escape);
	Look(TEXT("WBP_PauseMenu"));
	S.Click(TEXT("WBP_PauseMenu/RestartButton"));
	Look(TEXT("WBP_PauseMenu"), TEXT("(question)"));
	S.Click(TEXT("WBP_PauseMenu/StayButton"));
	S.Click(TEXT("WBP_PauseMenu/SaveButton"));
	S.Click(TEXT("WBP_PauseMenu/PlanetsButton"));
	Look(TEXT("WBP_PlanetsPage"));
	S.Press(EKeys::Escape);
	S.Click(TEXT("WBP_PauseMenu/OptionsButton"));
	for (int32 Tab = 0; Tab < 4; ++Tab)
	{
		S.Click(*FString::Printf(TEXT("WBP_OptionsPage/TabPart[%d]/Button"), Tab));
		Look(TEXT("WBP_OptionsPage"), *FString::Printf(TEXT("(onglet %d)"), Tab + 1));
	}
	S.Press(EKeys::Escape);
	S.Press(EKeys::Escape);
	S.ExpectHidden(TEXT("WBP_PauseMenu"));
	// Everybody dies: the last page.
	InHUD([](UEvoHUDWidget& Hud)
	{
		UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
		TArray<int32> All;
		for (const FEvoCreature& C : Sim.GetCreatures()) { All.Add(C.Id); }
		for (const int32 Id : All) { FEvoSimulationLab(Sim).Kill(Id); }
		Sim.RunFor(2.f);
		Hud.ShowSilence();
	});
	Look(TEXT("WBP_SilencePage"));
}

void FEvoLayoutSpec::Define()
{
	static const FVariant Variants[] = {
		{ TEXT("Français 1600 x 900"), TEXT("fr"), { 1600, 900 }, false, 100 },
		{ TEXT("Anglais 1280 x 720"), TEXT("en"), { 1280, 720 }, false, 100 },
		{ TEXT("Français grand texte 1280 x 720"), TEXT("fr"), { 1280, 720 }, true, 100 },
		{ TEXT("Anglais grand texte fenêtre large"), TEXT("en"), { 1720, 720 }, true, 100 },
		{ TEXT("Français interface à 90 % fenêtre large"), TEXT("fr"), { 1720, 720 }, false, 90 },
	};
	for (const FVariant& V : Variants)
	{
		It(V.Name, EAsyncExecution::ThreadPool, EvoScreen::Limit, [this, V]()
		{
			Screen = MakeUnique<FEvoScreen>(*this);
			if (!Screen->OpenMenu(V.Size)) { return; }
			// The editor sets the language of the game each time it opens one: this one comes after, and leaves with it.
			FEvoScreen::InGame([&V]() { FTextLocalizationManager::Get().EnableGameLocalizationPreview(V.Culture); });
			FEvoScreen::InGame([&V]() { UEvoOptions::Get().Change([&V](FEvoOptionValues& Values) { Values.bLargeText = V.bLargeText; Values.InterfaceScale = V.Scale; }); });
			LookAtMenus();
			// Life has gone on for a quarter of an hour, and other species have come.
			FEvoScreen::InGame([]() { FEvoGameSetup Setup; Setup.Seed = 64352; FEvoScreen::GetGame()->StartGame(UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous(), Setup); });
			if (!Screen->ExpectPlanet()) { return; }
			FEvoScreen::InGame([]()
			{
				FEvoScreen::GetPlayer()->ToggleTime();
				FEvoScreen::GetSimulation()->RunFor(900.f);
				FEvoScreen::AddSpecies(8);
				FEvoScreen::GetSimulation()->RunFor(5.f);
				FEvoScreen::GetHUD()->ClosePages();
			});
			LookAtPlanet();
			LookAtPages();
			LookAtPause();
		});
	}

	AfterEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		if (Screen) { FEvoScreen::InGame([]() { UEvoOptions::Get().Change([](FEvoOptionValues& Values) { Values = FEvoOptionValues(); }); }); }
		Screen.Reset();
	});
}

#endif
