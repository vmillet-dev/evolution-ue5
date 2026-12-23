// Evolution — the great moments: a birth, a silent planet, the end of a challenge (boards of the page "5. Grands moments").

#include "EvoContentBuilder.h"
#include "EvoGlass.h"
#include "EvoPagePieces.h"
#include "UI/EvoBirthPageWidget.h"
#include "UI/EvoFigure.h"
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
}

#undef LOCTEXT_NAMESPACE
