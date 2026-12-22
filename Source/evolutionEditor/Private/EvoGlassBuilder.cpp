// Evolution — Widget Blueprints of the refreshed interface ("Verre" look, "Horizon" HUD: Docs/INTERFACE.md).

#include "EvoContentBuilder.h"
#include "EvoGlass.h"

#include "Components/Spacer.h"
#include "Components/WrapBox.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoAnimalCardWidget.h"
#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoComponentsWidget.h"
#include "UI/EvoEdgeCardWidget.h"
#include "UI/EvoFindTrayWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoLabCardWidget.h"
#include "UI/EvoLensLegendWidget.h"
#include "UI/EvoLensTrayWidget.h"
#include "UI/EvoMarksWidget.h"
#include "UI/EvoBannerWidget.h"
#include "UI/EvoNewsThreadWidget.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoObjectivePanelWidget.h"
#include "UI/EvoPauseMenuWidget.h"
#include "UI/EvoPickWidget.h"
#include "UI/EvoPlaceCardWidget.h"
#include "UI/EvoSettingWidget.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoStakesCardWidget.h"
#include "UI/EvoTimePanelWidget.h"
#include "UI/EvoTipWidget.h"
#include "UI/EvoToolTrayWidget.h"
#include "UI/EvoYearCardWidget.h"

#define LOCTEXT_NAMESPACE "EvoGlass"

namespace
{
	FString WidgetPath(const TCHAR* Name) { return FString(TEXT("/Game/UI/Widgets/")) + Name; }
	UTexture2D* SignTexture(const TCHAR* Name) { return FEvoContentBuilder::LoadAsset<UTexture2D>(FString(TEXT("/Game/UI/Icons/T_Icon_")) + Name); }
}

void FEvoContentBuilder::BuildGlass()
{
	using F = FEvoWidgetFactory;
	using Weight = EEvoFontWeight;
	const TCHAR* Folder = TEXT("/Game/UI/Widgets/");
	auto PathOf = [Folder](const TCHAR* Name) { return FString(Folder) + Name; };
	auto ClassOf = [&PathOf](const TCHAR* Name) { return LoadBlueprintClass(PathOf(Name)); };

	// References set on the class defaults are lost on an instance made in the same run: each instance gets its own.
	auto MiniPlanet = [&ClassOf](FEvoGlass& W, const TCHAR* Name)
	{
		UUserWidget* Planet = W.Child(ClassOf(TEXT("WBP_MiniPlanet")), Name);
		EvoBuilder::SetObject(Planet, TEXT("GlobeMaterial"), LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIGlobe")));
		return Planet;
	};
	// Glass of the trays, rounded at the top only: its lower edge is the line of the bottom.
	auto TrayGlass = [](FEvoGlass& W)
	{
		const FVector4 Corners(W.S.GlassRadius, W.S.GlassRadius, 0., 0.);
		UOverlay* Glass = W.Pane(nullptr, nullptr, FMargin(0.f), false, false);
		for (UWidget* Part : Glass->GetAllChildren())
		{
			if (auto* Blur = Cast<UBackgroundBlur>(Part)) { Blur->SetCornerRadius(Corners); }
			if (auto* Night = Cast<UBorder>(Part)) { FSlateBrush Brush = Night->Background; Brush.OutlineSettings.CornerRadii = Corners; Night->SetBrush(Brush); }
		}
		return Glass;
	};

	// ---------------------------------------------------------------- Small planet
	{
		FEvoGlass W(PathOf(TEXT("WBP_MiniPlanet")), UEvoMiniPlanetWidget::StaticClass());
		if (W.IsNew())
		{
			UImage* Globe = W.Picture(TEXT("Globe"), nullptr, 218.f, 218.f, FLinearColor::White);
			W.SetRoot(W.Size(Globe, 218.f, 218.f));
			W.Finish([](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("GlobeMaterial"), LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIGlobe"))); });
		}
	}

	// ---------------------------------------------------------------- Card of explanation
	{
		FEvoGlass W(PathOf(TEXT("WBP_Tip")), UEvoTipWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			auto* Stack = W.Make<UVerticalBox>();
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.Say(TEXT("TitleText"), LOCTEXT("TipSample", "Title"), 26.f, S.Ivory, Weight::Medium));
			F::AddH(Head, W.Say(TEXT("ShortText"), LOCTEXT("TipSample", "Title"), S.Body, S.Ivory, Weight::Medium));
			F::AddH(Head, W.Make<USpacer>(), FMargin(0.f), true);
			F::AddH(Head, W.KeyCap(FText::GetEmpty(), TEXT("KeyCap0"), TEXT("KeyText0")), FMargin(18, 0, 0, 0));
			F::AddH(Head, W.KeyCap(FText::GetEmpty(), TEXT("KeyCap1"), TEXT("KeyText1")), FMargin(10, 0, 0, 0));
			F::AddV(Stack, Head);
			F::AddV(Stack, W.Say(TEXT("BodyText"), FText::GetEmpty(), S.Body, S.Ivory, Weight::Regular, ETextJustify::Left, 366.f), FMargin(0, 8, 0, 0));
			F::AddV(Stack, W.Say(TEXT("NoteText"), FText::GetEmpty(), S.Label, S.Glacier, Weight::Regular, ETextJustify::Left, 366.f), FMargin(0, 9, 0, 0));
			W.SetRoot(W.Pane(nullptr, Stack, FMargin(24.f, 18.f), true));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Species of the bottom line: one place, then the row
	{
		FEvoGlass W(PathOf(TEXT("WBP_SpeciesCell")), UEvoSpeciesCellWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UOverlay* Whole = W.Make<UOverlay>();
			UOverlay* Chosen = W.Make<UOverlay>(TEXT("ChosenPart"));
			FEvoGlass::Stretch(Chosen->AddChildToOverlay(W.Bar(nullptr, 0.f, 0.f, S.Veil)));
			FEvoGlass::Put(Chosen, W.Bar(nullptr, 0.f, 2.f, S.Ivory), HAlign_Fill, VAlign_Top);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(Chosen));

			UOverlay* Inside = W.Make<UOverlay>();
			auto* Species = W.Make<UVerticalBox>(TEXT("SpeciesPart"));
			F::AddV(Species, W.Portrait(TEXT("Portrait"), 64.f), FMargin(0, 0, 0, 5), HAlign_Center);
			auto* Number = W.Make<UHorizontalBox>();
			F::AddH(Number, W.Say(TEXT("CountText"), FText::AsCultureInvariant(TEXT("0")), 20.f, S.Ivory, Weight::Medium), FMargin(0, 0, 4, 0));
			F::AddH(Number, W.Sign(TEXT("TrendSign"), TEXT("Steady"), 15.f, S.Quiet));
			F::AddV(Species, Number, FMargin(0.f), HAlign_Center);
			FEvoGlass::Put(Inside, Species, HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Inside, W.Say(TEXT("OthersText"), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium, ETextJustify::Center), HAlign_Center, VAlign_Center);
			UButton* Button = W.Press(TEXT("Button"), Inside, EEvoButtonLook::Quiet);
			FButtonStyle Look = Button->GetStyle();
			for (FSlateBrush* Brush : { &Look.Normal, &Look.Hovered, &Look.Pressed, &Look.Disabled }) { Brush->OutlineSettings.CornerRadii = FVector4(0., 0., 0., 0.); }
			Button->SetStyle(Look);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(Button));
			W.SetRoot(W.Size(Whole, 88.f, 124.f));
			W.Finish([](UObject* Defaults)
			{
				EvoBuilder::SetObject(Defaults, TEXT("Falling"), SignTexture(TEXT("Down")));
				EvoBuilder::SetObject(Defaults, TEXT("Steady"), SignTexture(TEXT("Steady")));
				EvoBuilder::SetObject(Defaults, TEXT("Rising"), SignTexture(TEXT("Up")));
			});
		}
	}
	{
		FEvoGlass W(PathOf(TEXT("WBP_SpeciesStrip")), UEvoSpeciesStripWidget::StaticClass());
		if (W.IsNew())
		{
			UOverlay* Whole = W.Make<UOverlay>();
			FEvoGlass::Put(Whole, W.Make<UHorizontalBox>(TEXT("CellBox")), HAlign_Left, VAlign_Center);
			FEvoGlass::Put(Whole, W.Say(TEXT("EmptyText"), FText::GetEmpty(), W.S.Heading, W.S.Quiet), HAlign_Left, VAlign_Center, FMargin(6, 0, 0, 0));
			W.SetRoot(W.Size(Whole, 0.f, 124.f));
			UClass* CellClass = ClassOf(TEXT("WBP_SpeciesCell"));
			W.Finish([CellClass](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("CellClass"), CellClass); });
		}
	}

	// ---------------------------------------------------------------- Button of a family, then the whole line
	{
		FEvoGlass W(PathOf(TEXT("WBP_ShelfButton")), UEvoShelfButtonWidget::StaticClass());
		if (W.IsNew())
		{
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Sign(TEXT("Sign"), TEXT("FamilyLand"), 33.f, W.S.Ivory), FMargin(0, 0, 0, 6), HAlign_Center);
			F::AddV(Stack, W.Say(TEXT("Label"), FText::GetEmpty(), W.S.Label, W.S.Ivory, Weight::Regular, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			UButton* Button = W.Press(TEXT("Button"), Stack, EEvoButtonLook::Quiet);
			CastChecked<UButtonSlot>(Stack->Slot)->SetPadding(FMargin(0, 5, 0, 0));
			W.SetRoot(Button);
			W.Finish();
		}
	}
	{
		FEvoGlass W(PathOf(TEXT("WBP_BottomLine")), UEvoBottomLineWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			auto Opens = [&](const TCHAR* Name, EEvoShelf Shelf, const TCHAR* Picture, const FText& Word, float Width)
			{
				UUserWidget* Button = W.Child(ClassOf(TEXT("WBP_ShelfButton")), Name);
				EvoBuilder::SetValue(Button, TEXT("Shelf"), Shelf);
				EvoBuilder::SetObject(Button, TEXT("Picture"), SignTexture(Picture));
				EvoBuilder::SetValue(Button, TEXT("Word"), Word);
				return W.Size(Button, Width, 124.f);
			};
			UOverlay* Whole = W.Make<UOverlay>();
			// Only the upper edge of the glass is drawn: the three others stand just outside the screen.
			FEvoGlass::Stretch(Whole->AddChildToOverlay(W.Pane(nullptr, nullptr, FMargin(0.f), false, false, 0.f)))->SetPadding(FMargin(-2.f, 0.f, -2.f, -2.f));
			UCanvasPanel* Places = W.Make<UCanvasPanel>();
			UUserWidget* Species = W.Child(ClassOf(TEXT("WBP_SpeciesStrip")), TEXT("Species"));
			EvoBuilder::SetObject(Species, TEXT("CellClass"), ClassOf(TEXT("WBP_SpeciesCell")));
			FEvoGlass::At(Places, Species, 34.f, 0.f);

			auto* Middle = W.Make<UHorizontalBox>(TEXT("Middle"));
			auto* Energy = W.Make<UVerticalBox>(TEXT("EnergyPart"));
			F::AddV(Energy, W.Say(TEXT("EnergyText"), FText::AsCultureInvariant(TEXT("0")), S.Display, S.Glacier, Weight::Medium, ETextJustify::Center), FMargin(0, 16, 0, -8), HAlign_Center);
			F::AddV(Energy, W.Say(nullptr, LOCTEXT("Energy", "energy"), S.Caption, S.Glacier, Weight::Regular, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			F::AddH(Middle, W.Size(Energy, 124.f, 124.f));
			F::AddH(Middle, Opens(TEXT("Land"), EEvoShelf::Land, TEXT("FamilyLand"), LOCTEXT("ShelfLand", "Land"), 106.f));
			F::AddH(Middle, Opens(TEXT("Climate"), EEvoShelf::Climate, TEXT("FamilyClimate"), LOCTEXT("ShelfClimate", "Climate"), 106.f));
			F::AddH(Middle, Opens(TEXT("Plants"), EEvoShelf::Plants, TEXT("FamilyPlants"), LOCTEXT("ShelfPlants", "Plants"), 106.f));
			F::AddH(Middle, Opens(TEXT("Animals"), EEvoShelf::Animals, TEXT("FamilyAnimals"), LOCTEXT("ShelfAnimals", "Animals"), 106.f));
			F::AddH(Middle, Opens(TEXT("Wonders"), EEvoShelf::Wonders, TEXT("Meteor"), LOCTEXT("ShelfWonders", "Wonders"), 106.f));
			F::AddH(Middle, Opens(TEXT("Lab"), EEvoShelf::Lab, TEXT("FamilyLab"), LOCTEXT("ShelfLab", "Lab"), 106.f));
			F::AddCanvas(Places, Middle, FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FMargin(0.f), true);
			F::AddCanvas(Places, Opens(TEXT("Lenses"), EEvoShelf::Lenses, TEXT("Lens"), LOCTEXT("ShelfLenses", "Lenses"), 104.f), FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FMargin(-258.f, 0.f, 0.f, 0.f), true);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(Places));
			W.SetRoot(Whole);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Finding animals: the tray, the card at the edge of the screen
	{
		FEvoGlass W(PathOf(TEXT("WBP_FindTray")), UEvoFindTrayWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UOverlay* Whole = W.Make<UOverlay>();
			FEvoGlass::Stretch(Whole->AddChildToOverlay(TrayGlass(W)));
			auto* Row = W.Make<UHorizontalBox>();
			auto Step = [&](const TCHAR* Name, const TCHAR* Icon) { return W.Size(W.Press(Name, W.Sign(nullptr, Icon, 25.f, S.Quiet), EEvoButtonLook::Quiet), 40.f, 56.f); };
			// One line each, whatever the name: cut with three dots.
			auto Short = [&](const TCHAR* Name, float Pixels, const FLinearColor& Colour, Weight Thick)
			{
				UTextBlock* Text = W.Say(Name, FText::GetEmpty(), Pixels, Colour, Thick);
				Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
				return Text;
			};
			F::AddH(Row, Step(TEXT("PreviousButton"), TEXT("Back")), FMargin(12, 0, 8, 0));
			auto* Words = W.Make<UVerticalBox>();
			F::AddV(Words, Short(TEXT("NameText"), S.Heading, S.Ivory, Weight::Medium));
			F::AddV(Words, Short(TEXT("PlaceText"), S.Label, S.Ivory, Weight::Regular));
			F::AddV(Words, W.Say(TEXT("StateText"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, 262.f));
			F::AddH(Row, W.Size(Words, 264.f, 0.f));
			F::AddH(Row, Step(TEXT("NextButton"), TEXT("Next")), FMargin(8, 0, 14, 0));
			F::AddH(Row, W.PressText(TEXT("GoButton"), LOCTEXT("GoThere", "Go there"), EEvoButtonLook::Solid));
			F::AddH(Row, W.PressText(TEXT("SheetButton"), LOCTEXT("SpeciesPage", "Its page"), EEvoButtonLook::Line), FMargin(10, 0, 0, 0));
			F::AddH(Row, W.Make<USpacer>(), FMargin(0.f), true);
			F::AddH(Row, W.Bar(nullptr, 1.f, 74.f, S.Line), FMargin(0, 0, 18, 0));
			struct FSearch { const TCHAR* Name; const TCHAR* Icon; FText Word; };
			const FSearch Searches[] = { { TEXT("Hungry"), TEXT("Hungry"), LOCTEXT("FindHungry", "Hungry") }, { TEXT("Young"), TEXT("Young"), LOCTEXT("FindYoung", "Young") },
				{ TEXT("Hunters"), TEXT("Predator"), LOCTEXT("FindHunters", "Hunters") }, { TEXT("Random"), TEXT("Random"), LOCTEXT("FindRandom", "At random") } };
			for (const FSearch& Search : Searches)
			{
				auto* Inside = W.Make<UHorizontalBox>();
				F::AddH(Inside, W.Sign(*(FString(Search.Name) + TEXT("Sign")), Search.Icon, 19.f, S.Ivory), FMargin(0, 0, 8, 0));
				F::AddH(Inside, W.Say(nullptr, Search.Word, S.Label, S.Ivory));
				F::AddH(Row, W.Size(W.Press(*(FString(Search.Name) + TEXT("Button")), Inside, EEvoButtonLook::Line, FMargin(12.f, 0.f)), 0.f, 44.f), FMargin(0, 0, 8, 0));
			}
			F::AddH(Row, W.Make<USpacer>(), FMargin(5, 0));
			FEvoGlass::Put(Whole, Row, HAlign_Fill, VAlign_Center);
			W.SetRoot(W.Size(Whole, 1120.f, 114.f));
			W.Finish();
		}
	}
	{
		FEvoGlass W(PathOf(TEXT("WBP_EdgeCard")), UEvoEdgeCardWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UOverlay* Whole = W.Make<UOverlay>();
			FEvoGlass::Stretch(Whole->AddChildToOverlay(W.Pane(nullptr, nullptr, FMargin(0.f), false, false)));
			auto* Row = W.Make<UHorizontalBox>();
			F::AddH(Row, W.Sign(TEXT("LeftSign"), TEXT("Back"), 26.f, S.Ivory), FMargin(0, 0, 10, 0));
			F::AddH(Row, W.Portrait(TEXT("Portrait"), 56.f), FMargin(0, 0, 13, 0));
			auto* Words = W.Make<UVerticalBox>();
			F::AddV(Words, W.Say(TEXT("CountText"), FText::GetEmpty(), 24.f, S.Ivory, Weight::Medium));
			F::AddV(Words, W.Say(TEXT("WhereText"), FText::GetEmpty(), S.Caption, S.Quiet), FMargin(0, -3, 0, 0));
			F::AddH(Row, Words);
			F::AddH(Row, W.Sign(TEXT("RightSign"), TEXT("Next"), 26.f, S.Ivory), FMargin(10, 0, 0, 0));
			FEvoGlass::Stretch(Whole->AddChildToOverlay(W.Press(TEXT("Button"), Row, EEvoButtonLook::Quiet, FMargin(16.f, 0.f))));
			W.SetRoot(W.Size(Whole, 0.f, 82.f));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- An animal, tied to its card in the world
	{
		FEvoGlass W(PathOf(TEXT("WBP_AnimalCard")), UEvoAnimalCardWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Inside = 376.f;
			auto* Stack = W.Make<UVerticalBox>();
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.Portrait(TEXT("Portrait"), 76.f, false), FMargin(0, 0, 18, 0));
			auto* Names = W.Make<UVerticalBox>();
			F::AddV(Names, W.Say(TEXT("NameText"), FText::GetEmpty(), 28.f, S.Ivory, Weight::Medium, ETextJustify::Left, 282.f));
			F::AddV(Names, W.Say(TEXT("WhoText"), FText::GetEmpty(), S.Body, S.Ivory, Weight::Regular, ETextJustify::Left, 282.f), FMargin(0, 1, 0, 0));
			F::AddV(Names, W.Say(TEXT("PlaceText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, 282.f), FMargin(0, 1, 0, 0));
			F::AddH(Head, Names);
			F::AddV(Stack, Head);
			F::AddV(Stack, W.Say(TEXT("WantText"), FText::GetEmpty(), 21.f, S.Ivory, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 20, 0, 18));
			for (int32 I = 0; I < 3; ++I)
			{
				auto Numbered = [I](const TCHAR* Name) { return FString::Printf(TEXT("%s%d"), Name, I); };
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Size(W.Say(*Numbered(TEXT("Need")), FText::GetEmpty(), S.Label, S.Ivory), 92.f, 0.f));
				F::AddH(Row, W.Line(*Numbered(TEXT("NeedGauge")), 0.5f), FMargin(0, 0, 14, 0), true);
				F::AddH(Row, W.Size(W.Say(*Numbered(TEXT("NeedWord")), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Right), 92.f, 0.f));
				F::AddV(Stack, W.Size(Row, Inside, 0.f), FMargin(0, I ? 10 : 0, 0, 0));
			}
			F::AddV(Stack, W.Bar(nullptr, Inside, 1.f, S.Line), FMargin(0, 20, 0, 16));
			auto* Family = W.Make<UHorizontalBox>();
			F::AddH(Family, W.Say(TEXT("KinText"), FText::GetEmpty(), S.Label, S.Ivory, Weight::Regular, ETextJustify::Left, 214.f), FMargin(0, 0, 10, 0), true);
			for (int32 I = 0; I < 3; ++I)
			{
				const float Side = I ? 42.f : 50.f;
				F::AddH(Family, W.Size(W.Press(*FString::Printf(TEXT("Kin%d"), I), W.Portrait(*FString::Printf(TEXT("KinPortrait%d"), I), Side), EEvoButtonLook::Quiet), Side, Side), FMargin(6, 0, 0, 0));
			}
			F::AddV(Stack, W.Size(Family, Inside, 0.f));
			auto* Orders = W.Make<UHorizontalBox>();
			F::AddH(Orders, W.PressText(TEXT("MoreButton"), LOCTEXT("KnowMore", "Know more"), EEvoButtonLook::Solid), FMargin(0, 0, 10, 0), true);
			F::AddH(Orders, W.PressText(TEXT("FollowButton"), LOCTEXT("FollowAnimal", "Follow"), EEvoButtonLook::Line, 152.f, 48.f, 0.f, TEXT("FollowText")));
			F::AddV(Stack, W.Size(Orders, Inside, 0.f), FMargin(0, 22, 0, 0));
			W.SetRoot(W.Pane(nullptr, Stack, FMargin(26.f), true));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Choices: a tile (ground, scent), and a question of the laboratory
	{
		FEvoGlass W(PathOf(TEXT("WBP_Pick")), UEvoPickWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UOverlay* Whole = W.Make<UOverlay>();
			UOverlay* Chosen = W.Make<UOverlay>(TEXT("ChosenPart"));
			FEvoGlass::Stretch(Chosen->AddChildToOverlay(W.Bar(nullptr, 0.f, 0.f, S.Veil)));
			FEvoGlass::Put(Chosen, W.Bar(nullptr, 0.f, S.GaugeThickness, S.Glacier), HAlign_Fill, VAlign_Bottom);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(Chosen));
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Sign(TEXT("Sign"), TEXT("Sand"), 27.f, S.Quiet), FMargin(0, 0, 0, 5), HAlign_Center);
			F::AddV(Stack, W.Say(TEXT("Label"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(W.Press(TEXT("Button"), Stack, EEvoButtonLook::Quiet)));
			W.SetRoot(W.Size(Whole, 0.f, 76.f));
			W.Finish();
		}
	}
	{
		// A map on the tray of the lenses: as high as the tray, as wide as its word.
		FEvoGlass W(PathOf(TEXT("WBP_LensTile")), UEvoPickWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UOverlay* Whole = W.Make<UOverlay>();
			UOverlay* Chosen = W.Make<UOverlay>(TEXT("ChosenPart"));
			FEvoGlass::Stretch(Chosen->AddChildToOverlay(W.Bar(nullptr, 0.f, 0.f, S.Veil)));
			FEvoGlass::Put(Chosen, W.Bar(nullptr, 0.f, S.GaugeThickness, S.Glacier), HAlign_Fill, VAlign_Bottom);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(Chosen));
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Sign(TEXT("Sign"), TEXT("Lens"), 29.f, S.Ivory), FMargin(0, 0, 0, 7), HAlign_Center);
			F::AddV(Stack, W.Say(TEXT("Label"), FText::GetEmpty(), S.Label, S.Ivory, Weight::Regular, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			UButton* Button = W.Press(TEXT("Button"), Stack, EEvoButtonLook::Quiet);
			FButtonStyle Look = Button->GetStyle();
			for (FSlateBrush* Brush : { &Look.Normal, &Look.Hovered, &Look.Pressed, &Look.Disabled }) { Brush->OutlineSettings.CornerRadii = FVector4(0., 0., 0., 0.); }
			Button->SetStyle(Look);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(Button));
			USizeBox* Frame = W.Make<USizeBox>(TEXT("Frame"));
			Frame->SetWidthOverride(132.f);
			Frame->SetHeightOverride(114.f);
			Frame->AddChild(Whole);
			W.SetRoot(Frame);
			W.Finish([](UObject* Defaults) { EvoBuilder::SetValue(Defaults, TEXT("bBright"), true); });
		}
	}
	{
		FEvoGlass W(PathOf(TEXT("WBP_Question")), UEvoPickWidget::StaticClass());
		if (W.IsNew())
		{
			UTextBlock* Word = W.Say(TEXT("Label"), FText::GetEmpty(), W.S.Label, W.S.Ivory, Weight::Medium, ETextJustify::Center);
			W.SetRoot(W.Size(W.Press(TEXT("Button"), Word, EEvoButtonLook::Line, FMargin(18.f, 0.f)), 0.f, 46.f));
			W.Finish([](UObject* Defaults) { EvoBuilder::SetValue(Defaults, TEXT("bSolid"), true); });
		}
	}

	// ---------------------------------------------------------------- News: a card, the thread, the large announcement
	{
		FEvoGlass W(PathOf(TEXT("WBP_NewsCard")), UEvoNewsCardWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Words = 242.f;
			auto* Row = W.Make<UHorizontalBox>();
			UOverlay* Who = W.Make<UOverlay>();
			FEvoGlass::Put(Who, W.Portrait(TEXT("Portrait"), 53.f), HAlign_Center, VAlign_Center);
			UOverlay* Alone = W.Make<UOverlay>(TEXT("SignPart"));
			FEvoGlass::Put(Alone, W.Sign(TEXT("Sign"), TEXT("Star"), 32.f, S.Ivory), HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Who, Alone, HAlign_Center, VAlign_Center);
			F::AddH(Row, W.Size(Who, 53.f, 53.f), FMargin(0, 0, 16, 0));
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(TEXT("TitleText"), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium, ETextJustify::Left, Words));
			F::AddV(Stack, W.Say(TEXT("LineText"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, Words), FMargin(0, 2, 0, 0));
			F::AddH(Row, W.Size(Stack, Words + 4.f, 0.f), FMargin(0.f), true);
			F::AddH(Row, W.Sign(TEXT("Chevron"), TEXT("Next"), 22.f, S.Quiet), FMargin(10, 0, 0, 0));
			UButton* Button = W.Press(TEXT("Button"), Row, EEvoButtonLook::Quiet, FMargin(16.f, 12.f, 12.f, 12.f));
			FButtonStyle Look = Button->GetStyle();
			for (FSlateBrush* Brush : { &Look.Normal, &Look.Hovered, &Look.Pressed, &Look.Disabled }) { Brush->OutlineSettings.CornerRadii = FVector4(S.GlassRadius, S.GlassRadius, S.GlassRadius, S.GlassRadius); }
			Button->SetStyle(Look);
			W.SetRoot(W.Size(W.Pane(nullptr, Button, FMargin(0.f), false, false), 390.f, 0.f));
			W.Finish();
		}
	}
	{
		FEvoGlass W(PathOf(TEXT("WBP_NewsThread")), UEvoNewsThreadWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			auto* Stack = W.Make<UVerticalBox>();
			// The space between two cards goes with the card: a free place leaves no gap.
			for (int32 I = 0; I < 3; ++I) { F::AddV(Stack, W.Child(ClassOf(TEXT("WBP_NewsCard")), *FString::Printf(TEXT("Card%d"), I)), FMargin(0, 0, 0, 12), HAlign_Right); }
			UButton* Button = W.Press(TEXT("LineButton"), W.Say(TEXT("LineText"), FText::GetEmpty(), S.Label, S.Ivory, Weight::Regular, ETextJustify::Right, 356.f), EEvoButtonLook::Quiet, FMargin(16.f, 8.f));
			FButtonStyle Look = Button->GetStyle();
			for (FSlateBrush* Brush : { &Look.Normal, &Look.Hovered, &Look.Pressed, &Look.Disabled }) { Brush->OutlineSettings.CornerRadii = FVector4(19., 19., 19., 19.); }
			Button->SetStyle(Look);
			F::AddV(Stack, W.Pane(TEXT("LinePart"), Button, FMargin(0.f), false, false, 19.f), FMargin(0.f), HAlign_Right);
			W.SetRoot(Stack);
			W.Finish();
		}
	}
	{
		FEvoGlass W(PathOf(TEXT("WBP_Banner")), UEvoBannerWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Words = 506.f;
			UOverlay* Both = W.Make<UOverlay>();

			// ---- Large: the animal on the left, a little out of the pane; what happened; the way there and the reason
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(TEXT("KickerText"), FText::GetEmpty(), S.Body, S.Glacier, Weight::Regular, ETextJustify::Left, Words - 30.f));
			F::AddV(Stack, W.Say(TEXT("TitleText"), FText::GetEmpty(), 42.f, S.Ivory, Weight::Medium, ETextJustify::Left, Words), FMargin(0, 3, 0, 3));
			F::AddV(Stack, W.Say(TEXT("SubtitleText"), FText::GetEmpty(), 20.f, S.Ivory, Weight::Regular, ETextJustify::Left, Words));
			auto* Answers = W.Make<UHorizontalBox>(TEXT("Answers"));
			auto Named = [&W](const TCHAR* Name, UWidget* Content) { UOverlay* Part = W.Make<UOverlay>(Name); FEvoGlass::Put(Part, Content, HAlign_Fill, VAlign_Fill); return Part; };
			F::AddH(Answers, Named(TEXT("GoPart"), W.PressText(TEXT("GoButton"), LOCTEXT("GoAndSee", "Go and see"), EEvoButtonLook::Solid)), FMargin(0, 0, 12, 0));
			F::AddH(Answers, Named(TEXT("WhyPart"), W.PressText(TEXT("WhyButton"), LOCTEXT("Why", "Why?"), EEvoButtonLook::Line)));
			F::AddV(Stack, Answers, FMargin(0, 20, 0, 0));
			UOverlay* Whole = W.Make<UOverlay>(TEXT("Whole"));
			FEvoGlass::Stretch(Whole->AddChildToOverlay(W.Pane(nullptr, W.Size(W.Make<USpacer>(), 0.f, 0.f), FMargin(0.f))));
			FEvoGlass::Put(Whole, W.Size(Stack, Words, 0.f), HAlign_Left, VAlign_Center, FMargin(334.f, 26.f, 34.f, 28.f));
			FEvoGlass::Put(Whole, W.Picture(TEXT("Figure"), nullptr, 340.f, 204.f, FLinearColor::White), HAlign_Left, VAlign_Center, FMargin(-44.f, 0.f, 0.f, 0.f));
			UOverlay* Alone = W.Make<UOverlay>(TEXT("SignPart"));
			FEvoGlass::Put(Alone, W.Sign(TEXT("Sign"), TEXT("Star"), 92.f, S.Glacier), HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Whole, W.Size(Alone, 300.f, 130.f), HAlign_Left, VAlign_Center, FMargin(17.f, 0.f, 0.f, 0.f));
			FEvoGlass::Put(Whole, W.PressSign(TEXT("CloseButton"), TEXT("Close"), 22.f, EEvoButtonLook::Quiet, 40.f), HAlign_Right, VAlign_Top, FMargin(0.f, 12.f, 12.f, 0.f));
			FEvoGlass::Put(Both, W.Size(Whole, 880.f, 0.f), HAlign_Center, VAlign_Top);

			// ---- In front of a dialog: a strip
			auto* Row = W.Make<UHorizontalBox>();
			UOverlay* Who = W.Make<UOverlay>();
			FEvoGlass::Put(Who, W.Portrait(TEXT("StripPortrait"), 44.f), HAlign_Center, VAlign_Center);
			FEvoGlass::Put(Who, W.Sign(TEXT("StripSign"), TEXT("Star"), 28.f, S.Glacier), HAlign_Center, VAlign_Center);
			F::AddH(Row, W.Size(Who, 44.f, 44.f), FMargin(0, 0, 14, 0));
			auto* Lines = W.Make<UVerticalBox>();
			F::AddV(Lines, W.Say(TEXT("StripKicker"), FText::GetEmpty(), S.Caption, S.Glacier));
			F::AddV(Lines, W.Say(TEXT("StripTitle"), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium, ETextJustify::Left, 560.f));
			F::AddH(Row, Lines);
			UOverlay* Strip = W.Pane(TEXT("Strip"), Row, FMargin(16.f, 9.f, 22.f, 9.f), true, false);
			Strip->SetVisibility(ESlateVisibility::Collapsed);
			FEvoGlass::Put(Both, Strip, HAlign_Center, VAlign_Top);
			W.SetRoot(Both);
			UMaterialInterface* Material = LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIAnimal"));
			W.Finish([Material](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("FigureMaterial"), Material); });
		}
	}

	// ---------------------------------------------------------------- The pause: a column of glass on the left, the world grey and blurred
	{
		FEvoGlass W(PathOf(TEXT("WBP_PauseMenu")), UEvoPauseMenuWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Wide = 640.f, Inside = 472.f, High = 58.f;
			UCanvasPanel* Canvas = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
			const FAnchors Everywhere(0.f, 0.f, 1.f, 1.f), LeftEdge(0.f, 0.f, 0.f, 1.f), Low(0.f, 1.f);
			UBackgroundBlur* Blur = W.Make<UBackgroundBlur>();
			Blur->SetBlurStrength(3.f);
			F::AddCanvas(Canvas, Blur, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			// It also stops every click on its way to the planet.
			UImage* Veil = W.Bar(TEXT("Veil"), 64.f, 64.f, FLinearColor(0.f, 0.f, 0.f, 0.4f));
			Veil->SetVisibility(ESlateVisibility::Visible);
			F::AddCanvas(Canvas, Veil, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- The menu
			UCanvasPanel* Column = W.Make<UCanvasPanel>(TEXT("Column"));
			UBackgroundBlur* Frost = W.Make<UBackgroundBlur>();
			Frost->SetBlurStrength(S.GlassBlur);
			F::AddCanvas(Column, Frost, LeftEdge, FVector2D(0.f, 0.f), FMargin(0.f, 0.f, Wide, 0.f), false);
			F::AddCanvas(Column, W.Bar(nullptr, 64.f, 64.f, UEvoUIStyle::WithAlpha(S.Night, S.GlassOpacity)), LeftEdge, FVector2D(0.f, 0.f), FMargin(0.f, 0.f, Wide, 0.f), false);
			F::AddCanvas(Column, W.Bar(nullptr, 1.f, 64.f, S.Line), LeftEdge, FVector2D(0.f, 0.f), FMargin(Wide - 1.f, 0.f, 1.f, 0.f), false);
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(nullptr, LOCTEXT("PauseTitle", "Pause"), 104.f, S.Ivory), FMargin(-4, 0, 0, 34));
			auto* Resume = W.Make<UHorizontalBox>();
			F::AddH(Resume, W.Say(nullptr, LOCTEXT("Resume", "Resume"), S.Title, S.Night, Weight::Medium), FMargin(28, 0, 0, 0), true);
			UBorder* Cap = W.Make<UBorder>();
			Cap->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, S.ButtonRadius, S.Night, S.LineWidth));
			Cap->SetPadding(FMargin(11.f, 3.f));
			Cap->SetContent(W.Say(nullptr, LOCTEXT("KeyEscape", "Esc"), S.Caption, S.Night));
			F::AddH(Resume, Cap, FMargin(0, 0, 28, 0));
			F::AddV(Stack, W.Size(W.Press(TEXT("ResumeButton"), W.Size(Resume, Inside, 0.f), EEvoButtonLook::Solid), Inside, 96.f), FMargin(0, 0, 0, 18));
			// A line of the menu: its word, a value or a key on the right, a thin line under it.
			auto Entry = [&](const TCHAR* Name, const FText& Label, const TCHAR* Value = nullptr, UWidget* Key = nullptr, const TCHAR* Part = nullptr)
			{
				auto* Row = W.Make<UHorizontalBox>();
				F::AddH(Row, W.Say(nullptr, Label, 24.f, S.Ivory), FMargin(0.f), true);
				if (Value) { F::AddH(Row, W.Say(Value, FText::GetEmpty(), S.Label, S.Quiet), FMargin(14, 0, 0, 0)); }
				if (Key) { F::AddH(Row, Key); }
				UOverlay* Whole = W.Make<UOverlay>(Part);
				FEvoGlass::Put(Whole, W.Size(W.Press(Name, W.Size(Row, Inside, 0.f), EEvoButtonLook::Quiet), Inside, High), HAlign_Fill, VAlign_Fill);
				FEvoGlass::Put(Whole, W.Bar(nullptr, Inside, 1.f, S.Line), HAlign_Fill, VAlign_Bottom);
				F::AddV(Stack, Whole);
			};
			Entry(TEXT("SaveButton"), LOCTEXT("KeepGame", "Keep the game"));
			Entry(TEXT("LoadButton"), LOCTEXT("LastSave", "Last save"), TEXT("LoadValue"), nullptr, TEXT("LoadPart"));
			Entry(TEXT("BeforeButton"), LOCTEXT("BeforeChange", "Before the transformation"), TEXT("BeforeValue"), nullptr, TEXT("BeforePart"));
			Entry(TEXT("RestartButton"), LOCTEXT("StartAgain", "Start again"));
			Entry(TEXT("ObserveButton"), LOCTEXT("ObserveMenu", "Watch without the interface"), nullptr, W.KeyCap(LOCTEXT("ObserveKey", "P")));
			Entry(TEXT("TextSizeButton"), LOCTEXT("TextSizeLine", "Size of the text"), TEXT("TextSizeValue"));
			Entry(TEXT("AutoPauseButton"), LOCTEXT("AutoPauseLine", "Stop time on major events"), TEXT("AutoPauseValue"));
			Entry(TEXT("MainMenuButton"), LOCTEXT("MainMenu", "Main menu"));
			F::AddCanvas(Column, Stack, FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FMargin(96.f, 74.f, 0.f, 0.f), true);
			auto* Foot = W.Make<UVerticalBox>();
			F::AddV(Foot, W.Say(TEXT("StatusText"), FText::GetEmpty(), S.Body, S.Ivory, Weight::Medium, ETextJustify::Left, Inside), FMargin(0, 0, 0, 6));
			F::AddV(Foot, W.Say(TEXT("KeptText"), FText::GetEmpty(), S.Body, S.Quiet, Weight::Regular, ETextJustify::Left, Inside));
			F::AddCanvas(Column, Foot, Low, FVector2D(0.f, 1.f), FMargin(96.f, -44.f, 0.f, 0.f), true);
			F::AddCanvas(Canvas, Column, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- The question, over a darker world
			UCanvasPanel* Question = W.Make<UCanvasPanel>(TEXT("QuestionPart"));
			F::AddCanvas(Question, W.Bar(nullptr, 64.f, 64.f, FLinearColor(0.f, 0.f, 0.f, 0.42f)), Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			auto* Asked = W.Make<UVerticalBox>();
			UUserWidget* Planet = W.Child(ClassOf(TEXT("WBP_MiniPlanet")), TEXT("QuestionPlanet"));
			EvoBuilder::SetObject(Planet, TEXT("GlobeMaterial"), LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIGlobe")));
			EvoBuilder::SetValue(Planet, TEXT("bBare"), true);
			Planet->SetVisibility(ESlateVisibility::HitTestInvisible);
			F::AddV(Asked, W.Size(Planet, 218.f, 218.f), FMargin(0, 0, 0, 22), HAlign_Center);
			F::AddV(Asked, W.Say(TEXT("QuestionTitle"), FText::GetEmpty(), 46.f, S.Ivory, Weight::Regular, ETextJustify::Center, 680.f), FMargin(0.f), HAlign_Center);
			F::AddV(Asked, W.Say(TEXT("QuestionText"), FText::GetEmpty(), 21.f, S.Quiet, Weight::Regular, ETextJustify::Center, 660.f), FMargin(0, 14, 0, 34), HAlign_Center);
			auto* Answers = W.Make<UHorizontalBox>();
			F::AddH(Answers, W.PressText(TEXT("StayButton"), LOCTEXT("StayHere", "Stay here"), EEvoButtonLook::Line, 0.f, S.Heading + 36.f, 21.f), FMargin(0, 0, 12, 0));
			F::AddH(Answers, W.PressText(TEXT("ConfirmButton"), LOCTEXT("Confirm", "Yes"), EEvoButtonLook::Solid, 0.f, S.Heading + 36.f, 21.f, TEXT("ConfirmText")));
			F::AddV(Asked, Answers, FMargin(0.f), HAlign_Center);
			F::AddCanvas(Question, W.Pane(nullptr, W.Size(Asked, 680.f, 0.f), FMargin(60.f, 44.f, 60.f, 48.f), true), FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f), true);
			F::AddCanvas(Canvas, Question, Everywhere, FVector2D(0.f, 0.f), FMargin(0.f), false);
			Question->SetVisibility(ESlateVisibility::Collapsed);
			W.SetRoot(Canvas);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Lenses: the tray, the two legends, the place under the mouse
	{
		FEvoGlass W(PathOf(TEXT("WBP_LensTray")), UEvoLensTrayWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UOverlay* Whole = W.Make<UOverlay>();
			FEvoGlass::Stretch(Whole->AddChildToOverlay(TrayGlass(W)));
			auto* Row = W.Make<UHorizontalBox>();
			auto Step = [&](const TCHAR* Name, const TCHAR* Icon) { return W.Size(W.Press(Name, W.Sign(nullptr, Icon, 25.f, S.Quiet), EEvoButtonLook::Quiet), 36.f, 56.f); };
			F::AddH(Row, Step(TEXT("PreviousButton"), TEXT("Back")), FMargin(10, 0, 6, 0));
			auto* Words = W.Make<UVerticalBox>();
			F::AddV(Words, W.Say(TEXT("FamilyText"), FText::GetEmpty(), 23.f, S.Ivory, Weight::Medium), FMargin(0, 0, 0, 4));
			auto* Key = W.Make<UHorizontalBox>();
			F::AddH(Key, W.KeyCap(FText::AsCultureInvariant(TEXT("H"))), FMargin(0, 0, 8, 0));
			F::AddH(Key, W.Say(nullptr, LOCTEXT("NextMap", "next map"), S.Caption, S.Quiet));
			F::AddV(Words, Key);
			F::AddH(Row, W.Size(Words, 130.f, 0.f));
			F::AddH(Row, Step(TEXT("NextButton"), TEXT("Next")), FMargin(4, 0, 12, 0));
			F::AddH(Row, W.Bar(nullptr, 1.f, 74.f, S.Line));
			UOverlay* Room = W.Make<UOverlay>();
			FEvoGlass::Put(Room, W.Make<UHorizontalBox>(TEXT("TileBox")), HAlign_Center, VAlign_Fill);
			F::AddH(Row, Room, FMargin(0.f), true, VAlign_Fill);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(Row));
			W.SetRoot(W.Size(Whole, 1120.f, 114.f));
			UClass* TileClass = ClassOf(TEXT("WBP_LensTile"));
			W.Finish([TileClass](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("TileClass"), TileClass); });
		}
	}
	// Scale with its bounds, and swatches for a map painted by kinds: in both legends.
	auto ScalePart = [](FEvoGlass& W, UVerticalBox* Stack, float Width, bool bMiddle)
	{
		const UEvoUIStyle& S = W.S;
		auto* Part = W.Make<UVerticalBox>(TEXT("ScalePart"));
		UEvoTrack* Scale = W.Line(TEXT("Scale"), 0.f);
		Scale->Thickness = 6.f;
		F::AddV(Part, Scale);
		UCanvasPanel* Bounds = W.Make<UCanvasPanel>();
		F::AddCanvas(Bounds, W.Say(TEXT("LowText"), FText::GetEmpty(), S.Caption, S.Quiet), FAnchors(0.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f), true);
		F::AddCanvas(Bounds, W.Say(TEXT("HighText"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Right), FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FMargin(0.f), true);
		if (bMiddle) { F::AddCanvas(Bounds, W.Say(TEXT("MiddleText"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Center), FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FMargin(0.f), true); }
		F::AddV(Part, W.Size(Bounds, 0.f, 25.f), FMargin(0, 6, 0, 0));
		auto* Row = W.Make<UHorizontalBox>();
		if (bMiddle) { F::AddH(Row, W.Size(W.Make<USpacer>(TEXT("ScaleIndent")), 0.f, 1.f)); }
		F::AddH(Row, Part, FMargin(0.f), true);
		F::AddV(Stack, W.Size(Row, Width, 0.f));
		UWrapBox* Kinds = W.Make<UWrapBox>();
		Kinds->SetInnerSlotPadding(FVector2D(20.f, 6.f));
		Kinds->SetExplicitWrapSize(true);
		Kinds->SetWrapSize(Width);
		for (int32 I = 0; I < 8; ++I)
		{
			auto* Kind = W.Make<UHorizontalBox>(*FString::Printf(TEXT("Kind%d"), I));
			F::AddH(Kind, W.Bar(*FString::Printf(TEXT("KindSwatch%d"), I), 17.f, 17.f, S.Ivory), FMargin(0, 1, 8, 0));
			F::AddH(Kind, W.Say(*FString::Printf(TEXT("KindText%d"), I), FText::GetEmpty(), S.Label, S.Ivory));
			Kind->SetVisibility(ESlateVisibility::Collapsed);
			Kinds->AddChildToWrapBox(Kind);
		}
		F::AddV(Stack, W.Size(Kinds, Width, 0.f));
	};
	{
		FEvoGlass W(PathOf(TEXT("WBP_LensLegend")), UEvoLensLegendWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Inside = 328.f;
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(TEXT("NameText"), FText::GetEmpty(), 26.f, S.Ivory, Weight::Medium, ETextJustify::Left, Inside));
			F::AddV(Stack, W.Say(TEXT("NoteText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 5, 0, 18));
			for (int32 I = 0; I < 5; ++I)
			{
				auto* Row = W.Make<UHorizontalBox>(*FString::Printf(TEXT("Row%d"), I));
				F::AddH(Row, W.Portrait(*FString::Printf(TEXT("RowPortrait%d"), I), 44.f), FMargin(0, 0, 14, 0));
				UEvoTrack* Range = W.Line(*FString::Printf(TEXT("RowRange%d"), I), 0.5f);
				Range->Thickness = 5.f;
				F::AddH(Row, Range, FMargin(0.f), true);
				Row->SetVisibility(ESlateVisibility::Collapsed);
				F::AddV(Stack, W.Size(Row, Inside, 0.f), FMargin(0, 0, 0, 10));
			}
			ScalePart(W, Stack, Inside, true);
			W.SetRoot(W.Size(W.Pane(nullptr, Stack, FMargin(26.f, 24.f, 26.f, 18.f)), 380.f, 0.f));
			W.Finish();
		}
	}
	{
		FEvoGlass W(PathOf(TEXT("WBP_LensKey")), UEvoLensLegendWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Inside = 222.f;
			auto* Stack = W.Make<UVerticalBox>();
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.Say(TEXT("NameText"), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium, ETextJustify::Left, 186.f), FMargin(0.f), true);
			F::AddH(Head, W.PressSign(TEXT("CloseButton"), TEXT("Close"), 20.f, EEvoButtonLook::Quiet, 30.f), FMargin(4, 0, -7, 0), false, VAlign_Top);
			F::AddV(Stack, W.Size(Head, Inside, 0.f), FMargin(0, 0, 0, 9));
			ScalePart(W, Stack, Inside, false);
			W.SetRoot(W.Pane(nullptr, Stack, FMargin(18.f, 12.f, 18.f, 8.f), false, false));
			W.Finish();
		}
	}
	{
		FEvoGlass W(PathOf(TEXT("WBP_PlaceCard")), UEvoPlaceCardWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Inside = 374.f, Column = 110.f, Heads = 104.f;
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(TEXT("TitleText"), FText::GetEmpty(), S.Title, S.Ivory, Weight::Medium, ETextJustify::Left, Inside));
			F::AddV(Stack, W.Say(TEXT("WhereText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 3, 0, 18));
			auto* Gauges = W.Make<UHorizontalBox>();
			for (int32 I = 0; I < 3; ++I)
			{
				auto Numbered = [I](const TCHAR* Name) { return FString::Printf(TEXT("%s%d"), Name, I); };
				auto* One = W.Make<UVerticalBox>();
				auto* Value = W.Make<UHorizontalBox>();
				F::AddH(Value, W.Sign(*Numbered(TEXT("GaugeSign")), TEXT("Thermometer"), 21.f, S.Ivory), FMargin(0, 0, 6, 0));
				F::AddH(Value, W.Say(*Numbered(TEXT("GaugeValue")), FText::GetEmpty(), 22.f, S.Ivory, Weight::Medium));
				F::AddV(One, Value);
				UEvoTrack* Gauge = W.Line(*Numbered(TEXT("Gauge")), 0.5f);
				Gauge->bPointer = true;
				Gauge->Thickness = 4.f;
				F::AddV(One, Gauge, FMargin(0, 2, 0, 1));
				F::AddV(One, W.Say(*Numbered(TEXT("GaugeWord")), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, Column + 4.f));
				F::AddH(Gauges, W.Size(One, Column, 0.f), FMargin(I ? 22 : 0, 0, 0, 0), false, VAlign_Top);
			}
			F::AddV(Stack, Gauges);
			F::AddV(Stack, W.Say(TEXT("LensText"), FText::GetEmpty(), S.Label, S.Glacier, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 14, 0, 0));
			F::AddV(Stack, W.Bar(nullptr, Inside, 1.f, S.Line), FMargin(0, 18, 0, 14));
			auto* Eaten = W.Make<UHorizontalBox>();
			F::AddH(Eaten, W.Size(W.Say(nullptr, LOCTEXT("ToEat", "To eat"), S.Body, S.Quiet), Heads, 0.f), FMargin(0.f), false, VAlign_Top);
			UWrapBox* Foods = W.Make<UWrapBox>();
			Foods->SetInnerSlotPadding(FVector2D(18.f, 4.f));
			Foods->SetExplicitWrapSize(true);
			Foods->SetWrapSize(Inside - Heads);
			for (int32 I = 0; I < 4; ++I)
			{
				auto* Food = W.Make<UHorizontalBox>(*FString::Printf(TEXT("Food%d"), I));
				F::AddH(Food, W.Sign(*FString::Printf(TEXT("FoodSign%d"), I), TEXT("Grass"), 21.f, S.Ivory), FMargin(0, 0, 7, 0));
				F::AddH(Food, W.Say(*FString::Printf(TEXT("FoodName%d"), I), FText::GetEmpty(), S.Body, S.Ivory));
				Foods->AddChildToWrapBox(Food);
			}
			Foods->AddChildToWrapBox(W.Say(TEXT("NoFoodText"), LOCTEXT("NoFood", "nothing"), S.Body, S.Ivory));
			F::AddH(Eaten, W.Size(Foods, Inside - Heads, 0.f), FMargin(0.f), false, VAlign_Top);
			F::AddV(Stack, Eaten);
			auto* Living = W.Make<UHorizontalBox>();
			F::AddH(Living, W.Size(W.Say(nullptr, LOCTEXT("CouldLive", "Could live there"), S.Body, S.Quiet, Weight::Regular, ETextJustify::Left, Heads - 6.f), Heads, 0.f));
			for (int32 I = 0; I < 5; ++I) { F::AddH(Living, W.Portrait(*FString::Printf(TEXT("Portrait%d"), I), 46.f), FMargin(0, 0, 7, 0)); }
			F::AddH(Living, W.Say(TEXT("NobodyText"), LOCTEXT("Nobody", "nobody, as they are now"), S.Body, S.Ivory));
			F::AddV(Stack, Living, FMargin(0, 10, 0, 0));
			F::AddV(Stack, W.Say(TEXT("LivingText"), FText::GetEmpty(), S.Label, S.Ivory, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 12, 0, 0));
			F::AddV(Stack, W.Say(TEXT("EffectsText"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 8, 0, 0));
			W.SetRoot(W.Pane(nullptr, Stack, FMargin(28.f, 24.f), true));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- One setting: name, value in words, slider; or a row of tiles
	auto SetPictures = [](UObject* Setting)
	{
		const TPair<const TCHAR*, const TCHAR*> Pairs[] = { { TEXT("Sand"), TEXT("Sand") }, { TEXT("Rock"), TEXT("Rock") }, { TEXT("Dunes"), TEXT("Dunes") }, { TEXT("Mud"), TEXT("Mud") }, { TEXT("Snow"), TEXT("Snow") },
			{ TEXT("Soil"), TEXT("Soil") }, { TEXT("Relief"), TEXT("Relief") }, { TEXT("Prey"), TEXT("Prey") }, { TEXT("Carcass"), TEXT("Carcass") }, { TEXT("Mate"), TEXT("Heart") }, { TEXT("Territory"), TEXT("Territory") } };
		TMap<FName, TObjectPtr<UTexture2D>>& Pictures = CastChecked<UEvoSettingWidget>(Setting)->Pictures;
		Pictures.Reset();
		for (const auto& Pair : Pairs) { Pictures.Add(Pair.Key, SignTexture(Pair.Value)); }
	};
	{
		FEvoGlass W(PathOf(TEXT("WBP_Setting")), UEvoSettingWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			auto* Slider = W.Make<UVerticalBox>(TEXT("SliderPart"));
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.Say(TEXT("NameText"), FText::GetEmpty(), S.Label, S.Ivory), FMargin(0, 0, 14, 0));
			F::AddH(Head, W.Make<USpacer>(), FMargin(0.f), true);
			F::AddH(Head, W.Say(TEXT("ReadingText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Right));
			UButton* Name = W.Press(TEXT("NameButton"), nullptr, EEvoButtonLook::Quiet);
			UButtonSlot* Inside = CastChecked<UButtonSlot>(Name->AddChild(Head));
			Inside->SetPadding(FMargin(0.f));
			Inside->SetHorizontalAlignment(HAlign_Fill);
			F::AddV(Slider, Name);
			// The line is as wide as the words: the round handle goes past them on both sides.
			F::AddV(Slider, W.Line(TEXT("Track"), 0.5f, true), FMargin(-8, 1, -8, 0));
			UOverlay* Whole = W.Make<UOverlay>();
			FEvoGlass::Put(Whole, Slider, HAlign_Fill, VAlign_Center);
			FEvoGlass::Put(Whole, W.Make<UHorizontalBox>(TEXT("TileBox")), HAlign_Fill, VAlign_Center);
			USizeBox* Frame = W.Make<USizeBox>(TEXT("Frame"));
			Frame->SetWidthOverride(200.f);
			Frame->AddChild(Whole);
			W.SetRoot(Frame);
			UClass* PickClass = ClassOf(TEXT("WBP_Pick"));
			W.Finish([PickClass, &SetPictures](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("PickClass"), PickClass); SetPictures(Defaults); });
		}
	}

	// ---------------------------------------------------------------- Tray of the tools: one tile, then the whole
	{
		FEvoGlass W(PathOf(TEXT("WBP_ToolTile")), UEvoToolTileWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UOverlay* Inside = W.Make<UOverlay>();
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Sign(TEXT("Sign"), TEXT("Rain"), 30.f, S.Ivory), FMargin(0, 0, 0, 6), HAlign_Center);
			F::AddV(Stack, W.Say(TEXT("Label"), FText::GetEmpty(), S.Label, S.Ivory, Weight::Regular, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			FEvoGlass::Put(Inside, Stack, HAlign_Fill, VAlign_Center, FMargin(0, 6, 0, 0));
			auto* Price = W.Make<UHorizontalBox>(TEXT("PricePart"));
			F::AddH(Price, W.Sign(nullptr, TEXT("Star"), 15.f, S.Glacier), FMargin(0, 0, 4, 0));
			F::AddH(Price, W.Say(TEXT("PriceText"), FText::GetEmpty(), S.Caption, S.Glacier, Weight::Medium));
			FEvoGlass::Put(Inside, Price, HAlign_Right, VAlign_Top, FMargin(0, 8, 10, 0));
			FEvoGlass::Put(Inside, W.Sign(TEXT("LockSign"), TEXT("Lock"), 17.f, S.Quiet), HAlign_Right, VAlign_Top, FMargin(0, 12, 14, 0));
			FEvoGlass::Put(Inside, W.Bar(TEXT("Mark"), 0.f, S.GaugeThickness, S.Glacier), HAlign_Fill, VAlign_Bottom);
			UButton* Button = W.Press(TEXT("Button"), nullptr, EEvoButtonLook::Quiet);
			FButtonStyle Look = Button->GetStyle();
			for (FSlateBrush* Brush : { &Look.Normal, &Look.Hovered, &Look.Pressed, &Look.Disabled }) { Brush->OutlineSettings.CornerRadii = FVector4(0., 0., 0., 0.); }
			Button->SetStyle(Look);
			UButtonSlot* Fill = CastChecked<UButtonSlot>(Button->AddChild(Inside));
			Fill->SetPadding(FMargin(0.f));
			Fill->SetHorizontalAlignment(HAlign_Fill);
			Fill->SetVerticalAlignment(VAlign_Fill);
			USizeBox* Frame = W.Make<USizeBox>(TEXT("Frame"));
			Frame->SetWidthOverride(122.f);
			Frame->SetHeightOverride(114.f);
			Frame->AddChild(Button);
			W.SetRoot(Frame);
			W.Finish();
		}
	}
	{
		FEvoGlass W(PathOf(TEXT("WBP_ToolTray")), UEvoToolTrayWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			UOverlay* Whole = W.Make<UOverlay>();
			FEvoGlass::Stretch(Whole->AddChildToOverlay(TrayGlass(W)));

			UOverlay* List = W.Make<UOverlay>(TEXT("ListPart"));
			FEvoGlass::Put(List, W.Make<UHorizontalBox>(TEXT("TileBox")), HAlign_Center, VAlign_Fill);
			FEvoGlass::Put(List, W.Say(TEXT("EmptyText"), LOCTEXT("NoTool", "This planet has no tool of this kind."), S.Body, S.Quiet), HAlign_Center, VAlign_Center);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(List));

			auto* Settings = W.Make<UHorizontalBox>(TEXT("SettingsPart"));
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.Size(W.Press(TEXT("BackButton"), W.Sign(nullptr, TEXT("Back"), 24.f, S.Quiet), EEvoButtonLook::Quiet), 40.f, 52.f), FMargin(8, 0, 12, 0));
			auto* Named = W.Make<UHorizontalBox>(TEXT("Head"));
			F::AddH(Named, W.Sign(TEXT("ToolSign"), TEXT("Heat"), 28.f, S.Ivory), FMargin(0, 0, 13, 0));
			F::AddH(Named, W.Say(TEXT("ToolName"), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium, ETextJustify::Left, 128.f));
			F::AddH(Head, Named);
			F::AddH(Settings, W.Size(Head, 238.f, 0.f));
			F::AddH(Settings, W.Bar(nullptr, 1.f, 74.f, S.Line), FMargin(0, 0, 24, 0));
			UOverlay* Room = W.Make<UOverlay>();
			auto* Row = W.Make<UHorizontalBox>();
			F::AddH(Row, W.Make<UHorizontalBox>(TEXT("SettingBox")));
			auto* Words = W.Make<UVerticalBox>(TEXT("WordsPart"));
			F::AddV(Words, W.Say(TEXT("WordsText"), FText::GetEmpty(), S.Label, S.Ivory, Weight::Regular, ETextJustify::Left, 690.f));
			F::AddV(Words, W.Say(TEXT("UseText"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, 690.f), FMargin(0, 4, 0, 0));
			F::AddH(Row, Words, FMargin(8, 0, 0, 0));
			auto* Plateau = W.Make<UVerticalBox>(TEXT("PlateauPart"));
			auto* PlateauHead = W.Make<UHorizontalBox>();
			F::AddH(PlateauHead, W.Say(nullptr, LOCTEXT("Plateau", "Plateau"), S.Label, S.Ivory), FMargin(0, 0, 10, 0));
			F::AddH(PlateauHead, W.Say(TEXT("PlateauText"), FText::GetEmpty(), S.Label, S.Quiet));
			F::AddV(Plateau, PlateauHead);
			F::AddV(Plateau, W.Say(TEXT("PlateauHelp"), LOCTEXT("PlateauHelp", "Alt + click to pick"), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, 192.f), FMargin(0, 6, 0, 0));
			F::AddV(Plateau, W.Size(W.Press(TEXT("ReleaseButton"), W.Say(nullptr, LOCTEXT("PlateauRelease", "Release"), S.Caption, S.Glacier), EEvoButtonLook::Quiet, FMargin(6.f, 0.f)), 0.f, 28.f), FMargin(-6, 2, 0, 0), HAlign_Left);
			F::AddH(Row, W.Size(Plateau, 196.f, 0.f), FMargin(28, 0, 0, 0));
			FEvoGlass::Put(Room, Row, HAlign_Left, VAlign_Center);

			auto* Undo = W.Make<UHorizontalBox>();
			F::AddH(Undo, W.Sign(TEXT("UndoSign"), TEXT("Undo"), 22.f, S.Ivory), FMargin(0, 0, 10, 0));
			F::AddH(Undo, W.Say(TEXT("UndoText"), LOCTEXT("UndoWord", "Undo"), S.Body, S.Ivory, Weight::Medium));
			USizeBox* UndoPart = W.Make<USizeBox>(TEXT("UndoPart"));
			UndoPart->SetWidthOverride(144.f);
			UndoPart->SetHeightOverride(48.f);
			UndoPart->AddChild(W.Press(TEXT("UndoButton"), Undo, EEvoButtonLook::Line));
			FEvoGlass::Put(Room, UndoPart, HAlign_Right, VAlign_Center);
			auto* Price = W.Make<UHorizontalBox>(TEXT("PricePart"));
			F::AddH(Price, W.Sign(nullptr, TEXT("Star"), 19.f, S.Glacier), FMargin(0, 0, 5, 0));
			F::AddH(Price, W.Say(TEXT("PriceText"), FText::GetEmpty(), 24.f, S.Glacier, Weight::Medium));
			FEvoGlass::Put(Room, Price, HAlign_Right, VAlign_Center);

			auto* Global = W.Make<UVerticalBox>(TEXT("GlobalPart"));
			auto* Orders = W.Make<UHorizontalBox>();
			F::AddH(Orders, W.PressText(TEXT("GiveUpButton"), LOCTEXT("GiveUp", "Give up"), EEvoButtonLook::Line, 0.f, 46.f), FMargin(0, 0, 10, 0));
			F::AddH(Orders, W.PressText(TEXT("ApplyButton"), LOCTEXT("Apply", "Apply"), EEvoButtonLook::Solid, 0.f, 46.f, 0.f, TEXT("ApplyText")));
			F::AddV(Global, Orders, FMargin(0.f), HAlign_Right);
			auto* Keep = W.Make<UHorizontalBox>();
			UOverlay* Box = W.Make<UOverlay>();
			UBorder* Square = W.Make<UBorder>();
			Square->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 3.f, UEvoUIStyle::WithAlpha(S.Ivory, 0.6f), 1.f));
			FEvoGlass::Stretch(Box->AddChildToOverlay(Square));
			FEvoGlass::Put(Box, W.Sign(TEXT("KeepMark"), TEXT("Check"), 16.f, S.Glacier), HAlign_Center, VAlign_Center);
			F::AddH(Keep, W.Size(Box, 18.f, 18.f), FMargin(0, 0, 9, 0));
			F::AddH(Keep, W.Say(nullptr, LOCTEXT("KeepWorld", "Keep this world first"), S.Caption, S.Quiet));
			F::AddV(Global, W.Size(W.Press(TEXT("KeepButton"), Keep, EEvoButtonLook::Quiet, FMargin(8.f, 0.f)), 0.f, 30.f), FMargin(0, 6, 0, 0), HAlign_Right);
			FEvoGlass::Put(Room, Global, HAlign_Right, VAlign_Center);
			F::AddH(Settings, W.Size(Room, 833.f, 0.f), FMargin(0.f), false, VAlign_Fill);
			FEvoGlass::Stretch(Whole->AddChildToOverlay(Settings));
			W.SetRoot(W.Size(Whole, 1120.f, 114.f));
			UClass *TileClass = ClassOf(TEXT("WBP_ToolTile")), *SettingClass = ClassOf(TEXT("WBP_Setting"));
			W.Finish([TileClass, SettingClass](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("TileClass"), TileClass); EvoBuilder::SetObject(Defaults, TEXT("SettingClass"), SettingClass); });
		}
	}

	// ---------------------------------------------------------------- What is at stake, beside the zone aimed at
	{
		FEvoGlass W(PathOf(TEXT("WBP_StakesCard")), UEvoStakesCardWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Inside = 358.f;
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(TEXT("KindText"), FText::GetEmpty(), S.Label, S.Quiet), FMargin(0, 0, 0, 2));
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.Say(TEXT("TitleText"), FText::GetEmpty(), 26.f, S.Ivory, Weight::Medium, ETextJustify::Left, 264.f), FMargin(0.f), false, VAlign_Center);
			auto* Value = W.Make<UHorizontalBox>(TEXT("ValuePart"));
			F::AddH(Value, W.Say(TEXT("BeforeText"), FText::GetEmpty(), 32.f, S.Quiet, Weight::Medium), FMargin(0, 0, 12, 0));
			F::AddH(Value, W.Sign(TEXT("ArrowSign"), TEXT("Go"), 22.f, S.Ivory), FMargin(0, 0, 12, 0));
			F::AddH(Value, W.Say(TEXT("AfterText"), FText::GetEmpty(), 32.f, S.Ivory, Weight::Medium));
			F::AddH(Head, Value);
			F::AddH(Head, W.Make<USpacer>(), FMargin(0.f), true);
			F::AddH(Head, W.Say(TEXT("CellsText"), FText::GetEmpty(), S.Label, S.Quiet));
			F::AddV(Stack, W.Size(Head, Inside, 0.f));
			UEvoTrack* Scale = W.Line(TEXT("Scale"), 0.5f);
			Scale->bPointer = true;
			Scale->Thickness = 5.f;
			F::AddV(Stack, Scale, FMargin(0, 14, 0, 0));
			F::AddV(Stack, W.Say(TEXT("ChangesText"), FText::GetEmpty(), S.Label, S.Ivory, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 12, 0, 0));
			F::AddV(Stack, W.Say(TEXT("FactsText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 6, 0, 0));
			for (int32 I = 0; I < 3; ++I)
			{
				auto* Group = W.Make<UHorizontalBox>(*FString::Printf(TEXT("Group%d"), I));
				F::AddH(Group, W.Portrait(*FString::Printf(TEXT("Portrait%d"), I), 46.f), FMargin(0, 0, 13, 0));
				F::AddH(Group, W.Say(*FString::Printf(TEXT("GroupText%d"), I), FText::GetEmpty(), S.Body, S.Ivory, Weight::Regular, ETextJustify::Left, 296.f));
				F::AddV(Stack, Group, FMargin(0, I ? 10 : 16, 0, 0));
			}
			F::AddV(Stack, W.Say(TEXT("OthersText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 10, 0, 0));
			auto* Possible = W.Make<UVerticalBox>(TEXT("PossiblePart"));
			F::AddV(Possible, W.Bar(nullptr, Inside, 1.f, S.Line), FMargin(0, 16, 0, 12));
			F::AddV(Possible, W.Say(nullptr, LOCTEXT("MayFollow", "What may follow"), S.Caption, S.Ivory, Weight::Medium));
			F::AddV(Possible, W.Say(TEXT("PossibleText"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 2, 0, 0));
			F::AddV(Stack, Possible);
			F::AddV(Stack, W.Say(TEXT("WarningText"), FText::GetEmpty(), S.Label, S.Ember, Weight::Medium, ETextJustify::Left, Inside), FMargin(0, 14, 0, 0));
			W.SetRoot(W.Pane(nullptr, Stack, FMargin(26.f, 22.f), true));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Experimental zone: the question, its conditions
	{
		FEvoGlass W(PathOf(TEXT("WBP_LabCard")), UEvoLabCardWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Inside = 636.f;
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(nullptr, LOCTEXT("LabTitle", "What is the question?"), 32.f, S.Ivory, Weight::Medium));
			F::AddV(Stack, W.Say(TEXT("InsideText"), FText::GetEmpty(), S.Label, S.Quiet), FMargin(0, 6, 0, 0));
			UWrapBox* Questions = W.Make<UWrapBox>(TEXT("QuestionBox"));
			Questions->SetInnerSlotPadding(FVector2D(10.f, 10.f));
			Questions->SetExplicitWrapSize(true);
			Questions->SetWrapSize(Inside);
			F::AddV(Stack, W.Size(Questions, Inside, 0.f), FMargin(0, 20, 0, 24));
			for (int32 RowIndex = 0; RowIndex < 3; ++RowIndex)
			{
				auto* Row = W.Make<UHorizontalBox>();
				for (int32 I = 0; I < 2; ++I)
				{
					UUserWidget* Setting = W.Child(ClassOf(TEXT("WBP_Setting")), *FString::Printf(TEXT("Setting%d"), RowIndex * 2 + I));
					EvoBuilder::SetObject(Setting, TEXT("PickClass"), ClassOf(TEXT("WBP_Pick")));
					F::AddH(Row, Setting, FMargin(I ? 40 : 0, 0, 0, 0));
				}
				F::AddV(Stack, Row, FMargin(0, RowIndex ? 16 : 0, 0, 0));
			}
			auto* Orders = W.Make<UHorizontalBox>();
			auto* Run = W.Make<UHorizontalBox>();
			F::AddH(Run, W.Say(TEXT("RunText"), LOCTEXT("LabRun", "Start the experiment"), 20.f, S.Night, Weight::Medium));
			auto* Price = W.Make<UHorizontalBox>(TEXT("RunPrice"));
			F::AddH(Price, W.Sign(nullptr, TEXT("Star"), 17.f, S.Night), FMargin(11, 0, 5, 0));
			F::AddH(Price, W.Say(TEXT("RunCost"), FText::GetEmpty(), 20.f, S.Night, Weight::Medium));
			F::AddH(Run, Price);
			F::AddH(Orders, W.Size(W.Press(TEXT("RunButton"), Run, EEvoButtonLook::Solid), 0.f, 54.f), FMargin(0, 0, 12, 0), true);
			F::AddH(Orders, W.PressText(TEXT("CompareButton"), LOCTEXT("LabCompare", "Compare"), EEvoButtonLook::Line, 0.f, 54.f, 0.f, TEXT("CompareText")));
			F::AddV(Stack, W.Size(Orders, Inside, 0.f), FMargin(0, 26, 0, 0));
			W.SetRoot(W.Pane(nullptr, Stack, FMargin(32.f, 28.f), true));
			UClass* QuestionClass = ClassOf(TEXT("WBP_Question"));
			W.Finish([QuestionClass](UObject* Defaults) { EvoBuilder::SetObject(Defaults, TEXT("QuestionClass"), QuestionClass); });
		}
	}

	// ---------------------------------------------------------------- Sky and seasons: the year ahead
	{
		FEvoGlass W(PathOf(TEXT("WBP_YearCard")), UEvoYearCardWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			constexpr float Inside = 334.f;
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(nullptr, LOCTEXT("YearTitle", "The year ahead"), S.Title, S.Ivory, Weight::Medium));
			F::AddV(Stack, W.Say(nullptr, LOCTEXT("YearWhat", "How fast the grass grows, month by month. The thin line is the present sky."), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, Inside), FMargin(0, 4, 0, 0));
			const FText Places[] = { LOCTEXT("YearPole", "Near the poles"), LOCTEXT("YearMiddle", "Halfway"), LOCTEXT("YearEquator", "At the equator") };
			for (int32 I = 0; I < 3; ++I)
			{
				auto* Head = W.Make<UHorizontalBox>();
				F::AddH(Head, W.Say(nullptr, Places[I], S.Label, S.Ivory));
				F::AddH(Head, W.Make<USpacer>(), FMargin(0.f), true);
				F::AddH(Head, W.Say(*FString::Printf(TEXT("BandLife%d"), I), FText::GetEmpty(), S.Caption, S.Quiet));
				F::AddV(Stack, W.Size(Head, Inside, 0.f), FMargin(0, 16, 0, 6));
				F::AddV(Stack, W.Make<UEvoYearBand>(*FString::Printf(TEXT("Band%d"), I)));
				F::AddV(Stack, W.Say(*FString::Printf(TEXT("BandRange%d"), I), FText::GetEmpty(), S.Caption, S.Quiet), FMargin(0, 3, 0, 0), HAlign_Right);
			}
			auto* Months = W.Make<UHorizontalBox>();
			F::AddH(Months, W.Say(nullptr, LOCTEXT("YearWinter", "winter"), S.Caption, S.Quiet));
			F::AddH(Months, W.Make<USpacer>(), FMargin(0.f), true);
			F::AddH(Months, W.Say(nullptr, LOCTEXT("YearSummer", "summer"), S.Caption, S.Quiet));
			F::AddH(Months, W.Make<USpacer>(), FMargin(0.f), true);
			F::AddH(Months, W.Say(nullptr, LOCTEXT("YearWinter", "winter"), S.Caption, S.Quiet));
			F::AddV(Stack, W.Size(Months, Inside, 0.f), FMargin(0, 2, 0, 0));
			F::AddV(Stack, W.Bar(nullptr, Inside, 1.f, S.Line), FMargin(0, 14, 0, 12));
			F::AddV(Stack, W.Say(TEXT("PossibleText"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, Inside));
			W.SetRoot(W.Pane(nullptr, Stack, FMargin(28.f, 24.f), true));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Goal
	{
		FEvoGlass W(PathOf(TEXT("WBP_ObjectivePanel")), UEvoObjectivePanelWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			auto* Stack = W.Make<UVerticalBox>();
			auto* Head = W.Make<UHorizontalBox>();
			F::AddH(Head, W.Say(TEXT("GoalText"), LOCTEXT("GoalSample", "Reach 300 creatures"), S.Heading, S.Ivory, Weight::Medium, ETextJustify::Left, 258.f), FMargin(0.f), true, VAlign_Top);
			F::AddH(Head, W.Say(TEXT("ValueText"), FText::AsCultureInvariant(TEXT("0")), S.Body, S.Quiet), FMargin(8, 3, 0, 0), false, VAlign_Top);
			F::AddV(Stack, Head);
			UEvoTrack* Gauge = W.Line(TEXT("Gauge"), 0.5f);
			Gauge->Fill = S.Glacier;
			F::AddV(Stack, W.Size(Gauge, 320.f, S.GaugeThickness), FMargin(0, 7, 0, 7));
			F::AddV(Stack, W.Say(TEXT("ProgressText"), FText::GetEmpty(), S.Caption, S.Quiet, Weight::Regular, ETextJustify::Left, 318.f));
			F::AddV(Stack, W.Say(TEXT("SideText"), FText::GetEmpty(), S.Caption, S.Ivory, Weight::Regular, ETextJustify::Left, 318.f));
			W.SetRoot(W.Size(W.Press(TEXT("Button"), W.Size(Stack, 320.f, 0.f), EEvoButtonLook::Quiet, FMargin(12.f, 8.f)), 344.f, 0.f));
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Season and speeds
	{
		FEvoGlass W(PathOf(TEXT("WBP_TimePanel")), UEvoTimePanelWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			auto* Stack = W.Make<UVerticalBox>();
			F::AddV(Stack, W.Say(TEXT("SeasonText"), FText::GetEmpty(), S.Heading, S.Ivory, Weight::Medium, ETextJustify::Center), FMargin(0, 0, 0, 4), HAlign_Center);
			auto* Speeds = W.Make<UHorizontalBox>(TEXT("Speeds"));
			F::AddH(Speeds, W.Tab(TEXT("PauseButton"), W.Sign(TEXT("PauseSign"), TEXT("Pause"), 22.f, S.Quiet), TEXT("PauseMark"), 54.f, 38.f));
			F::AddH(Speeds, W.Tab(TEXT("NormalButton"), W.Sign(TEXT("NormalSign"), TEXT("Play"), 22.f, S.Quiet), TEXT("NormalMark"), 54.f, 38.f));
			F::AddH(Speeds, W.Tab(TEXT("FastButton"), W.Say(TEXT("FastText"), FText::AsCultureInvariant(TEXT("\u00D710")), S.Body, S.Quiet), TEXT("FastMark"), 54.f, 38.f));
			F::AddH(Speeds, W.Tab(TEXT("VeryFastButton"), W.Say(TEXT("VeryFastText"), FText::AsCultureInvariant(TEXT("\u00D7100")), S.Body, S.Quiet), TEXT("VeryFastMark"), 54.f, 38.f));
			F::AddV(Stack, Speeds, FMargin(0.f), HAlign_Center);
			W.SetRoot(Stack);
			W.Finish();
		}
	}

	// ---------------------------------------------------------------- Board of the pieces (development: evo.Components)
	{
		FEvoGlass W(PathOf(TEXT("WBP_Components")), UEvoComponentsWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			// Nothing here is shown to the player: samples, in French like the board they are compared with.
			auto Raw = [](const TCHAR* Text) { return FText::AsCultureInvariant(Text); };
			UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("RootCanvas"));

			// ---- The board "Composants"
			UCanvasPanel* Board = W.Make<UCanvasPanel>(TEXT("Board"));
			FEvoGlass::At(Board, W.Bar(nullptr, 1920.f, 1080.f, S.Night), 0.f, 0.f, 1920.f, 1080.f);
			FEvoGlass::At(Board, W.Say(nullptr, Raw(TEXT("La bo\u00EEte \u00E0 pi\u00E8ces")), 64.f, S.Ivory), 70.f, 52.f);
			auto Part = [&](float X, float Y, const TCHAR* Title)
			{
				FEvoGlass::At(Board, W.Bar(nullptr, 540.f, 1.f, S.Line), X, Y, 540.f, 1.f);
				FEvoGlass::At(Board, W.Say(nullptr, Raw(Title), 20.f, S.Glacier), X, Y + 19.f);
			};
			Part(70.f, 180.f, TEXT("La lettre"));
			FEvoGlass::At(Board, W.Say(nullptr, Raw(TEXT("Jost")), 96.f, S.Ivory), 70.f, 226.f);
			FEvoGlass::At(Board, W.Say(nullptr, Raw(TEXT("Une seule lettre, trois graisses. Fine pour les titres, moyenne pour ce qui compte. Jamais sous 16 pixels en 1080p.")), S.Body, S.Quiet, Weight::Regular, ETextJustify::Left, 540.f), 70.f, 350.f);
			FEvoGlass::At(Board, W.Say(nullptr, Raw(TEXT("\u00E0\u00E2\u00E7\u00E9\u00E8\u00EA\u00EB\u00EE\u00EF\u00F4\u00F9\u00FB\u0153 \u00C0\u00C9\u00C8\u0152 \u00AB\u00A0\u2019\u2026\u00A0\u00BB 0123456789 2\u202F000 \u00D710 \u00B0 % \u2192")), S.Body, S.Ivory, Weight::Medium), 70.f, 420.f);

			Part(70.f, 480.f, TEXT("Les couleurs"));
			struct FSwatch { const FLinearColor& Colour; const TCHAR* Name; const TCHAR* Use; };
			const FSwatch Swatches[] = { { S.Night, TEXT("Nuit"), TEXT("la vitre") }, { S.Ivory, TEXT("Ivoire"), TEXT("le choix") }, { S.Glacier, TEXT("Glacier"), TEXT("ce qui progresse") }, { S.Ember, TEXT("Braise"), TEXT("le danger") } };
			for (int32 I = 0; I < UE_ARRAY_COUNT(Swatches); ++I)
			{
				UBorder* Square = W.Make<UBorder>();
				Square->SetBrush(UEvoUIStyle::MakeBox(Swatches[I].Colour, 3.f, S.Line, 1.f));
				FEvoGlass::At(Board, Square, 70.f + 139.f * I, 549.f, 123.f, 78.f);
				FEvoGlass::At(Board, W.Say(nullptr, Raw(Swatches[I].Name), 20.f, S.Ivory, Weight::Medium), 70.f + 139.f * I, 635.f);
				FEvoGlass::At(Board, W.Say(nullptr, Raw(Swatches[I].Use), S.Caption, S.Quiet), 70.f + 139.f * I, 664.f);
			}

			Part(70.f, 742.f, TEXT("Les esp\u00E8ces"));
			for (int32 I = 0; I < 10; ++I) { FEvoGlass::At(Board, W.Portrait(*FString::Printf(TEXT("Portrait%d"), I), 78.f), 70.f + 112.f * (I % 5), 811.f + 96.f * (I / 5)); }

			Part(690.f, 180.f, TEXT("Les boutons"));
			FEvoGlass::At(Board, W.PressText(nullptr, Raw(TEXT("Donner la vie")), EEvoButtonLook::Solid, 192.f, 60.f, 22.f), 690.f, 249.f);
			FEvoGlass::At(Board, W.PressText(nullptr, Raw(TEXT("En savoir plus")), EEvoButtonLook::Line, 176.f, 60.f, 20.f), 894.f, 249.f);
			FEvoGlass::At(Board, W.PressText(nullptr, Raw(TEXT("Supprimer")), EEvoButtonLook::Line, 134.f, 48.f, 0.f, nullptr, &S.Ember), 690.f, 331.f);
			FEvoGlass::At(Board, W.PressText(nullptr, Raw(TEXT("Plus tard")), EEvoButtonLook::Quiet, 119.f), 836.f, 331.f);
			FEvoGlass::At(Board, W.PressSign(nullptr, TEXT("Next"), 24.f), 967.f, 331.f);
			FEvoGlass::At(Board, W.PressSign(nullptr, TEXT("Close"), 28.f, EEvoButtonLook::Quiet), 1027.f, 331.f);
			auto* Keys = W.Make<UHorizontalBox>();
			F::AddH(Keys, W.KeyCap(Raw(TEXT("\u00C9chap"))), FMargin(0, 0, 10, 0));
			F::AddH(Keys, W.Say(nullptr, Raw(TEXT("Reprendre")), S.Label, S.Quiet));
			FEvoGlass::At(Board, Keys, 1096.f, 341.f);

			auto* Speeds = W.Make<UHorizontalBox>();
			F::AddH(Speeds, W.Tab(nullptr, W.Sign(nullptr, TEXT("Pause"), 22.f, S.Ivory), nullptr, 54.f, 38.f));
			F::AddH(Speeds, W.Tab(nullptr, W.Sign(nullptr, TEXT("Play"), 22.f, S.Ivory), nullptr, 54.f, 38.f, true));
			for (const TCHAR* Speed : { TEXT("\u00D710"), TEXT("\u00D7100") }) { F::AddH(Speeds, W.Tab(nullptr, W.Say(nullptr, Raw(Speed), S.Body, S.Ivory), nullptr, 54.f, 38.f)); }
			FEvoGlass::At(Board, Speeds, 690.f, 412.f);

			Part(690.f, 480.f, TEXT("Les outils"));
			auto Tile = [&](const TCHAR* Icon, const TCHAR* Label, bool bHeld, const TCHAR* Price, bool bLocked)
			{
				UOverlay* Whole = W.Make<UOverlay>();
				if (bHeld) { FEvoGlass::Stretch(Whole->AddChildToOverlay(W.Bar(nullptr, 0.f, 0.f, S.Veil))); FEvoGlass::Put(Whole, W.Bar(nullptr, 0.f, S.GaugeThickness, S.Glacier), HAlign_Fill, VAlign_Bottom); }
				const FLinearColor Colour = bLocked ? S.Quiet : S.Ivory;
				auto* Stack = W.Make<UVerticalBox>();
				F::AddV(Stack, W.Sign(nullptr, Icon, 30.f, Colour), FMargin(0, 0, 0, 5), HAlign_Center);
				F::AddV(Stack, W.Say(nullptr, Raw(Label), S.Label, Colour, bHeld ? Weight::Medium : Weight::Regular), FMargin(0.f), HAlign_Center);
				FEvoGlass::Put(Whole, Stack, HAlign_Center, VAlign_Center, FMargin(0, 4, 0, 0));
				if (Price)
				{
					auto* Row = W.Make<UHorizontalBox>();
					F::AddH(Row, W.Sign(nullptr, TEXT("Star"), 15.f, S.Glacier), FMargin(0, 0, 4, 0));
					F::AddH(Row, W.Say(nullptr, Raw(Price), S.Caption, S.Glacier, Weight::Medium));
					FEvoGlass::Put(Whole, Row, HAlign_Right, VAlign_Top, FMargin(0, 8, 10, 0));
				}
				if (bLocked) { FEvoGlass::Put(Whole, W.Sign(nullptr, TEXT("Lock"), 17.f, S.Quiet), HAlign_Right, VAlign_Top, FMargin(0, 13, 16, 0)); }
				return W.Size(Whole, 134.f, 114.f);
			};
			auto* Tools = W.Make<UHorizontalBox>();
			F::AddH(Tools, Tile(TEXT("Forest"), TEXT("Au repos"), false, nullptr, false));
			F::AddH(Tools, Tile(TEXT("Rain"), TEXT("En main"), true, nullptr, false));
			F::AddH(Tools, Tile(TEXT("Plenty"), TEXT("Payant"), false, TEXT("20"), false));
			F::AddH(Tools, Tile(TEXT("Weather"), TEXT("Ferm\u00E9"), false, nullptr, true));
			FEvoGlass::At(Board, W.Pane(nullptr, Tools, FMargin(1.f)), 690.f, 549.f, 540.f, 116.f);
			FEvoGlass::At(Board, W.Say(nullptr, Raw(TEXT("M\u00EAme cadre, m\u00EAme place dans tous les \u00E9tats. Le plateau ne change jamais de taille.")), S.Body, S.Quiet, Weight::Regular, ETextJustify::Left, 540.f), 690.f, 686.f);

			Part(690.f, 768.f, TEXT("Les r\u00E9glages"));
			auto Setting = [&](float Y, const TCHAR* Name, const TCHAR* Value, UEvoTrack* Track)
			{
				FEvoGlass::At(Board, W.Say(nullptr, Raw(Name), S.Label, S.Ivory), 690.f, Y);
				FEvoGlass::At(Board, W.Size(W.Say(nullptr, Raw(Value), S.Label, S.Quiet, Weight::Regular, ETextJustify::Right), 540.f, 0.f), 690.f, Y);
				FEvoGlass::At(Board, Track, 682.f, Y + 29.f, 556.f, 24.f);
			};
			Setting(837.f, TEXT("Pluie"), TEXT("une averse"), W.Line(nullptr, 0.58f, true));
			UEvoTrack* Warm = W.Line(nullptr, 0.64f, true);
			for (const TCHAR* Code : { TEXT("3E6E9E"), TEXT("A9D6DF"), TEXT("EEF3F2"), TEXT("E0B878"), TEXT("C0523C") }) { Warm->Scale.Add(FLinearColor::FromSRGBColor(FColor::FromHex(Code))); }
			Setting(909.f, TEXT("Temp\u00E9rature"), TEXT("24\u00B0"), Warm);
			UEvoTrack* Dry = W.Line(nullptr, 0.34f, true);
			Dry->Origin = 0.5f;
			Setting(983.f, TEXT("Humidit\u00E9"), TEXT("plus sec"), Dry);

			Part(1310.f, 180.f, TEXT("Les vitres"));
			auto* Card = W.Make<UVerticalBox>();
			F::AddV(Card, W.Say(nullptr, Raw(TEXT("Une vitre")), 24.f, S.Ivory, Weight::Medium), FMargin(0, 0, 0, 6));
			auto* Need = W.Make<UHorizontalBox>();
			F::AddH(Need, W.Say(nullptr, Raw(TEXT("Faim")), S.Label, S.Ivory), FMargin(0, 0, 32, 0));
			UEvoTrack* Hunger = W.Line(nullptr, 0.78f);
			Hunger->Fill = S.Ember;
			F::AddH(Need, Hunger, FMargin(0, 0, 26, 0), true);
			F::AddH(Need, W.Say(nullptr, Raw(TEXT("pressante")), S.Label, S.Ember));
			F::AddV(Card, Need);
			FEvoGlass::At(Board, W.Pane(nullptr, Card, FMargin(116.f, 22.f, 26.f, 22.f)), 1310.f, 249.f, 540.f, 120.f);
			FEvoGlass::At(Board, W.Say(nullptr, Raw(TEXT("Elles floutent le monde sans le cacher. Un fil les relie \u00E0 ce dont elles parlent.")), S.Body, S.Quiet, Weight::Regular, ETextJustify::Left, 540.f), 1310.f, 390.f);

			Part(1310.f, 480.f, TEXT("Les signes"));
			const TCHAR* Signs[] = { TEXT("FamilyLand"), TEXT("FamilyClimate"), TEXT("FamilyPlants"), TEXT("FamilyAnimals"), TEXT("Meteor"), TEXT("FamilyLab"), TEXT("Lens"), TEXT("Research"),
				TEXT("Fruit"), TEXT("FamilyPlants"), TEXT("Insect"), TEXT("Carcass"), TEXT("Thermometer"), TEXT("Drop"), TEXT("Wind"), TEXT("Altitude"),
				TEXT("Young"), TEXT("Night"), TEXT("Wings"), TEXT("Genes"), TEXT("Fire"), TEXT("Hand"), TEXT("Fish"), TEXT("Burrow") };
			for (int32 I = 0; I < UE_ARRAY_COUNT(Signs); ++I) { FEvoGlass::At(Board, W.Sign(nullptr, Signs[I], 34.f, S.Ivory), 1310.f + 72.3f * (I % 8), 549.f + 60.f * (I / 8)); }
			Part(1310.f, 742.f, TEXT("La petite plan\u00E8te"));
			FEvoGlass::At(Board, MiniPlanet(W, TEXT("Planet")), 1310.f, 812.f, 218.f, 218.f);
			F::AddCanvas(Root, Board, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f, 0.f, 1920.f, 1080.f), false);

			// ---- The same portraits large, to judge them
			UCanvasPanel* Large = W.Make<UCanvasPanel>(TEXT("Portraits"));
			FEvoGlass::At(Large, W.Bar(nullptr, 1920.f, 1080.f, S.Night), 0.f, 0.f, 1920.f, 1080.f);
			for (int32 I = 0; I < 10; ++I)
			{
				const float X = 60.f + 366.f * (I % 5), Y = 60.f + 510.f * (I / 5);
				FEvoGlass::At(Large, W.Portrait(*FString::Printf(TEXT("Large%d"), I), 320.f), X, Y);
				FEvoGlass::At(Large, W.Portrait(*FString::Printf(TEXT("Card%d"), I), 72.f), X + 60.f, Y + 352.f);
				FEvoGlass::At(Large, W.Portrait(*FString::Printf(TEXT("Strip%d"), I), 64.f), X + 148.f, Y + 356.f);
				FEvoGlass::At(Large, W.Portrait(*FString::Printf(TEXT("Mark%d"), I), 36.f, false), X + 228.f, Y + 370.f);
			}
			F::AddCanvas(Root, Large, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f, 0.f, 1920.f, 1080.f), false);

			// ---- One animal large on the left of a page, over the world out of focus (board "FicheAnimal")
			auto Backdrop = [&](UCanvasPanel* Page)
			{
				UBackgroundBlur* Blur = W.Make<UBackgroundBlur>();
				Blur->SetBlurStrength(9.f);
				F::AddCanvas(Page, Blur, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false);
				F::AddCanvas(Page, W.Bar(nullptr, 64.f, 64.f, S.Night.CopyWithNewOpacity(0.62f)), FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false);
			};
			UCanvasPanel* Animal = W.Make<UCanvasPanel>(TEXT("Animal"));
			Backdrop(Animal);
			UCanvasPanel* Sheet = W.Make<UCanvasPanel>();
			FEvoGlass::At(Sheet, W.Figure(TEXT("Big0"), 880.f), 0.f, 60.f);
			for (int32 I = 0; I < 4; ++I) { FEvoGlass::At(Sheet, W.Portrait(*FString::Printf(TEXT("Near%d"), I), 420.f), 960.f + 460.f * (I % 2), 100.f + 460.f * (I / 2)); }
			F::AddCanvas(Animal, Sheet, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f, 0.f, 1920.f, 1080.f), false);
			F::AddCanvas(Root, Animal, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- Six bodies, each as large as it can be: legs, tails, organs, joints
			UCanvasPanel* Bodies = W.Make<UCanvasPanel>(TEXT("Bodies"));
			FEvoGlass::At(Bodies, W.Bar(nullptr, 1920.f, 1080.f, S.Night), 0.f, 0.f, 1920.f, 1080.f);
			for (int32 I = 0; I < 6; ++I) { FEvoGlass::At(Bodies, W.Figure(*FString::Printf(TEXT("Body%d"), I), 620.f, EEvoPicture::Form), 20.f + 630.f * (I % 3), 50.f + 510.f * (I / 3)); }
			F::AddCanvas(Root, Bodies, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f, 0.f, 1920.f, 1080.f), false);

			// ---- Three forms of a lineage on one floor, at one scale (board "FicheLignee")
			UCanvasPanel* Forms = W.Make<UCanvasPanel>(TEXT("Forms"));
			FEvoGlass::At(Forms, W.Bar(nullptr, 1920.f, 1080.f, S.Night), 0.f, 0.f, 1920.f, 1080.f);
			FEvoGlass::At(Forms, W.Say(nullptr, Raw(TEXT("Trois formes, \u00E0 la m\u00EAme \u00E9chelle")), 26.f, S.Ivory, Weight::SemiBold), 76.f, 250.f);
			const TCHAR* When[] = { TEXT("Au premier jour"), TEXT("En chemin"), TEXT("Aujourd\u2019hui") };
			for (int32 I = 0; I < 3; ++I)
			{
				FEvoGlass::At(Forms, W.Figure(*FString::Printf(TEXT("Form%d"), I), 600.f, EEvoPicture::Form), 40.f + 620.f * I, 330.f);
				FEvoGlass::At(Forms, W.Size(W.Say(nullptr, Raw(When[I]), 21.f, S.Ivory, Weight::Regular, ETextJustify::Center), 600.f, 0.f), 40.f + 620.f * I, 800.f);
			}
			FEvoGlass::At(Forms, W.Bar(nullptr, 1920.f, 1.f, S.Line), 0.f, 330.f + 440.f * (1.f - S.Portrait.Floor), 1920.f, 1.f);
			F::AddCanvas(Root, Forms, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f, 0.f, 1920.f, 1080.f), false);

			// ---- In place, over the world: species at the left of the bottom line, small planet at its right end
			UCanvasPanel* Place = W.Make<UCanvasPanel>(TEXT("Place"));
			F::AddCanvas(Place, W.Pane(nullptr, nullptr, FMargin(0.f), false, false, 0.f), FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 124.f), false);
			for (int32 I = 0; I < 10; ++I)
			{
				auto* Cell = W.Make<UVerticalBox>();
				F::AddV(Cell, W.Portrait(*FString::Printf(TEXT("Cell%d"), I), 64.f), FMargin(0, 0, 0, 5), HAlign_Center);
				F::AddV(Cell, W.Say(*FString::Printf(TEXT("Count%d"), I), FText::GetEmpty(), 20.f, S.Ivory, Weight::Medium, ETextJustify::Center), FMargin(0.f), HAlign_Center);
				F::AddCanvas(Place, Cell, FAnchors(0.f, 1.f), FVector2D(0.5f, 1.f), FMargin(78.f + 88.f * I, -10.f, 0.f, 0.f), true);
			}
			F::AddCanvas(Place, MiniPlanet(W, TEXT("PlanetInPlace")), FAnchors(1.f, 1.f), FVector2D(1.f, 1.f), FMargin(-29.f, -27.f, 218.f, 218.f), false);
			F::AddCanvas(Root, Place, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false);

			// ---- Every sign with its file name, on ivory and on night
			UCanvasPanel* All = W.Make<UCanvasPanel>(TEXT("Signs"));
			FEvoGlass::At(All, W.Bar(nullptr, 1920.f, 1080.f, S.Night), 0.f, 0.f, 1920.f, 1080.f);
			TArray<FString> Files;
			IFileManager::Get().FindFiles(Files, *(FPaths::ProjectDir() / TEXT("Tools/Art/Icons/*.svg")), true, false);
			Files.Sort();
			for (int32 I = 0; I < Files.Num(); ++I)
			{
				const FString Name = FPaths::GetBaseFilename(Files[I]);
				const float X = 60.f + 150.f * (I % 12), Y = 50.f + 126.f * (I / 12);
				FEvoGlass::At(All, W.Sign(nullptr, *Name, 30.f, S.Ivory), X + 10.f, Y);
				FEvoGlass::At(All, W.Sign(nullptr, *Name, 56.f, S.Glacier), X + 60.f, Y - 13.f);
				FEvoGlass::At(All, W.Say(nullptr, FText::AsCultureInvariant(Name), 16.f, S.Quiet), X, Y + 46.f);
			}
			F::AddCanvas(Root, All, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f, 0.f, 1920.f, 1080.f), false);

			// ---- Panes over the world, as large as those of the HUD: line of the bottom, tray, card (cost of the blur)
			UCanvasPanel* Panes = W.Make<UCanvasPanel>(TEXT("Panes"));
			auto Words = [&](const TCHAR* Text) { return W.Say(nullptr, Raw(Text), S.Body, S.Ivory); };
			F::AddCanvas(Panes, W.Pane(nullptr, Words(TEXT("Ligne du bas, 124 pixels")), FMargin(40.f, 40.f), false, false, 0.f), FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 124.f), false);
			F::AddCanvas(Panes, W.Pane(nullptr, Words(TEXT("Plateau, 1120 x 114")), FMargin(24.f)), FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FMargin(0.f, -126.f, 1120.f, 114.f), false);
			F::AddCanvas(Panes, W.Pane(nullptr, Words(TEXT("Carte, 560 x 126")), FMargin(24.f)), FAnchors(0.f, 0.5f), FVector2D(0.f, 0.5f), FMargin(120.f, 0.f, 560.f, 126.f), false);
			F::AddCanvas(Root, Panes, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false);
			W.SetRoot(Root);
			W.Finish();
		}
	}
}

void FEvoContentBuilder::BuildHud()
{
	using F = FEvoWidgetFactory;
	using Weight = EEvoFontWeight;
	auto ClassOf = [](const TCHAR* Name) { return LoadBlueprintClass(WidgetPath(Name)); };
	FEvoGlass W(WidgetPath(TEXT("WBP_HUD")), UEvoHUDWidget::StaticClass());
	if (!W.IsNew()) { return; }
	const UEvoUIStyle& S = W.S;
	UCanvasPanel* Canvas = W.Make<UCanvasPanel>(TEXT("RootCanvas"));
	Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	const FAnchors TopLeft(0.f, 0.f), Top(0.5f, 0.f), TopRight(1.f, 0.f), Bottom(0.5f, 1.f), BottomRight(1.f, 1.f), Middle(0.5f, 0.5f);

	// ---- Upper edge, over a simple veil that never stops the mouse
	UImage* Veil = W.Picture(TEXT("TopVeil"), LoadAsset<UTexture2D>(TEXT("/Game/UI/Icons/T_TopVeil")), 64.f, 210.f, FLinearColor::FromSRGBColor(FColor(6, 16, 19)));
	F::AddCanvas(Canvas, Veil, FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f, 0.f, 0.f, 210.f), false);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_ObjectivePanel")), TEXT("ObjectivePanel")), TopLeft, FVector2D(0.f, 0.f), FMargin(28.f, 21.f, 0.f, 0.f), true);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_TimePanel")), TEXT("TimePanel")), Top, FVector2D(0.5f, 0.f), FMargin(0.f, 25.f, 0.f, 0.f), true);
	auto* Right = W.Make<UHorizontalBox>(TEXT("TopRight"));
	auto* Research = W.Make<UHorizontalBox>();
	auto* ResearchSign = W.Make<UOverlay>();
	FEvoGlass::Put(ResearchSign, W.Sign(nullptr, TEXT("Research"), 27.f, S.Ivory), HAlign_Center, VAlign_Center);
	UBorder* Dot = W.Make<UBorder>(TEXT("ResearchDot"));
	Dot->SetBrush(UEvoUIStyle::MakeBox(S.Glacier, 5.f));
	FEvoGlass::Put(ResearchSign, W.Size(Dot, 10.f, 10.f), HAlign_Right, VAlign_Top, FMargin(0.f, -4.f, -5.f, 0.f));
	F::AddH(Research, ResearchSign, FMargin(0, 0, 13, 0));
	F::AddH(Research, W.Say(TEXT("ResearchLabel"), LOCTEXT("ResearchLabel", "Research"), S.Body, S.Ivory));
	F::AddH(Right, W.Size(W.Press(TEXT("ResearchButton"), Research, EEvoButtonLook::Quiet, FMargin(16.f, 0.f)), 0.f, 52.f), FMargin(0, 0, 8, 0));
	F::AddH(Right, W.Bar(nullptr, 1.f, 26.f, S.Line), FMargin(0, 0, 8, 0));
	F::AddH(Right, W.Size(W.Press(TEXT("MenuButton"), W.Sign(nullptr, TEXT("Menu"), 29.f, S.Ivory), EEvoButtonLook::Quiet), 56.f, 52.f));
	F::AddCanvas(Canvas, Right, TopRight, FVector2D(1.f, 0.f), FMargin(-28.f, 24.f, 0.f, 0.f), true);

	// ---- Lower edge
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_BottomLine")), TEXT("Line")), FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 124.f), false);
	UUserWidget* Planet = W.Child(ClassOf(TEXT("WBP_MiniPlanet")), TEXT("MiniPlanet"));
	EvoBuilder::SetObject(Planet, TEXT("GlobeMaterial"), LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIGlobe")));
	F::AddCanvas(Canvas, Planet, BottomRight, FVector2D(1.f, 1.f), FMargin(-29.f, -27.f, 218.f, 218.f), false);

	// ---- Lenses: their tray at the place of the tools, the large legend on the left, the small one above the small planet, the place under the mouse
	// Child instances copy their class defaults when created: the class references are set on each instance.
	UUserWidget* Lenses = W.Child(ClassOf(TEXT("WBP_LensTray")), TEXT("LensTray"));
	EvoBuilder::SetObject(Lenses, TEXT("TileClass"), ClassOf(TEXT("WBP_LensTile")));
	F::AddCanvas(Canvas, Lenses, Bottom, FVector2D(0.5f, 1.f), FMargin(0.f, -123.f, 1120.f, 114.f), false);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_LensLegend")), TEXT("Legend")), TopLeft, FVector2D(0.f, 0.f), FMargin(40.f, 190.f, 0.f, 0.f), true);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_LensKey")), TEXT("LensKey")), BottomRight, FVector2D(1.f, 1.f), FMargin(-37.f, -272.f, 0.f, 0.f), true);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_PlaceCard")), TEXT("PlaceCard")), TopLeft, FVector2D(0.f, 0.f), FMargin(0.f), true);

	// ---- Tools: the tray on the line, and what the one in hand draws over the world
	UEvoAimWidget* Aim = W.Make<UEvoAimWidget>(TEXT("Aim"));
	Aim->SetVisibility(ESlateVisibility::HitTestInvisible);
	F::AddCanvas(Canvas, Aim, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false)->SetZOrder(-10);
	UUserWidget* Tray = W.Child(ClassOf(TEXT("WBP_ToolTray")), TEXT("Tray"));
	EvoBuilder::SetObject(Tray, TEXT("TileClass"), ClassOf(TEXT("WBP_ToolTile")));
	EvoBuilder::SetObject(Tray, TEXT("SettingClass"), ClassOf(TEXT("WBP_Setting")));
	F::AddCanvas(Canvas, Tray, Bottom, FVector2D(0.5f, 1.f), FMargin(0.f, -123.f, 1120.f, 114.f), false);

	// ---- Animals: the tray that finds them at the same place, a mark per herd, the way to those out of sight, the card of the one met
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_FindTray")), TEXT("FindTray")), Bottom, FVector2D(0.5f, 1.f), FMargin(0.f, -123.f, 1120.f, 114.f), false);
	UEvoMarksWidget* Marks = W.Make<UEvoMarksWidget>(TEXT("Marks"));
	Marks->PortraitMaterial = LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIPortrait"));
	Marks->SetVisibility(ESlateVisibility::HitTestInvisible);
	F::AddCanvas(Canvas, Marks, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false)->SetZOrder(-9);
	// ---- News: the same planted in the world, and the thread on the right
	UEvoMarksWidget* Signs = W.Make<UEvoMarksWidget>(TEXT("Signs"));
	Signs->PortraitMaterial = Marks->PortraitMaterial;
	Signs->SetVisibility(ESlateVisibility::HitTestInvisible);
	F::AddCanvas(Canvas, Signs, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false)->SetZOrder(-9);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_NewsThread")), TEXT("News")), TopRight, FVector2D(1.f, 0.f), FMargin(-36.f, 430.f, 0.f, 0.f), true);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_EdgeCard")), TEXT("EdgeCard")), TopRight, FVector2D(1.f, 0.f), FMargin(-56.f, 420.f, 0.f, 0.f), true);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_AnimalCard")), TEXT("AnimalCard")), TopLeft, FVector2D(0.f, 0.f), FMargin(0.f), true);

	// ---- Cards of the tools
	UUserWidget* Stakes = W.Child(ClassOf(TEXT("WBP_StakesCard")), TEXT("StakesCard"));
	Stakes->SetVisibility(ESlateVisibility::Collapsed);
	F::AddCanvas(Canvas, Stakes, TopLeft, FVector2D(0.f, 0.f), FMargin(0.f), true);
	UUserWidget* Lab = W.Child(ClassOf(TEXT("WBP_LabCard")), TEXT("LabCard"));
	EvoBuilder::SetObject(Lab, TEXT("QuestionClass"), ClassOf(TEXT("WBP_Question")));
	F::AddCanvas(Canvas, Lab, TopLeft, FVector2D(0.f, 0.f), FMargin(0.f), true);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_YearCard")), TEXT("YearCard")), TopRight, FVector2D(1.f, 0.f), FMargin(-48.f, 116.f, 0.f, 0.f), true);
	UEvoHandle* Handle = W.Make<UEvoHandle>(TEXT("AxisHandle"));
	Handle->Colour = S.Ivory;
	F::AddCanvas(Canvas, Handle, TopLeft, FVector2D(0.5f, 0.5f), FMargin(0.f), true);
	auto* Angle = W.Make<UHorizontalBox>();
	F::AddH(Angle, W.Say(TEXT("AxisText"), FText::GetEmpty(), 34.f, S.Ivory, Weight::Medium), FMargin(0, 0, 16, 0));
	F::AddH(Angle, W.Say(nullptr, LOCTEXT("AxisHelp", "Drag the axis"), S.Label, S.Quiet));
	F::AddCanvas(Canvas, W.Pane(TEXT("AxisPill"), Angle, FMargin(20.f, 9.f), false, false), TopLeft, FVector2D(0.f, 0.f), FMargin(0.f), true);

	// ---- What the game says, between the two edges
	auto Pill = [&](const TCHAR* Name, UWidget* Content) { return W.Pane(Name, Content, FMargin(18.f, 12.f), false, false, S.ButtonRadius); };
	auto Words = [&](const TCHAR* Name, const FText& Text) { return W.Say(Name, Text, S.Body, S.Ivory, EEvoFontWeight::Regular, ETextJustify::Center, 620.f); };
	auto WithKey = [&](const FText& Text, const FText& Key)
	{
		auto* Row = W.Make<UHorizontalBox>();
		F::AddH(Row, W.Say(nullptr, Text, S.Body, S.Ivory), FMargin(0, 0, 14, 0));
		F::AddH(Row, W.KeyCap(Key));
		return Row;
	};
	F::AddCanvas(Canvas, Pill(TEXT("PausedPill"), WithKey(LOCTEXT("PausedWords", "You can look, aim and act"), LOCTEXT("PausedKey", "Space"))), Top, FVector2D(0.5f, 0.f), FMargin(0.f, 142.f, 0.f, 0.f), true);
	F::AddCanvas(Canvas, Pill(TEXT("ObservePill"), WithKey(LOCTEXT("ObserveWords", "Bring the interface back"), LOCTEXT("ObserveKey", "P"))), Bottom, FVector2D(0.5f, 1.f), FMargin(0.f, -40.f, 0.f, 0.f), true);
	F::AddCanvas(Canvas, Pill(TEXT("HintPill"), Words(TEXT("HintText"), FText::GetEmpty())), Bottom, FVector2D(0.5f, 1.f), FMargin(0.f, -140.f, 0.f, 0.f), true);
	F::AddCanvas(Canvas, Pill(TEXT("StatusPill"), Words(TEXT("StatusText"), FText::GetEmpty())), Bottom, FVector2D(0.5f, 1.f), FMargin(0.f, -140.f, 0.f, 0.f), true);

	// ---- Dialogs: in the middle of the room left between the two edges
	auto* Comparison = W.Panel(TEXT("ComparisonPanel"), FMargin(22.f), FLinearColor(0.009f, 0.032f, 0.035f, 0.985f));
	auto* Results = W.Make<UVerticalBox>();
	auto* Head = W.Make<UHorizontalBox>();
	F::AddH(Head, W.Text(TEXT("ComparisonTitle"), FText::GetEmpty(), 18, EvoStyle::TextMain, true, ETextJustify::Left, 490.f), FMargin(0.f), true);
	F::AddH(Head, W.TextButton(TEXT("ComparisonClose"), LOCTEXT("CloseResults", "Close"), 12));
	F::AddV(Results, Head);
	auto* Columns = W.Make<UHorizontalBox>();
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Stack = W.Make<UVerticalBox>();
		F::AddV(Stack, W.TextButton(I ? TEXT("GoB") : TEXT("GoA"), I ? LOCTEXT("SiteB", "Go to B") : LOCTEXT("SiteA", "Go to A"), 12, I ? FLinearColor(0.37f, 0.22f, 0.06f) : FLinearColor(0.04f, 0.26f, 0.25f)));
		F::AddV(Stack, W.Text(I ? TEXT("ComparisonB") : TEXT("ComparisonA"), FText::GetEmpty(), 13, EvoStyle::TextMain, false, ETextJustify::Left, 440.f), FMargin(0, 8));
		F::AddH(Columns, W.Size(Stack, 444.f, 0.f), FMargin(6, 0), false, VAlign_Top);
	}
	F::AddV(Results, Columns, FMargin(0, 14, 0, 6));
	F::AddV(Results, W.Text(TEXT("ComparisonNotes"), FText::GetEmpty(), 12, EvoStyle::Accent, false, ETextJustify::Left, 886.f));
	Comparison->SetContent(Results);
	F::AddCanvas(Canvas, Comparison, Middle, FVector2D(0.5f, 0.5f), FMargin(0.f, -8.f, 0.f, 0.f), true);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_AnimalPage")), TEXT("AnimalPage")), FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false)->SetZOrder(5);
	UUserWidget* Lineage = W.Child(ClassOf(TEXT("WBP_Lineage")), TEXT("Lineage"));
	EvoBuilder::SetObject(Lineage, TEXT("NodeClass"), ClassOf(TEXT("WBP_ChoiceButton")));
	F::AddCanvas(Canvas, Lineage, Middle, FVector2D(0.5f, 0.5f), FMargin(0.f, -8.f, 0.f, 0.f), true);
	UUserWidget* Book = W.Child(ClassOf(TEXT("WBP_Book")), TEXT("Book"));
	EvoBuilder::SetObject(Book, TEXT("EntryClass"), ClassOf(TEXT("WBP_ChoiceButton")));
	EvoBuilder::SetObject(Book, TEXT("GeneBarClass"), ClassOf(TEXT("WBP_GeneBar")));
	F::AddCanvas(Canvas, Book, Middle, FVector2D(0.5f, 0.5f), FMargin(0.f, -8.f, 0.f, 0.f), true);

	// ---- Time is stopped: a line around the whole screen, over the two edges
	UBorder* Frame = W.Make<UBorder>(TEXT("StopFrame"));
	Frame->SetBrush(UEvoUIStyle::MakeBox(FLinearColor::Transparent, 0.f, S.Glacier, 3.f));
	Frame->SetVisibility(ESlateVisibility::Collapsed);
	F::AddCanvas(Canvas, Frame, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f), false)->SetZOrder(10);

	// ---- In front of all: explanations, then announcements, told even while the book or the lineage is open
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_Tip")), TEXT("Tip")), TopLeft, FVector2D(0.5f, 0.f), FMargin(0.f), true)->SetZOrder(15);
	UUserWidget* Banner = W.Child(ClassOf(TEXT("WBP_Banner")), TEXT("Banner"));
	EvoBuilder::SetObject(Banner, TEXT("FigureMaterial"), LoadAsset<UMaterialInterface>(TEXT("/Game/Materials/M_UIAnimal")));
	F::AddCanvas(Canvas, Banner, Top, FVector2D(0.5f, 0.f), FMargin(0.f, 150.f, 0.f, 0.f), true)->SetZOrder(20);
	W.SetRoot(Canvas);
	W.Finish();
}

#undef LOCTEXT_NAMESPACE
