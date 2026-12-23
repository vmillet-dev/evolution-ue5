// Evolution — Widget Blueprints of what stands around a game: planets kept, the way from one world to another, main menu, options, new planet (Docs/INTERFACE.md, lot 4).

#include "EvoPagePieces.h"

#include "Components/ButtonSlot.h"
#include "UI/EvoLoadingWidget.h"
#include "UI/EvoMainMenuWidget.h"
#include "UI/EvoNewGameWidget.h"
#include "UI/EvoPlanetsPageWidget.h"

#define LOCTEXT_NAMESPACE "EvoOutside"

using namespace EvoPagePieces;

namespace EvoOutsidePieces
{
	/** A question over the whole page: title, words, stay or go on (QuestionPart, QuestionTitle, QuestionText, KeepButton, TakeButton). */
	static void Question(FEvoGlass& W, UCanvasPanel* Page, const FText& Stay, const FText& Go, bool bDanger)
	{
		const UEvoUIStyle& S = W.S;
		UCanvasPanel* Whole = W.Make<UCanvasPanel>(TEXT("QuestionPart"));
		UImage* Dark = W.Bar(nullptr, 64.f, 64.f, FLinearColor(0.f, 0.f, 0.f, 0.5f));
		Dark->SetVisibility(ESlateVisibility::Visible);
		FEvoGlass::AddCanvas(Whole, Dark, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
		auto* Asked = W.Make<UVerticalBox>();
		FEvoGlass::AddV(Asked, W.Say(TEXT("QuestionTitle"), FText::GetEmpty(), 42.f, S.Ivory, EEvoFontWeight::Regular, ETextJustify::Center, 660.f), FMargin(0.f), HAlign_Center);
		FEvoGlass::AddV(Asked, W.Say(TEXT("QuestionText"), FText::GetEmpty(), 21.f, S.Quiet, EEvoFontWeight::Regular, ETextJustify::Center, 640.f), FMargin(0, 14, 0, 34), HAlign_Center);
		auto* Answers = W.Make<UHorizontalBox>();
		FEvoGlass::AddH(Answers, W.PressText(TEXT("KeepButton"), Stay, EEvoButtonLook::Solid, 0.f, 60.f, 21.f), FMargin(0, 0, 12, 0));
		FEvoGlass::AddH(Answers, W.PressText(TEXT("TakeButton"), Go, EEvoButtonLook::Line, 0.f, 60.f, 21.f, nullptr, bDanger ? &S.Ember : nullptr));
		FEvoGlass::AddV(Asked, Answers, FMargin(0.f), HAlign_Center);
		FEvoGlass::AddCanvas(Whole, W.Pane(nullptr, W.Size(Asked, 680.f, 0.f), FMargin(60.f, 44.f, 60.f, 48.f), true), FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f), true);
		FEvoGlass::AddCanvas(Page, Whole, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
	}

	/** Plain night over the whole screen; nothing under it answers. */
	static void Night(FEvoGlass& W, UCanvasPanel* Page)
	{
		UImage* Dark = W.Bar(nullptr, 64.f, 64.f, W.S.Night.CopyWithNewOpacity(1.f));
		Dark->SetVisibility(ESlateVisibility::Visible);
		FEvoGlass::AddCanvas(Page, Dark, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
	}
}

void FEvoContentBuilder::BuildOutside()
{
	using F = FEvoWidgetFactory;
	using Weight = EEvoFontWeight;
	auto ClassOf = [this](const TCHAR* Name) { return LoadBlueprintClass(PagePath(Name)); };

	// ---------------------------------------------------------------- A planet of the list (board "Sauvegardes")
	{
		FEvoGlass W(PagePath(TEXT("WBP_PlanetTile")), UEvoPlanetTileWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Wide = 400.f, High = 500.f;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			FEvoGlass::At(Root, PressId(W, TEXT("Button"), nullptr), 0.f, 0.f, Wide, High);
			F::AddCanvas(Root, W.Globe(TEXT("Globe"), 226.f, 1.f), LeftTop, FVector2D(0.5f, 0.5f), FMargin(0.5f * Wide, 160.f, 0.f, 0.f), true);
			auto* Names = W.Make<UHorizontalBox>(TEXT("NamePart"));
			auto* Either = W.Make<UOverlay>();
			FEvoGlass::Put(Either, W.Say(TEXT("NameText"), FText::GetEmpty(), 32.f, S.Ivory, Weight::Medium), HAlign_Center, VAlign_Center);
			F::AddH(Names, Shrinks(W, nullptr, Either, Wide - 70.f));
			F::AddH(Names, W.PressSign(TEXT("RenameButton"), TEXT("Edit"), 20.f, EEvoButtonLook::Quiet, 40.f), FMargin(6, 0, 0, 0));
			F::AddCanvas(Root, Names, LeftTop, FVector2D(0.5f, 0.5f), FMargin(0.5f * Wide, 354.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Size(Field(W, TEXT("NameBox"), 28.f), 340.f, 0.f), LeftTop, FVector2D(0.5f, 0.5f), FMargin(0.5f * Wide, 354.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Say(TEXT("LineText"), FText::GetEmpty(), 19.f, S.Quiet, Weight::Regular, ETextJustify::Center), LeftTop, FVector2D(0.5f, 0.f), FMargin(0.5f * Wide, 381.f, 0.f, 0.f), true);
			auto* Animals = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < 5; ++I) { F::AddH(Animals, W.Portrait(*Numbered(TEXT("Portrait"), I), 42.f), FMargin(3.f, 0.f)); }
			F::AddCanvas(Root, Animals, LeftTop, FVector2D(0.5f, 0.f), FMargin(0.5f * Wide, 424.f, 0.f, 0.f), true);
			W.SetRoot(W.Size(Root, Wide, High));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- "My planets" (board "Sauvegardes")
	{
		FEvoGlass W(PagePath(TEXT("WBP_PlanetsPage")), UEvoPlanetsPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			EvoOutsidePieces::Night(W, Root);
			BackWay(W, Root);
			F::AddCanvas(Root, W.Say(TEXT("TitleText"), FText::GetEmpty(), 52.f, S.Ivory, Weight::Regular, ETextJustify::Center), CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 27.f, 0.f, 0.f), true);
			UTextBlock* Away = W.Say(TEXT("TrashText"), FText::GetEmpty(), 19.f, S.Quiet);
			F::AddCanvas(Root, W.Size(W.Press(TEXT("TrashButton"), Away, EEvoButtonLook::Quiet, FMargin(14.f, 0.f)), 0.f, 48.f), RightTop, FVector2D(1.f, 0.f), FMargin(-44.f, 44.f, 0.f, 0.f), true);

			auto* Row = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < UEvoPlanetsPageWidget::MaxTiles; ++I) { F::AddH(Row, W.Child(ClassOf(TEXT("WBP_PlanetTile")), *Numbered(TEXT("Tile"), I)), FMargin(30.f, 0.f)); }
			F::AddCanvas(Root, Row, CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 150.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.PressSign(TEXT("EarlierButton"), TEXT("Back"), 24.f, EEvoButtonLook::Quiet, 44.f), LeftTop, FVector2D(0.f, 0.f), FMargin(10.f, 288.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.PressSign(TEXT("LaterButton"), TEXT("Next"), 24.f, EEvoButtonLook::Quiet, 44.f), RightTop, FVector2D(1.f, 0.f), FMargin(-10.f, 288.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Say(TEXT("EmptyText"), FText::GetEmpty(), 23.f, S.Quiet, Weight::Regular, ETextJustify::Center, 700.f), CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 330.f, 0.f, 0.f), true);

			// ---- The moments of the one chosen, along a line
			UCanvasPanel* Pane = W.Make<UCanvasPanel>();
			FEvoGlass::At(Pane, W.Say(TEXT("LineTitle"), FText::GetEmpty(), 34.f, S.Ivory), 49.f, 32.f);
			UScaleBox* Facts = W.Make<UScaleBox>();
			Facts->SetStretch(EStretch::ScaleToFit);
			Facts->SetStretchDirection(EStretchDirection::DownOnly);
			if (UScaleBoxSlot* Right = Cast<UScaleBoxSlot>(Facts->AddChild(W.Say(TEXT("FactsText"), FText::GetEmpty(), 19.f, S.Quiet, Weight::Regular, ETextJustify::Right)))) { Right->SetHorizontalAlignment(HAlign_Right); Right->SetVerticalAlignment(VAlign_Center); }
			F::AddCanvas(Pane, Facts, FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(370.f, 40.f, 454.f, 36.f), false);
			UCanvasPanel* Area = W.Make<UCanvasPanel>(TEXT("LineArea"));
			FEvoGlass::At(Area, W.Bar(TEXT("LineBar"), 64.f, 2.f, UEvoUIStyle::WithAlpha(S.Ivory, 0.5f)), 0.f, 35.f, 64.f, 2.f);
			F::AddCanvas(Area, W.Say(TEXT("CloseText"), FText::GetEmpty(), 19.f, S.Ivory, Weight::Regular, ETextJustify::Center), LeftTop, FVector2D(0.5f, 0.f), FMargin(0.f, 70.f, 0.f, 0.f), true);
			for (int32 I = 0; I < UEvoPlanetsPageWidget::MaxMarks; ++I)
			{
				auto* Stack = W.Make<UVerticalBox>();
				UBorder* Disc = W.Make<UBorder>(*Numbered(TEXT("MarkDisc"), I));
				Disc->SetBrush(UEvoUIStyle::MakeBox(S.Night, 24.f, UEvoUIStyle::WithAlpha(S.Ivory, 0.75f), 1.5f));
				Disc->SetHorizontalAlignment(HAlign_Center);
				Disc->SetVerticalAlignment(VAlign_Center);
				Disc->SetContent(W.Sign(*Numbered(TEXT("MarkSign"), I), TEXT("Play"), 26.f, S.Ivory));
				F::AddV(Stack, W.Size(Disc, 48.f, 48.f), FMargin(0, 0, 0, 10), HAlign_Center);
				F::AddV(Stack, W.Say(*Numbered(TEXT("MarkText"), I), FText::GetEmpty(), 19.f, S.Quiet, Weight::Regular, ETextJustify::Center, 160.f), FMargin(0.f), HAlign_Center);
				UEvoIdButton* Mark = PressId(W, *Numbered(TEXT("Mark"), I), Stack, EEvoButtonLook::Quiet, FMargin(0.f, 6.f));
				if (UButtonSlot* Inside = Cast<UButtonSlot>(Stack->Slot)) { Inside->SetVerticalAlignment(VAlign_Top); }
				FEvoGlass::At(Area, Mark, 0.f, 6.f, 170.f, 126.f);
			}
			F::AddCanvas(Pane, Area, FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(36.f, 100.f, 440.f, 150.f), false);
			F::AddCanvas(Pane, W.Bar(nullptr, 1.f, 192.f, S.Line), RightTop, FVector2D(0.f, 0.f), FMargin(-398.f, 41.f, 1.f, 192.f), false);
			auto* Orders = W.Make<UVerticalBox>(TEXT("KeptOrders"));
			F::AddV(Orders, W.PressText(TEXT("GoButton"), LOCTEXT("ResumeHere", "Resume here"), EEvoButtonLook::Solid, 300.f, 64.f, 23.f, TEXT("GoText")), FMargin(0, 0, 0, 12));
			auto* Pair = W.Make<UHorizontalBox>();
			F::AddH(Pair, W.PressText(TEXT("CopyButton"), LOCTEXT("Copy", "Copy"), EEvoButtonLook::Line, 144.f, 48.f, 19.f), FMargin(0, 0, 12, 0));
			F::AddH(Pair, W.PressText(TEXT("DeleteButton"), LOCTEXT("TakeAway", "Take away"), EEvoButtonLook::Line, 144.f, 48.f, 19.f, nullptr, &S.Ember));
			F::AddV(Orders, Pair);
			F::AddCanvas(Pane, Orders, RightTop, FVector2D(0.f, 0.f), FMargin(-349.f, 73.f, 0.f, 0.f), true);
			auto* Back = W.Make<UVerticalBox>(TEXT("TrashOrders"));
			F::AddV(Back, W.PressText(TEXT("PutBackButton"), LOCTEXT("PutBack", "Put it back"), EEvoButtonLook::Solid, 300.f, 64.f, 23.f));
			F::AddCanvas(Pane, Back, RightTop, FVector2D(0.f, 0.f), FMargin(-349.f, 103.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Pane(TEXT("LinePane"), Pane, FMargin(0.f), true), FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(100.f, 714.f, 100.f, 270.f), false);

			// ---- What has just been done
			auto* Said = W.Make<UHorizontalBox>();
			F::AddH(Said, W.Say(TEXT("StatusText"), FText::GetEmpty(), S.Body, S.Ivory, Weight::Medium, ETextJustify::Center));
			auto* Undo = W.Make<UHorizontalBox>(TEXT("UndoPart"));
			F::AddH(Undo, W.PressText(TEXT("UndoButton"), LOCTEXT("PutBack", "Put it back"), EEvoButtonLook::Line, 0.f, 44.f, 18.f), FMargin(18, 0, 0, 0));
			F::AddH(Said, Undo);
			F::AddCanvas(Root, Said, CentreTop, FVector2D(0.5f, 0.5f), FMargin(0.f, 1032.f, 0.f, 0.f), true);
			EvoOutsidePieces::Question(W, Root, LOCTEXT("KeepIt", "Leave it here"), LOCTEXT("TakeIt", "Take it away"), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- From one world to another (board "Chargement")
	{
		FEvoGlass W(PagePath(TEXT("WBP_Loading")), UEvoLoadingWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			EvoOutsidePieces::Night(W, Root);
			UScaleBox* Fill = W.Make<UScaleBox>(TEXT("PicturePart"));
			Fill->SetStretch(EStretch::ScaleToFill);
			Fill->SetClipping(EWidgetClipping::ClipToBounds);
			Fill->AddChild(W.Bar(TEXT("Picture"), 1600.f, 900.f, FLinearColor::White));
			F::AddCanvas(Root, Fill, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			UCanvasPanel* Far = W.Make<UCanvasPanel>(TEXT("GlobePart"));
			F::AddCanvas(Far, W.Globe(TEXT("Globe"), 1240.f), FAnchors(0.66f, 0.42f), FVector2D(0.5f, 0.5f), FMargin(0.f), true);
			F::AddCanvas(Far, W.Figure(TEXT("Figure"), 760.f), FAnchors(0.68f, 0.f), FVector2D(0.5f, 1.f), FMargin(0.f, 800.f, 0.f, 0.f), true);
			F::AddCanvas(Root, Far, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Bar(TEXT("Shade"), 64.f, 64.f, FLinearColor::White), FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 640.f), false);
			auto* Words = W.Make<UVerticalBox>();
			F::AddV(Words, W.Say(TEXT("PlaceText"), FText::GetEmpty(), 22.f, S.Glacier), FMargin(2, 0, 0, 6));
			UTextBlock* Sentence = W.Say(TEXT("SentenceText"), FText::GetEmpty(), 54.f, S.Ivory, Weight::Regular, ETextJustify::Left, 1180.f);
			Sentence->SetLineHeightPercentage(0.8f);
			F::AddV(Words, Sentence);
			F::AddCanvas(Root, Words, FAnchors(0.f, 1.f), FVector2D(0.f, 1.f), FMargin(108.f, -152.f, 0.f, 0.f), true);
			UEvoTrack* Line = W.Line(TEXT("Line"), 0.f);
			F::AddCanvas(Root, Line, FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 0.5f), FMargin(110.f, -76.f, 110.f, 12.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}
}

void FEvoContentBuilder::BuildMenus()
{
	using F = FEvoWidgetFactory;
	using Weight = EEvoFontWeight;
	auto ClassOf = [this](const TCHAR* Name) { return LoadBlueprintClass(PagePath(Name)); };

	// ---------------------------------------------------------------- Main menu (board "MenuPrincipal")
	{
		FEvoGlass W(PagePath(TEXT("WBP_MainMenu")), UEvoMainMenuWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Wide = 640.f, Inside = 471.f, High = 68.f;
			const FAnchors LeftEdge(0.f, 0.f, 0.f, 1.f);
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UImage* Veil = W.Bar(TEXT("Veil"), 64.f, 64.f, S.Night.CopyWithNewOpacity(1.f));
			F::AddCanvas(Root, Veil, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			UCanvasPanel* Frame = W.Make<UCanvasPanel>(TEXT("MenuFrame"));
			UBackgroundBlur* Frost = W.Make<UBackgroundBlur>();
			Frost->SetBlurStrength(S.GlassBlur);
			F::AddCanvas(Frame, Frost, LeftEdge, FVector2D(0.f, 0.f), FMargin(0.f, 0.f, Wide, 0.f), false);
			F::AddCanvas(Frame, W.Bar(nullptr, 64.f, 64.f, UEvoUIStyle::WithAlpha(S.Night, S.GlassOpacity)), LeftEdge, FVector2D(0.f, 0.f), FMargin(0.f, 0.f, Wide, 0.f), false);
			F::AddCanvas(Frame, W.Bar(nullptr, 1.f, 64.f, S.Line), LeftEdge, FVector2D(0.f, 0.f), FMargin(Wide - 1.f, 0.f, 1.f, 0.f), false);

			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(nullptr, FText::AsCultureInvariant(TEXT("Evolution")), 104.f, S.Ivory), FMargin(-4, 0, 0, 60));
			// The filled button: the planet left, or the first one to make.
			auto Filled = [&](const TCHAR* Part, const TCHAR* Name, const FText& Label, const TCHAR* Value, const FText& Text)
			{
				auto* Row = W.Make<UHorizontalBox>();
				auto* Words = W.Make<UVerticalBox>();
				F::AddV(Words, W.Say(nullptr, Label, 28.f, S.Night, Weight::Medium));
				F::AddV(Words, Shrinks(W, nullptr, W.Say(Value, Text, 18.f, S.Night), Inside - 100.f), FMargin(0, -2, 0, 0), HAlign_Left);
				F::AddH(Row, Words, FMargin(29, 0, 0, 0), true);
				F::AddH(Row, W.Sign(nullptr, TEXT("Go"), 28.f, S.Night), FMargin(0, 0, 29, 0));
				USizeBox* Whole = W.Size(W.Press(Name, W.Size(Row, Inside, 0.f), EEvoButtonLook::Solid), Inside, 104.f, Part);
				F::AddV(Stack, Whole, FMargin(0, 0, 0, 26));
			};
			Filled(TEXT("ResumePart"), TEXT("ResumeButton"), LOCTEXT("MenuResume", "Resume"), TEXT("ResumeLine"), FText::GetEmpty());
			Filled(TEXT("FirstPart"), TEXT("FirstButton"), LOCTEXT("NewPlanet", "New planet"), nullptr, LOCTEXT("FirstWords", "A world to shape, a first herd to watch"));
			auto Entry = [&](const TCHAR* Part, const TCHAR* Name, const FText& Label, const TCHAR* Value)
			{
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Say(nullptr, Label, 25.f, S.Ivory), FMargin(0.f), true);
				if (Value) { F::AddH(Row, W.Say(Value, FText::GetEmpty(), 18.f, S.Quiet), FMargin(14, 0, 0, 0)); }
				UOverlay* Whole = W.Make<UOverlay>(Part);
				FEvoGlass::Put(Whole, W.Size(W.Press(Name, W.Size(Row, Inside, 0.f), EEvoButtonLook::Quiet), Inside, High), HAlign_Fill, VAlign_Fill);
				FEvoGlass::Put(Whole, W.Bar(nullptr, Inside, 1.f, S.Line), HAlign_Fill, VAlign_Bottom);
				F::AddV(Stack, Whole);
			};
			Entry(TEXT("NewPart"), TEXT("NewGameButton"), LOCTEXT("NewPlanet", "New planet"), nullptr);
			Entry(nullptr, TEXT("ChallengesButton"), LOCTEXT("Challenges", "Challenges"), TEXT("ChallengesValue"));
			Entry(TEXT("PlanetsPart"), TEXT("PlanetsButton"), LOCTEXT("MyPlanets", "My planets"), TEXT("PlanetsValue"));
			Entry(nullptr, TEXT("LanguageButton"), LOCTEXT("Language", "Language"), TEXT("LanguageText"));
			Entry(nullptr, TEXT("TextSizeButton"), LOCTEXT("TextSizeLine", "Size of the text"), TEXT("TextSizeValue"));
			F::AddCanvas(Frame, Stack, LeftTop, FVector2D(0.f, 0.f), FMargin(96.f, 89.f, 0.f, 0.f), true);
			F::AddCanvas(Frame, W.Size(W.Press(TEXT("QuitButton"), W.Say(nullptr, LOCTEXT("Quit", "Quit"), 20.f, S.Quiet), EEvoButtonLook::Quiet, FMargin(14.f, 0.f)), 0.f, 48.f), FAnchors(0.f, 1.f), FVector2D(0.f, 1.f), FMargin(82.f, -52.f, 0.f, 0.f), true);
			F::AddCanvas(Root, Frame, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			UUserWidget* Setup = W.Child(ClassOf(TEXT("WBP_NewGame")), TEXT("NewGame"));
			EvoBuilder::SetObject(Setup, TEXT("EntryClass"), ClassOf(TEXT("WBP_ChoiceButton")));
			F::AddCanvas(Root, Setup, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f), true);
			F::AddCanvas(Root, W.Child(ClassOf(TEXT("WBP_PlanetsPage")), TEXT("PlanetsPage")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}
}

#undef LOCTEXT_NAMESPACE
