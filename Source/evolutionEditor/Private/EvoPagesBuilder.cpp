// Evolution — Widget Blueprints of the full pages of the interface: sheets, book, menus, great moments (Docs/INTERFACE.md, section 12).

#include "EvoContentBuilder.h"
#include "EvoGlass.h"

#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/WrapBox.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoComparisonPageWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoLineagePageWidget.h"
#include "UI/EvoSpeciesPageWidget.h"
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
	USizeBox* Shrinks(FEvoGlass& W, const TCHAR* Name, UWidget* Content, float Most = 0.f)
	{
		UScaleBox* Scale = W.Make<UScaleBox>();
		Scale->SetStretch(EStretch::ScaleToFit);
		Scale->SetStretchDirection(EStretchDirection::DownOnly);
		if (UScaleBoxSlot* Inside = Cast<UScaleBoxSlot>(Scale->AddChild(Content))) { Inside->SetHorizontalAlignment(HAlign_Left); Inside->SetVerticalAlignment(VAlign_Center); }
		USizeBox* Box = W.Make<USizeBox>(Name);
		if (Most > 0.f) { Box->SetMaxDesiredWidth(Most); }
		Box->AddChild(Scale);
		return Box;
	}

	/** Where the player types: dark, with a line under it while it listens. */
	UEditableTextBox* Field(FEvoGlass& W, const TCHAR* Name, float Pixels)
	{
		UEditableTextBox* Out = W.Make<UEditableTextBox>(Name);
		FEditableTextBoxStyle Style = Out->GetWidgetStyle();
		Style.BackgroundImageNormal = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Night, 0.6f), W.S.ButtonRadius, W.S.Line, 1.f);
		Style.BackgroundImageHovered = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Night, 0.7f), W.S.ButtonRadius, UEvoUIStyle::WithAlpha(W.S.Ivory, 0.4f), 1.f);
		Style.BackgroundImageFocused = UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(W.S.Night, 0.8f), W.S.ButtonRadius, W.S.Glacier, 1.f);
		Style.BackgroundImageReadOnly = Style.BackgroundImageNormal;
		Style.TextStyle.SetFont(W.S.MakeFont(Pixels));
		Style.TextStyle.SetColorAndOpacity(FSlateColor(W.S.Ivory));
		Style.ForegroundColor = Style.FocusedForegroundColor = FSlateColor(W.S.Ivory);
		Style.Padding = FMargin(14.f, 2.f);
		Out->SetWidgetStyle(Style);
		EvoBuilder::SetValue(Out, TEXT("SelectAllTextWhenFocused"), true);
		EvoBuilder::SetValue(Out, TEXT("ClearKeyboardFocusOnCommit"), true);
		return Out;
	}

	/** One step back, at the top left of a page: an arrow and where it leads (BackButton, BackText). */
	void BackWay(FEvoGlass& W, UCanvasPanel* Page)
	{
		auto* Row = W.Make<UHorizontalBox>();
		FEvoGlass::AddH(Row, W.Sign(nullptr, TEXT("Back"), 24.f, W.S.Ivory), FMargin(0, 0, 12, 0));
		FEvoGlass::AddH(Row, W.Say(TEXT("BackText"), LOCTEXT("ThePlanet", "The planet"), 20.f, W.S.Ivory));
		FEvoGlass::AddCanvas(Page, W.Size(W.Press(TEXT("BackButton"), Row, EEvoButtonLook::Quiet, FMargin(12.f, 0.f)), 0.f, 48.f), LeftTop, FVector2D(0.f, 0.f), FMargin(44.f, 44.f, 0.f, 0.f), true);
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

	// ---------------------------------------------------------------- Page of a species (board "FicheEspece")
	{
		FEvoGlass W(PagePath(TEXT("WBP_SpeciesPage")), UEvoSpeciesPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			Backdrop(W, Root, 0.5f, 7.f);

			// ---- On the left: who they are
			F::AddCanvas(Root, W.Figure(TEXT("Figure"), 930.f), LeftTop, FVector2D(0.5f, 0.f), FMargin(465.f, 240.f, 0.f, 0.f), true);
			BackWay(W, Root);
			auto* Names = W.Make<UVerticalBox>();
			auto* NameRow = W.Make<UHorizontalBox>(TEXT("NameRow"));
			F::AddH(NameRow, Shrinks(W, TEXT("NameFrame"), W.Say(TEXT("NameText"), FText::GetEmpty(), 104.f, S.Ivory)), FMargin(0, 0, 14, 0));
			F::AddH(NameRow, W.PressSign(TEXT("RenameButton"), TEXT("Edit"), 27.f, EEvoButtonLook::Quiet, 48.f), FMargin(0, 14, 0, 0));
			F::AddV(Names, W.Size(NameRow, 0.f, 150.f), FMargin(0, 0, 0, -8), HAlign_Left);
			UEditableTextBox* NameBox = Field(W, TEXT("NameBox"), 72.f);
			F::AddV(Names, W.Size(NameBox, 640.f, 0.f), FMargin(0, 8, 0, 14), HAlign_Left);
			UTextBlock* From = W.Say(TEXT("OriginText"), FText::GetEmpty(), 23.f, S.Ivory);
			From->SetAutoWrapText(true);
			F::AddV(Names, From);
			UTextBlock* Titles = W.Say(TEXT("TitleText"), FText::GetEmpty(), S.Body, S.Glacier);
			Titles->SetAutoWrapText(true);
			F::AddV(Names, Titles, FMargin(0, 6, 0, 0));
			USizeBox* Column = W.Make<USizeBox>(TEXT("LeftColumn"));
			Column->SetWidthOverride(840.f);
			Column->AddChild(Names);
			F::AddCanvas(Root, Column, LeftTop, FVector2D(0.f, 0.f), FMargin(76.f, 90.f, 0.f, 0.f), true);
			auto* Orders = W.Make<UWrapBox>();
			Orders->SetInnerSlotPadding(FVector2D(12.f, 12.f));
			Orders->AddChildToWrapBox(W.PressText(TEXT("FindButton"), LOCTEXT("FindThem", "Find them"), EEvoButtonLook::Solid, 0.f, 54.f, 20.f));
			Orders->AddChildToWrapBox(W.PressText(TEXT("LineageButton"), LOCTEXT("TheirLineage", "Their lineage"), EEvoButtonLook::Line, 0.f, 54.f, 20.f));
			Orders->AddChildToWrapBox(W.PressText(TEXT("CompareButton"), LOCTEXT("Compare", "Compare"), EEvoButtonLook::Line, 0.f, 54.f, 20.f));
			USizeBox* OrderColumn = W.Make<USizeBox>(TEXT("OrderColumn"));
			OrderColumn->SetWidthOverride(840.f);
			OrderColumn->AddChild(Orders);
			F::AddCanvas(Root, OrderColumn, FAnchors(0.f, 1.f), FVector2D(0.f, 1.f), FMargin(76.f, -72.f, 0.f, 0.f), true);

			// ---- On the right: how they are doing
			constexpr float Wide = 900.f, Edge = 38.f, Inside = Wide - 2.f * Edge, Body = 910.f;
			auto* Sheet = W.Make<UVerticalBox>();
			UCanvasPanel* Told = W.Make<UCanvasPanel>();
			F::AddV(Sheet, W.Size(Told, Wide, Body));
			F::AddV(Sheet, W.Bar(nullptr, Wide, 1.f, S.Line));
			auto* Foot = W.Make<UHorizontalBox>();
			F::AddH(Foot, W.PressText(TEXT("GeneButton"), FText::GetEmpty(), EEvoButtonLook::Quiet, 0.f, 40.f, 0.f, TEXT("GeneText")), FMargin(-14, 0, 0, 0));
			F::AddH(Foot, W.Make<USizeBox>(), FMargin(0.f), true);
			F::AddH(Foot, NumbersBox(W, LOCTEXT("ShowNumbers", "Show the numbers")));
			F::AddV(Sheet, W.Size(Foot, 0.f, 63.f), FMargin(Edge, 0.f, Edge - 12.f, 0.f));
			F::AddCanvas(Root, W.Pane(TEXT("SheetPane"), Sheet, FMargin(0.f)), RightTop, FVector2D(1.f, 0.f), FMargin(-56.f, 52.f, Wide, 974.f), false);

			auto* Count = W.Make<UHorizontalBox>();
			F::AddH(Count, W.Say(TEXT("AliveText"), FText::GetEmpty(), 64.f, S.Ivory, Weight::Medium), FMargin(0, 0, 14, 0));
			F::AddH(Count, W.Say(TEXT("AliveWord"), FText::GetEmpty(), 21.f, S.Quiet), FMargin(0, 0, 0, 13), false, VAlign_Bottom);
			FEvoGlass::At(Told, Count, Edge, 14.f);
			F::AddCanvas(Told, W.Say(TEXT("DeltaText"), FText::GetEmpty(), 20.f, S.Glacier, Weight::Regular, ETextJustify::Right), RightTop, FVector2D(1.f, 0.f), FMargin(-Edge, 60.f, 0.f, 0.f), true);
			FEvoGlass::At(Told, W.Make<UEvoTimeline>(TEXT("History")), Edge, 112.f, Inside, 240.f);
			FEvoGlass::At(Told, W.Bar(nullptr, Inside, 1.f, S.Line), Edge, 376.f, Inside, 1.f);

			UCanvasPanel* Words = W.Make<UCanvasPanel>(TEXT("WordPart"));
			FEvoGlass::At(Told, Words, 0.f, 376.f, Wide, Body - 376.f);
			auto Title = [&](float X, float Y, const FText& Text) { FEvoGlass::At(Words, W.Say(nullptr, Text, 24.f, S.Ivory, Weight::Medium), X, Y); };
			constexpr float Half = 384.f, Second = Edge + Half + 56.f;
			Title(Edge, 20.f, LOCTEXT("WhatWeighs", "What weighs on them"));
			UTextBlock* NoWeight = W.Say(TEXT("WeightNone"), FText::GetEmpty(), 20.f, S.Quiet, Weight::Regular, ETextJustify::Left, Half);
			FEvoGlass::At(Words, NoWeight, Edge, 68.f);
			for (int32 I = 0; I < 3; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>(*Numbered(TEXT("Weight"), I));
				auto* Said = W.Make<UVerticalBox>();
				F::AddV(Said, W.Say(*Numbered(TEXT("WeightName"), I), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium));
				F::AddV(Said, W.Say(*Numbered(TEXT("WeightLine"), I), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, 296.f), FMargin(0, -1, 0, 0));
				F::AddH(Row, Said, FMargin(0.f), true, VAlign_Center);
				auto* Bars = W.Make<UHorizontalBox>();
				for (int32 Step = 0; Step < 3; ++Step) { F::AddH(Bars, W.Bar(*FString::Printf(TEXT("WeightBar%d_%d"), I, Step), 20.67f, 4.f, FLinearColor::White), FMargin(Step ? 5 : 0, 0, 0, 0)); }
				F::AddH(Row, Bars);
				FEvoGlass::At(Words, W.Size(Row, Half, 74.f), Edge, 54.f + 76.f * I);
			}
			Title(Second, 20.f, LOCTEXT("WhatTheyEat", "What they eat"));
			FEvoGlass::At(Words, W.Say(TEXT("MealNone"), LOCTEXT("MealNone", "Known after a first minute of life."), 20.f, S.Quiet, Weight::Regular, ETextJustify::Left, Half), Second, 68.f);
			for (int32 I = 0; I < 3; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>(*Numbered(TEXT("Meal"), I));
				F::AddH(Row, W.Sign(*Numbered(TEXT("MealSign"), I), TEXT("Grass"), 30.f, S.Ivory), FMargin(0, 0, 16, 0));
				F::AddH(Row, W.Size(W.Say(*Numbered(TEXT("MealName"), I), FText::GetEmpty(), S.Body, S.Ivory), 128.f, 0.f));
				UEvoTrack* Track = W.Line(*Numbered(TEXT("MealGauge"), I), 0.5f);
				Track->Thickness = 4.f;
				F::AddH(Row, Track, FMargin(0.f), true);
				F::AddH(Row, W.Size(W.Say(*Numbered(TEXT("MealShare"), I), FText::GetEmpty(), S.Body, S.Quiet, Weight::Regular, ETextJustify::Right), 72.f, 0.f));
				FEvoGlass::At(Words, W.Size(Row, Half, 74.f), Second, 54.f + 76.f * I);
			}
			FEvoGlass::At(Words, W.Bar(nullptr, Inside, 1.f, S.Line), Edge, 290.f, Inside, 1.f);
			Title(Edge, 312.f, LOCTEXT("WhatChanged", "What changed since the first day"));
			FEvoGlass::At(Words, W.Say(TEXT("ChangeNone"), LOCTEXT("ChangeNone", "Nothing yet: they look like the first of their lineage."), 20.f, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), Edge, 366.f);
			for (int32 I = 0; I < 3; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>(*Numbered(TEXT("Change"), I));
				F::AddH(Row, W.Size(W.Say(*Numbered(TEXT("ChangeName"), I), FText::GetEmpty(), S.Body, S.Ivory), 214.f, 0.f));
				UEvoTrack* Track = W.Line(*Numbered(TEXT("ChangeTrack"), I), 0.5f);
				Track->bChange = true;
				Track->Fill = S.Glacier;
				Track->MarkColour = S.Quiet;
				F::AddH(Row, Track, FMargin(0.f), true);
				F::AddH(Row, W.Size(W.Say(*Numbered(TEXT("ChangeWord"), I), FText::GetEmpty(), S.Body, S.Quiet, Weight::Regular, ETextJustify::Right), 118.f, 0.f));
				FEvoGlass::At(Words, W.Size(Row, Inside, 40.f), Edge, 362.f + 48.f * I);
			}

			// ---- In its place, everything that is measured
			UScrollBox* Scroll = W.Make<UScrollBox>(TEXT("NumberPart"));
			auto* All = W.Make<UVerticalBox>();
			const FText Heads[] = { LOCTEXT("FactWeighs", "What weighs on them"), LOCTEXT("FactEat", "What they eat"), LOCTEXT("FactStand", "What they stand"), LOCTEXT("FactLife", "How they live and die"), LOCTEXT("FactPlaces", "Where they live, their journeys"), LOCTEXT("FactCan", "What they can do"), LOCTEXT("FactStory", "Their story") };
			for (int32 I = 0; I < UE_ARRAY_COUNT(Heads); ++I)
			{
				auto* One = W.Make<UVerticalBox>(*Numbered(TEXT("Fact"), I));
				F::AddV(One, W.Say(nullptr, Heads[I], 21.f, S.Ivory, Weight::Medium), FMargin(0, 0, 0, 4));
				F::AddV(One, W.Say(*Numbered(TEXT("FactText"), I), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inside - 24.f));
				F::AddV(All, One, FMargin(0, 0, 0, 20));
			}
			auto* Remembered = W.Make<UVerticalBox>(TEXT("HeroPart"));
			F::AddV(Remembered, W.Say(nullptr, LOCTEXT("Heroes", "Those the records remember"), 21.f, S.Ivory, Weight::Medium), FMargin(0, 0, 0, 10));
			auto* Row = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < 6; ++I)
			{
				auto* One = W.Make<UVerticalBox>(*Numbered(TEXT("HeroBox"), I));
				F::AddV(One, W.Size(PressId(W, *Numbered(TEXT("Hero"), I), W.Portrait(*Numbered(TEXT("HeroPortrait"), I), 66.f)), 66.f, 66.f), FMargin(0, 0, 0, 6), HAlign_Center);
				F::AddV(One, W.Say(*Numbered(TEXT("HeroName"), I), FText::GetEmpty(), S.Label, S.Ivory, Weight::Medium, ETextJustify::Center), FMargin(0.f), HAlign_Center);
				F::AddV(One, W.Say(*Numbered(TEXT("HeroRole"), I), FText::GetEmpty(), 16.f, S.Quiet, Weight::Regular, ETextJustify::Center, 126.f), FMargin(0.f), HAlign_Center);
				F::AddV(One, W.Say(*Numbered(TEXT("HeroRecord"), I), FText::GetEmpty(), 16.f, S.Quiet, Weight::Regular, ETextJustify::Center, 126.f), FMargin(0.f), HAlign_Center);
				F::AddH(Row, W.Size(One, 130.f, 0.f), FMargin(0.f), false, VAlign_Top);
			}
			F::AddV(Remembered, Row);
			F::AddV(All, Remembered, FMargin(0, 0, 0, 22));
			F::AddV(All, W.Say(nullptr, LOCTEXT("Genes", "Their genes"), 21.f, S.Ivory, Weight::Medium), FMargin(0, 0, 0, 6));
			const float Columns[] = { 290.f, 150.f, 120.f, 110.f, 120.f };
			const FText Tops[] = { FText::GetEmpty(), LOCTEXT("GeneAtFirst", "The first ones"), LOCTEXT("GeneToday", "Today"), LOCTEXT("GeneSpread", "Spread"), FText::GetEmpty() };
			const TCHAR* Lists[] = { TEXT("GeneNames"), TEXT("GeneBefore"), TEXT("GeneNow"), TEXT("GeneSpread"), TEXT("GeneFollowed") };
			auto *Top = W.Make<UHorizontalBox>(), *Table = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < 5; ++I)
			{
				F::AddH(Top, W.Size(W.Say(I == 4 ? TEXT("FollowedHead") : nullptr, Tops[I], S.Label, S.Quiet), Columns[I], 0.f));
				UTextBlock* List = W.Say(Lists[I], FText::GetEmpty(), S.Label, I == 0 || I == 2 ? S.Ivory : S.Quiet);
				List->SetLineHeightPercentage(1.12f);
				F::AddH(Table, W.Size(List, Columns[I], 0.f), FMargin(0.f), false, VAlign_Top);
			}
			F::AddV(All, Top, FMargin(0, 0, 0, 8));
			F::AddV(All, Table, FMargin(0, 0, 0, 20));
			Scroll->AddChild(All);
			FEvoGlass::At(Told, Scroll, Edge, 394.f, Inside + 14.f, Body - 394.f);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Tree of life (board "FicheLignee")
	{
		FEvoGlass W(PagePath(TEXT("WBP_LineagePage")), UEvoLineagePageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			Backdrop(W, Root, 0.93f, 9.f);

			// ---- Its name, the lineages of the planet, what is shown
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.PressSign(TEXT("BackButton"), TEXT("Back"), 28.f, EEvoButtonLook::Quiet, 52.f), FMargin(0, 0, 14, 0));
			F::AddH(Head, Shrinks(W, nullptr, W.Say(TEXT("HeadingText"), LOCTEXT("TreeOfLife", "The tree of life"), 46.f, S.Ivory), 940.f), FMargin(0, 0, 40, 0));
			for (int32 I = 0; I < 8; ++I) { F::AddH(Head, W.Size(PressId(W, *Numbered(TEXT("Root"), I), W.Portrait(*Numbered(TEXT("RootDisc"), I), 52.f)), 52.f, 52.f, *Numbered(TEXT("RootBox"), I)), FMargin(0, 0, 8, 0)); }
			F::AddCanvas(Root, W.Size(Head, 0.f, 70.f), LeftTop, FVector2D(0.f, 0.f), FMargin(50.f, 35.f, 0.f, 0.f), true);
			auto* Filters = W.Make<UHorizontalBox>();
			const FText Kinds[] = { LOCTEXT("FilterAll", "All"), LOCTEXT("FilterLiving", "Living"), LOCTEXT("FilterGone", "Gone") };
			for (int32 I = 0; I < 3; ++I) { F::AddH(Filters, PageTab(W, I, Kinds[I], 46.f, 20.f, TEXT("Filter"))); }
			F::AddCanvas(Root, Filters, RightTop, FVector2D(1.f, 0.f), FMargin(-38.f, 47.f, 0.f, 0.f), true);

			// ---- The tree, the portrait of its root, and the names of the living at the end of their branch
			F::AddCanvas(Root, W.Make<UEvoTreeOfLife>(TEXT("Tree")), FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f, 140.f, 0.f, 530.f), false);
			F::AddCanvas(Root, W.Portrait(TEXT("RootPortrait"), 76.f), LeftTop, FVector2D(0.5f, 0.5f), FMargin(114.f, 400.f, 0.f, 0.f), true);
			for (int32 I = 0; I < 18; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Size(W.Portrait(*Numbered(TEXT("RowDisc"), I), 70.f), 70.f, 70.f, *Numbered(TEXT("RowSize"), I)), FMargin(0, 0, 18, 0));
				auto* Words = W.Make<UVerticalBox>();
				F::AddV(Words, Shrinks(W, nullptr, W.Say(*Numbered(TEXT("RowName"), I), FText::GetEmpty(), 24.f, S.Ivory, Weight::Medium), 300.f), FMargin(0.f), HAlign_Left);
				F::AddV(Words, W.Say(*Numbered(TEXT("RowCount"), I), FText::GetEmpty(), S.Label, S.Quiet), FMargin(0, -2, 0, 0), HAlign_Left);
				F::AddH(Row, Words);
				USizeBox* Box = W.Make<USizeBox>(*Numbered(TEXT("RowBox"), I));
				Box->AddChild(PressId(W, *Numbered(TEXT("Row"), I), Row, EEvoButtonLook::Quiet, FMargin(6.f, 0.f, 12.f, 0.f)));
				F::AddCanvas(Root, Box, LeftTop, FVector2D(0.f, 0.5f), FMargin(1494.f, 200.f, 0.f, 0.f), true);
			}
			UTextBlock* Lonely = W.Say(TEXT("LonelyText"), LOCTEXT("Lonely", "Only one species here so far. A herd splits when a barrier, a climate or a food keeps some of them apart for long."), 20.f, S.Quiet, Weight::Regular, ETextJustify::Left, 620.f);
			F::AddCanvas(Root, Lonely, LeftTop, FVector2D(0.f, 0.f), FMargin(200.f, 470.f, 0.f, 0.f), true);

			// ---- Below: how it became what it is
			UCanvasPanel* Strip = W.Make<UCanvasPanel>();
			F::AddCanvas(Root, Strip, FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 391.f), false);
			UBorder* Ground = W.Make<UBorder>();
			Ground->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::FromSRGBColor(FColor(0x1A, 0x30, 0x35)), 0.f));
			F::AddCanvas(Strip, Ground, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Strip, W.Bar(nullptr, 10.f, 1.f, S.Line), FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f, 0.f, 0.f, 1.f), false);
			UCanvasPanel* Stage = W.Make<UCanvasPanel>(TEXT("FormPart"));
			F::AddCanvas(Strip, Stage, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Stage, W.Bar(nullptr, 10.f, 1.f, S.Line), FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, -62.f, 0.f, 1.f), false);
			const FAnchors LeftBottom(0.f, 1.f);
			const float Centres[] = { 285.f, 925.f, 1585.f };
			for (int32 I = 0; I < 3; ++I) { F::AddCanvas(Stage, W.Figure(*Numbered(TEXT("Form"), I), 430.f, EEvoPicture::Form), LeftBottom, FVector2D(0.5f, 1.f), FMargin(Centres[I], -32.f, 0.f, 0.f), true); }
			for (int32 I = 0; I < 3; ++I)
			{
				auto* Date = W.Make<UHorizontalBox>();
				if (I == 1) { F::AddH(Date, W.PressSign(TEXT("OlderButton"), TEXT("Back"), 20.f, EEvoButtonLook::Quiet, 36.f)); }
				F::AddH(Date, W.Say(*Numbered(TEXT("FormDate"), I), FText::GetEmpty(), 20.f, S.Ivory), FMargin(8, 0));
				if (I == 1) { F::AddH(Date, W.PressSign(TEXT("NewerButton"), TEXT("Next"), 20.f, EEvoButtonLook::Quiet, 36.f)); }
				F::AddCanvas(Stage, W.Size(Date, 0.f, 40.f, *Numbered(TEXT("DateBox"), I)), LeftBottom, FVector2D(0.5f, 1.f), FMargin(Centres[I], -10.f, 0.f, 0.f), true);
			}
			for (int32 I = 0; I < 2; ++I)
			{
				auto* Change = W.Make<UVerticalBox>();
				F::AddV(Change, W.Say(*Numbered(TEXT("ChangeText"), I), FText::GetEmpty(), 20.f, S.Ivory, Weight::Regular, ETextJustify::Center, 250.f), FMargin(0, 0, 0, 8), HAlign_Center);
				UOverlay* Arrow = W.Make<UOverlay>();
				FEvoGlass::Put(Arrow, W.Bar(nullptr, 10.f, 2.f, S.Glacier), HAlign_Fill, VAlign_Center, FMargin(0, 0, 7, 0));
				FEvoGlass::Put(Arrow, W.Sign(nullptr, TEXT("Next"), 24.f, S.Glacier), HAlign_Right, VAlign_Center);
				F::AddV(Change, W.Size(Arrow, 218.f, 24.f), FMargin(0.f), HAlign_Center);
				USizeBox* Box = W.Make<USizeBox>(*Numbered(TEXT("ChangeBox"), I));
				Box->AddChild(Change);
				F::AddCanvas(Stage, Box, LeftBottom, FVector2D(0.5f, 1.f), FMargin(I ? 1254.f : 609.f, -150.f, 0.f, 0.f), true);
			}
			// Or every gene of the three.
			UScrollBox* Numbers = W.Make<UScrollBox>(TEXT("NumberPart"));
			auto* Blocks = W.Make<UHorizontalBox>();
			for (int32 Block = 0; Block < 3; ++Block)
			{
				auto* One = W.Make<UHorizontalBox>();
				auto Column = [&](const TCHAR* BoxName, const TCHAR* HeadName, const TCHAR* Name, float Wide, const FLinearColor& Colour)
				{
					auto* Stack = W.Make<UVerticalBox>();
					F::AddV(Stack, W.Size(W.Say(HeadName, FText::GetEmpty(), 16.f, S.Glacier, Weight::Regular, HeadName ? ETextJustify::Right : ETextJustify::Left), 0.f, 26.f), FMargin(0, 0, 0, 2));
					UTextBlock* List = W.Say(Name, FText::GetEmpty(), 16.f, Colour, Weight::Regular, HeadName ? ETextJustify::Right : ETextJustify::Left);
					List->SetLineHeightPercentage(0.86f);
					F::AddV(Stack, List);
					F::AddH(One, Wide > 0.f ? static_cast<UWidget*>(W.Size(Stack, Wide, 0.f, BoxName)) : Stack, FMargin(0.f), Wide <= 0.f, VAlign_Top);
				};
				Column(nullptr, nullptr, *Numbered(TEXT("TraitNames"), Block), 0.f, S.Ivory);
				for (int32 Form = 0; Form < 3; ++Form) { Column(*FString::Printf(TEXT("TraitColumn%d_%d"), Block, Form), *FString::Printf(TEXT("TraitHead%d_%d"), Block, Form), *FString::Printf(TEXT("TraitValues%d_%d"), Block, Form), 114.f, Form == 2 ? S.Ivory : S.Quiet); }
				F::AddH(Blocks, One, FMargin(Block ? 48 : 0, 0, 0, 0), true, VAlign_Top);
			}
			Numbers->AddChild(Blocks);
			F::AddCanvas(Strip, Numbers, Everywhere, FVector2D(0.f, 0.f), FMargin(76.f, 62.f, 64.f, 4.f), false);
			auto* Bar = W.Make<UHorizontalBox>();
			F::AddH(Bar, Shrinks(W, TEXT("StoryFrame"), W.Say(TEXT("StoryText"), FText::GetEmpty(), 28.f, S.Ivory, Weight::Medium)), FMargin(0, 0, 24, 0));
			F::AddH(Bar, W.Say(TEXT("StoryNote"), FText::GetEmpty(), S.Label, S.Quiet), FMargin(0, 5, 0, 0));
			F::AddH(Bar, W.Make<USizeBox>(), FMargin(0.f), true);
			F::AddH(Bar, W.PressText(TEXT("OtherButton"), FText::GetEmpty(), EEvoButtonLook::Quiet, 0.f, 44.f, 0.f, TEXT("OtherText")), FMargin(0, 0, 4, 0));
			F::AddH(Bar, W.PressText(TEXT("PageButton"), LOCTEXT("TheirPage", "Their page"), EEvoButtonLook::Line, 0.f, 44.f), FMargin(0, 0, 12, 0));
			F::AddH(Bar, NumbersBox(W, LOCTEXT("ShowNumbers", "Show the numbers")));
			F::AddCanvas(Strip, Bar, FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(76.f, 10.f, 44.f, 48.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Two populations face to face (board "Comparer")
	{
		FEvoGlass W(PagePath(TEXT("WBP_ComparisonPage")), UEvoComparisonPageWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			Backdrop(W, Root);
			// The world is hidden while its camera photographs the two places; then each has its half of the screen.
			UBorder* Cover = W.Make<UBorder>(TEXT("Cover"));
			Cover->SetBrush(UEvoUIStyle::MakeBox(S.Night.CopyWithNewOpacity(1.f), 0.f));
			UOverlay* Places = W.Make<UOverlay>();
			UCanvasPanel* Halves = W.Make<UCanvasPanel>();
			for (int32 K = 0; K < 2; ++K) { F::AddCanvas(Halves, W.Bar(K ? TEXT("PictureB") : TEXT("PictureA"), 960.f, 1080.f, FLinearColor(0.82f, 0.82f, 0.82f)), FAnchors(0.5f * K, 0.f, 0.5f * K + 0.5f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false); }
			F::AddCanvas(Halves, W.Bar(TEXT("Shade"), 10.f, 10.f, FLinearColor::White), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			F::AddCanvas(Halves, W.Bar(nullptr, 2.f, 10.f, UEvoUIStyle::WithAlpha(S.Ivory, 0.8f)), FAnchors(0.5f, 0.f, 0.5f, 1.f), FVector2D(0.5f, 0.f), FMargin(0.f, 0.f, 2.f, 0.f), false);
			FEvoGlass::Put(Places, Halves, HAlign_Fill, VAlign_Fill);
			Cover->SetPadding(FMargin(0.f));
			Cover->SetHorizontalAlignment(HAlign_Fill);
			Cover->SetVerticalAlignment(VAlign_Fill);
			Cover->SetContent(Places);
			F::AddCanvas(Root, Cover, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- The result, in a sentence
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.PressSign(TEXT("BackButton"), TEXT("Back"), 26.f, EEvoButtonLook::Quiet, 52.f), FMargin(-12, 0, 20, 0));
			F::AddH(Head, W.Portrait(TEXT("Portrait"), 100.f), FMargin(0, 0, 26, 0));
			auto* Words = W.Make<UVerticalBox>();
			F::AddV(Words, W.Say(TEXT("HeadlineText"), FText::GetEmpty(), 42.f, S.Ivory, Weight::Regular, ETextJustify::Left, 1130.f));
			F::AddV(Words, W.Say(TEXT("StoryText"), FText::GetEmpty(), 20.f, S.Quiet, Weight::Regular, ETextJustify::Left, 1130.f), FMargin(0, 2, 0, 0));
			F::AddH(Head, Words, FMargin(0.f), true);
			F::AddH(Head, W.PressSign(TEXT("CloseButton"), TEXT("Close"), 30.f, EEvoButtonLook::Quiet, 52.f), FMargin(0.f), false, VAlign_Top);
			USizeBox* Top = W.Size(W.Pane(nullptr, Head, FMargin(32.f, 28.f, 26.f, 28.f)), 1400.f, 0.f, TEXT("TopFrame"));
			F::AddCanvas(Root, Top, CentreTop, FVector2D(0.5f, 0.f), FMargin(0.f, 48.f, 0.f, 0.f), true);

			UCanvasPanel* Ready = W.Make<UCanvasPanel>(TEXT("ReadyPart"));
			F::AddCanvas(Root, Ready, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			auto Letter = [&](int32 K, float Side, float Pixels)
			{
				UBorder* Ring = W.Make<UBorder>();
				Ring->SetBrush(UEvoUIStyle::MakeBox(UEvoUIStyle::WithAlpha(S.Night, 0.8f), 0.5f * Side, S.Ivory, 1.5f));
				Ring->SetHorizontalAlignment(HAlign_Center);
				Ring->SetVerticalAlignment(VAlign_Center);
				Ring->SetPadding(FMargin(0.f));
				Ring->SetContent(W.Say(nullptr, K ? LOCTEXT("LetterB", "B") : LOCTEXT("LetterA", "A"), Pixels, S.Ivory, Weight::Regular, ETextJustify::Center));
				return W.Size(Ring, Side, Side);
			};
			for (int32 K = 0; K < 2; ++K)
			{
				auto* Place = W.Make<UHorizontalBox>();
				F::AddH(Place, Letter(K, 70.f, 32.f), FMargin(0, 0, 20, 0));
				auto* Said = W.Make<UVerticalBox>();
				F::AddV(Said, W.Say(*Numbered(TEXT("PlaceName"), K), FText::GetEmpty(), 42.f, S.Ivory));
				F::AddV(Said, W.Say(*Numbered(TEXT("PlaceUnder"), K), FText::GetEmpty(), 20.f, S.Ivory), FMargin(0, -4, 0, 0));
				F::AddH(Place, Said);
				USizeBox* Box = W.Make<USizeBox>(*Numbered(TEXT("PlaceBox"), K));
				Box->AddChild(Place);
				F::AddCanvas(Ready, Box, K ? RightTop : LeftTop, FVector2D(K, 0.f), FMargin(K ? -90.f : 90.f, 341.f, 0.f, 0.f), true);
			}

			// ---- What sets them apart
			auto* Lower = W.Make<UVerticalBox>();
			auto* Title = W.Make<UHorizontalBox>();
			F::AddH(Title, W.Say(nullptr, LOCTEXT("Gaps", "What sets them apart, from the widest gap to the narrowest"), 24.f, S.Ivory, Weight::Medium), FMargin(0.f), true);
			F::AddH(Title, W.Say(TEXT("SinceText"), FText::GetEmpty(), S.Label, S.Quiet));
			F::AddV(Lower, Title, FMargin(0, 0, 0, 12));
			UOverlay* Sides = W.Make<UOverlay>();
			for (int32 K = 0; K < 2; ++K)
			{
				auto* Side = W.Make<UHorizontalBox>();
				UWidget* Mark = Letter(K, 34.f, 17.f);
				UWidget* Name = W.Say(*Numbered(TEXT("SideName"), K), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium);
				if (K) { F::AddH(Side, Name, FMargin(0, 0, 12, 0)); F::AddH(Side, Mark); }
				else { F::AddH(Side, Mark, FMargin(0, 0, 12, 0)); F::AddH(Side, Name); }
				FEvoGlass::Put(Sides, W.Size(Side, 0.f, 44.f, *Numbered(TEXT("SideBox"), K)), K ? HAlign_Right : HAlign_Left, VAlign_Center);
			}
			F::AddV(Lower, Sides);
			auto* Lines = W.Make<UVerticalBox>();
			for (int32 I = 0; I < 28; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Size(W.Say(*Numbered(TEXT("LineA"), I), FText::GetEmpty(), 23.f, S.Quiet, Weight::Regular, ETextJustify::Right), 110.f, 0.f), FMargin(0, 0, 20, 0));
				for (int32 K = 0; K < 2; ++K)
				{
					UEvoTrack* Bar = W.Line(*Numbered(K ? TEXT("BarB") : TEXT("BarA"), I), 0.f);
					Bar->Thickness = 6.f;
					F::AddH(Row, W.Size(Bar, 0.f, 16.f), FMargin(0.f), true);
					if (!K) { F::AddH(Row, W.Size(W.Say(*Numbered(TEXT("LineName"), I), FText::GetEmpty(), S.Body, S.Ivory, Weight::Regular, ETextJustify::Center, 226.f), 230.f, 0.f), FMargin(10, 0)); }
				}
				F::AddH(Row, W.Size(W.Say(*Numbered(TEXT("LineB"), I), FText::GetEmpty(), 23.f, S.Quiet), 110.f, 0.f), FMargin(20, 0, 0, 0));
				USizeBox* Box = W.Make<USizeBox>(*Numbered(TEXT("LineBox"), I));
				Box->SetMinDesiredHeight(50.f);
				Box->AddChild(Row);
				F::AddV(Lines, Box);
			}
			UScrollBox* Scroll = W.Make<UScrollBox>(TEXT("ListScroll"));
			Scroll->AddChild(Lines);
			USizeBox* List = W.Make<USizeBox>(TEXT("ListFrame"));
			List->AddChild(Scroll);
			F::AddV(Lower, List);
			F::AddV(Lower, W.Bar(nullptr, 10.f, 1.f, S.Line), FMargin(0, 16, 0, 24));
			auto* Foot = W.Make<UHorizontalBox>();
			F::AddH(Foot, W.PressText(TEXT("FoldButton"), FText::GetEmpty(), EEvoButtonLook::Quiet, 0.f, 48.f, 0.f, TEXT("FoldText"), &S.Quiet), FMargin(-22, 0, 0, 0));
			F::AddH(Foot, W.Make<USizeBox>(), FMargin(0.f), true);
			F::AddH(Foot, W.PressText(TEXT("SeeAButton"), LOCTEXT("SeeA", "See A"), EEvoButtonLook::Line), FMargin(0, 0, 12, 0));
			F::AddH(Foot, W.PressText(TEXT("SeeBButton"), LOCTEXT("SeeB", "See B"), EEvoButtonLook::Line), FMargin(0, 0, 12, 0));
			F::AddH(Foot, W.PressText(TEXT("KeepButton"), LOCTEXT("KeepIt", "Keep this result"), EEvoButtonLook::Solid, 0.f, 48.f, 0.f, TEXT("KeepText")));
			F::AddV(Lower, Foot);
			F::AddCanvas(Ready, W.Size(W.Pane(nullptr, Lower, FMargin(40.f, 28.f, 40.f, 30.f)), 1400.f, 0.f, TEXT("LowFrame")), FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FMargin(0.f, -54.f, 0.f, 0.f), true);

			// ---- A single population: the experiment that makes two of them
			auto* Offer = W.Make<UVerticalBox>();
			auto* Twins = W.Make<UHorizontalBox>();
			for (int32 K = 0; K < 2; ++K)
			{
				auto* Twin = W.Make<UVerticalBox>();
				UOverlay* Disc = W.Make<UOverlay>();
				FEvoGlass::Put(Disc, W.Portrait(*Numbered(TEXT("OfferDisc"), K), 150.f), HAlign_Center, VAlign_Center);
				FEvoGlass::Put(Disc, Letter(K, 44.f, 22.f), K ? HAlign_Right : HAlign_Left, VAlign_Bottom);
				F::AddV(Twin, W.Size(Disc, 176.f, 156.f), FMargin(0, 0, 0, 10), HAlign_Center);
				F::AddV(Twin, W.Say(*Numbered(TEXT("OfferUnder"), K), FText::GetEmpty(), 20.f, S.Ivory, Weight::Regular, ETextJustify::Center), FMargin(0.f), HAlign_Center);
				F::AddH(Twins, W.Size(Twin, 250.f, 0.f), FMargin(0.f), false, VAlign_Top);
				if (!K) { F::AddH(Twins, W.Bar(nullptr, 170.f, 2.f, UEvoUIStyle::WithAlpha(S.Ivory, 0.35f)), FMargin(0, 75, 0, 0), false, VAlign_Top); }
			}
			F::AddV(Offer, Twins, FMargin(0, 0, 0, 40), HAlign_Center);
			F::AddV(Offer, W.PressText(TEXT("SettleButton"), LOCTEXT("Settle", "Settle twin colonies"), EEvoButtonLook::Solid, 0.f, 56.f, 22.f), FMargin(0, 0, 0, 20), HAlign_Center);
			F::AddV(Offer, W.Say(TEXT("SettleNote"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Center, 860.f), FMargin(0.f), HAlign_Center);
			USizeBox* Empty = W.Make<USizeBox>(TEXT("EmptyPart"));
			Empty->AddChild(Offer);
			F::AddCanvas(Root, Empty, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f, 90.f, 0.f, 0.f), true);
			W.SetRoot(Root);
			W.Finish();
		}
	}
}

#undef LOCTEXT_NAMESPACE
