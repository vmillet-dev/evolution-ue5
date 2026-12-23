// Evolution — the great moments: a birth, a silent planet, the end of a challenge (boards of the page "5. Grands moments").

#include "EvoContentBuilder.h"
#include "EvoGlass.h"
#include "EvoPagePieces.h"
#include "UI/EvoBirthPageWidget.h"
#include "UI/EvoSilencePageWidget.h"
#include "UI/EvoTrack.h"
#include "UI/EvoVerdictPageWidget.h"
#include "UI/EvoFigure.h"
#include "UI/EvoObserveWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoUIStyle.h"

#define LOCTEXT_NAMESPACE "EvoMoments"

using namespace EvoPagePieces;

void FEvoContentBuilder::BuildMoments()
{
	using F = FEvoWidgetFactory;
	using Weight = EEvoFontWeight;
	const FAnchors Foot(0.f, 1.f, 1.f, 1.f), LeftBottom(0.f, 1.f), RightBottom(1.f, 1.f);

	// ---------------------------------------------------------------- A species is born (boards "NaissanceMonde", "Naissance")
	{
		FEvoGlass W(PagePath(TEXT("WBP_BirthPage")), UEvoBirthPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			const FLinearColor Deep = FLinearColor::FromSRGBColor(FColor(6, 13, 15));
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			// Nothing under the page answers.
			UBorder* Stops = W.Make<UBorder>();
			Stops->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 0.f));
			Stops->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Root, Stops, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- The scene
			UCanvasPanel* Scene = W.Make<UCanvasPanel>(TEXT("ScenePart"));
			F::AddCanvas(Scene, W.Bar(TEXT("TopBand"), 64.f, 74.f, Deep), FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f, 0.f, 0.f, 74.f), false);
			F::AddCanvas(Scene, W.Bar(TEXT("Shade"), 10.f, 10.f, FLinearColor::White), Foot, FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 620.f), false);
			auto* Said = W.Make<UVerticalBox>();
			F::AddV(Said, Shrinks(W, nullptr, W.Say(TEXT("SceneTitle"), FText::GetEmpty(), 68.f, S.Ivory), 1300.f), FMargin(0.f), HAlign_Left);
			F::AddV(Said, W.Say(TEXT("SceneLine"), FText::GetEmpty(), 23.f, S.Quiet, Weight::Regular, ETextJustify::Left, 1240.f), FMargin(0, 12, 0, 0));
			F::AddCanvas(Scene, Said, LeftBottom, FVector2D(0.f, 1.f), FMargin(110.f, -84.f, 0.f, 0.f), true);
			F::AddCanvas(Scene, W.Size(W.PressText(TEXT("MeetButton"), LOCTEXT("Meet", "Get to know it"), EEvoButtonLook::Solid, 0.f, 64.f, 22.f), 0.f, 64.f, TEXT("MeetPart")), RightBottom, FVector2D(1.f, 1.f), FMargin(-110.f, -84.f, 0.f, 0.f), true);
			F::AddCanvas(Root, Scene, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- The meeting
			UCanvasPanel* Meeting = W.Make<UCanvasPanel>(TEXT("MeetingPart"));
			Backdrop(W, Meeting, 0.78f, 9.f);
			F::AddCanvas(Meeting, W.Bar(TEXT("Light"), 1300.f, 1120.f, FLinearColor::White), LeftTop, FVector2D(0.5f, 0.5f), FMargin(460.f, 605.f, 0.f, 0.f), true);
			F::AddCanvas(Meeting, W.Figure(TEXT("Figure"), 900.f), LeftTop, FVector2D(0.5f, 0.f), FMargin(460.f, 222.f, 0.f, 0.f), true);
			constexpr float Wide = 800.f;
			auto* Page = W.Make<UVerticalBox>();
			F::AddV(Page, W.Say(TEXT("WhenText"), FText::GetEmpty(), 22.f, S.Glacier));
			F::AddV(Page, W.Say(nullptr, LOCTEXT("WhatName", "What is its name?"), 21.f, S.Quiet), FMargin(0, 50, 0, 0));
			auto* Line = W.Make<UHorizontalBox>();
			UEditableTextBox* Name = Field(W, TEXT("NameBox"), 116.f);
			{
				// A line under the name, and nothing else.
				FEditableTextBoxStyle Look = Name->GetWidgetStyle();
				Look.BackgroundImageNormal = Look.BackgroundImageHovered = Look.BackgroundImageFocused = Look.BackgroundImageReadOnly = UEvoUIStyle::MakeBox(FLinearColor::Transparent, 0.f);
				Look.Padding = FMargin(0.f);
				Name->SetWidgetStyle(Look);
			}
			UOverlay* Under = W.Make<UOverlay>();
			FEvoGlass::Put(Under, W.Size(Name, 0.f, 136.f), HAlign_Fill, VAlign_Fill);
			FEvoGlass::Put(Under, W.Bar(nullptr, 64.f, 2.f, S.Ivory), HAlign_Fill, VAlign_Bottom);
			F::AddH(Line, Under, FMargin(0, 0, 18, 0), true);
			auto* Dice = W.Make<UHorizontalBox>();
			F::AddH(Dice, W.Sign(nullptr, TEXT("Random"), 23.f, S.Ivory), FMargin(0, 0, 10, 0));
			F::AddH(Dice, W.Say(nullptr, LOCTEXT("Another", "Another"), 19.f, S.Ivory, Weight::Medium));
			F::AddH(Line, W.Size(W.Press(TEXT("AnotherButton"), Dice, EEvoButtonLook::Line, FMargin(22.f, 0.f)), 0.f, 48.f), FMargin(0.f), false, VAlign_Bottom);
			F::AddV(Page, W.Size(Line, Wide, 136.f), FMargin(0, 4, 0, 0));
			auto* Kin = W.Make<UHorizontalBox>();
			F::AddH(Kin, W.Portrait(TEXT("MotherDisc"), 68.f), FMargin(0, 0, 18, 0));
			F::AddH(Kin, W.Sign(nullptr, TEXT("Go"), 28.f, S.Quiet), FMargin(0, 0, 18, 0));
			F::AddH(Kin, W.Portrait(TEXT("DaughterDisc"), 80.f), FMargin(0, 0, 28, 0));
			F::AddH(Kin, W.Say(TEXT("StoryText"), FText::GetEmpty(), 21.f, S.Ivory, Weight::Regular, ETextJustify::Left, 530.f), FMargin(0.f), true);
			F::AddV(Page, W.Size(Kin, Wide, 0.f), FMargin(0, 50, 0, 44));
			auto* Gaps = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < UEvoBirthPageWidget::MaxDifferences; ++I)
			{
				auto* One = W.Make<UVerticalBox>(*Numbered(TEXT("GapBox"), I));
				F::AddV(One, W.Bar(nullptr, 248.f, 1.f, S.Line), FMargin(0, 0, 0, 18));
				F::AddV(One, W.Say(*Numbered(TEXT("GapName"), I), FText::GetEmpty(), 21.f, S.Ivory, Weight::Medium, ETextJustify::Left, 248.f));
				F::AddV(One, W.Say(*Numbered(TEXT("GapLine"), I), FText::GetEmpty(), 19.f, S.Quiet, Weight::Regular, ETextJustify::Left, 248.f), FMargin(0, 5, 0, 0));
				F::AddH(Gaps, One, FMargin(0, 0, I < UEvoBirthPageWidget::MaxDifferences - 1 ? 28.f : 0.f, 0), false, VAlign_Top);
			}
			F::AddV(Page, Gaps);
			auto* Orders = W.Make<UHorizontalBox>();
			F::AddH(Orders, W.PressText(TEXT("AcceptButton"), LOCTEXT("ThisName", "That is their name"), EEvoButtonLook::Solid, 0.f, 64.f, 23.f), FMargin(0, 0, 12, 0));
			F::AddH(Orders, W.PressText(TEXT("TreeButton"), LOCTEXT("TheirLine", "Their lineage"), EEvoButtonLook::Line, 0.f, 64.f, 21.f));
			F::AddV(Page, Orders, FMargin(0, 52, 0, 0));
			F::AddCanvas(Meeting, Page, RightTop, FVector2D(1.f, 0.f), FMargin(-130.f, 150.f, 0.f, 0.f), true);
			F::AddCanvas(Root, Meeting, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Nothing lives any more (board "PlaneteMorte")
	{
		FEvoGlass W(PagePath(TEXT("WBP_SilencePage")), UEvoSilencePageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UBorder* Veil = W.Make<UBorder>();
			Veil->SetBrush(UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(FLinearColor::FromSRGBColor(FColor(6, 16, 19)), 0.5f), 0.f));
			Veil->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Root, Veil, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Bar(TEXT("Shade"), 10.f, 10.f, FLinearColor::White), Foot, FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 820.f), false);
			auto* Said = W.Make<UVerticalBox>();
			F::AddV(Said, W.Say(TEXT("TitleText"), LOCTEXT("Silence", "The planet has fallen silent"), 100.f, S.Ivory, Weight::Regular, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			F::AddV(Said, W.Say(TEXT("FarewellText"), FText::GetEmpty(), 24.f, S.Ivory, Weight::Regular, ETextJustify::Center, 1300.f), FMargin(0, 18, 0, 0), HAlign_Center);
			F::AddCanvas(Root, Said, CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 200.f, 0.f, 0.f), true);
			const float Places[] = { 0.203f, 0.5f, 0.797f };
			for (int32 I = 0; I < UEvoSilencePageWidget::MaxSteps; ++I)
			{
				auto* Step = W.Make<UVerticalBox>(*Numbered(TEXT("Step"), I));
				auto* Disc = W.Make<UOverlay>();
				UBorder* Ring = W.Make<UBorder>();
				Ring->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(1.f), 38.f, S.Quiet, 1.5f));
				FEvoGlass::Stretch(Disc->AddChildToOverlay(Ring));
				FEvoGlass::Put(Disc, W.Sign(*Numbered(TEXT("StepSign"), I), TEXT("Hourglass"), 38.f, S.Ivory), HAlign_Center, VAlign_Center);
				FEvoGlass::Put(Disc, W.Portrait(*Numbered(TEXT("StepPortrait"), I), 68.f, false), HAlign_Center, VAlign_Center);
				F::AddV(Step, W.Size(Disc, 76.f, 76.f, *Numbered(TEXT("StepDisc"), I)), FMargin(0.f), HAlign_Center);
				F::AddV(Step, W.Say(*Numbered(TEXT("StepTitle"), I), FText::GetEmpty(), 25.f, S.Ivory, Weight::Medium, ETextJustify::Center, 400.f), FMargin(0, 24, 0, 0), HAlign_Center);
				F::AddV(Step, W.Say(*Numbered(TEXT("StepLine"), I), FText::GetEmpty(), 19.f, S.Quiet, Weight::Regular, ETextJustify::Center, 380.f), FMargin(0, 8, 0, 0), HAlign_Center);
				F::AddCanvas(Root, W.Size(Step, 400.f, 0.f), FAnchors(Places[I], 0.f), FVector2D(0.5f, 0.f), FMargin(0.f, 520.f, 0.f, 0.f), true);
			}
			auto* Doors = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < UEvoSilencePageWidget::MaxDoors; ++I)
			{
				// The first one is the only light of the page.
				const EEvoButtonLook Look = I == 0 ? EEvoButtonLook::Solid : EEvoButtonLook::Line;
				const FLinearColor Ink = S.GetLabelColour(Look), Under = I == 0 ? FLinearColor::FromSRGBColor(FColor(44, 62, 67)) : S.Quiet;
				auto* Door = W.Make<UHorizontalBox>();
				F::AddH(Door, W.Sign(*Numbered(TEXT("DoorSign"), I), TEXT("Globe"), 44.f, Ink), FMargin(0, 0, 28, 0));
				auto* Words = W.Make<UVerticalBox>();
				UTextBlock* Title = W.Say(*Numbered(TEXT("DoorTitle"), I), FText::GetEmpty(), 25.f, Ink, Weight::Medium);
				Title->SetAutoWrapText(true);
				F::AddV(Words, Title);
				UTextBlock* Line = W.Say(*Numbered(TEXT("DoorLine"), I), FText::GetEmpty(), 18.f, Under);
				Line->SetAutoWrapText(true);
				F::AddV(Words, Line, FMargin(0, 7, 0, 0));
				F::AddH(Door, Words, FMargin(0.f), true);
				UEvoIdButton* Press = PressId(W, *Numbered(TEXT("Door"), I), Door, Look, FMargin(34.f, 14.f));
				if (UButtonSlot* Inside = Cast<UButtonSlot>(Door->Slot)) { Inside->SetHorizontalAlignment(HAlign_Fill); }
				USizeBox* Size = W.Size(Press, 540.f, 0.f, *Numbered(TEXT("DoorSize"), I));
				Size->SetMinDesiredHeight(150.f);
				F::AddH(Doors, Size, FMargin(I ? 40.f : 0.f, 0, 0, 0), false, VAlign_Fill);
			}
			F::AddCanvas(Root, Doors, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FMargin(0.f, -70.f, 0.f, 0.f), true);
			F::AddCanvas(Root, W.Say(TEXT("RefusalText"), FText::GetEmpty(), 19.f, S.Ember, Weight::Regular, ETextJustify::Center, 1300.f), FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FMargin(0.f, -240.f, 0.f, 0.f), true);
			BackWay(W, Root);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- A challenge is decided (boards "DefiGagne", "DefiPerdu")
	{
		FEvoGlass W(PagePath(TEXT("WBP_VerdictPage")), UEvoVerdictPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UBorder* Stops = W.Make<UBorder>();
			Stops->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 0.f));
			Stops->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Root, Stops, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Bar(TEXT("Dusk"), 10.f, 10.f, UEvoUIStyle::WithAlpha(FLinearColor::FromSRGBColor(FColor(6, 16, 19)), 0.42f)), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Bar(TEXT("Shade"), 10.f, 10.f, FLinearColor::White), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- One number, one sentence
			auto* Said = W.Make<UVerticalBox>();
			F::AddV(Said, W.Say(TEXT("KickerText"), FText::GetEmpty(), 22.f, S.Glacier));
			F::AddV(Said, W.Say(TEXT("TitleText"), FText::GetEmpty(), 98.f, S.Ivory, Weight::Regular, ETextJustify::Left, 1150.f), FMargin(0, 8, 0, 0));
			auto* Won = W.Make<UHorizontalBox>(TEXT("WonPart"));
			F::AddH(Won, W.Say(TEXT("WonNumber"), FText::GetEmpty(), 112.f, S.Ivory, Weight::Medium), FMargin(0, 0, 30, 0));
			auto* Lines = W.Make<UVerticalBox>();
			F::AddV(Lines, W.Say(TEXT("WonCounted"), FText::GetEmpty(), 24.f, S.Ivory, Weight::Regular, ETextJustify::Left, 620.f));
			F::AddV(Lines, W.Say(TEXT("WonNeeded"), FText::GetEmpty(), 24.f, S.Quiet), FMargin(0, 4, 0, 0));
			F::AddH(Won, Lines);
			F::AddV(Said, Won, FMargin(0, 26, 0, 0), HAlign_Left);
			auto* Lost = W.Make<UHorizontalBox>(TEXT("LostPart"));
			F::AddH(Lost, W.Say(TEXT("LostNumber"), FText::GetEmpty(), 80.f, S.Ivory, Weight::Medium), FMargin(0, 0, 28, 0));
			F::AddH(Lost, W.Size(W.Line(TEXT("LostTrack"), 0.f), 540.f, 26.f), FMargin(0, 6, 28, 0));
			F::AddH(Lost, W.Say(TEXT("LostNeed"), FText::GetEmpty(), 34.f, S.Quiet), FMargin(0, 6, 0, 0));
			F::AddV(Said, Lost, FMargin(0, 20, 0, 0), HAlign_Left);
			F::AddV(Said, W.Say(TEXT("StoryText"), FText::GetEmpty(), 23.f, S.Quiet, Weight::Regular, ETextJustify::Left, 840.f), FMargin(0, 26, 0, 0));
			F::AddV(Said, W.Say(TEXT("RecordText"), FText::GetEmpty(), 21.f, S.Ivory, Weight::Medium), FMargin(0, 22, 0, 0));
			F::AddCanvas(Root, Said, LeftTop, FVector2D(0.f, 0.f), FMargin(100.f, 142.f, 0.f, 0.f), true);

			// ---- The way there
			auto* Panel = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < UEvoVerdictPageWidget::MaxPoints; ++I)
			{
				auto* Point = W.Make<UVerticalBox>();
				auto* Disc = W.Make<UBorder>(*Numbered(TEXT("PointDisc"), I));
				Disc->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(1.f), 25.f, S.Ivory, 1.5f));
				Disc->SetHorizontalAlignment(HAlign_Center);
				Disc->SetVerticalAlignment(VAlign_Center);
				Disc->SetContent(W.Sign(*Numbered(TEXT("PointSign"), I), TEXT("Star"), 25.f, S.Ivory));
				F::AddV(Point, W.Size(Disc, 50.f, 50.f), FMargin(0.f), HAlign_Center);
				F::AddV(Point, W.Say(*Numbered(TEXT("PointTitle"), I), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium, ETextJustify::Center), FMargin(0, 14, 0, 0), HAlign_Center);
				UTextBlock* Line = W.Say(*Numbered(TEXT("PointLine"), I), FText::GetEmpty(), 18.f, S.Quiet, Weight::Regular, ETextJustify::Center);
				Line->SetAutoWrapText(true);
				F::AddV(Point, Line, FMargin(0, 5, 0, 0));
				UEvoIdButton* Press = PressId(W, *Numbered(TEXT("Point"), I), Point, EEvoButtonLook::Quiet, FMargin(6.f, 0.f));
				if (UButtonSlot* Inside = Cast<UButtonSlot>(Point->Slot)) { Inside->SetHorizontalAlignment(HAlign_Fill); Inside->SetVerticalAlignment(VAlign_Top); }
				F::AddH(Panel, W.Size(Press, 0.f, 0.f, *Numbered(TEXT("PointPart"), I)), FMargin(0.f), true, VAlign_Top);
			}
			F::AddH(Panel, W.Size(W.Bar(nullptr, 1.f, 134.f, S.Line), 1.f, 134.f), FMargin(24, 0, 48, 0));
			auto* Orders = W.Make<UVerticalBox>();
			F::AddV(Orders, W.PressText(TEXT("MainButton"), FText::GetEmpty(), EEvoButtonLook::Solid, 0.f, 58.f, 21.f, TEXT("MainText")), FMargin(0, 0, 0, 12), HAlign_Fill);
			F::AddV(Orders, W.PressText(TEXT("OtherButton"), FText::GetEmpty(), EEvoButtonLook::Line, 0.f, 52.f, 19.f, TEXT("OtherText")), FMargin(0.f), HAlign_Fill);
			F::AddH(Panel, W.Size(Orders, 300.f, 0.f));
			F::AddCanvas(Root, W.Pane(nullptr, Panel, FMargin(20.f, 34.f, 48.f, 30.f)), Foot, FVector2D(0.f, 1.f), FMargin(100.f, -72.f, 100.f, 218.f), false);
			F::AddCanvas(Root, W.Say(TEXT("RefusalText"), FText::GetEmpty(), 19.f, S.Ember, Weight::Regular, ETextJustify::Left, 1300.f), LeftBottom, FVector2D(0.f, 1.f), FMargin(104.f, -306.f, 0.f, 0.f), true);

			// ---- Lost: the planet goes on living
			auto* Free = W.Make<UHorizontalBox>();
			F::AddH(Free, W.Sign(nullptr, TEXT("Back"), 24.f, S.Ivory), FMargin(0, 0, 12, 0));
			F::AddH(Free, W.Say(nullptr, LOCTEXT("GoOnFreely", "Go on freely"), 20.f, S.Ivory));
			F::AddCanvas(Root, W.Size(W.Press(TEXT("FreeButton"), Free, EEvoButtonLook::Quiet, FMargin(12.f, 0.f)), 0.f, 48.f, TEXT("FreePart")), LeftTop, FVector2D(0.f, 0.f), FMargin(88.f, 56.f, 0.f, 0.f), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Watching, and keeping a picture of it (board "Photo")
	{
		FEvoGlass W(PagePath(TEXT("WBP_Observe")), UEvoObserveWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			UCanvasPanel* All = W.Make<UCanvasPanel>(TEXT("Controls"));
			F::AddCanvas(All, W.Bar(TEXT("Shade"), 10.f, 420.f, FLinearColor::White), FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 420.f), false);

			// ---- What the postcard will say, at the foot of the frame
			auto* Said = W.Make<UVerticalBox>(TEXT("Caption"));
			F::AddV(Said, Shrinks(W, nullptr, W.Say(TEXT("TitleText"), FText::GetEmpty(), 62.f, S.Ivory)), FMargin(0.f), HAlign_Left);
			F::AddV(Said, Shrinks(W, nullptr, W.Say(TEXT("LineText"), FText::GetEmpty(), 22.f, S.Ivory)), FMargin(0, 6, 0, 0), HAlign_Left);
			F::AddCanvas(All, Said, LeftTop, FVector2D(0.f, 1.f), FMargin(120.f, 830.f, 900.f, 130.f), false);

			// ---- The shape
			auto* Shapes = W.Make<UHorizontalBox>(TEXT("FramePart"));
			auto Shape = [&](const TCHAR* Name, const FText& Label)
			{
				UOverlay* Whole = W.Make<UOverlay>();
				FEvoGlass::Put(Whole, W.Size(W.Press(*(FString(Name) + TEXT("Button")), W.Say(*(FString(Name) + TEXT("Text")), Label, 21.f, S.Quiet), EEvoButtonLook::Quiet, FMargin(20.f, 0.f)), 0.f, 48.f), HAlign_Fill, VAlign_Fill);
				FEvoGlass::Put(Whole, W.Bar(*(FString(Name) + TEXT("Mark")), 24.f, 2.f, S.Ivory), HAlign_Fill, VAlign_Bottom, FMargin(0.f));
				F::AddH(Shapes, Whole);
			};
			Shape(TEXT("Free"), LOCTEXT("FrameFree", "Free"));
			Shape(TEXT("Wide"), FText::AsCultureInvariant(TEXT("16:9")));
			Shape(TEXT("Square"), LOCTEXT("FrameSquare", "Square"));
			F::AddCanvas(All, Shapes, LeftBottom, FVector2D(0.f, 0.5f), FMargin(126.f, -98.f, 0.f, 0.f), true);

			// ---- The shutter
			auto* Shutter = W.Make<UOverlay>();
			UBorder* Ring = W.Make<UBorder>();
			Ring->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 46.f, S.Ivory, 2.f));
			FEvoGlass::Stretch(Shutter->AddChildToOverlay(Ring));
			UBorder* Disc = W.Make<UBorder>();
			Disc->SetBrush(UEvoUIStyle::MakeBox(S.Ivory, 37.f));
			FEvoGlass::Put(Shutter, W.Size(Disc, 74.f, 74.f), HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Shutter, W.Sign(nullptr, TEXT("Camera"), 34.f, S.Night), HAlign_Center, VAlign_Center);
			F::AddCanvas(All, W.Size(W.Press(TEXT("ShootButton"), W.Size(Shutter, 92.f, 92.f), EEvoButtonLook::Quiet), 92.f, 92.f), FAnchors(0.5f, 1.f), FVector2D(0.5f, 0.5f), FMargin(0.f, -98.f, 0.f, 0.f), true);

			// ---- The hour of the light, and time
			auto* Light = W.Make<UHorizontalBox>(TEXT("LightPart"));
			auto* Hours = W.Make<UVerticalBox>();
			auto* Words = W.Make<UHorizontalBox>();
			F::AddH(Words, W.Say(nullptr, LOCTEXT("Light", "Light"), 18.f, S.Ivory, Weight::Medium), FMargin(0.f), true);
			F::AddH(Words, W.Say(TEXT("LightText"), FText::GetEmpty(), 18.f, S.Quiet));
			F::AddV(Hours, Words);
			F::AddV(Hours, W.Size(W.Line(TEXT("LightTrack"), 0.5f, true), 240.f, 28.f), FMargin(0, 2, 0, 0));
			F::AddH(Light, W.Size(Hours, 240.f, 0.f), FMargin(0, 0, 26, 0), false, VAlign_Center);
			F::AddH(Light, W.Size(W.Press(TEXT("TimeButton"), W.Sign(TEXT("TimeSign"), TEXT("Pause"), 30.f, S.Ivory), EEvoButtonLook::Quiet), 48.f, 48.f), FMargin(0.f), false, VAlign_Center);
			F::AddCanvas(All, Light, RightBottom, FVector2D(1.f, 0.5f), FMargin(-118.f, -98.f, 0.f, 0.f), true);

			// ---- What became of the last one: one line above every frame
			auto* Kept = W.Make<UHorizontalBox>();
			F::AddH(Kept, W.Bar(TEXT("KeptPicture"), 100.f, 56.f, FLinearColor::White), FMargin(0, 0, 18, 0), false, VAlign_Center);
			F::AddH(Kept, W.Say(TEXT("KeptText"), FText::GetEmpty(), 18.f, S.Ivory, Weight::Medium, ETextJustify::Left, 480.f), FMargin(0, 0, 18, 0), false, VAlign_Center);
			F::AddH(Kept, W.PressText(TEXT("AlbumButton"), LOCTEXT("MyPhotographs", "My photographs"), EEvoButtonLook::Line, 0.f, 40.f, 17.f), FMargin(0.f), false, VAlign_Center);
			F::AddCanvas(All, W.Pane(TEXT("KeptPart"), Kept, FMargin(10.f, 8.f)), FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FMargin(0.f, 14.f, 0.f, 0.f), true);

			// ---- One gesture to come back
			auto* Back = W.Make<UHorizontalBox>();
			F::AddH(Back, W.Say(nullptr, LOCTEXT("BackToGame", "Back to the game"), 19.f, S.Ivory, Weight::Medium), FMargin(0, 0, 12, 0));
			F::AddH(Back, W.KeyCap(FText::GetEmpty(), nullptr, TEXT("LeaveKeyText")));
			F::AddCanvas(All, W.Pane(nullptr, W.Size(W.Press(TEXT("LeaveButton"), Back, EEvoButtonLook::Quiet, FMargin(20.f, 0.f)), 0.f, 46.f), FMargin(0.f)), RightTop, FVector2D(1.f, 0.f), FMargin(-40.f, 34.f, 0.f, 0.f), true);
			F::AddCanvas(Root, All, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Root, W.Bar(TEXT("Flash"), 10.f, 10.f, FLinearColor::White), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}
}

#undef LOCTEXT_NAMESPACE
