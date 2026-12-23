// Evolution — Widget Blueprints of the book of the planet: its frame, the research tree, the chronicle, the collection, the planet (Docs/INTERFACE.md, lot 3).

#include "EvoPagePieces.h"

#include "Components/WrapBox.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoAlbumViewWidget.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoChronicleViewWidget.h"
#include "UI/EvoCollectionViewWidget.h"
#include "UI/EvoGrove.h"
#include "UI/EvoIdeasPageWidget.h"
#include "UI/EvoOpenedPageWidget.h"
#include "UI/EvoPlanetViewWidget.h"
#include "UI/EvoResearchNodeWidget.h"
#include "UI/EvoResearchViewWidget.h"
#include "UI/EvoTimeline.h"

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
				UTextBlock* Text = W.Say(*Numbered(TEXT("WhyText"), I), FText::GetEmpty(), S.Body, S.Ivory, Weight::Regular, ETextJustify::Left, Inner - 66.f);
				F::AddH(Row, Text, FMargin(0.f), true);
				USizeBox* Line = W.Make<USizeBox>(*Numbered(TEXT("WhyRow"), I));
				Line->SetMinDesiredHeight(44.f);
				Line->AddChild(Row);
				F::AddV(Words, Line);
			}
			auto* Price = W.Make<UHorizontalBox>(TEXT("PriceRow"));
			F::AddH(Price, W.Sign(nullptr, TEXT("Steady"), 21.f, S.Ember), FMargin(0, 2, 12, 0), false, VAlign_Top);
			UTextBlock* Cost = W.Say(TEXT("PriceText"), FText::GetEmpty(), S.Label, S.Ember, Weight::Regular, ETextJustify::Left, Inner - 42.f);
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

	// ---------------------------------------------------------------- Chronicle (board "Chronique")
	{
		FEvoGlass W(PagePath(TEXT("WBP_ChronicleView")), UEvoChronicleViewWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			const FAnchors Across(0.f, 0.f, 1.f, 0.f);
			F::AddCanvas(Root, W.Bar(TEXT("Sky"), 10.f, 10.f, FLinearColor::White), Across, FVector2D(0.f, 0.f), FMargin(0.f, 93.f, 0.f, 519.f), false);
			UEvoTimeline* Line = W.Make<UEvoTimeline>(TEXT("Line"));
			Line->bDiscs = true;
			F::AddCanvas(Root, Line, Across, FVector2D(0.f, 0.f), FMargin(0.f, 93.f, 0.f, 519.f), false);
			for (int32 I = 0; I < UEvoChronicleViewWidget::MaxFaces; ++I) { F::AddCanvas(Root, W.Portrait(*Numbered(TEXT("Face"), I), 41.f, false), LeftTop, FVector2D(0.5f, 0.5f), FMargin(100.f, 300.f, 0.f, 0.f), true); }

			UCanvasPanel* Part = W.Make<UCanvasPanel>(TEXT("StoryPart"));
			F::AddCanvas(Root, Part, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Part, W.Make<UEvoAimWidget>(TEXT("Links")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			// ---- What is told
			constexpr float Told = 442.f;
			auto* Words = W.Make<UVerticalBox>();
			F::AddV(Words, W.Say(TEXT("KickerText"), FText::GetEmpty(), 20.f, S.Glacier));
			UTextBlock* Title = W.Say(TEXT("TitleText"), FText::GetEmpty(), 34.f, S.Ivory, Weight::Regular, ETextJustify::Left, Told);
			Title->SetLineHeightPercentage(0.84f);
			F::AddV(Words, Title, FMargin(0, 2, 0, 8));
			F::AddV(Words, W.Say(TEXT("FactsText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Told));
			UOverlay* Cause = W.Make<UOverlay>();
			FEvoGlass::Put(Cause, W.Press(TEXT("CauseButton"), Shrinks(W, nullptr, W.Say(TEXT("CauseText"), FText::GetEmpty(), S.Label, S.Glacier, Weight::Medium), Told - 16.f), EEvoButtonLook::Quiet, FMargin(8.f, 2.f)), HAlign_Left, VAlign_Center, FMargin(-8, 0, 0, 0));
			F::AddV(Words, Cause, FMargin(0, 6, 0, 0));
			auto* Buttons = W.Make<UHorizontalBox>();
			F::AddH(Buttons, W.PressText(TEXT("PlaceButton"), LOCTEXT("SeePlace", "See the place"), EEvoButtonLook::Solid), FMargin(0, 0, 8, 0));
			F::AddH(Buttons, W.PressText(TEXT("SpeciesButton"), LOCTEXT("TheirPage", "Their page"), EEvoButtonLook::Line), FMargin(0, 0, 8, 0));
			F::AddH(Buttons, W.PressSign(TEXT("BeforeButton"), TEXT("Back"), 24.f), FMargin(0, 0, 8, 0));
			F::AddH(Buttons, W.PressSign(TEXT("AfterButton"), TEXT("Next"), 24.f));
			F::AddV(Words, Buttons, FMargin(0, 14, 0, 0), HAlign_Left);
			auto* Legend = W.Make<UHorizontalBox>(TEXT("Legend"));
			auto Stroke = [&](std::initializer_list<float> Pieces, float Gap, const FText& Label)
			{
				auto* Row = W.Make<UHorizontalBox>();
				for (const float Piece : Pieces) { F::AddH(Row, W.Bar(nullptr, Piece, 2.f, S.Ivory), FMargin(0, 0, Gap, 0)); }
				F::AddH(Row, W.Say(nullptr, Label, S.Label, S.Quiet), FMargin(6, 0, 22, 0));
				F::AddH(Legend, Row);
			};
			Stroke({ 40.f }, 4.f, LOCTEXT("Sure", "Sure"));
			Stroke({ 10.f, 10.f, 10.f }, 6.f, LOCTEXT("Likely", "Likely"));
			Stroke({ 2.f, 2.f, 2.f, 2.f, 2.f }, 6.f, LOCTEXT("ByChance", "By chance?"));
			F::AddV(Words, Legend, FMargin(0, 16, 0, 0), HAlign_Left);
			F::AddV(Words, W.Say(TEXT("NoteText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Told), FMargin(0, 10, 0, 0));
			F::AddCanvas(Part, Words, LeftTop, FVector2D(0.f, 0.f), FMargin(48.f, 640.f, 0.f, 0.f), true);

			// ---- What followed; or, when nothing did, the animal it is about
			F::AddCanvas(Part, W.Figure(TEXT("Figure"), 620.f, EEvoPicture::Figure), FAnchors(0.62f, 1.f), FVector2D(0.5f, 1.f), FMargin(60.f, -18.f, 0.f, 0.f), true);
			for (int32 I = 0; I < 9; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>();
				UOverlay* Mark = W.Make<UOverlay>();
				FEvoGlass::Put(Mark, W.Sign(*Numbered(TEXT("CardSign"), I), nullptr, 34.f, S.Ivory), HAlign_Center, VAlign_Center);
				FEvoGlass::Put(Mark, W.Portrait(*Numbered(TEXT("CardFace"), I), 46.f), HAlign_Center, VAlign_Center);
				F::AddH(Row, W.Size(Mark, 46.f, 46.f), FMargin(18, 0, 16, 0));
				auto* Said = W.Make<UVerticalBox>();
				UTextBlock* Head = W.Say(*Numbered(TEXT("CardTitle"), I), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium, ETextJustify::Left, 316.f);
				Head->SetLineHeightPercentage(0.86f);
				F::AddV(Said, Head);
				F::AddV(Said, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("CardLine"), I), FText::GetEmpty(), S.Label, S.Quiet), 316.f), FMargin(0, 2, 0, 0), HAlign_Left);
				F::AddH(Row, Said, FMargin(0, 0, 14, 0), true);
				UEvoIdButton* Card = PressId(W, *Numbered(TEXT("Card"), I), Row, EEvoButtonLook::Line);
				if (UButtonSlot* Inside = Cast<UButtonSlot>(Row->Slot)) { Inside->SetHorizontalAlignment(HAlign_Fill); }
				FButtonStyle Look = Card->GetStyle();
				Look.Normal = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Ivory, 0.05f), S.GlassRadius, UEvoUIStyle::WithAlpha(S.Ivory, 0.2f), 1.f);
				Look.Hovered = Look.Pressed = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Ivory, 0.1f), S.GlassRadius, UEvoUIStyle::WithAlpha(S.Ivory, 0.45f), 1.f);
				Card->SetStyle(Look);
				F::AddCanvas(Part, W.Size(Card, 412.f, 118.f, *Numbered(TEXT("CardBox"), I)), LeftTop, FVector2D(0.f, 0.f), FMargin(540.f + 460.f * (I / 3), 664.f + 130.f * (I % 3), 0.f, 0.f), true);
			}
			F::AddCanvas(Part, W.PressText(TEXT("MoreButton"), FText::GetEmpty(), EEvoButtonLook::Quiet, 0.f, 36.f, S.Label, TEXT("MoreText"), &S.Quiet), RightTop, FVector2D(1.f, 0.f), FMargin(-34.f, 622.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Say(TEXT("EmptyText"), FText::GetEmpty(), 20.f, S.Quiet, Weight::Regular, ETextJustify::Left, 760.f), LeftTop, FVector2D(0.f, 0.f), FMargin(48.f, 680.f, 0.f, 0.f), true);

			// ---- What is shown
			auto* Shown = W.Make<UHorizontalBox>();
			F::AddH(Shown, W.Say(TEXT("FilterText"), FText::GetEmpty(), S.Label, S.Ivory, Weight::Medium), FMargin(0, 0, 12, 0));
			UImage* Chevron = W.Sign(nullptr, TEXT("Next"), 20.f, S.Ivory);
			Chevron->SetRenderTransformAngle(90.f);
			F::AddH(Shown, Chevron);
			F::AddCanvas(Root, W.Size(W.Press(TEXT("FilterButton"), Shown, EEvoButtonLook::Line, FMargin(20.f, 0.f)), 0.f, 46.f), RightTop, FVector2D(1.f, 0.f), FMargin(-48.f, 23.f, 0.f, 0.f), true);
			auto* Kinds = W.Make<UVerticalBox>();
			const FText Names[] = { LOCTEXT("ShowAll", "Show everything"), LOCTEXT("ShowGestures", "Your gestures"), LOCTEXT("ShowHistory", "Firsts and eras"), LOCTEXT("ShowLife", "Life") };
			for (int32 I = 0; I < 4; ++I)
			{
				UTextBlock* Name = W.Say(nullptr, Names[I], S.Label, S.Ivory);
				UEvoIdButton* Pick = PressId(W, *Numbered(TEXT("FilterPick"), I), Name, EEvoButtonLook::Quiet, FMargin(18.f, 0.f));
				if (UButtonSlot* Inside = Cast<UButtonSlot>(Name->Slot)) { Inside->SetHorizontalAlignment(HAlign_Left); }
				F::AddV(Kinds, W.Size(Pick, 230.f, 44.f));
			}
			USizeBox* List = W.Make<USizeBox>(TEXT("FilterList"));
			List->AddChild(W.Pane(nullptr, Kinds, FMargin(4.f), true));
			F::AddCanvas(Root, List, RightTop, FVector2D(1.f, 0.f), FMargin(-48.f, 76.f, 0.f, 0.f), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- The photographs of the player, inside the collection
	{
		FEvoGlass W(PagePath(TEXT("WBP_AlbumView")), UEvoAlbumViewWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			// ---- All of them: a picture and the two lines of its postcard (the code gives sizes and places)
			UCanvasPanel* List = W.Make<UCanvasPanel>(TEXT("ListPart"));
			for (int32 I = 0; I < UEvoAlbumViewWidget::MaxThumbs; ++I)
			{
				auto* One = W.Make<UVerticalBox>();
				UOverlay* Plate = W.Make<UOverlay>();
				UBorder* Frame = W.Make<UBorder>();
				Frame->SetBrush(UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Ivory, 0.05f), S.GlassRadius));
				FEvoGlass::Stretch(Plate->AddChildToOverlay(Frame));
				FEvoGlass::Put(Plate, W.Bar(*Numbered(TEXT("PhotoPicture"), I), 10.f, 10.f, FLinearColor::White), HAlign_Fill, VAlign_Fill);
				F::AddV(One, W.Size(Plate, 0.f, 200.f, *Numbered(TEXT("PhotoPlate"), I)));
				F::AddV(One, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("PhotoTitle"), I), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium)), FMargin(2, 7, 2, 0), HAlign_Left);
				F::AddV(One, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("PhotoLine"), I), FText::GetEmpty(), S.Caption, S.Quiet)), FMargin(2, 0, 2, 0), HAlign_Left);
				UEvoIdButton* Photo = PressId(W, *Numbered(TEXT("Photo"), I), One);
				if (UButtonSlot* Fill = Cast<UButtonSlot>(One->Slot)) { Fill->SetHorizontalAlignment(HAlign_Fill); Fill->SetVerticalAlignment(VAlign_Top); }
				FButtonStyle Look = Photo->GetStyle();
				Look.Normal = UEvoUIStyle::MakeBox(FLinearColor::Transparent, S.GlassRadius);
				Look.Hovered = Look.Pressed = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Ivory, 0.07f), S.GlassRadius);
				Look.NormalPadding = Look.PressedPadding = FMargin(0.f);
				Photo->SetStyle(Look);
				F::AddCanvas(List, W.Size(Photo, 356.f, 262.f, *Numbered(TEXT("PhotoBox"), I)), LeftTop, FVector2D(0.f, 0.f), FMargin(40.f + 370.f * (I % 5), 128.f + 282.f * (I / 5), 0.f, 0.f), true);
			}
			auto* Pager = W.Make<UHorizontalBox>(TEXT("ListPager"));
			F::AddH(Pager, W.PressSign(TEXT("ListBefore"), TEXT("Back"), 24.f), FMargin(0, 0, 16, 0));
			F::AddH(Pager, W.Say(TEXT("ListPage"), FText::GetEmpty(), S.Label, S.Quiet));
			F::AddH(Pager, W.PressSign(TEXT("ListAfter"), TEXT("Next"), 24.f), FMargin(16, 0, 0, 0));
			F::AddCanvas(List, Pager, RightTop, FVector2D(1.f, 0.f), FMargin(-40.f, 1014.f, 0.f, 0.f), true);
			F::AddCanvas(Root, List, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- Nothing yet: how to take the first one
			auto* Empty = W.Make<UVerticalBox>(TEXT("EmptyPart"));
			F::AddV(Empty, W.Sign(nullptr, TEXT("Camera"), 72.f, UEvoUIStyle::WithAlpha(S.Quiet, 0.55f)), FMargin(0.f), HAlign_Center);
			F::AddV(Empty, W.Say(nullptr, LOCTEXT("NoPhoto", "No photograph yet"), 40.f, S.Ivory, Weight::Regular, ETextJustify::Center), FMargin(0, 18, 0, 0), HAlign_Center);
			F::AddV(Empty, W.Say(nullptr, LOCTEXT("NoPhotoHow", "Watch the planet, choose a frame and a light: each picture comes here with the name of the animal, the place and the season."), S.Body, S.Quiet, Weight::Regular, ETextJustify::Center, 620.f),
				FMargin(0, 10, 0, 26), HAlign_Center);
			auto* Watch = W.Make<UHorizontalBox>();
			F::AddH(Watch, W.Say(nullptr, LOCTEXT("WatchPlanet", "Watch the planet"), S.Body, S.Ivory, Weight::Medium), FMargin(0, 0, 14, 0));
			F::AddH(Watch, W.KeyCap(FText::GetEmpty(), nullptr, TEXT("WatchKeyText")));
			F::AddV(Empty, W.Size(W.Press(TEXT("WatchButton"), Watch, EEvoButtonLook::Line, FMargin(22.f, 0.f)), 0.f, 52.f), FMargin(0.f), HAlign_Center);
			F::AddCanvas(Root, Empty, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f, 0.f, 0.f, 0.f), true);

			// ---- One of them, as large as the page allows
			UCanvasPanel* Large = W.Make<UCanvasPanel>(TEXT("LargePart"));
			UBorder* Ground = W.Make<UBorder>();
			Ground->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(1.f), 0.f));
			Ground->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Large, Ground, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f, 93.f, 0.f, 0.f), false);
			UOverlay* Card = W.Make<UOverlay>(TEXT("LargeFrame"));
			FEvoGlass::Stretch(Card->AddChildToOverlay(W.Bar(TEXT("LargePicture"), 10.f, 10.f, FLinearColor::White)));
			FEvoGlass::Stretch(Card->AddChildToOverlay(W.Bar(TEXT("LargeNight"), 10.f, 10.f, FLinearColor::White)));
			auto* Words = W.Make<UVerticalBox>(TEXT("LargeWords"));
			UTextBlock* Title = W.Say(TEXT("LargeTitle"), FText::GetEmpty(), 74.f, S.Ivory);
			Title->SetLineHeightPercentage(0.9f);
			F::AddV(Words, Title);
			F::AddV(Words, W.Say(TEXT("LargeLine"), FText::GetEmpty(), 27.f, S.Ivory), FMargin(0, 10, 0, 0));
			FEvoGlass::Put(Card, Words, HAlign_Left, VAlign_Bottom, FMargin(45.f, 0.f, 0.f, 45.f));
			F::AddCanvas(Large, Card, CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 118.f, 1540.f, 866.f), false);
			F::AddCanvas(Large, W.PressSign(TEXT("LargeBefore"), TEXT("Back"), 32.f, EEvoButtonLook::Quiet, 64.f), FAnchors(0.f, 0.5f), FVector2D(0.f, 0.5f), FMargin(20.f, 12.f, 0.f, 0.f), true);
			F::AddCanvas(Large, W.PressSign(TEXT("LargeAfter"), TEXT("Next"), 32.f, EEvoButtonLook::Quiet, 64.f), FAnchors(1.f, 0.5f), FVector2D(1.f, 0.5f), FMargin(-20.f, 12.f, 0.f, 0.f), true);
			F::AddCanvas(Large, W.PressSign(TEXT("LargeClose"), TEXT("Close"), 28.f, EEvoButtonLook::Quiet, 52.f), RightTop, FVector2D(1.f, 0.f), FMargin(-26.f, 110.f, 0.f, 0.f), true);
			F::AddCanvas(Large, W.Say(TEXT("WhereText"), FText::GetEmpty(), S.Label, S.Quiet), FAnchors(0.f, 1.f), FVector2D(0.f, 0.5f), FMargin(48.f, -46.f, 0.f, 0.f), true);
			auto* Orders = W.Make<UHorizontalBox>(TEXT("ActionPart"));
			UWidget* Who = W.PressText(TEXT("WhoButton"), FText::GetEmpty(), EEvoButtonLook::Solid, 0.f, 48.f, 0.f, TEXT("WhoText"));
			auto* WhoPart = W.Make<UHorizontalBox>(TEXT("WhoPart"));
			F::AddH(WhoPart, Who, FMargin(0, 0, 12, 0));
			F::AddH(Orders, WhoPart);
			F::AddH(Orders, W.PressText(TEXT("FolderButton"), LOCTEXT("OpenFolder", "Open the folder"), EEvoButtonLook::Line), FMargin(0, 0, 12, 0));
			F::AddH(Orders, W.PressText(TEXT("DeleteButton"), LOCTEXT("TakeAway", "Take it away"), EEvoButtonLook::Line));
			F::AddCanvas(Large, Orders, FAnchors(1.f, 1.f), FVector2D(1.f, 0.5f), FMargin(-40.f, -46.f, 0.f, 0.f), true);
			auto* Question = W.Make<UHorizontalBox>(TEXT("QuestionPart"));
			F::AddH(Question, W.Say(TEXT("QuestionText"), FText::GetEmpty(), S.Body, S.Ivory), FMargin(0, 0, 24, 0));
			F::AddH(Question, W.PressText(TEXT("KeepButton"), LOCTEXT("KeepIt", "Keep it"), EEvoButtonLook::Solid), FMargin(0, 0, 12, 0));
			F::AddH(Question, W.PressText(TEXT("EraseButton"), LOCTEXT("EraseIt", "Yes, take it away"), EEvoButtonLook::Line, 0.f, 48.f, 0.f, nullptr, &S.Ember));
			F::AddCanvas(Large, Question, FAnchors(1.f, 1.f), FVector2D(1.f, 0.5f), FMargin(-40.f, -46.f, 0.f, 0.f), true);
			F::AddCanvas(Root, Large, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Collection (board "Collection")
	{
		FEvoGlass W(PagePath(TEXT("WBP_CollectionView")), UEvoCollectionViewWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UCanvasPanel* Cases = W.Make<UCanvasPanel>(TEXT("CasesPart"));
			// ---- A case per species: its animal on the floor, its name, its number
			constexpr float Middle = 131.f, Floor = 234.f, Wide = 240.f;
			for (int32 I = 0; I < UEvoCollectionViewWidget::MaxCases; ++I)
			{
				UCanvasPanel* Inside = W.Make<UCanvasPanel>();
				F::AddCanvas(Inside, W.Bar(*Numbered(TEXT("CaseLight"), I), 10.f, 10.f, FLinearColor::White), Everywhere, FVector2D(0.f, 0.f), FMargin(1.f), false);
				F::AddCanvas(Inside, W.Bar(nullptr, 10.f, 1.f, S.Line), FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f, Floor, 0.f, 1.f), false);
				// The picture goes a little below the soles.
				const float Below = S.Portrait.Floor * Wide * S.Portrait.CaseResolution.Y / FMath::Max(S.Portrait.CaseResolution.X, 1);
				F::AddCanvas(Inside, W.Figure(*Numbered(TEXT("CaseFigure"), I), Wide, EEvoPicture::Case), LeftTop, FVector2D(0.5f, 1.f), FMargin(Middle, Floor + Below, 0.f, 0.f), true);
				Centred(Inside, W.Sign(*Numbered(TEXT("CaseSign"), I), nullptr, 72.f, UEvoUIStyle::WithAlpha(S.Quiet, 0.55f)), Middle, 116.f);
				Centred(Inside, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("CaseName"), I), FText::GetEmpty(), 24.f, S.Ivory, Weight::Medium), 238.f), Middle, 264.f);
				Centred(Inside, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("CaseLine"), I), FText::GetEmpty(), S.Label, S.Quiet), 238.f), Middle, 302.f);
				Centred(Inside, W.Say(*Numbered(TEXT("CaseHint"), I), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Center, 226.f), Middle, 256.f);
				UEvoIdButton* Case = PressId(W, *Numbered(TEXT("Case"), I), Inside, EEvoButtonLook::Line);
				if (UButtonSlot* Fill = Cast<UButtonSlot>(Inside->Slot)) { Fill->SetHorizontalAlignment(HAlign_Fill); Fill->SetVerticalAlignment(VAlign_Fill); }
				FButtonStyle Look = Case->GetStyle();
				Look.Normal = UEvoUIStyle::MakeBox(FLinearColor::Transparent, S.GlassRadius, S.Line, 1.f);
				Look.Hovered = Look.Pressed = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Ivory, 0.05f), S.GlassRadius, UEvoUIStyle::WithAlpha(S.Ivory, 0.5f), 1.f);
				Look.NormalPadding = Look.PressedPadding = FMargin(0.f);
				Case->SetStyle(Look);
				F::AddCanvas(Cases, W.Size(Case, 262.f, 400.f, *Numbered(TEXT("CaseBox"), I)), LeftTop, FVector2D(0.f, 0.f), FMargin(40.f + 274.f * (I % 5), 128.f + 424.f * (I / 5), 0.f, 0.f), true);
			}
			auto* Pager = W.Make<UHorizontalBox>(TEXT("Pager"));
			F::AddH(Pager, W.PressSign(TEXT("BeforeButton"), TEXT("Back"), 24.f), FMargin(0, 0, 16, 0));
			F::AddH(Pager, W.Say(TEXT("PageText"), FText::GetEmpty(), S.Label, S.Quiet));
			F::AddH(Pager, W.PressSign(TEXT("AfterButton"), TEXT("Next"), 24.f), FMargin(16, 0, 0, 0));
			F::AddCanvas(Cases, Pager, LeftTop, FVector2D(1.f, 0.f), FMargin(1398.f, 1014.f, 0.f, 0.f), true);
			auto* Where = W.Make<UHorizontalBox>(TEXT("WherePart"));
			F::AddH(Where, PageTab(W, 0, LOCTEXT("ThisPlanet", "This planet"), 48.f, 20.f, TEXT("Where")));
			F::AddH(Where, PageTab(W, 1, LOCTEXT("AllPlanets", "All my planets"), 48.f, 20.f, TEXT("Where")));
			F::AddH(Where, PageTab(W, 2, LOCTEXT("MyPhotographs", "My photographs"), 48.f, 20.f, TEXT("Where")));

			// ---- Those the planet remembers
			UCanvasPanel* Side = W.Make<UCanvasPanel>(TEXT("SidePart"));
			UBorder* Glass = W.Make<UBorder>();
			Glass->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(0.94f), S.GlassRadius, S.Line, 1.f));
			F::AddCanvas(Side, Glass, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Side, W.Say(TEXT("SideTitle"), LOCTEXT("Heroes", "The heroes"), 34.f, S.Ivory), LeftTop, FVector2D(0.f, 0.f), FMargin(32.f, 24.f, 0.f, 0.f), true);
			for (int32 I = 0; I < UEvoCollectionViewWidget::MaxHeroes; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>();
				UOverlay* Either = W.Make<UOverlay>();
				FEvoGlass::Put(Either, W.Portrait(*Numbered(TEXT("HeroPortrait"), I), 56.f), HAlign_Center, VAlign_Center);
				FEvoGlass::Put(Either, W.Globe(*Numbered(TEXT("PlanetGlobe"), I), 54.f, 1.f), HAlign_Center, VAlign_Center);
				F::AddH(Row, Either, FMargin(8, 0, 16, 0));
				auto* Words = W.Make<UVerticalBox>();
				F::AddV(Words, W.Say(*Numbered(TEXT("HeroName"), I), FText::GetEmpty(), 21.f, S.Ivory, Weight::Medium));
				F::AddV(Words, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("HeroLine"), I), FText::GetEmpty(), S.Label, S.Quiet), 300.f), FMargin(0.f), HAlign_Left);
				F::AddH(Row, Words, FMargin(0.f), true);
				UEvoIdButton* Hero = PressId(W, *Numbered(TEXT("Hero"), I), Row);
				if (UButtonSlot* Fill = Cast<UButtonSlot>(Row->Slot)) { Fill->SetHorizontalAlignment(HAlign_Fill); }
				F::AddCanvas(Side, W.Size(Hero, 392.f, 64.f, *Numbered(TEXT("HeroBox"), I)), LeftTop, FVector2D(0.f, 0.f), FMargin(24.f, 88.f + 66.f * I, 0.f, 0.f), true);
			}
			F::AddCanvas(Side, W.Bar(nullptr, 376.f, 1.f, S.Line), LeftTop, FVector2D(0.f, 0.f), FMargin(32.f, 500.f, 0.f, 0.f), true);
			F::AddCanvas(Side, W.Say(nullptr, LOCTEXT("Firsts", "The firsts"), 24.f, S.Ivory, Weight::Medium), LeftTop, FVector2D(0.f, 0.f), FMargin(32.f, 516.f, 0.f, 0.f), true);
			F::AddCanvas(Side, W.Say(TEXT("FirstsNumber"), FText::GetEmpty(), S.Label, S.Quiet), RightTop, FVector2D(1.f, 0.f), FMargin(-32.f, 522.f, 0.f, 0.f), true);
			F::AddCanvas(Side, W.Make<UEvoAimWidget>(TEXT("Rims")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			for (int32 I = 0; I < UEvoCollectionViewWidget::MaxFirsts; ++I)
			{
				UOverlay* Disc = W.Make<UOverlay>();
				UBorder* Ring = W.Make<UBorder>(*Numbered(TEXT("FirstRing"), I));
				Ring->SetBrush(UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Ivory, 0.06f), 22.f, UEvoUIStyle::WithAlpha(S.Ivory, 0.85f), 1.5f));
				FEvoGlass::Stretch(Disc->AddChildToOverlay(Ring));
				FEvoGlass::Put(Disc, W.Sign(*Numbered(TEXT("FirstSign"), I), nullptr, 24.f, S.Ivory), HAlign_Center, VAlign_Center);
				UEvoIdButton* First = PressId(W, *Numbered(TEXT("First"), I), Disc);
				if (UButtonSlot* Fill = Cast<UButtonSlot>(Disc->Slot)) { Fill->SetHorizontalAlignment(HAlign_Fill); Fill->SetVerticalAlignment(VAlign_Fill); }
				FButtonStyle Look = First->GetStyle();
				Look.Normal = UEvoUIStyle::MakeBox(FLinearColor::Transparent, 22.f);
				Look.Hovered = Look.Pressed = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Ivory, 0.12f), 22.f);
				Look.NormalPadding = Look.PressedPadding = FMargin(0.f);
				First->SetStyle(Look);
				F::AddCanvas(Side, W.Size(First, 44.f, 44.f, *Numbered(TEXT("FirstBox"), I)), LeftTop, FVector2D(0.f, 0.f), FMargin(32.f + 54.f * (I % 7), 570.f + 52.f * (I / 7), 0.f, 0.f), true);
			}
			F::AddCanvas(Side, W.Say(TEXT("NextText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, 368.f), LeftTop, FVector2D(0.f, 0.f), FMargin(32.f, 738.f, 0.f, 0.f), true);
			F::AddCanvas(Cases, W.Size(Side, 440.f, 912.f), RightTop, FVector2D(1.f, 0.f), FMargin(-40.f, 128.f, 0.f, 0.f), true);
			F::AddCanvas(Root, Cases, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, Where, LeftTop, FVector2D(0.f, 0.f), FMargin(22.f, 1014.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Child(ClassOf(TEXT("WBP_AlbumView")), TEXT("AlbumView")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- The planet itself, seen from afar behind the page (board "Partie")
	{
		FEvoGlass W(PagePath(TEXT("WBP_PlanetView")), UEvoPlanetViewWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Wide = 430.f, Inner = 366.f;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UImage* Veil = W.Bar(TEXT("Veil"), 10.f, 10.f, FLinearColor::White);
			// The planet does not answer the mouse under a page.
			Veil->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Root, Veil, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Bar(TEXT("Ground"), 10.f, 10.f, FLinearColor::White), FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 400.f), false);
			auto Glass = [&](const TCHAR* Name, UWidget* Content)
			{
				UBorder* Frame = W.Make<UBorder>(Name);
				Frame->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(0.88f), S.GlassRadius, S.Line, 1.f));
				Frame->SetPadding(FMargin(32.f, 24.f, 32.f, 26.f));
				Frame->SetContent(Content);
				return W.Size(Frame, Wide, 0.f);
			};

			// ---- What is asked of the player
			auto* Asked = W.Make<UVerticalBox>();
			F::AddV(Asked, W.Say(TEXT("OutcomeTitle"), FText::GetEmpty(), 28.f, S.Glacier));
			F::AddV(Asked, W.Say(TEXT("OutcomeText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inner - 8.f), FMargin(0, 2, 0, 16));
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.Say(nullptr, NSLOCTEXT("EvoGame", "YourGoals", "Your goals"), 34.f, S.Ivory), FMargin(0.f), true);
			F::AddH(Head, W.Say(TEXT("LeftText"), FText::GetEmpty(), S.Label, S.Glacier), FMargin(0, 8, 0, 0));
			F::AddV(Asked, Head, FMargin(0, 0, 0, 2));
			for (int32 I = 0; I < UEvoPlanetViewWidget::MaxGoals; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>(*Numbered(TEXT("Goal"), I));
				UOverlay* Disc = W.Make<UOverlay>();
				FEvoGlass::Stretch(Disc->AddChildToOverlay(W.Bar(*Numbered(TEXT("GoalDisc"), I), 34.f, 34.f, FLinearColor::White)));
				FEvoGlass::Put(Disc, W.Sign(*Numbered(TEXT("GoalSign"), I), TEXT("Check"), 19.f, S.Ivory), HAlign_Center, VAlign_Center);
				F::AddH(Row, W.Size(Disc, 34.f, 34.f), FMargin(0, 0, 18, 0), false, VAlign_Top);
				auto* Words = W.Make<UVerticalBox>();
				UTextBlock* Title = W.Say(*Numbered(TEXT("GoalTitle"), I), FText::GetEmpty(), 21.f, S.Ivory, Weight::Regular, ETextJustify::Left, 312.f);
				Title->SetLineHeightPercentage(0.88f);
				F::AddV(Words, Title, FMargin(0, 1, 0, 0));
				F::AddV(Words, W.Size(W.Line(*Numbered(TEXT("GoalBar"), I), 0.f), 0.f, 14.f), FMargin(0, 3, 0, 0));
				F::AddV(Words, W.Say(*Numbered(TEXT("GoalLine"), I), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, 312.f));
				F::AddH(Row, Words, FMargin(0.f), true, VAlign_Top);
				F::AddV(Asked, Row, FMargin(0, 18, 0, 0));
			}
			UOverlay* Rules = W.Make<UOverlay>();
			FEvoGlass::Put(Rules, W.PressText(TEXT("RulesButton"), FText::GetEmpty(), EEvoButtonLook::Line, 0.f, 44.f, S.Label, TEXT("RulesWord")), HAlign_Left, VAlign_Center);
			F::AddV(Asked, Rules, FMargin(0, 20, 0, 0));
			F::AddCanvas(Root, Glass(TEXT("GoalPart"), Asked), LeftTop, FVector2D(0.f, 0.f), FMargin(40.f, 132.f, 0.f, 0.f), true);

			// ---- The games played on this planet
			auto* Played = W.Make<UVerticalBox>(TEXT("GamesBox"));
			F::AddV(Played, W.Say(nullptr, NSLOCTEXT("EvoGame", "YourGames", "Your games here"), 34.f, S.Ivory), FMargin(0, 0, 0, 4));
			for (int32 I = 0; I < UEvoPlanetViewWidget::MaxGames; ++I)
			{
				auto* Stack = W.Make<UVerticalBox>();
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Say(*Numbered(TEXT("GameName"), I), FText::GetEmpty(), 20.f, S.Ivory), FMargin(0.f), true);
				F::AddH(Row, W.Say(*Numbered(TEXT("GameLine"), I), FText::GetEmpty(), S.Label, S.Quiet));
				F::AddV(Stack, Row);
				F::AddV(Stack, W.Size(W.Line(*Numbered(TEXT("GameBar"), I), 0.f), 0.f, 10.f), FMargin(0, 1, 0, 0));
				UEvoIdButton* Game = PressId(W, *Numbered(TEXT("Game"), I), Stack);
				if (UButtonSlot* Fill = Cast<UButtonSlot>(Stack->Slot)) { Fill->SetHorizontalAlignment(HAlign_Fill); Fill->SetPadding(FMargin(8.f, 0.f)); }
				F::AddV(Played, W.Size(Game, 0.f, 50.f, *Numbered(TEXT("GameBox"), I)), FMargin(-8, 2, -8, 0));
			}
			F::AddV(Played, W.Bar(nullptr, 10.f, 1.f, S.Line), FMargin(0, 14, 0, 12));
			F::AddV(Played, W.Say(TEXT("PathTitle"), FText::GetEmpty(), 24.f, S.Ivory, Weight::Medium));
			auto* Path = W.Make<UWrapBox>(TEXT("Path"));
			for (int32 I = 0; I < UEvoPlanetViewWidget::MaxSigns; ++I)
			{
				UOverlay* Step = W.Make<UOverlay>();
				FEvoGlass::Put(Step, W.Sign(*Numbered(TEXT("PathSign"), I), nullptr, 28.f, S.Ivory), HAlign_Left, VAlign_Center);
				Path->AddChildToWrapBox(W.Size(Step, 45.f, 40.f, *Numbered(TEXT("PathBox"), I)));
			}
			F::AddV(Played, Path, FMargin(0, 4, 0, 0));
			F::AddV(Played, W.Say(TEXT("PathNote"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inner - 8.f), FMargin(0, 2, 0, 0));
			F::AddV(Played, W.Say(nullptr, NSLOCTEXT("EvoGame", "InNumbers", "In numbers"), 24.f, S.Ivory, Weight::Medium), FMargin(0, 12, 0, 2));
			for (int32 I = 0; I < UEvoPlanetViewWidget::MaxNumbers; ++I) { F::AddV(Played, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("Number"), I), FText::GetEmpty(), S.Label, S.Quiet), Inner), FMargin(0.f), HAlign_Left); }
			auto* Told = W.Make<UVerticalBox>(TEXT("RulesBox"));
			F::AddV(Told, W.Say(nullptr, NSLOCTEXT("EvoGame", "TheRules", "The rules"), 34.f, S.Ivory), FMargin(0, 0, 0, 8));
			UScrollBox* Long = Scrolls(W, TEXT("RulesScroll"));
			Long->AddChild(W.Say(TEXT("RulesText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inner - 14.f));
			USizeBox* Bound = W.Make<USizeBox>();
			Bound->SetMaxDesiredHeight(590.f);
			Bound->AddChild(Long);
			F::AddV(Told, Bound);
			auto* Right = W.Make<UVerticalBox>();
			F::AddV(Right, Played);
			F::AddV(Right, Told);
			F::AddCanvas(Root, Glass(TEXT("GamePart"), Right), RightTop, FVector2D(1.f, 0.f), FMargin(-40.f, 132.f, 0.f, 0.f), true);

			// ---- Its name, and three numbers
			F::AddCanvas(Root, W.Say(TEXT("KickerText"), FText::GetEmpty(), 20.f, S.Glacier, Weight::Regular, ETextJustify::Center), CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 846.f, 0.f, 0.f), true);
			F::AddCanvas(Root, Shrinks(W, TEXT("NameFrame"), W.Say(TEXT("NameText"), FText::GetEmpty(), 76.f, S.Ivory), 900.f), CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 872.f, 0.f, 0.f), true);
			auto* Counts = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < 3; ++I)
			{
				auto* One = W.Make<UHorizontalBox>();
				F::AddH(One, W.Say(*Numbered(TEXT("Count"), I), FText::GetEmpty(), 34.f, S.Ivory, Weight::Medium), FMargin(0, 0, 10, 0), false, VAlign_Bottom);
				F::AddH(One, W.Say(*Numbered(TEXT("Word"), I), FText::GetEmpty(), 19.f, S.Quiet), FMargin(0, 0, 0, 6), false, VAlign_Bottom);
				F::AddH(Counts, One, FMargin(I ? 52.f : 0.f, 0.f, 0.f, 0.f));
			}
			F::AddCanvas(Root, Shrinks(W, TEXT("CountFrame"), Counts, 900.f), CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 984.f, 0.f, 0.f), true);

			// ---- Its seed; how to keep it, and how to start again
			const FAnchors LeftFoot(0.f, 1.f), RightFoot(1.f, 1.f);
			F::AddCanvas(Root, W.Say(TEXT("SeedText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, 400.f), LeftFoot, FVector2D(0.f, 1.f), FMargin(40.f, -40.f, 0.f, 0.f), true);
			auto* Orders = W.Make<UVerticalBox>();
			F::AddV(Orders, W.PressText(TEXT("ModelButton"), NSLOCTEXT("EvoGame", "KeepModel", "Keep this world as a model"), EEvoButtonLook::Line, Wide, 54.f, 19.f));
			F::AddV(Orders, W.PressText(TEXT("RestartButton"), NSLOCTEXT("EvoGame", "StartAgain", "Start again here"), EEvoButtonLook::Line, Wide, 54.f, 19.f), FMargin(0, 12, 0, 8));
			F::AddV(Orders, W.Say(TEXT("AnswerText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Center, Wide - 8.f), FMargin(0.f), HAlign_Center);
			F::AddCanvas(Root, Orders, RightFoot, FVector2D(1.f, 1.f), FMargin(-40.f, -40.f, 0.f, 0.f), true);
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
			// Night behind the tabs, but for the last one, which shows the planet: nothing of the world is lost while the player reads, it goes on.
			UBorder* Shade = W.Make<UBorder>(TEXT("Cover"));
			Shade->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(1.f), 0.f));
			Shade->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Root, Shade, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			UUserWidget* Research = W.Child(ClassOf(TEXT("WBP_ResearchView")), TEXT("ResearchView"));
			EvoBuilder::SetObject(Research, TEXT("NodeClass"), ClassOf(TEXT("WBP_ResearchNode")));
			F::AddCanvas(Root, Research, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Child(ClassOf(TEXT("WBP_ChronicleView")), TEXT("ChronicleView")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Child(ClassOf(TEXT("WBP_CollectionView")), TEXT("CollectionView")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Child(ClassOf(TEXT("WBP_PlanetView")), TEXT("PlanetView")), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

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
				UTextBlock* Reason = W.Say(*Numbered(TEXT("WhyText"), I), FText::GetEmpty(), S.Body, S.Ivory, Weight::Regular, ETextJustify::Left, Inner - 56.f);
				F::AddH(Why, Reason, FMargin(0.f), true);
				F::AddV(Above, Why);
				auto* Price = W.Make<UHorizontalBox>(*Numbered(TEXT("PriceRow"), I));
				F::AddH(Price, W.Sign(nullptr, TEXT("Steady"), 21.f, S.Ember), FMargin(4, 2, 14, 0), false, VAlign_Top);
				UTextBlock* Cost = W.Say(*Numbered(TEXT("PriceText"), I), FText::GetEmpty(), S.Label, S.Ember, Weight::Regular, ETextJustify::Left, Inner - 47.f);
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
