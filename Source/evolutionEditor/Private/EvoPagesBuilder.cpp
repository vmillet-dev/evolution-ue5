// Evolution — Widget Blueprints of the full pages of the interface: sheets, book, menus, great moments (Docs/INTERFACE.md, section 12).

#include "EvoContentBuilder.h"
#include "EvoGlass.h"

#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/ScrollBox.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoTimeline.h"

#define LOCTEXT_NAMESPACE "EvoPages"

namespace
{
	FString PagePath(const TCHAR* Name) { return FString(TEXT("/Game/UI/Widgets/")) + Name; }
	FString Numbered(const TCHAR* Name, int32 Index) { return FString::Printf(TEXT("%s%d"), Name, Index); }

	const FAnchors Everywhere(0.f, 0.f, 1.f, 1.f), LeftTop(0.f, 0.f), RightTop(1.f, 0.f), CentreTop(0.5f, 0.f);

	/** The world out of focus and in the dark: a page stands on it, and nothing under it answers the mouse. */
	void Backdrop(FEvoGlass& W, UCanvasPanel* Page, float Dark = 0.62f, float Blurred = 9.f)
	{
		UBackgroundBlur* Blur = W.Make<UBackgroundBlur>();
		Blur->SetBlurStrength(Blurred);
		FEvoGlass::AddCanvas(Page, Blur, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
		UBorder* Shade = W.Make<UBorder>();
		Shade->SetBrush(UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Night, Dark), 0.f));
		Shade->SetVisibility(ESlateVisibility::Visible);
		FEvoGlass::AddCanvas(Page, Shade, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
	}

	/** Button that knows who it stands for, around any content. */
	UEvoIdButton* PressId(FEvoGlass& W, const TCHAR* Name, UWidget* Content, EEvoButtonLook Look = EEvoButtonLook::Quiet, const FMargin& Padding = FMargin(0.f))
	{
		UEvoIdButton* Out = W.Make<UEvoIdButton>(Name);
		Out->SetStyle(W.S.MakeButton(Look, Padding));
		EvoBuilder::SetValue(Out, TEXT("IsFocusable"), false);
		if (UButtonSlot* Inside = Content ? Cast<UButtonSlot>(Out->AddChild(Content)) : nullptr)
		{
			Inside->SetPadding(FMargin(0.f));
			Inside->SetHorizontalAlignment(HAlign_Center);
			Inside->SetVerticalAlignment(VAlign_Center);
		}
		return Out;
	}

	/** Words of a tab, underlined when it is the one open (TabButton<n>, TabText<n>, TabMark<n>). */
	UOverlay* PageTab(FEvoGlass& W, int32 Index, const FText& Label, float Height, float Pixels = 22.f, const TCHAR* Prefix = TEXT("Tab"))
	{
		UOverlay* Whole = W.Make<UOverlay>();
		UTextBlock* Text = W.Say(*Numbered(*(FString(Prefix) + TEXT("Text")), Index), Label, Pixels, W.S.Quiet);
		FEvoGlass::Put(Whole, W.Size(W.Press(*Numbered(*(FString(Prefix) + TEXT("Button")), Index), Text, EEvoButtonLook::Quiet, FMargin(18.f, 0.f)), 0.f, Height), HAlign_Fill, VAlign_Fill);
		UImage* Mark = W.Bar(*Numbered(*(FString(Prefix) + TEXT("Mark")), Index), 24.f, 3.f, W.S.Glacier);
		FEvoGlass::Put(Whole, Mark, HAlign_Fill, VAlign_Bottom, FMargin(18.f, 0.f));
		return Whole;
	}

	/** "Show the numbers": a box to tick. */
	UButton* NumbersBox(FEvoGlass& W, const FText& Label)
	{
		UOverlay* Box = W.Make<UOverlay>();
		UBorder* Frame = W.Make<UBorder>();
		Frame->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 3.f, UEvoUIStyle::WithAlpha(W.S.Ivory, 0.5f), 1.f));
		FEvoGlass::Stretch(Box->AddChildToOverlay(Frame));
		FEvoGlass::Put(Box, W.Sign(TEXT("NumbersMark"), TEXT("Check"), 18.f, W.S.Glacier), HAlign_Center, VAlign_Center);
		auto* Row = W.Make<UHorizontalBox>();
		FEvoGlass::AddH(Row, W.Size(Box, 21.f, 21.f), FMargin(0, 0, 12, 0));
		FEvoGlass::AddH(Row, W.Say(nullptr, Label, W.S.Body, W.S.Quiet));
		return W.Press(TEXT("NumbersButton"), Row, EEvoButtonLook::Quiet, FMargin(12.f, 6.f));
	}

	/** One line that shrinks when its room is too narrow, never cut. */
	USizeBox* Shrinks(FEvoGlass& W, const TCHAR* Name, UWidget* Content)
	{
		UScaleBox* Scale = W.Make<UScaleBox>();
		Scale->SetStretch(EStretch::ScaleToFit);
		Scale->SetStretchDirection(EStretchDirection::DownOnly);
		if (UScaleBoxSlot* Inside = Cast<UScaleBoxSlot>(Scale->AddChild(Content))) { Inside->SetHorizontalAlignment(HAlign_Left); Inside->SetVerticalAlignment(VAlign_Center); }
		USizeBox* Box = W.Make<USizeBox>(Name);
		Box->AddChild(Scale);
		return Box;
	}

	UCanvasPanelSlot* Centred(UCanvasPanel* Canvas, UWidget* Widget, float X, float Y)
	{
		return FEvoGlass::AddCanvas(Canvas, Widget, LeftTop, FVector2D(0.5f, 0.f), FMargin(X, Y, 0.f, 0.f), true);
	}
}

void FEvoContentBuilder::BuildPages()
{
	using F = FEvoWidgetFactory;
	using Weight = EEvoFontWeight;

	// ---------------------------------------------------------------- Sheet of an animal (boards "FicheAnimal", "FicheAnimalCorps", "FicheAnimalFamille", "FicheAnimalMilieu")
	{
		FEvoGlass W(PagePath(TEXT("WBP_AnimalPage")), UEvoAnimalPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			Backdrop(W, Root);

			// ---- The animal, on the left
			F::AddCanvas(Root, W.Figure(TEXT("Figure"), 864.f), LeftTop, FVector2D(0.5f, 0.f), FMargin(400.f, 92.f, 0.f, 0.f), true);
			auto* Names = W.Make<UVerticalBox>();
			F::AddV(Names, Shrinks(W, nullptr, W.Say(TEXT("NameText"), FText::GetEmpty(), 88.f, S.Ivory)), FMargin(0.f), HAlign_Left);
			UTextBlock* Kind = W.Say(TEXT("KindText"), FText::GetEmpty(), S.Heading, S.Ivory);
			Kind->SetAutoWrapText(true);
			F::AddV(Names, Kind, FMargin(0, -6, 0, 0));
			UTextBlock* Rank = W.Say(TEXT("RankText"), FText::GetEmpty(), S.Body, S.Quiet);
			Rank->SetAutoWrapText(true);
			F::AddV(Names, Rank, FMargin(0, 4, 0, 0));
			auto* Orders = W.Make<UHorizontalBox>();
			F::AddH(Orders, W.PressText(TEXT("FollowButton"), LOCTEXT("Follow", "Follow"), EEvoButtonLook::Solid, 0.f, 48.f, 0.f, TEXT("FollowText")), FMargin(0, 0, 12, 0));
			F::AddH(Orders, W.PressText(TEXT("SpeciesButton"), LOCTEXT("ItsSpecies", "Its species"), EEvoButtonLook::Line));
			F::AddV(Names, Orders, FMargin(0, 24, 0, 0), HAlign_Left);
			USizeBox* Column = W.Make<USizeBox>(TEXT("LeftColumn"));
			Column->SetWidthOverride(680.f);
			Column->AddChild(Names);
			F::AddCanvas(Root, Column, LeftTop, FVector2D(0.f, 0.f), FMargin(80.f, 736.f, 0.f, 0.f), true);

			// ---- What is said of it, on the right
			constexpr float Wide = 1060.f, High = 836.f, Edge = 44.f, Inside = Wide - 2.f * Edge;
			auto* Sheet = W.Make<UVerticalBox>();
			auto* Head = W.Make<UHorizontalBox>();
			const FText Titles[] = { LOCTEXT("TabLife", "Its life"), LOCTEXT("TabBody", "Its body"), LOCTEXT("TabFamily", "Its family"), LOCTEXT("TabPlace", "Its places") };
			for (int32 I = 0; I < 4; ++I) { F::AddH(Head, PageTab(W, I, Titles[I], 76.f)); }
			F::AddH(Head, W.Make<USizeBox>(), FMargin(0.f), true);
			F::AddH(Head, W.PressSign(TEXT("CloseButton"), TEXT("Close"), 28.f, EEvoButtonLook::Quiet, 52.f));
			F::AddV(Sheet, W.Size(Head, 0.f, 76.f), FMargin(Edge - 18.f, 0.f, 20.f, 0.f));
			F::AddV(Sheet, W.Bar(nullptr, Wide, 1.f, S.Line));
			UOverlay* Tabs = W.Make<UOverlay>();
			F::AddV(Sheet, W.Size(Tabs, Wide, High));
			F::AddV(Sheet, W.Bar(nullptr, Wide, 1.f, S.Line));
			auto* Foot = W.Make<UHorizontalBox>();
			F::AddH(Foot, W.Make<USizeBox>(), FMargin(0.f), true);
			F::AddH(Foot, NumbersBox(W, LOCTEXT("ShowNumbers", "Show the numbers")));
			F::AddV(Sheet, W.Size(Foot, 0.f, 64.f), FMargin(Edge, 0.f, Edge - 12.f, 0.f));
			F::AddCanvas(Root, W.Pane(TEXT("SheetPane"), Sheet, FMargin(0.f)), RightTop, FVector2D(1.f, 0.f), FMargin(-60.f, 52.f, Wide, 978.f), false);

			auto Page = [&](int32 Index) { UCanvasPanel* Canvas = W.Make<UCanvasPanel>(*Numbered(TEXT("Tab"), Index)); FEvoGlass::Stretch(Tabs->AddChildToOverlay(Canvas)); return Canvas; };
			auto Title = [&](UCanvasPanel* On, float Y, const FText& Text, const TCHAR* Name = nullptr) { FEvoGlass::At(On, W.Say(Name, Text, 24.f, S.Ivory, Weight::SemiBold), Edge, Y); };
			auto Rule = [&](UCanvasPanel* On, float Y) { FEvoGlass::At(On, W.Bar(nullptr, Inside, 1.f, S.Line), Edge, Y, Inside, 1.f); };
			// On the right of a title.
			auto Aside = [&](UCanvasPanel* On, float Y, const TCHAR* Name, const FText& Text) { FEvoGlass::At(On, W.Size(W.Say(Name, Text, S.Label, S.Quiet, Weight::Regular, ETextJustify::Right), 560.f, 0.f), Wide - Edge - 560.f, Y); };

			// ---- Its life
			{
				UCanvasPanel* Life = Page(0);
				auto* Said = W.Make<UVerticalBox>();
				F::AddV(Said, W.Say(TEXT("WantText"), FText::GetEmpty(), 36.f, S.Ivory, Weight::Regular, ETextJustify::Left, Inside));
				F::AddV(Said, W.Say(TEXT("WhyText"), FText::GetEmpty(), 20.f, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 6, 0, 0));
				FEvoGlass::At(Life, Said, Edge, 32.f);
				UCanvasPanel* Needs = W.Make<UCanvasPanel>(TEXT("NeedPart"));
				for (int32 I = 0; I < 3; ++I)
				{
					constexpr float Gauge = 296.f;
					const float X = I * (Gauge + 42.f);
					auto* Row = W.Make<UHorizontalBox>();
					F::AddH(Row, W.Say(*Numbered(TEXT("Need"), I), FText::GetEmpty(), 20.f, S.Ivory), FMargin(0.f), true);
					F::AddH(Row, W.Say(*Numbered(TEXT("NeedWord"), I), FText::GetEmpty(), S.Label, S.Quiet));
					FEvoGlass::At(Needs, W.Size(Row, Gauge, 0.f), X, 0.f);
					UEvoTrack* Track = W.Line(*Numbered(TEXT("NeedGauge"), I), 0.5f);
					Track->Thickness = 4.f;
					FEvoGlass::At(Needs, Track, X, 32.f, Gauge, 8.f);
				}
				auto* Fine = W.Make<UHorizontalBox>();
				auto* FineTitle = W.Make<UHorizontalBox>(TEXT("FineTitle"));
				F::AddH(FineTitle, W.Sign(nullptr, TEXT("Check"), 20.f, S.Glacier), FMargin(0, 0, 10, 0));
				F::AddH(FineTitle, W.Say(nullptr, LOCTEXT("FineTitle", "All the rest is fine"), S.Label, S.Glacier), FMargin(0, 0, 22, 0));
				F::AddH(Fine, FineTitle);
				F::AddH(Fine, W.Say(TEXT("FineText"), FText::GetEmpty(), S.Label, S.Quiet));
				FEvoGlass::At(Needs, Fine, 0.f, 66.f);
				FEvoGlass::At(Life, Needs, Edge, 176.f, Inside, 122.f);
				FEvoGlass::At(Life, W.Say(TEXT("LifeNumbers"), FText::GetEmpty(), S.Label, S.Glacier, Weight::Regular, ETextJustify::Left, Inside), Edge, 300.f);
				Rule(Life, 346.f);
				Title(Life, 368.f, LOCTEXT("AroundIt", "Close to it now"));
				FEvoGlass::At(Life, W.Say(TEXT("NearNone"), LOCTEXT("NearNone", "None of its relatives is nearby."), 20.f, S.Quiet), Edge, 418.f);
				auto* Near = W.Make<UHorizontalBox>(TEXT("NearPart"));
				for (int32 I = 0; I < 5; ++I)
				{
					auto* One = W.Make<UHorizontalBox>(*Numbered(TEXT("NearBox"), I));
					F::AddH(One, W.Size(PressId(W, *Numbered(TEXT("Near"), I), W.Portrait(*Numbered(TEXT("NearPortrait"), I), 78.f)), 82.f, 82.f), FMargin(0, 0, 12, 0));
					auto* Words = W.Make<UVerticalBox>();
					F::AddV(Words, W.Say(*Numbered(TEXT("NearName"), I), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium));
					F::AddV(Words, W.Say(*Numbered(TEXT("NearRole"), I), FText::GetEmpty(), S.Caption, S.Quiet), FMargin(0, 1, 0, 0));
					F::AddH(One, Words);
					F::AddH(Near, One, FMargin(0, 0, 26, 0));
				}
				FEvoGlass::At(Life, Near, Edge, 416.f);
				Rule(Life, 548.f);
				Title(Life, 572.f, LOCTEXT("SoFar", "Its life so far"));
				UCanvasPanel* Along = W.Make<UCanvasPanel>();
				FEvoGlass::At(Along, W.Make<UEvoTimeline>(TEXT("LifeLine")), 0.f, 0.f, Inside, 160.f);
				Centred(Along, W.Portrait(TEXT("TodayDisc"), 56.f), 100.f, 30.f)->SetAlignment(FVector2D(0.5f, 0.5f));
				FEvoGlass::At(Life, Along, Edge, 640.f, Inside, 170.f);
			}

			// ---- Its body
			{
				UCanvasPanel* Body = Page(1);
				UCanvasPanel* Words = W.Make<UCanvasPanel>(TEXT("BodyPart"));
				FEvoGlass::At(Body, Words, 0.f, 0.f, Wide, High);
				Title(Words, 34.f, FText::GetEmpty(), TEXT("CompareTitle"));
				auto* Mean = W.Make<UHorizontalBox>();
				F::AddH(Mean, W.Bar(nullptr, 2.f, 20.f, S.Glacier), FMargin(0, 0, 10, 0));
				F::AddH(Mean, W.Say(nullptr, LOCTEXT("MeanOf", "the mean of its species"), S.Label, S.Quiet));
				F::AddCanvas(Words, Mean, RightTop, FVector2D(1.f, 0.f), FMargin(-Edge, 38.f, 0.f, 0.f), true);
				for (int32 I = 0; I < 5; ++I)
				{
					const float Y = 112.f + 52.f * I;
					FEvoGlass::At(Words, W.Say(*Numbered(TEXT("Skill"), I), FText::GetEmpty(), 20.f, S.Ivory), Edge, Y);
					UEvoTrack* Track = W.Line(*Numbered(TEXT("SkillTrack"), I), 0.5f);
					Track->Thickness = 4.f;
					Track->MarkColour = S.Glacier;
					FEvoGlass::At(Words, Track, 232.f, Y + 1.f, 540.f, 26.f);
					FEvoGlass::At(Words, W.Say(*Numbered(TEXT("SkillWord"), I), FText::GetEmpty(), S.Label, S.Quiet), 800.f, Y + 1.f);
				}
				Rule(Words, 398.f);
				Title(Words, 422.f, LOCTEXT("NothingFree", "Nothing is free"));
				Aside(Words, 426.f, nullptr, LOCTEXT("SinceFirst", "since the first of its lineage"));
				FEvoGlass::At(Words, W.Say(TEXT("AssetNone"), LOCTEXT("AssetNone", "Nothing sets it apart from the first of its lineage yet."), 20.f, S.Quiet), Edge, 478.f);
				for (int32 I = 0; I < 3; ++I)
				{
					auto* One = W.Make<UVerticalBox>(*Numbered(TEXT("Asset"), I));
					F::AddV(One, W.Say(*Numbered(TEXT("AssetName"), I), FText::GetEmpty(), 21.f, S.Ivory, Weight::Medium, ETextJustify::Left, 300.f), FMargin(0, 0, 0, 8));
					auto Half = [&](const TCHAR* Sign, const TCHAR* Name, const FLinearColor& Colour, const FLinearColor& Tone)
					{
						auto* Row = W.Make<UHorizontalBox>();
						F::AddH(Row, W.Size(W.Say(nullptr, FText::AsCultureInvariant(Sign), 24.f, Tone), 26.f, 0.f), FMargin(0.f), false, VAlign_Top);
						F::AddH(Row, W.Say(*Numbered(Name, I), FText::GetEmpty(), S.Body, Colour, Weight::Regular, ETextJustify::Left, 268.f), FMargin(0, 3, 0, 0));
						F::AddV(One, Row, FMargin(0, 0, 0, 2));
					};
					Half(TEXT("+"), TEXT("AssetGain"), S.Ivory, S.Glacier);
					Half(TEXT("\u2212"), TEXT("AssetPrice"), S.Ember, S.Ember);
					FEvoGlass::At(Words, One, Edge + 334.f * I, 474.f);
				}
				Rule(Words, 640.f);
				Title(Words, 664.f, LOCTEXT("FromWhom", "Whom it takes after"));
				Aside(Words, 668.f, TEXT("OriginCount"), FText::GetEmpty());
				FEvoGlass::At(Words, W.Say(TEXT("OriginNone"), FText::GetEmpty(), 20.f, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), Edge, 718.f);
				auto* Bars = W.Make<UHorizontalBox>(TEXT("OriginBars"));
				auto* OriginWords = W.Make<UHorizontalBox>(TEXT("OriginWords"));
				const FLinearColor Tones[] = { S.Ivory, UEvoUIStyle::WithAlpha(S.Ivory, 0.55f), S.Glacier };
				for (int32 I = 0; I < 3; ++I)
				{
					auto* One = W.Make<UVerticalBox>(*Numbered(TEXT("OriginBar"), I));
					F::AddV(One, W.Bar(nullptr, 2.f, 10.f, Tones[I]));
					F::AddH(Bars, One, FMargin(0, 0, I < 2 ? 4 : 0, 0), true, VAlign_Top);
					// Each part said beside its own colour: a part of one gene has no room for words.
					auto* Said = W.Make<UHorizontalBox>(*Numbered(TEXT("OriginSaid"), I));
					F::AddH(Said, W.Bar(nullptr, 10.f, 10.f, Tones[I]), FMargin(0, 1, 11, 0));
					F::AddH(Said, W.Say(*Numbered(TEXT("OriginText"), I), FText::GetEmpty(), S.Body, S.Ivory));
					F::AddH(OriginWords, Said, FMargin(0, 0, 40, 0));
				}
				FEvoGlass::At(Words, Bars, Edge, 722.f, Inside, 10.f);
				FEvoGlass::At(Words, OriginWords, Edge, 746.f);

				auto* Numbers = W.Make<UVerticalBox>(TEXT("GenePart"));
				F::AddV(Numbers, W.Say(TEXT("BodyNumbers"), FText::GetEmpty(), S.Label, S.Glacier, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 0, 0, 18));
				const float Columns[] = { 330.f, 330.f, 140.f, 150.f };
				const FText Heads[] = { LOCTEXT("ColumnGene", "Gene"), LOCTEXT("ColumnOwn", "This animal"), LOCTEXT("ColumnMean", "Its species"), LOCTEXT("ColumnFrom", "From") };
				const TCHAR* Lists[] = { TEXT("GeneNames"), TEXT("GeneValues"), TEXT("GeneMeans"), TEXT("GeneFrom") };
				auto* Top = W.Make<UHorizontalBox>();
				auto* All = W.Make<UHorizontalBox>();
				for (int32 I = 0; I < 4; ++I)
				{
					F::AddH(Top, W.Size(W.Say(nullptr, Heads[I], S.Label, S.Quiet), Columns[I], 0.f));
					UTextBlock* List = W.Say(Lists[I], FText::GetEmpty(), S.Label, I == 0 ? S.Ivory : I == 1 ? S.Ivory : S.Quiet);
					List->SetLineHeightPercentage(1.12f);
					F::AddH(All, W.Size(List, Columns[I], 0.f), FMargin(0.f), false, VAlign_Top);
				}
				F::AddV(Numbers, Top, FMargin(0, 0, 0, 8));
				F::AddV(Numbers, W.Bar(nullptr, Inside, 1.f, S.Line), FMargin(0, 0, 0, 10));
				UScrollBox* Scroll = W.Make<UScrollBox>(TEXT("GeneScroll"));
				Scroll->AddChild(All);
				F::AddV(Numbers, Scroll, FMargin(0.f), HAlign_Fill, true);
				F::AddV(Numbers, W.Say(nullptr, LOCTEXT("SmallVariations", "Most genes also vary a little at each birth: only clear changes are called its own."), S.Caption, S.Quiet), FMargin(0, 10, 0, 0));
				FEvoGlass::At(Body, Numbers, Edge, 32.f, Inside, High - 48.f);
			}

			// ---- Its family
			{
				UCanvasPanel* Family = Page(2);
				UEvoAimWidget* Links = W.Make<UEvoAimWidget>(TEXT("FamilyLinks"));
				Links->SetVisibility(ESlateVisibility::HitTestInvisible);
				FEvoGlass::At(Family, Links, 0.f, 0.f, Wide, High);
				Title(Family, 34.f, LOCTEXT("ThreeGenerations", "Three generations"));
				FEvoGlass::At(Family, W.Say(TEXT("FamilyText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, 640.f), Edge, 68.f);
				Aside(Family, 38.f, nullptr, LOCTEXT("ClickRelative", "A click opens the other sheet"));
				UWidget* Others = W.PressText(TEXT("OthersButton"), FText::GetEmpty(), EEvoButtonLook::Line, 0.f, 36.f, 0.f, TEXT("OthersText"));
				FEvoGlass::AddCanvas(Family, Others, LeftTop, FVector2D(1.f, 0.f), FMargin(Wide - Edge, 68.f, 0.f, 0.f), true);
				struct FPlace { float X, Y, Diameter; };
				const FPlace Places[] = { { 215.f, 118.f, 70.f }, { 405.f, 118.f, 70.f }, { 655.f, 118.f, 70.f }, { 845.f, 118.f, 70.f }, { 310.f, 292.f, 70.f }, { 750.f, 292.f, 70.f },
					{ 120.f, 478.f, 66.f }, { 292.f, 478.f, 66.f }, { 768.f, 478.f, 66.f }, { 940.f, 478.f, 66.f }, { 530.f, 462.f, 98.f },
					{ 190.f, 692.f, 62.f }, { 360.f, 692.f, 62.f }, { 530.f, 692.f, 62.f }, { 700.f, 692.f, 62.f }, { 870.f, 692.f, 62.f } };
				for (int32 I = 0; I < UE_ARRAY_COUNT(Places); ++I)
				{
					const float D = Places[I].Diameter;
					auto* One = W.Make<UVerticalBox>(*Numbered(TEXT("KinBox"), I));
					F::AddV(One, W.Size(PressId(W, *Numbered(TEXT("Kin"), I), W.Portrait(*Numbered(TEXT("KinPortrait"), I), D)), D, D), FMargin(0, 0, 0, 7), HAlign_Center);
					F::AddV(One, W.Say(*Numbered(TEXT("KinName"), I), FText::GetEmpty(), I == 10 ? 24.f : 20.f, S.Ivory, Weight::Medium, ETextJustify::Center), FMargin(0.f), HAlign_Center);
					F::AddV(One, W.Say(*Numbered(TEXT("KinRole"), I), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Center, 168.f), FMargin(0, 1, 0, 0), HAlign_Center);
					Centred(Family, One, Places[I].X, Places[I].Y);
				}
			}

			// ---- The places that suit it
			{
				UCanvasPanel* Whole = Page(3);
				UCanvasPanel* Places = W.Make<UCanvasPanel>(TEXT("PlacePart"));
				FEvoGlass::At(Whole, Places, 0.f, 0.f, Wide, High);
				Title(Places, 34.f, LOCTEXT("WhereWell", "Where it feels well"));
				Aside(Places, 38.f, nullptr, LOCTEXT("PortraitMarks", "Its portrait marks where it is"));
				for (int32 I = 0; I < 3; ++I)
				{
					UCanvasPanel* Row = W.Make<UCanvasPanel>(*Numbered(TEXT("FactorRow"), I));
					FEvoGlass::At(Row, W.Say(*Numbered(TEXT("Factor"), I), FText::GetEmpty(), 20.f, S.Ivory), Edge, 6.f);
					FEvoGlass::At(Row, W.Say(*Numbered(TEXT("FactorWord"), I), FText::GetEmpty(), S.Caption, S.Quiet), Edge, 34.f);
					UEvoTrack* Track = W.Line(*Numbered(TEXT("FactorTrack"), I), 0.6f);
					Track->Thickness = 7.f;
					Track->bScaleInRange = true;
					FEvoGlass::At(Row, Track, 330.f, 17.f, 560.f, 30.f);
					Centred(Row, W.Portrait(*Numbered(TEXT("FactorDisc"), I), 46.f), 500.f, 9.f);
					FEvoGlass::At(Row, W.Size(W.Say(*Numbered(TEXT("FactorValue"), I), FText::GetEmpty(), 22.f, S.Ivory, Weight::Medium, ETextJustify::Right), 120.f, 0.f), Wide - Edge - 120.f, 17.f);
					FEvoGlass::At(Places, Row, 0.f, 104.f + 88.f * I, Wide, 66.f);
				}
				Rule(Places, 392.f);
				Title(Places, 416.f, LOCTEXT("WhereLive", "Where it could live"));
				Aside(Places, 420.f, TEXT("LandHelp"), FText::GetEmpty());
				for (int32 I = 0; I < 6; ++I)
				{
					auto* One = W.Make<UVerticalBox>(*Numbered(TEXT("Land"), I));
					F::AddV(One, W.Say(*Numbered(TEXT("LandName"), I), FText::GetEmpty(), 20.f, S.Ivory), FMargin(0, 0, 0, 9));
					UEvoTrack* Track = W.Line(*Numbered(TEXT("LandGauge"), I), 0.5f);
					Track->Thickness = 4.f;
					F::AddV(One, W.Size(Track, 138.f, 6.f), FMargin(0, 0, 0, 9), HAlign_Left);
					F::AddV(One, W.Say(*Numbered(TEXT("LandWord"), I), FText::GetEmpty(), S.Label, S.Quiet));
					FEvoGlass::At(Places, One, Edge + 166.6f * I, 470.f);
				}
				Rule(Places, 614.f);
				Title(Places, 638.f, LOCTEXT("WhatFeeds", "What feeds it"));
				FEvoGlass::At(Places, W.Say(TEXT("FoodNone"), LOCTEXT("FoodNone", "None of the foods of the land: it hunts."), 20.f, S.Quiet), Edge, 692.f);
				FEvoGlass::At(Places, W.Say(TEXT("FoodMore"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), Edge, 772.f);
				for (int32 I = 0; I < 3; ++I)
				{
					auto* One = W.Make<UHorizontalBox>(*Numbered(TEXT("Food"), I));
					F::AddH(One, W.Sign(*Numbered(TEXT("FoodSign"), I), TEXT("Grass"), 38.f, S.Ivory), FMargin(0, 0, 16, 0));
					auto* Words = W.Make<UVerticalBox>();
					F::AddV(Words, W.Say(*Numbered(TEXT("FoodName"), I), FText::GetEmpty(), 21.f, S.Ivory, Weight::Medium));
					F::AddV(Words, W.Say(*Numbered(TEXT("FoodWord"), I), FText::GetEmpty(), S.Label, S.Quiet), FMargin(0, 2, 0, 0));
					F::AddH(One, Words);
					FEvoGlass::At(Places, One, Edge + 334.f * I, 694.f);
				}
			}
			UTextBlock* Lost = W.Say(TEXT("LostText"), LOCTEXT("LostBody", "Its body is no longer known: only remarkable animals keep theirs in the records."), 22.f, S.Quiet, Weight::Regular, ETextJustify::Left, Inside);
			FEvoGlass::Put(Tabs, Lost, HAlign_Left, VAlign_Top, FMargin(Edge, 40.f, Edge, 0.f));
			W.SetRoot(Root);
			W.Finish();
		}
	}
}

#undef LOCTEXT_NAMESPACE
