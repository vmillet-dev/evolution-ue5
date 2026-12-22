// Evolution — Widget Blueprints of the refreshed interface ("Verre" look, "Horizon" HUD: Docs/INTERFACE.md).

#include "EvoContentBuilder.h"
#include "EvoGlass.h"

#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UI/EvoComponentsWidget.h"
#include "UI/EvoMiniPlanetWidget.h"

#define LOCTEXT_NAMESPACE "EvoGlass"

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

#undef LOCTEXT_NAMESPACE
