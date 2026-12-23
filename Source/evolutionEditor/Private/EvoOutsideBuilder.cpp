// Evolution — Widget Blueprints of what stands around a game: planets kept, the way from one world to another, main menu, options, new planet (Docs/INTERFACE.md, lot 4).

#include "EvoPagePieces.h"

#include "Components/ButtonSlot.h"
#include "UI/EvoLoadingWidget.h"
#include "UI/EvoMainMenuWidget.h"
#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/EvoTrack.h"
#include "UI/EvoNewWorldPageWidget.h"
#include "UI/EvoChallengesPageWidget.h"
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

	/** Choices side by side in one outline (<Name>0.. and <Name>Text0..); the code fills the one chosen. */
	static UWidget* Choices(FEvoGlass& W, const TCHAR* Name, const TArray<FText>& Words)
	{
		const UEvoUIStyle& S = W.S;
		auto* Row = W.Make<UHorizontalBox>();
		for (int32 I = 0; I < Words.Num(); ++I)
		{
			if (I > 0) { FEvoGlass::AddH(Row, W.Bar(nullptr, 1.f, 46.f, S.Line)); }
			UEvoIdButton* One = PressId(W, *Numbered(Name, I), W.Say(*Numbered(*(FString(Name) + TEXT("Text")), I), Words[I], 19.f, S.Quiet, EEvoFontWeight::Regular, ETextJustify::Center), EEvoButtonLook::Quiet, FMargin(20.f, 0.f));
			FEvoGlass::AddH(Row, W.Size(One, 0.f, 46.f));
		}
		UBorder* Outline = W.Make<UBorder>();
		Outline->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, S.ButtonRadius, S.Line, 1.f));
		Outline->SetPadding(FMargin(1.f));
		Outline->SetContent(Row);
		return Outline;
	}

	/** Yes or no (<Name>0, with its lane and its knob). */
	static UWidget* Switch(FEvoGlass& W, const TCHAR* Name)
	{
		UBorder* Knob = W.Make<UBorder>(*Numbered(*(FString(Name) + TEXT("Knob")), 0));
		Knob->SetBrush(UEvoUIStyle::MakeBox(W.S.Ivory, 12.f));
		UBorder* Lane = W.Make<UBorder>(*Numbered(*(FString(Name) + TEXT("Lane")), 0));
		Lane->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 16.f, UEvoUIStyle::WithAlpha(W.S.Ivory, 0.45f), 1.5f));
		Lane->SetPadding(FMargin(5.f));
		Lane->SetVerticalAlignment(VAlign_Center);
		Lane->SetContent(W.Size(Knob, 22.f, 22.f));
		return W.Size(PressId(W, *Numbered(Name, 0), W.Size(Lane, 58.f, 32.f)), 58.f, 32.f);
	}

	/** A line of the options: its word, what it does under it, its control on the right. */
	static UWidget* Option(FEvoGlass& W, const FText& Label, const FText& Note, UWidget* Control, const TCHAR* NoteName = nullptr, float Width = 900.f)
	{
		const UEvoUIStyle& S = W.S;
		auto* Words = W.Make<UVerticalBox>();
		FEvoGlass::AddV(Words, W.Say(nullptr, Label, 21.f, S.Ivory));
		if (NoteName || !Note.IsEmpty()) { FEvoGlass::AddV(Words, W.Say(NoteName, Note, 18.f, S.Quiet)); }
		auto* Row = W.Make<UHorizontalBox>();
		FEvoGlass::AddH(Row, Words, FMargin(0.f), true);
		FEvoGlass::AddH(Row, Control);
		UOverlay* Whole = W.Make<UOverlay>();
		FEvoGlass::Put(Whole, W.Bar(nullptr, Width, 1.f, S.Line), HAlign_Fill, VAlign_Top);
		FEvoGlass::Put(Whole, Row, HAlign_Fill, VAlign_Center);
		return W.Size(Whole, Width, 89.f);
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

	// ---------------------------------------------------------------- Options (boards "Options", "OptionsTouches", "OptionsJeu", "OptionsLecture")
	{
		FEvoGlass W(PagePath(TEXT("WBP_OptionsPage")), UEvoOptionsPageWidget::StaticClass());
		if (W.IsNew())
		{
			using namespace EvoOutsidePieces;
			const UEvoUIStyle& S = W.S;
			using Page = UEvoOptionsPageWidget;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			Backdrop(W, Root, 0.62f, 8.f);
			UCanvasPanel* Pane = W.Make<UCanvasPanel>();

			// ---- On the left, the tabs
			F::AddCanvas(Pane, W.Bar(nullptr, 1.f, 64.f, S.Line), FAnchors(0.f, 0.f, 0.f, 1.f), FVector2D(0.f, 0.f), FMargin(310.f, 0.f, 1.f, 0.f), false);
			FEvoGlass::At(Pane, W.Say(nullptr, LOCTEXT("Options", "Options"), 44.f, S.Ivory), 41.f, 36.f);
			const FText Names[] = { LOCTEXT("TabImage", "Image"), LOCTEXT("TabKeys", "Keys"), LOCTEXT("TabGame", "Playing"), LOCTEXT("TabReading", "Reading") };
			const TCHAR* const Icons[] = { TEXT("Screen"), TEXT("Keyboard"), TEXT("Gamepad"), TEXT("Reading") };
			for (int32 I = 0; I < Page::NumTabs; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Sign(*Numbered(TEXT("OptionTabSign"), I), Icons[I], 27.f, S.Quiet), FMargin(43, 0, 18, 0));
				F::AddH(Row, W.Say(*Numbered(TEXT("OptionTabText"), I), Names[I], 21.f, S.Quiet), FMargin(0.f), true);
				UOverlay* Whole = W.Make<UOverlay>();
				UEvoIdButton* One = PressId(W, *Numbered(TEXT("OptionTab"), I), Row);
				if (UButtonSlot* Fill = Cast<UButtonSlot>(Row->Slot)) { Fill->SetHorizontalAlignment(HAlign_Fill); }
				UOverlay* Lit = W.Make<UOverlay>(*Numbered(TEXT("OptionTabMark"), I));
				FEvoGlass::Put(Lit, W.Bar(nullptr, 309.f, 66.f, S.Veil), HAlign_Fill, VAlign_Fill);
				FEvoGlass::Put(Lit, W.Bar(nullptr, 3.f, 66.f, S.Glacier), HAlign_Left, VAlign_Fill);
				FEvoGlass::Put(Whole, Lit, HAlign_Fill, VAlign_Fill);
				FEvoGlass::Put(Whole, W.Size(One, 309.f, 66.f), HAlign_Fill, VAlign_Fill);
				FEvoGlass::At(Pane, Whole, 1.f, 131.f + 66.f * I);
			}
			F::AddCanvas(Pane, W.PressText(TEXT("ResetButton"), LOCTEXT("AsAtStart", "As at the start"), EEvoButtonLook::Line, 237.f, 48.f, 19.f), FAnchors(0.f, 1.f), FVector2D(0.f, 1.f), FMargin(37.f, -35.f, 0.f, 0.f), true);
			F::AddCanvas(Pane, W.PressSign(TEXT("CloseButton"), TEXT("Close"), 27.f, EEvoButtonLook::Quiet, 52.f), RightTop, FVector2D(1.f, 0.f), FMargin(-23.f, 21.f, 0.f, 0.f), true);
			F::AddCanvas(Pane, W.Say(TEXT("SaidText"), FText::GetEmpty(), 18.f, S.Glacier, Weight::Regular, ETextJustify::Left, 880.f), FAnchors(0.f, 1.f), FVector2D(0.f, 1.f), FMargin(363.f, -30.f, 0.f, 0.f), true);
			auto Tab = [&](int32 Index) { auto* Stack = W.Make<UVerticalBox>(*Numbered(TEXT("OptionPage"), Index)); FEvoGlass::At(Pane, Stack, 363.f, 97.f); return Stack; };

			// ---- Image: the world as it is drawn now
			{
				UVerticalBox* Rows = Tab(Page::Image);
				UOverlay* Seen = W.Make<UOverlay>();
				UImage* Picture = W.Bar(TEXT("Preview"), 900.f, 290.f, UEvoUIStyle::WithAlpha(S.Veil, 0.6f));
				FEvoGlass::Put(Seen, Picture, HAlign_Fill, VAlign_Fill);
				UBorder* Chip = W.Make<UBorder>();
				Chip->SetBrush(UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Night, 0.86f), S.ButtonRadius));
				Chip->SetPadding(FMargin(18.f, 9.f));
				Chip->SetContent(W.Say(TEXT("FramesText"), FText::GetEmpty(), 18.f, S.Ivory));
				FEvoGlass::Put(Seen, Chip, HAlign_Right, VAlign_Bottom, FMargin(0.f, 0.f, 16.f, 16.f));
				F::AddV(Rows, W.Size(Seen, 900.f, 290.f), FMargin(0, 0, 0, 26));
				F::AddV(Rows, Option(W, LOCTEXT("Quality", "Quality"), FText::GetEmpty(), Choices(W, TEXT("Quality"), { LOCTEXT("QualityLight", "Simple"), LOCTEXT("QualityBalanced", "Balanced"), LOCTEXT("QualityBeautiful", "Beautiful") }), TEXT("QualityNote")));
				F::AddV(Rows, Option(W, LOCTEXT("Window", "Display"), FText::GetEmpty(), Choices(W, TEXT("Window"), { LOCTEXT("WindowWindow", "Window"), LOCTEXT("WindowBorderless", "Borderless"), LOCTEXT("WindowFull", "Full screen") })));
				F::AddV(Rows, Option(W, LOCTEXT("Rate", "Frames per second"), LOCTEXT("RateNote", "At most; fewer leave more time to the simulation"), Choices(W, TEXT("Rate"), { FText::AsCultureInvariant(TEXT("60")), FText::AsCultureInvariant(TEXT("120")), FText::AsCultureInvariant(TEXT("144")), LOCTEXT("RateFree", "Free") })));
				F::AddV(Rows, Option(W, LOCTEXT("Grass", "Grass on the ground"), LOCTEXT("GrassNote", "Lightens the views close to the ground"), Choices(W, TEXT("Grass"), { LOCTEXT("GrassLittle", "Little"), LOCTEXT("GrassNormal", "Normal"), LOCTEXT("GrassDense", "Dense") })));
			}
			// ---- Keys: a click on one, then the new one
			{
				UVerticalBox* Rows = Tab(Page::Keys);
				auto* Columns = W.Make<UHorizontalBox>();
				UVerticalBox* Sides[2] = { W.Make<UVerticalBox>(), W.Make<UVerticalBox>() };
				auto Cap = [&](const FText& Word) { UWidget* One = W.KeyCap(Word); One->SetRenderOpacity(0.55f); return One; };
				auto KeyLine = [&](int32 Side, UWidget* Label, UWidget* Caps)
				{
					auto* Row = W.Make<UHorizontalBox>();
					F::AddH(Row, Label, FMargin(0.f), true);
					F::AddH(Row, Caps);
					UOverlay* Whole = W.Make<UOverlay>();
					FEvoGlass::Put(Whole, W.Bar(nullptr, 422.f, 1.f, S.Line), HAlign_Fill, VAlign_Top);
					FEvoGlass::Put(Whole, Row, HAlign_Fill, VAlign_Center);
					F::AddV(Sides[Side], W.Size(Whole, 422.f, 67.f));
				};
				auto Fixed = [&](int32 Side, const FText& Label, const FText& First, const FText& Last)
				{
					auto* Caps = W.Make<UHorizontalBox>();
					F::AddH(Caps, Cap(First));
					if (!Last.IsEmpty()) { F::AddH(Caps, W.Say(nullptr, LOCTEXT("KeyTo", "to"), 18.f, S.Quiet), FMargin(9, 0, 9, 0)); F::AddH(Caps, Cap(Last)); }
					KeyLine(Side, W.Say(nullptr, Label, 20.f, S.Ivory), Caps);
				};
				auto Free = [&](int32 Side, int32 Index, bool bControl = false)
				{
					auto* Caps = W.Make<UHorizontalBox>();
					if (bControl) { F::AddH(Caps, Cap(FText::AsCultureInvariant(TEXT("Ctrl"))), FMargin(0, 0, 8, 0)); }
					UEvoIdButton* Press = PressId(W, *Numbered(TEXT("KeyButton"), Index), W.Say(*Numbered(TEXT("KeyText"), Index), FText::GetEmpty(), 16.f, S.Ivory, Weight::Medium, ETextJustify::Center), EEvoButtonLook::Line, FMargin(10.f, 0.f));
					USizeBox* Room = W.Size(Press, 0.f, 32.f);
					Room->SetMinDesiredWidth(34.f);
					F::AddH(Caps, Room);
					KeyLine(Side, W.Say(*Numbered(TEXT("KeyDoes"), Index), FText::GetEmpty(), 20.f, S.Ivory), Caps);
				};
				// The order of EvoKeys::GetAll: stop, herd, follow, lens, book, undo, watch, faster, slower.
				Free(0, 0);
				Fixed(0, LOCTEXT("KeyFamilies", "Families of tools"), FText::AsCultureInvariant(TEXT("1")), FText::AsCultureInvariant(TEXT("6")));
				Free(0, 1); Free(0, 3); Free(0, 5, true); Free(0, 7);
				Fixed(1, LOCTEXT("KeyPause", "Full pause"), LOCTEXT("KeyEscape", "Esc"), FText::GetEmpty());
				Fixed(1, LOCTEXT("KeyTool", "Tool of the family"), FText::AsCultureInvariant(TEXT("1")), FText::AsCultureInvariant(TEXT("0")));
				Free(1, 2); Free(1, 4); Free(1, 6); Free(1, 8);
				F::AddH(Columns, Sides[0], FMargin(0, 0, 56, 0));
				F::AddH(Columns, Sides[1]);
				F::AddV(Rows, Columns);
				auto* Paces = W.Make<UHorizontalBox>();
				auto Pace = [&](const FText& Label, const TCHAR* Track, const TCHAR* Word, float Right)
				{
					auto* Head = W.Make<UHorizontalBox>();
					F::AddH(Head, W.Say(nullptr, Label, 18.f, S.Ivory), FMargin(0.f), true);
					F::AddH(Head, W.Say(Word, FText::GetEmpty(), 18.f, S.Quiet));
					auto* Stack = W.Make<UVerticalBox>();
					F::AddV(Stack, W.Bar(nullptr, 422.f, 1.f, S.Line), FMargin(0, 0, 0, 22));
					F::AddV(Stack, Head, FMargin(0, 0, 0, 6));
					F::AddV(Stack, W.Size(W.Line(Track, 0.5f, true), 422.f, 36.f), FMargin(0, 0, 0, 14));
					F::AddH(Paces, W.Size(Stack, 422.f, 0.f), FMargin(0, 0, Right, 0));
				};
				Pace(LOCTEXT("Turning", "Turning"), TEXT("TurningTrack"), TEXT("TurningWord"), 56.f);
				Pace(LOCTEXT("Zooming", "Zoom"), TEXT("ZoomingTrack"), TEXT("ZoomingWord"), 0.f);
				F::AddV(Rows, Paces);
				F::AddV(Rows, Option(W, LOCTEXT("Edges", "Turn by touching the edges"), LOCTEXT("EdgesNote", "The mouse against an edge of the screen turns the planet"), Switch(W, TEXT("Edges"))));
			}
			// ---- Game
			{
				UVerticalBox* Rows = Tab(Page::Game);
				F::AddV(Rows, Option(W, LOCTEXT("Language", "Language"), FText::GetEmpty(), Choices(W, TEXT("Language"), { FText::AsCultureInvariant(TEXT("Fran\u00E7ais")), FText::AsCultureInvariant(TEXT("English")) })));
				F::AddV(Rows, Option(W, LOCTEXT("StopTime", "Stop time at the great moments"), LOCTEXT("StopTimeNote", "A species is born, another one goes: so as not to miss it"), Switch(W, TEXT("StopTime"))));
				F::AddV(Rows, Option(W, LOCTEXT("Keep", "Automatic saving"), LOCTEXT("KeepNote", "Three moments take turns, the oldest leaves"), Choices(W, TEXT("Keep"), { LOCTEXT("Keep2", "2 min"), LOCTEXT("Keep5", "5 min"), LOCTEXT("Keep10", "10 min") })));
				F::AddV(Rows, Option(W, LOCTEXT("Hints", "Advice"), LOCTEXT("HintsNote", "An idea now and then at the beginning of a goal"), Switch(W, TEXT("Hints"))));
				F::AddV(Rows, Option(W, LOCTEXT("Confirm", "Confirm the dangerous wonders"), LOCTEXT("ConfirmNote", "Volcano and meteorite; the sea and the sky always ask"), Switch(W, TEXT("Confirm"))));
				F::AddV(Rows, Option(W, LOCTEXT("Told", "Announcements"), LOCTEXT("ToldNote", "What is not told stays in the chronicle"), Choices(W, TEXT("Told"), { LOCTEXT("ToldMajor", "Major"), LOCTEXT("ToldNotable", "Notable"), LOCTEXT("ToldAll", "All") })));
			}
			// ---- Reading: an animal, written as in the game
			{
				UVerticalBox* Rows = Tab(Page::Reading);
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Portrait(TEXT("SampleDisc"), 92.f), FMargin(0, 0, 28, 0));
				auto* Words = W.Make<UVerticalBox>();
				F::AddV(Words, W.Say(TEXT("SampleName"), FText::GetEmpty(), 34.f, S.Ivory, Weight::Medium));
				F::AddV(Words, W.Say(TEXT("SampleLine"), FText::GetEmpty(), S.Body, S.Quiet, Weight::Regular, ETextJustify::Left, 700.f));
				F::AddH(Row, Words, FMargin(0.f), true);
				UBorder* Case = W.Make<UBorder>();
				Case->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, S.GlassRadius, S.Line, 1.f));
				Case->SetPadding(FMargin(30.f, 0.f));
				Case->SetVerticalAlignment(VAlign_Center);
				Case->SetContent(Row);
				F::AddV(Rows, W.Size(Case, 900.f, 146.f), FMargin(0, 0, 0, 30));
				F::AddV(Rows, Option(W, LOCTEXT("TextSize", "Size of the text"), FText::GetEmpty(), Choices(W, TEXT("TextSize"), { LOCTEXT("TextNormal", "Normal"), LOCTEXT("TextLarge", "Large") })));
				F::AddV(Rows, Option(W, LOCTEXT("Scale", "Size of the interface"), LOCTEXT("ScaleNote", "Smaller, it leaves more room to the planet"), Choices(W, TEXT("Scale"), { FText::AsCultureInvariant(TEXT("90 %")), FText::AsCultureInvariant(TEXT("100 %")) })));
				auto* Colours = W.Make<UHorizontalBox>();
				for (int32 I = 0; I < Page::NumSwatches; ++I) { F::AddH(Colours, W.Portrait(*Numbered(TEXT("Swatch"), I), 42.f), FMargin(0, 0, 10, 0)); }
				F::AddH(Colours, W.PressText(TEXT("PaletteButton"), LOCTEXT("PaletteChange", "Change"), EEvoButtonLook::Line, 0.f, 48.f, 19.f), FMargin(8, 0, 0, 0));
				F::AddV(Rows, Option(W, LOCTEXT("Palette", "Colours of the species"), FText::GetEmpty(), Colours, TEXT("PaletteNote")));
				F::AddV(Rows, Option(W, LOCTEXT("Calm", "Fewer moves"), LOCTEXT("CalmNote", "The camera goes straight there, nothing turns by itself"), Switch(W, TEXT("Calm"))));
				F::AddV(Rows, Option(W, LOCTEXT("Contrast", "Stronger contrast"), LOCTEXT("ContrastNote", "The glass becomes full, the lines thicker"), Switch(W, TEXT("Contrast"))));
			}
			F::AddCanvas(Root, W.Size(W.Pane(nullptr, Pane, FMargin(0.f), true), 1320.f, 900.f), FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- A new planet (board "NouveauMonde")
	{
		FEvoGlass W(PagePath(TEXT("WBP_NewWorld")), UEvoNewWorldPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			// The painted planet, in the night (the one of the menu stays behind).
			UCanvasPanel* Sky = W.Make<UCanvasPanel>(TEXT("SkyPart"));
			EvoOutsidePieces::Night(W, Sky);
			F::AddCanvas(Sky, W.Bar(TEXT("Glow"), 1760.f, 1760.f, FLinearColor::White), CentreTop, FVector2D(0.5f, 0.5f), FMargin(0.f, 470.f, 0.f, 0.f), true);
			F::AddCanvas(Sky, W.Globe(TEXT("Globe"), 1290.f), CentreTop, FVector2D(0.5f, 0.5f), FMargin(0.f, 470.f, 0.f, 0.f), true);
			F::AddCanvas(Root, Sky, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			// Everything that is not a pane turns the planet.
			UBorder* Hand = W.Make<UBorder>(TEXT("Hand"));
			Hand->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 0.f));
			Hand->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Root, Hand, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Bar(TEXT("Shade"), 64.f, 220.f, FLinearColor::White), FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f, 0.f, 0.f, 220.f), false);
			BackWay(W, Root);
			F::AddCanvas(Root, W.Say(nullptr, LOCTEXT("WhichWorld", "Which world do you want?"), 58.f, S.Ivory, Weight::Regular, ETextJustify::Center), CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 23.f, 0.f, 0.f), true);

			// ---- On the left: the planet
			constexpr float Inside = 336.f;
			auto* Planet = W.Make<UVerticalBox>();
			F::AddV(Planet, W.Say(nullptr, LOCTEXT("MakerPlanet", "The planet"), 34.f, S.Ivory), FMargin(0, 0, 0, 20));
			auto* Shape = W.Make<UVerticalBox>(TEXT("ShapePart"));
			const TArray<FLinearColor> Heat = { FLinearColor::FromSRGBColor(FColor(0x3C, 0x67, 0x96)), FLinearColor::FromSRGBColor(FColor(0x86, 0xAB, 0xC4)), FLinearColor::FromSRGBColor(FColor(0xDC, 0xE6, 0xDF)), FLinearColor::FromSRGBColor(FColor(0xE3, 0xBE, 0x86)), FLinearColor::FromSRGBColor(FColor(0xB7, 0x59, 0x3F)) };
			auto Slider = [&](const FText& Label, const TCHAR* Track, const TCHAR* Word, bool bHeat)
			{
				auto* Head = W.Make<UHorizontalBox>();
				F::AddH(Head, W.Say(nullptr, Label, 18.f, S.Ivory), FMargin(0.f), true);
				F::AddH(Head, W.Say(Word, FText::GetEmpty(), 18.f, S.Quiet));
				F::AddV(Shape, W.Size(Head, Inside, 0.f));
				UEvoTrack* Line = W.Line(Track, 0.5f, true);
				if (bHeat) { Line->Scale = Heat; Line->Thickness = 5.f; }
				F::AddV(Shape, W.Size(Line, Inside, 36.f), FMargin(0, -2, 0, 21));
			};
			Slider(LOCTEXT("MakerWater", "Water"), TEXT("WaterTrack"), TEXT("WaterWord"), false);
			Slider(LOCTEXT("MakerWarmth", "Warmth"), TEXT("WarmthTrack"), TEXT("WarmthWord"), true);
			Slider(LOCTEXT("MakerRelief", "Relief"), TEXT("ReliefTrack"), TEXT("ReliefWord"), false);
			auto* Dice = W.Make<UHorizontalBox>();
			F::AddH(Dice, W.Sign(nullptr, TEXT("Random"), 22.f, S.Ivory), FMargin(0, 0, 12, 0));
			F::AddH(Dice, W.Say(nullptr, LOCTEXT("MakerRandom", "At random"), 19.f, S.Ivory, Weight::Medium));
			F::AddV(Shape, W.Size(W.Press(TEXT("RandomButton"), Dice, EEvoButtonLook::Line), Inside, 48.f), FMargin(0, 5, 0, 18));
			auto* Fold = W.Make<UHorizontalBox>();
			USizeBox* Arrow = W.Size(W.Sign(nullptr, TEXT("Next"), 16.f, S.Quiet), 16.f, 16.f, TEXT("ShareSign"));
			F::AddH(Fold, Arrow, FMargin(0, 0, 10, 0));
			F::AddH(Fold, W.Say(nullptr, LOCTEXT("MakerShare", "Share this world"), 18.f, S.Quiet));
			F::AddV(Shape, W.Size(W.Press(TEXT("ShareButton"), Fold, EEvoButtonLook::Quiet, FMargin(0.f, 0.f, 12.f, 0.f)), 0.f, 40.f), FMargin(0.f), HAlign_Left);
			auto* Share = W.Make<UVerticalBox>(TEXT("SharePart"));
			auto* Code = W.Make<UHorizontalBox>();
			F::AddH(Code, W.Size(Field(W, TEXT("CodeBox"), 18.f), 0.f, 44.f), FMargin(0, 0, 8, 0), true);
			F::AddH(Code, W.PressText(TEXT("CopyButton"), LOCTEXT("Copy", "Copy"), EEvoButtonLook::Line, 92.f, 44.f, 18.f));
			F::AddV(Share, W.Size(Code, Inside, 0.f), FMargin(0, 8, 0, 8));
			F::AddV(Share, W.Say(TEXT("CodeSaid"), FText::GetEmpty(), 17.f, S.Quiet, Weight::Regular, ETextJustify::Left, Inside));
			F::AddV(Shape, Share);
			F::AddV(Planet, Shape);
			auto* Kept = W.Make<UVerticalBox>(TEXT("ModelPart"));
			F::AddV(Kept, W.Say(TEXT("ModelText"), FText::GetEmpty(), 19.f, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 0, 0, 26));
			F::AddV(Kept, W.PressText(TEXT("DeleteButton"), FText::GetEmpty(), EEvoButtonLook::Line, Inside, 48.f, 19.f, TEXT("DeleteText")));
			F::AddV(Planet, Kept);
			F::AddCanvas(Root, W.Size(W.Pane(nullptr, Planet, FMargin(31.f, 26.f, 31.f, 20.f)), 400.f, 0.f), LeftTop, FVector2D(0.f, 0.f), FMargin(48.f, 170.f, 0.f, 0.f), true);

			// ---- On the right: who will live there
			auto* Life = W.Make<UVerticalBox>();
			UOverlay* Stage = W.Make<UOverlay>();
			FEvoGlass::Put(Stage, W.Figure(TEXT("LifeFigure"), 300.f, EEvoPicture::Form), HAlign_Center, VAlign_Center);
			F::AddV(Life, W.Size(Stage, 398.f, 216.f));
			auto* Words = W.Make<UVerticalBox>();
			F::AddV(Words, W.Say(nullptr, LOCTEXT("FirstOnes", "The first inhabitants"), 18.f, S.Glacier));
			auto* Who = W.Make<UHorizontalBox>();
			auto* Names = W.Make<UVerticalBox>();
			F::AddV(Names, W.Say(TEXT("LifeName"), FText::GetEmpty(), 34.f, S.Ivory));
			F::AddV(Names, Shrinks(W, nullptr, W.Say(TEXT("LifeCount"), FText::GetEmpty(), 18.f, S.Quiet), 236.f), FMargin(0.f), HAlign_Left);
			F::AddH(Who, Names, FMargin(0.f), true);
			F::AddH(Who, W.PressSign(TEXT("LifeBack"), TEXT("Back"), 20.f, EEvoButtonLook::Line, 44.f), FMargin(0, 0, 6, 0));
			F::AddH(Who, W.PressSign(TEXT("LifeNext"), TEXT("Next"), 20.f, EEvoButtonLook::Line, 44.f));
			F::AddV(Words, W.Size(Who, Inside, 0.f), FMargin(0, 4, 0, 14));
			auto* Facts = W.Make<UVerticalBox>(TEXT("LifeFacts"));
			auto Fact = [&](const TCHAR* Sign, const FLinearColor& Colour, const TCHAR* Text)
			{
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Sign(nullptr, Sign, 24.f, Colour), FMargin(0, 0, 13, 0));
				F::AddH(Row, W.Say(Text, FText::GetEmpty(), 18.f, S.Ivory));
				F::AddV(Facts, Row, FMargin(0, 0, 0, 7));
			};
			Fact(TEXT("Herbs"), S.Glacier, TEXT("LikesText"));
			Fact(TEXT("Thermometer"), S.Ember, TEXT("FearsText"));
			Fact(TEXT("Globe"), S.Glacier, TEXT("LifePlace"));
			F::AddV(Words, Facts);
			F::AddV(Words, W.Say(TEXT("LifeNote"), FText::GetEmpty(), 18.f, S.Quiet, Weight::Regular, ETextJustify::Left, Inside));
			F::AddV(Words, W.Bar(nullptr, Inside, 1.f, S.Line), FMargin(0, 13, 0, 18));
			UOverlay* Tick = W.Make<UOverlay>();
			UBorder* Box = W.Make<UBorder>(TEXT("FreeBox"));
			Box->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 3.f, UEvoUIStyle::WithAlpha(S.Ivory, 0.45f), 1.5f));
			FEvoGlass::Stretch(Tick->AddChildToOverlay(Box));
			FEvoGlass::Put(Tick, W.Size(W.Sign(nullptr, TEXT("Check"), 18.f, S.Night), 18.f, 18.f, TEXT("FreeSign")), HAlign_Center, VAlign_Center);
			auto* Free = W.Make<UHorizontalBox>();
			F::AddH(Free, W.Size(Tick, 22.f, 22.f), FMargin(0, 3, 15, 0), false, VAlign_Top);
			auto* Said = W.Make<UVerticalBox>();
			F::AddV(Said, W.Say(nullptr, LOCTEXT("FreeEvolution", "Free evolution"), 20.f, S.Ivory));
			F::AddV(Said, W.Say(nullptr, LOCTEXT("FreeWords", "Everything is open from the start, without a research tree"), 18.f, S.Quiet, Weight::Regular, ETextJustify::Left, 290.f));
			F::AddH(Free, Said);
			UButton* Press = W.Press(TEXT("FreeButton"), Free, EEvoButtonLook::Quiet);
			if (UButtonSlot* Left = Cast<UButtonSlot>(Free->Slot)) { Left->SetHorizontalAlignment(HAlign_Left); }
			F::AddV(Words, W.Size(Press, Inside, 0.f));
			F::AddV(Life, Words, FMargin(31, 0, 31, 26));
			F::AddCanvas(Root, W.Size(W.Pane(nullptr, Life, FMargin(1.f)), 400.f, 0.f), RightTop, FVector2D(1.f, 0.f), FMargin(-48.f, 170.f, 0.f, 0.f), true);

			// ---- Below: where to start from
			constexpr float Low = 226.f;
			const FAnchors Foot(0.f, 1.f, 1.f, 1.f);
			UBackgroundBlur* Frost = W.Make<UBackgroundBlur>();
			Frost->SetBlurStrength(S.GlassBlur);
			F::AddCanvas(Root, Frost, Foot, FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, Low), false);
			UImage* Floor = W.Bar(nullptr, 64.f, 64.f, UEvoUIStyle::WithAlpha(S.Night, S.GlassOpacity));
			Floor->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Root, Floor, Foot, FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, Low), false);
			F::AddCanvas(Root, W.Bar(nullptr, 64.f, 1.f, S.Line), Foot, FVector2D(0.f, 1.f), FMargin(0.f, 1.f - Low, 0.f, 1.f), false);
			auto* Tiles = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < UEvoNewWorldPageWidget::MaxTiles; ++I)
			{
				auto* Stack = W.Make<UVerticalBox>();
				UOverlay* Round = W.Make<UOverlay>();
				FEvoGlass::Put(Round, W.Globe(*Numbered(TEXT("TileGlobe"), I), 104.f, 1.f), HAlign_Center, VAlign_Center);
				F::AddV(Stack, W.Size(Round, 120.f, 120.f), FMargin(0, 0, 0, 7), HAlign_Center);
				F::AddV(Stack, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("TileName"), I), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium), 190.f), FMargin(0.f), HAlign_Center);
				F::AddV(Stack, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("TileBrief"), I), FText::GetEmpty(), 17.f, S.Quiet), 190.f), FMargin(0, 1, 0, 0), HAlign_Center);
				UOverlay* Lit = W.Make<UOverlay>(*Numbered(TEXT("TileLit"), I));
				FEvoGlass::Put(Lit, W.Bar(nullptr, 206.f, Low, S.Veil), HAlign_Fill, VAlign_Fill);
				FEvoGlass::Put(Lit, W.Bar(nullptr, 206.f, 2.f, S.Ivory), HAlign_Fill, VAlign_Top);
				UOverlay* Whole = W.Make<UOverlay>();
				FEvoGlass::Put(Whole, Lit, HAlign_Fill, VAlign_Fill);
				FEvoGlass::Put(Whole, W.Size(PressId(W, *Numbered(TEXT("Tile"), I), Stack), 206.f, Low), HAlign_Fill, VAlign_Fill);
				F::AddH(Tiles, W.Size(Whole, 206.f, Low, *Numbered(TEXT("TileBox"), I)));
			}
			F::AddH(Tiles, W.PressSign(TEXT("TilesNext"), TEXT("Next"), 24.f, EEvoButtonLook::Quiet, 44.f), FMargin(4, 0, 0, 0));
			F::AddCanvas(Root, Tiles, FAnchors(0.f, 1.f), FVector2D(0.f, 1.f), FMargin(48.f, 0.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.PressSign(TEXT("TilesBack"), TEXT("Back"), 24.f, EEvoButtonLook::Quiet, 44.f), FAnchors(0.f, 1.f), FVector2D(0.f, 0.5f), FMargin(2.f, -0.5f * Low, 0.f, 0.f), true);
			F::AddCanvas(Root, W.PressText(TEXT("StartButton"), FText::GetEmpty(), EEvoButtonLook::Solid, 283.f, 84.f, 30.f, TEXT("StartText")), FAnchors(1.f, 1.f), FVector2D(1.f, 1.f), FMargin(-48.f, -72.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Say(TEXT("RecordText"), FText::GetEmpty(), 17.f, S.Quiet, Weight::Regular, ETextJustify::Center, 283.f), FAnchors(1.f, 1.f), FVector2D(0.5f, 0.f), FMargin(-48.f - 141.5f, -62.f, 0.f, 0.f), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- A challenge (board "Defis")
	{
		FEvoGlass W(PagePath(TEXT("WBP_ChallengeCard")), UEvoChallengeCardWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Wide = 582.f, High = 864.f, Left = 38.f, Inside = 506.f;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UImage* Poster = W.Bar(TEXT("Poster"), Wide, 380.f, FLinearColor::White);
			FEvoGlass::At(Root, Poster, 0.f, 0.f, Wide, 380.f);
			F::AddCanvas(Root, W.Globe(TEXT("PosterGlobe"), 300.f), LeftTop, FVector2D(0.5f, 0.5f), FMargin(0.5f * Wide, 190.f, 0.f, 0.f), true);
			FEvoGlass::At(Root, Shrinks(W, nullptr, W.Say(TEXT("TitleText"), FText::GetEmpty(), 46.f, S.Ivory), Inside), Left, 400.f);
			FEvoGlass::At(Root, W.Say(TEXT("BriefText"), FText::GetEmpty(), 20.f, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), Left, 474.f);
			FEvoGlass::At(Root, W.Bar(nullptr, Inside, 1.f, S.Line), Left, 587.f, Inside, 1.f);
			for (int32 I = 0; I < UEvoChallengeCardWidget::MaxFacts; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>(*Numbered(TEXT("FactBox"), I));
				F::AddH(Row, W.Sign(*Numbered(TEXT("FactSign"), I), TEXT("Hourglass"), 25.f, S.Glacier), FMargin(0, 0, 15, 0));
				F::AddH(Row, W.Say(*Numbered(TEXT("FactText"), I), FText::GetEmpty(), 19.f, S.Ivory));
				F::AddCanvas(Root, Row, LeftTop, FVector2D(0.f, 0.5f), FMargin(Left, 624.f + 40.f * I, 0.f, 0.f), true);
			}
			F::AddCanvas(Root, W.Size(W.Press(TEXT("RulesButton"), W.Say(nullptr, LOCTEXT("AllRules", "All the rules"), 18.f, S.Glacier), EEvoButtonLook::Quiet, FMargin(12.f, 0.f)), 0.f, 40.f), LeftTop, FVector2D(1.f, 0.5f), FMargin(Left + Inside + 12.f, 704.f, 0.f, 0.f), true);
			auto* Orders = W.Make<UHorizontalBox>();
			F::AddH(Orders, W.PressText(TEXT("GoButton"), FText::GetEmpty(), EEvoButtonLook::Line, 0.f, 56.f, 21.f, TEXT("GoText")), FMargin(0, 0, 12, 0));
			F::AddH(Orders, W.PressText(TEXT("AgainButton"), LOCTEXT("StartOver", "Start over"), EEvoButtonLook::Line, 0.f, 56.f, 21.f));
			FEvoGlass::At(Root, Orders, Left, 772.f);
			F::AddCanvas(Root, Shrinks(W, nullptr, W.Say(TEXT("RecordText"), FText::GetEmpty(), 18.f, S.Quiet, Weight::Regular, ETextJustify::Right), 250.f), LeftTop, FVector2D(1.f, 0.5f), FMargin(Left + Inside, 800.f, 0.f, 0.f), true);
			// ---- The rules, in the place of the poster and of the words
			UCanvasPanel* Rules = W.Make<UCanvasPanel>(TEXT("RulesPart"));
			UImage* Dark = W.Bar(nullptr, 64.f, 64.f, S.Night.CopyWithNewOpacity(1.f));
			Dark->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Rules, Dark, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			FEvoGlass::At(Rules, W.Say(nullptr, LOCTEXT("AllRules", "All the rules"), 34.f, S.Ivory), Left, 28.f);
			F::AddCanvas(Rules, W.PressSign(TEXT("RulesClose"), TEXT("Close"), 26.f, EEvoButtonLook::Quiet, 48.f), RightTop, FVector2D(1.f, 0.f), FMargin(-16.f, 22.f, 0.f, 0.f), true);
			UScrollBox* Long = Scrolls(W, TEXT("RulesScroll"));
			Long->AddChild(W.Say(TEXT("RulesBody"), FText::GetEmpty(), 18.f, S.Quiet, Weight::Regular, ETextJustify::Left, Inside - 14.f));
			F::AddCanvas(Rules, Long, Everywhere, FVector2D(0.f, 0.f), FMargin(Left, 92.f, Wide - Left - Inside - 10.f, 12.f), false);
			FEvoGlass::At(Root, Rules, 0.f, 0.f, Wide, 752.f);
			W.SetRoot(W.Pane(nullptr, W.Size(Root, Wide, High), FMargin(1.f)));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- The challenges (board "Defis")
	{
		FEvoGlass W(PagePath(TEXT("WBP_ChallengesPage")), UEvoChallengesPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			EvoOutsidePieces::Night(W, Root);
			BackWay(W, Root);
			F::AddCanvas(Root, W.Say(nullptr, LOCTEXT("TheChallenges", "The challenges"), 52.f, S.Ivory, Weight::Regular, ETextJustify::Center), CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 27.f, 0.f, 0.f), true);
			auto* Row = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < UEvoChallengesPageWidget::MaxCards; ++I) { F::AddH(Row, W.Child(ClassOf(TEXT("WBP_ChallengeCard")), *Numbered(TEXT("Card"), I)), FMargin(18.f, 0.f)); }
			F::AddCanvas(Root, Row, CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 140.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.PressSign(TEXT("BeforeButton"), TEXT("Back"), 24.f, EEvoButtonLook::Quiet, 44.f), LeftTop, FVector2D(0.f, 0.5f), FMargin(8.f, 573.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.PressSign(TEXT("AfterButton"), TEXT("Next"), 24.f, EEvoButtonLook::Quiet, 44.f), RightTop, FVector2D(1.f, 0.5f), FMargin(-8.f, 573.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Say(TEXT("SaidText"), FText::GetEmpty(), 20.f, S.Ember, Weight::Medium, ETextJustify::Center, 1200.f), CentreTop, FVector2D(0.5f, 0.5f), FMargin(0.f, 1044.f, 0.f, 0.f), true);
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
			Entry(nullptr, TEXT("OptionsButton"), LOCTEXT("Options", "Options"), nullptr);
			F::AddCanvas(Frame, Stack, LeftTop, FVector2D(0.f, 0.f), FMargin(96.f, 89.f, 0.f, 0.f), true);
			F::AddCanvas(Frame, W.Size(W.Press(TEXT("QuitButton"), W.Say(nullptr, LOCTEXT("Quit", "Quit"), 20.f, S.Quiet), EEvoButtonLook::Quiet, FMargin(14.f, 0.f)), 0.f, 48.f), FAnchors(0.f, 1.f), FVector2D(0.f, 1.f), FMargin(82.f, -52.f, 0.f, 0.f), true);
			F::AddCanvas(Root, Frame, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			F::AddCanvas(Root, W.Child(ClassOf(TEXT("WBP_NewWorld")), TEXT("NewWorldPage")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Child(ClassOf(TEXT("WBP_ChallengesPage")), TEXT("ChallengesPage")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Child(ClassOf(TEXT("WBP_PlanetsPage")), TEXT("PlanetsPage")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Child(ClassOf(TEXT("WBP_OptionsPage")), TEXT("OptionsPage")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}
}

#undef LOCTEXT_NAMESPACE
