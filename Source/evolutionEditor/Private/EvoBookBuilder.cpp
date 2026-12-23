// Evolution — Widget Blueprints of the book of the planet: its frame, the research tree, the chronicle, the collection, the planet (Docs/INTERFACE.md, lot 3).

#include "EvoPagePieces.h"

#include "Components/WrapBox.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoBookTextWidget.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoGrove.h"
#include "UI/EvoIdeasPageWidget.h"
#include "UI/EvoOpenedPageWidget.h"
#include "UI/EvoResearchNodeWidget.h"
#include "UI/EvoResearchViewWidget.h"

#define LOCTEXT_NAMESPACE "EvoBookPages"

using namespace EvoPagePieces;

void FEvoContentBuilder::BuildBook()
{
	using F = FEvoWidgetFactory;
	using Weight = EEvoFontWeight;
	auto ClassOf = [](const TCHAR* Name) { return LoadBlueprintClass(PagePath(Name)); };

	// ---------------------------------------------------------------- A node of the research tree
	{
		FEvoGlass W(PagePath(TEXT("WBP_ResearchNode")), UEvoResearchNodeWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			auto* Stack = W.Make<UVerticalBox>();
			UOverlay* Disc = W.Make<UOverlay>();
			FEvoGlass::Put(Disc, W.Bar(TEXT("Halo"), 86.f, 86.f, FLinearColor::White), HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Disc, W.Bar(TEXT("Disc"), 72.f, 72.f, FLinearColor::White), HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Disc, W.Portrait(TEXT("Portrait"), 72.f), HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Disc, W.Sign(TEXT("SignImage"), nullptr, 38.f, S.Ivory), HAlign_Center, VAlign_Center);
			// Always the room of the halo: nothing moves when a node is chosen.
			USizeBox* Room = W.Make<USizeBox>(TEXT("Room"));
			Room->AddChild(Disc);
			F::AddV(Stack, Room, FMargin(0.f), HAlign_Center);
			F::AddV(Stack, W.Say(TEXT("NameText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			UEvoIdButton* Press = PressId(W, TEXT("Press"), Stack);
			FButtonStyle Bare = Press->GetStyle();
			// Neither veil nor frame under the mouse: the disc and its explanation say enough.
			for (FSlateBrush* Brush : { &Bare.Normal, &Bare.Hovered, &Bare.Pressed }) { *Brush = UEvoUIStyle::MakeBox(FLinearColor::Transparent, 0.f); }
			Bare.NormalPadding = Bare.PressedPadding = FMargin(0.f);
			Press->SetStyle(Bare);
			W.SetRoot(Press);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Research (board "Recherche")
	{
		FEvoGlass W(PagePath(TEXT("WBP_ResearchView")), UEvoResearchViewWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UEvoGrove* Grove = W.Make<UEvoGrove>(TEXT("Grove"));
			Grove->SetVisibility(ESlateVisibility::HitTestInvisible);
			F::AddCanvas(Root, Grove, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			const FText Titles[] = { LOCTEXT("LimbFeed", "Eating"), LOCTEXT("LimbProtect", "Staying safe"), LOCTEXT("LimbExplore", "Conquering"), LOCTEXT("LimbShape", "Changing body") };
			for (int32 I = 0; I < 4; ++I)
			{
				F::AddCanvas(Root, W.Say(*Numbered(TEXT("LimbTitle"), I), Titles[I], 20.f, S.Glacier, Weight::Regular, I < 2 ? ETextJustify::Right : ETextJustify::Left), LeftTop, FVector2D(I < 2 ? 1.f : 0.f, 0.f), FMargin(500.f, 118.f, 0.f, 0.f), true);
			}
			F::AddCanvas(Root, W.Make<UCanvasPanel>(TEXT("NodeCanvas")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Make<UEvoAimWidget>(TEXT("Rims")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Say(TEXT("HorizonText"), FText::GetEmpty(), S.Label, S.Ivory, Weight::Regular, ETextJustify::Center), LeftTop, FVector2D(0.5f, 0.f), FMargin(722.f, 1040.f, 0.f, 0.f), true);

			// ---- The card of the node chosen: the picture takes what the words leave
			constexpr float Inner = 368.f;
			UBorder* Card = W.Make<UBorder>();
			Card->SetBrush(UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Night, 1.25f).CopyWithNewOpacity(0.98f), S.GlassRadius, S.Line, 1.f));
			Card->SetPadding(FMargin(1.f));
			auto* Stack = W.Make<UVerticalBox>();
			UOverlay* Picture = W.Make<UOverlay>();
			Picture->SetClipping(EWidgetClipping::ClipToBounds);
			UBorder* Ground = W.Make<UBorder>();
			Ground->SetBrush(UEvoUIStyle::MakeBox(S.PortraitDark, 0.f));
			FEvoGlass::Stretch(Picture->AddChildToOverlay(Ground));
			FEvoGlass::Stretch(Picture->AddChildToOverlay(W.Bar(TEXT("CardLight"), 10.f, 10.f, FLinearColor::White)));
			UScaleBox* Fits = W.Make<UScaleBox>();
			Fits->SetStretch(EStretch::ScaleToFit);
			Fits->AddChild(W.Figure(TEXT("CardFigure"), 420.f, EEvoPicture::Figure));
			FEvoGlass::Put(Picture, Fits, HAlign_Fill, VAlign_Fill, FMargin(0.f, 6.f));
			FEvoGlass::Put(Picture, W.Sign(TEXT("CardSign"), nullptr, 96.f, S.Ivory), HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Picture, W.PressSign(TEXT("CloseCard"), TEXT("Close"), 26.f, EEvoButtonLook::Quiet, 48.f), HAlign_Right, VAlign_Top, FMargin(0, 6, 6, 0));
			F::AddV(Stack, Picture, FMargin(0.f), HAlign_Fill, true);
			auto* Words = W.Make<UVerticalBox>(TEXT("CardWords"));
			F::AddV(Words, Shrinks(W, nullptr, W.Say(TEXT("CardName"), FText::GetEmpty(), 42.f, S.Ivory), Inner), FMargin(0, 14, 0, 4), HAlign_Left);
			F::AddV(Words, W.Say(TEXT("CardBrief"), FText::GetEmpty(), S.Body, S.Ivory, Weight::Regular, ETextJustify::Left, Inner));
			F::AddV(Words, W.Bar(nullptr, 10.f, 1.f, S.Line), FMargin(0, 14, 0, 10));
			F::AddV(Words, W.Say(TEXT("WhyTitle"), FText::GetEmpty(), S.Label, S.Glacier), FMargin(0, 0, 0, 4));
			for (int32 I = 0; I < 2; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>();
				USizeBox* Frame = W.Make<USizeBox>(*Numbered(TEXT("WhyFrame"), I));
				Frame->SetWidthOverride(58.f);
				Frame->SetHeightOverride(44.f);
				UOverlay* Holder = W.Make<UOverlay>();
				FEvoGlass::Put(Holder, W.Sign(*Numbered(TEXT("WhySign"), I), nullptr, 32.f, S.Ivory), HAlign_Left, VAlign_Center, FMargin(6, 0, 0, 0));
				Frame->AddChild(Holder);
				F::AddH(Row, Frame);
				UTextBlock* Text = W.Say(*Numbered(TEXT("WhyText"), I), FText::GetEmpty(), S.Body, S.Ivory);
				Text->SetAutoWrapText(true);
				F::AddH(Row, Text, FMargin(0.f), true);
				USizeBox* Line = W.Make<USizeBox>(*Numbered(TEXT("WhyRow"), I));
				Line->SetMinDesiredHeight(44.f);
				Line->AddChild(Row);
				F::AddV(Words, Line);
			}
			auto* Price = W.Make<UHorizontalBox>(TEXT("PriceRow"));
			F::AddH(Price, W.Sign(nullptr, TEXT("Steady"), 21.f, S.Ember), FMargin(0, 2, 12, 0), false, VAlign_Top);
			UTextBlock* Cost = W.Say(TEXT("PriceText"), FText::GetEmpty(), S.Label, S.Ember);
			Cost->SetAutoWrapText(true);
			F::AddH(Price, Cost, FMargin(0.f), true);
			F::AddV(Words, Price, FMargin(0, 8, 0, 0));
			F::AddV(Words, W.PressText(TEXT("ChooseButton"), FText::GetEmpty(), EEvoButtonLook::Solid, Inner, 56.f, 21.f, TEXT("ChooseText")), FMargin(0, 14, 0, 0));
			F::AddV(Words, W.Say(TEXT("CardNote"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inner), FMargin(0, 14, 0, 0));
			F::AddV(Stack, Words, FMargin(28.f, 0.f, 28.f, 22.f));
			Card->SetContent(Stack);
			USizeBox* CardBox = W.Make<USizeBox>(TEXT("CardBox"));
			CardBox->AddChild(Card);
			F::AddCanvas(Root, CardBox, LeftTop, FVector2D(0.f, 0.f), FMargin(1450.f, 124.f, 430.f, 740.f), false);

			// ---- What the next node waits for
			auto* Next = W.Make<UVerticalBox>();
			F::AddV(Next, W.Say(TEXT("NextTitle"), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium));
			for (int32 I = 0; I < 2; ++I)
			{
				auto* Row = W.Make<UVerticalBox>(*Numbered(TEXT("NextRow"), I));
				auto* Line = W.Make<UHorizontalBox>();
				F::AddH(Line, W.Say(*Numbered(TEXT("NextText"), I), FText::GetEmpty(), S.Label, S.Ivory), FMargin(0.f), true);
				F::AddH(Line, W.Say(*Numbered(TEXT("NextNumber"), I), FText::GetEmpty(), S.Label, S.Quiet));
				F::AddV(Row, Line);
				UEvoTrack* Bar = W.Line(*Numbered(TEXT("NextBar"), I), 0.f);
				Bar->Fill = S.Glacier;
				F::AddV(Row, W.Size(Bar, 0.f, 12.f), FMargin(0, 2, 0, 0));
				F::AddV(Next, Row, FMargin(0, 9, 0, 0));
			}
			F::AddV(Next, W.Say(TEXT("NextNote"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, 240.f), FMargin(0, 8, 0, 0));
			UBorder* NextCard = W.Make<UBorder>();
			NextCard->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(0.94f), S.GlassRadius, S.Line, 1.f));
			NextCard->SetPadding(FMargin(28.f, 18.f, 28.f, 20.f));
			NextCard->SetContent(Next);
			USizeBox* NextBox = W.Make<USizeBox>(TEXT("NextBox"));
			NextBox->SetWidthOverride(430.f);
			NextBox->AddChild(NextCard);
			F::AddCanvas(Root, NextBox, LeftTop, FVector2D(0.f, 0.f), FMargin(1450.f, 880.f, 0.f, 0.f), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Pages not redrawn yet
	{
		F W(PagePath(TEXT("WBP_BookText")), UEvoBookTextWidget::StaticClass());
		if (W.IsNew())
		{
			auto* Box = W.Make<UVerticalBox>();
			F::AddV(Box, W.Text(TEXT("Heading"), FText::GetEmpty(), 18, EvoStyle::TextMain, true, ETextJustify::Left, 1300.f), FMargin(0, 8, 0, 0));
			F::AddV(Box, W.Text(TEXT("Summary"), FText::GetEmpty(), 13, EvoStyle::TextDim, false, ETextJustify::Left, 1300.f), FMargin(0, 2, 0, 12));
			auto* Columns = W.Make<UHorizontalBox>();
			USizeBox* ListFrame = W.Make<USizeBox>(TEXT("ListFrame"));
			ListFrame->SetWidthOverride(360.f);
			ListFrame->SetHeightOverride(760.f);
			ListFrame->AddChild(W.Make<UScrollBox>(TEXT("EntryList")));
			F::AddH(Columns, ListFrame, FMargin(0, 0, 24, 0), false, VAlign_Top);
			auto* Side = W.Make<UVerticalBox>();
			auto* Details = W.Make<UScrollBox>(TEXT("DetailScroll"));
			Details->AddChild(W.Make<UVerticalBox>(TEXT("DetailBox")));
			F::AddV(Side, Details, FMargin(0.f), HAlign_Fill, true);
			F::AddV(Side, W.Make<UWrapBox>(TEXT("ActionBox")), FMargin(0, 6, 0, 0));
			F::AddH(Columns, W.Size(Side, 0.f, 760.f), FMargin(0.f), true, VAlign_Top);
			F::AddV(Box, Columns);
			UTextBlock* Sample = W.Text(TEXT("Sample"), FText::GetEmpty(), 13, EvoStyle::TextMain);
			Sample->SetVisibility(ESlateVisibility::Collapsed);
			F::AddV(Box, Sample);
			UTextBlock* SampleTitle = W.Text(TEXT("SampleTitle"), FText::GetEmpty(), 15, EvoStyle::Accent, true);
			SampleTitle->SetVisibility(ESlateVisibility::Collapsed);
			F::AddV(Box, SampleTitle);
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			F::AddCanvas(Root, Box, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(48.f, 112.f, 48.f, 24.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- The book
	{
		FEvoGlass W(PagePath(TEXT("WBP_Book")), UEvoBookWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			// Night behind every tab: nothing of the world is lost while the player reads, it goes on.
			UBorder* Shade = W.Make<UBorder>(TEXT("Cover"));
			Shade->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(1.f), 0.f));
			Shade->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Root, Shade, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			UUserWidget* Research = W.Child(ClassOf(TEXT("WBP_ResearchView")), TEXT("ResearchView"));
			EvoBuilder::SetObject(Research, TEXT("NodeClass"), ClassOf(TEXT("WBP_ResearchNode")));
			F::AddCanvas(Root, Research, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			UUserWidget* Text = W.Child(ClassOf(TEXT("WBP_BookText")), TEXT("TextView"));
			EvoBuilder::SetObject(Text, TEXT("EntryClass"), ClassOf(TEXT("WBP_ChoiceButton")));
			F::AddCanvas(Root, Text, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- One bar for the four tabs
			F::AddCanvas(Root, W.Bar(nullptr, 10.f, 1.f, S.Line), FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f, 92.f, 0.f, 1.f), false);
			auto* Back = W.Make<UHorizontalBox>();
			F::AddH(Back, W.Sign(nullptr, TEXT("Back"), 24.f, S.Ivory), FMargin(0, 0, 12, 0));
			F::AddH(Back, Shrinks(W, nullptr, W.Say(TEXT("BackText"), NSLOCTEXT("EvoPages", "ThePlanet", "The planet"), 20.f, S.Ivory), 200.f));
			F::AddCanvas(Root, W.Size(W.Press(TEXT("BackButton"), Back, EEvoButtonLook::Quiet, FMargin(12.f, 0.f)), 0.f, 52.f), LeftTop, FVector2D(0.f, 0.f), FMargin(24.f, 20.f, 0.f, 0.f), true);
			auto* Tabs = W.Make<UHorizontalBox>();
			const FText Names[] = { NSLOCTEXT("EvoBook", "TabResearch", "Research"), NSLOCTEXT("EvoBook", "TabChronicle", "Chronicle"), NSLOCTEXT("EvoBook", "TabCollection", "Collection"), NSLOCTEXT("EvoBook", "TabPlanet", "Your planet") };
			for (int32 I = 0; I < 4; ++I) { F::AddH(Tabs, PageTab(W, I, Names[I], 93.f, S.Heading), FMargin(I ? 12.f : 0.f, 0.f, 0.f, 0.f)); }
			F::AddCanvas(Root, Tabs, CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 0.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Say(TEXT("SummaryText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Right), RightTop, FVector2D(1.f, 0.5f), FMargin(-48.f, 46.f, 0.f, 0.f), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- A milestone is reached (board "ChoixPiste")
	{
		FEvoGlass W(PagePath(TEXT("WBP_IdeasPage")), UEvoIdeasPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			Backdrop(W, Root, 0.5f, 7.f);
			// Night, while the camera of the world takes the pictures.
			UBorder* Cover = W.Make<UBorder>(TEXT("Cover"));
			Cover->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(1.f), 0.f));
			Cover->SetVisibility(ESlateVisibility::HitTestInvisible);
			F::AddCanvas(Root, Cover, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, Shrinks(W, nullptr, W.Say(TEXT("TitleText"), FText::GetEmpty(), 58.f, S.Ivory), 1360.f), CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 62.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Say(TEXT("SubtitleText"), FText::GetEmpty(), 23.f, S.Quiet, Weight::Regular, ETextJustify::Center), CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 152.f, 0.f, 0.f), true);
			constexpr float Inner = 368.f;
			auto* Cards = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < 3; ++I)
			{
				const bool bBest = I == 1;
				auto* Stack = W.Make<UVerticalBox>();
				UOverlay* Picture = W.Make<UOverlay>();
				UBorder* Ground = W.Make<UBorder>();
				Ground->SetBrush(UEvoUIStyle::MakeBox(S.PortraitDark, 0.f));
				FEvoGlass::Stretch(Picture->AddChildToOverlay(Ground));
				FEvoGlass::Stretch(Picture->AddChildToOverlay(W.Bar(*Numbered(TEXT("CardLight"), I), 10.f, 10.f, FLinearColor::White)));
				FEvoGlass::Stretch(Picture->AddChildToOverlay(W.Bar(*Numbered(TEXT("CardPicture"), I), 438.f, 270.f, FLinearColor(0.94f, 0.94f, 0.94f))));
				FEvoGlass::Put(Picture, W.Sign(*Numbered(TEXT("CardSign"), I), nullptr, 104.f, S.Ivory), HAlign_Center, VAlign_Center);
				USizeBox* Frame = W.Size(Picture, 0.f, 270.f, *Numbered(TEXT("PictureFrame"), I));
				Frame->SetClipping(EWidgetClipping::ClipToBounds);
				F::AddV(Stack, Frame);
				auto* Words = W.Make<UVerticalBox>();
				auto* Above = W.Make<UVerticalBox>(*Numbered(TEXT("CardWords"), I));
				F::AddV(Above, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("CardName"), I), FText::GetEmpty(), 40.f, S.Ivory), Inner), FMargin(0, 18, 0, 4), HAlign_Left);
				F::AddV(Above, W.Say(*Numbered(TEXT("CardBrief"), I), FText::GetEmpty(), S.Body, S.Ivory, Weight::Regular, ETextJustify::Left, Inner));
				F::AddV(Above, W.Bar(nullptr, 10.f, 1.f, S.Line), FMargin(0, 16, 0, 14));
				auto* Why = W.Make<UHorizontalBox>();
				USizeBox* Holder = W.Make<USizeBox>(*Numbered(TEXT("WhyFrame"), I));
				Holder->SetWidthOverride(48.f);
				UOverlay* Sign = W.Make<UOverlay>();
				FEvoGlass::Put(Sign, W.Sign(*Numbered(TEXT("WhySign"), I), nullptr, 34.f, S.Ivory), HAlign_Left, VAlign_Center);
				Holder->AddChild(Sign);
				F::AddH(Why, Holder);
				UTextBlock* Reason = W.Say(*Numbered(TEXT("WhyText"), I), FText::GetEmpty(), S.Body, S.Ivory);
				Reason->SetAutoWrapText(true);
				F::AddH(Why, Reason, FMargin(0.f), true);
				F::AddV(Above, Why);
				auto* Price = W.Make<UHorizontalBox>(*Numbered(TEXT("PriceRow"), I));
				F::AddH(Price, W.Sign(nullptr, TEXT("Steady"), 21.f, S.Ember), FMargin(4, 2, 14, 0), false, VAlign_Top);
				UTextBlock* Cost = W.Say(*Numbered(TEXT("PriceText"), I), FText::GetEmpty(), S.Label, S.Ember);
				Cost->SetAutoWrapText(true);
				F::AddH(Price, Cost, FMargin(0.f), true);
				F::AddV(Above, Price, FMargin(0, 12, 0, 0));
				F::AddV(Above, W.Size(W.Make<UOverlay>(), 10.f, 54.f + 32.f + 22.f));
				UOverlay* Lower = W.Make<UOverlay>();
				FEvoGlass::Put(Lower, Above, HAlign_Fill, VAlign_Top);
				UEvoIdButton* Open = PressId(W, *Numbered(TEXT("OpenButton"), I), W.Say(nullptr, LOCTEXT("OpenIdea", "Open"), 20.f, S.GetLabelColour(bBest ? EEvoButtonLook::Solid : EEvoButtonLook::Line), Weight::Medium, ETextJustify::Center), bBest ? EEvoButtonLook::Solid : EEvoButtonLook::Line);
				FEvoGlass::Put(Lower, W.Size(Open, 0.f, 54.f), HAlign_Fill, VAlign_Bottom, FMargin(0, 0, 0, 32));
				F::AddV(Words, Lower, FMargin(0.f), HAlign_Fill, true);
				F::AddV(Stack, Words, FMargin(32.f, 0.f), HAlign_Fill, true);
				UOverlay* Whole = W.Make<UOverlay>();
				FEvoGlass::Stretch(Whole->AddChildToOverlay(W.Pane(nullptr, Stack, FMargin(1.f), true)));
				if (bBest)
				{
					UBorder* Rim = W.Make<UBorder>();
					Rim->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, S.GlassRadius, S.Ivory, 2.f));
					Rim->SetVisibility(ESlateVisibility::HitTestInvisible);
					FEvoGlass::Stretch(Whole->AddChildToOverlay(Rim));
				}
				F::AddH(Cards, W.Size(Whole, 440.f, 682.f, *Numbered(TEXT("Card"), I)), FMargin(20, 0));
			}
			F::AddCanvas(Root, Cards, CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 250.f, 0.f, 0.f), true);
			auto* Foot = W.Make<UHorizontalBox>();
			F::AddH(Foot, W.PressText(TEXT("TreeButton"), LOCTEXT("WholeTree", "See the whole tree"), EEvoButtonLook::Line), FMargin(0, 0, 12, 0));
			F::AddH(Foot, W.PressText(TEXT("LaterButton"), LOCTEXT("Later", "Later"), EEvoButtonLook::Quiet));
			F::AddCanvas(Root, Foot, CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 970.f, 0.f, 0.f), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- A branch has grown (board "PisteOuverte")
	{
		FEvoGlass W(PagePath(TEXT("WBP_OpenedPage")), UEvoOpenedPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UBorder* Stops = W.Make<UBorder>();
			Stops->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 0.f));
			Stops->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Root, Stops, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			const FAnchors Low(0.f, 1.f, 1.f, 1.f), LeftBottom(0.f, 1.f), RightBottom(1.f, 1.f);
			F::AddCanvas(Root, W.Bar(TEXT("Shade"), 10.f, 10.f, FLinearColor::White), Low, FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 620.f), false);
			UOverlay* Disc = W.Make<UOverlay>();
			auto Ring = [&](float Side, const FLinearColor& Fill, const FLinearColor& Line, float Width)
			{
				UBorder* One = W.Make<UBorder>();
				One->SetBrush(UEvoUIStyle::MakeBox(Fill, 0.5f * Side, Line, Width));
				FEvoGlass::Put(Disc, W.Size(One, Side, Side), HAlign_Center, VAlign_Center);
			};
			Ring(236.f, UEvoUIStyle::WithAlpha(S.Glacier, 0.07f), FLinearColor::Transparent, 0.f);
			Ring(204.f, UEvoUIStyle::WithAlpha(S.Glacier, 0.12f), FLinearColor::Transparent, 0.f);
			Ring(184.f, S.PortraitDark, S.Ivory, 1.5f);
			FEvoGlass::Put(Disc, W.Sign(TEXT("NodeSign"), nullptr, 92.f, S.Ivory), HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Disc, W.Portrait(TEXT("Portrait"), 184.f), HAlign_Center, VAlign_Center);
			F::AddCanvas(Root, W.Size(Disc, 236.f, 236.f), LeftBottom, FVector2D(0.5f, 0.5f), FMargin(202.f, -260.f, 0.f, 0.f), true);
			auto* Said = W.Make<UVerticalBox>();
			F::AddV(Said, W.Say(nullptr, LOCTEXT("BranchGrew", "A branch has grown"), S.Heading, S.Glacier));
			F::AddV(Said, Shrinks(W, TEXT("TitleFrame"), W.Say(TEXT("TitleText"), FText::GetEmpty(), 82.f, S.Ivory), 1440.f), FMargin(0, -4, 0, 0), HAlign_Left);
			F::AddV(Said, W.Say(TEXT("StoryText"), FText::GetEmpty(), S.Heading, S.Ivory, Weight::Regular, ETextJustify::Left, 1000.f), FMargin(0, 2, 0, 0));
			F::AddCanvas(Root, Said, LeftBottom, FVector2D(0.f, 0.5f), FMargin(340.f, -260.f, 0.f, 0.f), true);
			auto* Foot = W.Make<UHorizontalBox>();
			F::AddH(Foot, W.PressText(TEXT("AgainButton"), LOCTEXT("Again", "Another choice waits"), EEvoButtonLook::Quiet), FMargin(0, 0, 12, 0));
			F::AddH(Foot, W.PressText(TEXT("WatchButton"), FText::GetEmpty(), EEvoButtonLook::Line, 0.f, 48.f, 0.f, TEXT("WatchText")), FMargin(0, 0, 12, 0));
			F::AddH(Foot, W.PressText(TEXT("CloseButton"), LOCTEXT("ToPlanet", "Back to the planet"), EEvoButtonLook::Solid));
			F::AddCanvas(Root, Foot, RightBottom, FVector2D(1.f, 1.f), FMargin(-110.f, -60.f, 0.f, 0.f), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}
}

#undef LOCTEXT_NAMESPACE
