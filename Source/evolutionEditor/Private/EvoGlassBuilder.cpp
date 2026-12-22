// Evolution — Widget Blueprints of the refreshed interface ("Verre" look, "Horizon" HUD: Docs/INTERFACE.md).

#include "EvoContentBuilder.h"
#include "EvoGlass.h"

#include "Components/Spacer.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UI/EvoBottomLineWidget.h"
#include "UI/EvoComponentsWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoObjectivePanelWidget.h"
#include "UI/EvoSpeciesCardWidget.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoTimePanelWidget.h"
#include "UI/EvoTipWidget.h"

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

	// ---------------------------------------------------------------- Card of the species chosen
	{
		FEvoGlass W(PathOf(TEXT("WBP_SpeciesCard")), UEvoSpeciesCardWidget::StaticClass());
		if (W.IsNew())
		{
			const UEvoUIStyle& S = W.S;
			auto* Row = W.Make<UHorizontalBox>();
			auto* Words = W.Make<UVerticalBox>();
			F::AddV(Words, W.Say(TEXT("NameText"), FText::GetEmpty(), 26.f, S.Ivory, Weight::Medium, ETextJustify::Left, 276.f));
			F::AddV(Words, W.Say(TEXT("StateText"), FText::GetEmpty(), S.Label, S.Quiet, Weight::Regular, ETextJustify::Left, 276.f), FMargin(0, 1, 0, 0));
			F::AddH(Row, Words, FMargin(0, 0, 18, 0), true);
			F::AddH(Row, W.PressText(TEXT("GoButton"), LOCTEXT("GoThere", "Go there"), EEvoButtonLook::Solid), FMargin(0, 0, 20, 0));
			F::AddH(Row, W.PressText(TEXT("SheetButton"), LOCTEXT("SpeciesPage", "Its page"), EEvoButtonLook::Line));
			W.SetRoot(W.Size(W.Pane(nullptr, Row, FMargin(24.f, 20.f)), 560.f, 0.f));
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
	const FAnchors TopLeft(0.f, 0.f), Top(0.5f, 0.f), TopRight(1.f, 0.f), Bottom(0.5f, 1.f), BottomLeft(0.f, 1.f), BottomRight(1.f, 1.f), Middle(0.5f, 0.5f);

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
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_SpeciesCard")), TEXT("SpeciesCard")), BottomLeft, FVector2D(0.f, 1.f), FMargin(34.f, -144.f, 0.f, 0.f), true);

	// ---- Former panels, opened by the buttons of the line until the tray, the lenses and the card of the animal replace them
	auto* Badge = W.Panel(TEXT("FollowBadge"), FMargin(14.f, 7.f), FLinearColor(0.005f, 0.026f, 0.029f, 0.88f), 18.f);
	auto* Track = W.Make<UVerticalBox>();
	F::AddV(Track, W.Text(TEXT("FollowState"), FText::GetEmpty(), 12, EvoStyle::TextMain, true, ETextJustify::Center, 360.f));
	F::AddV(Track, W.Size(W.FEvoWidgetFactory::Bar(TEXT("FollowEnergy"), EvoStyle::Accent), 0.f, 4.f), FMargin(0, 5, 0, 0));
	Badge->SetContent(Track);
	Badge->SetVisibility(ESlateVisibility::Collapsed);
	F::AddCanvas(Canvas, Badge, TopLeft, FVector2D(0.5f, 1.f), FMargin(0.f), true);
	auto* Cell = W.Panel(TEXT("CellPanel"), FMargin(12.f, 10.f));
	auto* Readout = W.Make<UVerticalBox>();
	F::AddV(Readout, W.Size(W.Text(TEXT("CellTitle"), FText::GetEmpty(), 14, EvoStyle::Accent, true, ETextJustify::Left, 354.f), 356.f, 0.f));
	F::AddV(Readout, W.Text(TEXT("CellInfoText"), FText::GetEmpty(), 12, EvoStyle::TextMain, false, ETextJustify::Left, 354.f), FMargin(0, 6, 0, 0));
	F::AddV(Readout, W.Text(TEXT("CellEffects"), FText::GetEmpty(), 12, EvoStyle::Gold, false, ETextJustify::Left, 354.f), FMargin(0, 8, 0, 0));
	F::AddV(Readout, W.Text(TEXT("CellStocks"), FText::GetEmpty(), 12, EvoStyle::TextDim, false, ETextJustify::Left, 354.f), FMargin(0, 8, 0, 0));
	Cell->SetContent(Readout);
	F::AddCanvas(Canvas, Cell, BottomLeft, FVector2D(0.f, 1.f), FMargin(24.f, -140.f, 0.f, 0.f), true);
	// Child instances copy their class defaults when created: the class references are set on each instance.
	UUserWidget* Maps = W.Child(ClassOf(TEXT("WBP_HeatmapPanel")), TEXT("HeatmapPanel"));
	EvoBuilder::SetObject(Maps, TEXT("ModeButtonClass"), ClassOf(TEXT("WBP_ChoiceButton")));
	F::AddCanvas(Canvas, Maps, BottomRight, FVector2D(1.f, 1.f), FMargin(-24.f, -257.f, 0.f, 0.f), true);
	UUserWidget* Tools = W.Child(ClassOf(TEXT("WBP_PowerBar")), TEXT("PowerBar"));
	EvoBuilder::SetObject(Tools, TEXT("PowerButtonClass"), ClassOf(TEXT("WBP_PowerButton")));
	EvoBuilder::SetObject(Tools, TEXT("SettingClass"), ClassOf(TEXT("WBP_ChoiceButton")));
	EvoBuilder::SetObject(Tools, TEXT("SliderClass"), ClassOf(TEXT("WBP_Slider")));
	F::AddCanvas(Canvas, Tools, Bottom, FVector2D(0.5f, 1.f), FMargin(0.f, -136.f, 0.f, 0.f), true);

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
	F::AddCanvas(Canvas, Pill(TEXT("PausedPill"), WithKey(LOCTEXT("PausedWords", "Time is stopped. You can look, aim and act"), LOCTEXT("PausedKey", "Space"))), Top, FVector2D(0.5f, 0.f), FMargin(0.f, 142.f, 0.f, 0.f), true);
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
	UUserWidget* Lineage = W.Child(ClassOf(TEXT("WBP_Lineage")), TEXT("Lineage"));
	EvoBuilder::SetObject(Lineage, TEXT("NodeClass"), ClassOf(TEXT("WBP_ChoiceButton")));
	F::AddCanvas(Canvas, Lineage, Middle, FVector2D(0.5f, 0.5f), FMargin(0.f, -8.f, 0.f, 0.f), true);
	UUserWidget* Book = W.Child(ClassOf(TEXT("WBP_Book")), TEXT("Book"));
	EvoBuilder::SetObject(Book, TEXT("EntryClass"), ClassOf(TEXT("WBP_ChoiceButton")));
	EvoBuilder::SetObject(Book, TEXT("NeedClass"), ClassOf(TEXT("WBP_Need")));
	EvoBuilder::SetObject(Book, TEXT("GeneBarClass"), ClassOf(TEXT("WBP_GeneBar")));
	F::AddCanvas(Canvas, Book, Middle, FVector2D(0.5f, 0.5f), FMargin(0.f, -8.f, 0.f, 0.f), true);

	// ---- In front of all: explanations, then announcements, told even while the book or the lineage is open
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_Tip")), TEXT("Tip")), TopLeft, FVector2D(0.5f, 0.f), FMargin(0.f), true)->SetZOrder(15);
	F::AddCanvas(Canvas, W.Child(ClassOf(TEXT("WBP_Banner")), TEXT("Banner")), Top, FVector2D(0.5f, 0.f), FMargin(0.f, 124.f, 0.f, 0.f), true)->SetZOrder(20);
	W.SetRoot(Canvas);
	W.Finish();
}

#undef LOCTEXT_NAMESPACE
