// Evolution — checks of what stands around a game: the planets kept, the way from one world to another, the menus. In the menu as on a planet (scripted runs only).

#include "Debug/EvoFormerNames.h"
#include "UI/Kit/EvoRows.h"
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Game/EvoGameInstance.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPlayerController.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Debug/EvoInterfaceTests.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoChallengesPageWidget.h"
#include "UI/EvoFaceSubsystem.h"
#include "UI/EvoGameTell.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/EvoHUDWidget.h"
#include "UI/Kit/EvoIdButton.h"
#include "Core/EvoInputSettings.h"
#include "UI/EvoLoadingWidget.h"
#include "UI/EvoMainMenuWidget.h"
#include "UI/EvoNewWorldPageWidget.h"
#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "UObject/UObjectIterator.h"

namespace EvoOutsideTests
{
	/** What was asked for, from one map to the next. */
	struct FAsked { uint32 Planet = 0; int32 Moment = 0; float Seconds = 0.f; int32 Seed = 0; FString Name; };
	static FAsked Asked;
	/** The planet seen before it was begun. */
	struct FMade { uint32 Relief = 0, Print = 0; int32 Seed = 0; bool bLife = false, bFree = false; };
	static FMade Made;
	static uint32 ReliefOf(const UEvoSimulation& Sim) { const TConstArrayView<float> All = Sim.GetAltitudes(); return FCrc::MemCrc32(All.GetData(), All.Num() * sizeof(float)); }

	template <typename T> static T* Open(const UWorld* World)
	{
		for (TObjectIterator<T> It; It; ++It) { if (It->GetWorld() == World && !It->IsTemplate() && It->GetCachedWidget().IsValid() && It->IsVisible()) { return *It; } }
		return nullptr;
	}

	static FString TextOf(const UUserWidget& In, const TCHAR* Name) { const UTextBlock* Text = Cast<UTextBlock>(EvoFormer::Find(In, Name)); return Text ? Text->GetText().ToString() : FString(TEXT("?")); }

	static bool Check(UWorld* World, const TArray<FString>& Args, FString& Why)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0], First = Args.IsValidIndex(1) ? Args[1] : FString();
		UEvoGameInstance* Game = World->GetGameInstance<UEvoGameInstance>();
		UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
		UEvoFaceSubsystem* Faces = UEvoFaceSubsystem::Get(World);
		const UEvoSimulation* Sim = UEvoSimulation::Get(World);
		if (!Game || !Planets || !Faces) { Why = TEXT("no game"); return false; }
		auto Fail = [&Why](const FString& What) { Why += What + TEXT("; "); };
		const UEvoPlanetsPageWidget* Page = Open<UEvoPlanetsPageWidget>(World);
		if (Page && !Page->IsOpen()) { Page = nullptr; }

		if (Mode == TEXT("planets"))
		{
			// The list says what is on the disk, planet by planet, and each one is dressed.
			if (!Page) { Why = TEXT("the page is not open"); return false; }
			const TArray<uint32> List = Page->GetList();
			if (!First.IsEmpty() && List.Num() != FCString::Atoi(*First)) { Fail(FString::Printf(TEXT("%d planets instead of %s"), List.Num(), *First)); }
			int32 Shown = 0, Chosen = 0;
			for (int32 I = 0; I < UEvoPlanetsPageWidget::MaxTiles; ++I)
			{
				const UEvoPlanetTileWidget* Tile = Cast<UEvoPlanetTileWidget>(EvoFormer::Find(*Page, FString::Printf(TEXT("Tile%d"), I)));
				if (!Tile || !Tile->IsVisible()) { continue; }
				++Shown;
				const FEvoPlanetEntry* Entry = Planets->Find(Tile->GetPlanet());
				if (!Entry) { Fail(FString::Printf(TEXT("tile %d shows nobody"), I)); continue; }
				if (TextOf(*Tile, TEXT("NameText")) != UEvoPlanetsPageWidget::NameOf(*Planets, *Entry).ToString()) { Fail(FString::Printf(TEXT("tile %d: another name"), I)); }
				if (!Page->ShowsTrash() && TextOf(*Tile, TEXT("LineText")) != UEvoPlanetsPageWidget::AgeOf(*Entry).ToString()) { Fail(FString::Printf(TEXT("tile %d: another age"), I)); }
				const UEvoGlobeDisc* Globe = Cast<UEvoGlobeDisc>(EvoFormer::Find(*Tile, TEXT("Globe")));
				if (!Tile->IsDressed() || !Globe || !Globe->HasMap()) { Fail(FString::Printf(TEXT("tile %d has no globe"), I)); }
				const int32 Animals = Faces->GetAnimals(Entry->Id, Entry->GetNewest()->Number).Num();
				int32 Portraits = 0;
				for (int32 P = 0; P < 5; ++P) { const auto* Disc = Cast<UEvoPortraitDisc>(EvoFormer::Find(*Tile, FString::Printf(TEXT("Portrait%d"), P))); Portraits += Disc && Disc->IsVisible() && Disc->IsShown(); }
				if (Portraits != Animals || Animals != FMath::Min(5, Entry->GetNewest()->Species)) { Fail(FString::Printf(TEXT("tile %d: %d portraits for %d species"), I, Portraits, Entry->GetNewest()->Species)); }
				Chosen += Globe && Globe->Diameter > 260.f;
				UE_LOG(LogEvolution, Display, TEXT("  planets: \"%s\" / \"%s\", %d portraits, %d moments"), *TextOf(*Tile, TEXT("NameText")), *TextOf(*Tile, TEXT("LineText")), Portraits, Entry->Moments.Num());
			}
			if (Shown == 0 || (List.Num() > Shown && Shown < 3) || Chosen != 1) { Fail(FString::Printf(TEXT("%d tiles, %d chosen"), Shown, Chosen)); }
			// The line: from the first day to now, in the order they were kept, each with its word.
			const TArray<int32> Marks = Page->GetMarks();
			FString Line;
			for (int32 I = 0; I < Marks.Num(); ++I)
			{
				const FString Word = TextOf(*Page, *FString::Printf(TEXT("MarkText%d"), I));
				Line += Word + TEXT(" | ");
				if (Word.IsEmpty()) { Fail(FString::Printf(TEXT("moment %d without a word"), I)); }
				if (Marks[I] > 0 && !Planets->Find(Page->GetChosen())->FindMoment(Marks[I])) { Fail(TEXT("a moment that is not on the disk")); }
				if (I > 0 && Marks[I] != FEvoWayBack::Now && Marks[I] <= Marks[I - 1]) { Fail(TEXT("the line is out of order")); }
			}
			if (Marks.Num() < 2 || Marks[0] != FEvoWayBack::FirstDay) { Fail(TEXT("the line does not start at the first day")); }
			if (Marks.FilterByPredicate([](int32 M) { return M > 0; }).Num() != Planets->Find(Page->GetChosen())->Moments.Num()) { Fail(TEXT("a moment is kept and not shown")); }
			if (TextOf(*Page, TEXT("FactsText")).IsEmpty()) { Fail(TEXT("nothing is said of the moment chosen")); }
			UE_LOG(LogEvolution, Display, TEXT("  planets: %s \"%s\""), *Line, *TextOf(*Page, TEXT("FactsText")));
		}
		else if (Mode == TEXT("menu"))
		{
			// One filled button: the planet left, or the first one to make. Behind it lives that very planet, of which nothing is ever kept.
			const UEvoMainMenuWidget* Menu = Open<UEvoMainMenuWidget>(World);
			const FEvoPlanetEntry* Last = Planets->GetLast();
			if (!Menu || !Sim) { Why = TEXT("no menu"); return false; }
			auto IsThere = [Menu](const TCHAR* Name) { const UWidget* Part = EvoFormer::Find(*Menu, Name); return Part && Part->IsVisible(); };
			if ((First == TEXT("first")) != (Last == nullptr)) { Fail(FString::Printf(TEXT("%d planets kept"), Planets->GetPlanets().Num())); }
			if (IsThere(TEXT("ResumePart")) != (Last != nullptr) || IsThere(TEXT("FirstPart")) != (Last == nullptr) || IsThere(TEXT("NewPart")) != (Last != nullptr)) { Fail(TEXT("not one filled button")); }
			if (Menu->GetPage()) { Fail(Menu->GetPage()->GetName() + TEXT(" stands over it")); }
			if (Menu->GetVeil() > 0.f) { Fail(TEXT("the planet is still hidden")); }
			if (!UEvoSimulationSubsystem::Get(Sim)->IsBackdrop() || Planets->CanKeep(World)) { Fail(TEXT("the world of the menu could be kept")); }
			const int32 Before = Last ? Last->Moments.Num() : 0;
			if (Planets->KeepNow(World, EEvoMomentKind::Kept) || (Last && Planets->GetLast()->Moments.Num() != Before)) { Fail(TEXT("the world of the menu was kept")); }
			if (Last)
			{
				Last = Planets->GetLast();
				const FEvoMomentCard& Card = *Last->GetNewest();
				if (Sim->GetSeed() != Last->Seed || Sim->GetSimTime() < Card.Seconds - 0.05f) { Fail(TEXT("another planet behind the menu")); }
				const FString Line = TextOf(*Menu, TEXT("ResumeLine"));
				if (!Line.Contains(UEvoPlanetsPageWidget::NameOf(*Planets, *Last).ToString())) { Fail(TEXT("the button does not say which planet")); }
				Asked = { Last->Id, Card.Number, Card.Seconds, Last->Seed, UEvoPlanetsPageWidget::NameOf(*Planets, *Last).ToString() };
				UE_LOG(LogEvolution, Display, TEXT("  menu: \"%s\", %s, %s; %.0f s behind it, kept at %.0f"), *Line, *TextOf(*Menu, TEXT("ChallengesValue")), *TextOf(*Menu, TEXT("PlanetsValue")), Sim->GetSimTime(), Card.Seconds);
			}
		}
		else if (Mode == TEXT("moment"))
		{
			if (!Page) { Why = TEXT("the page is not open"); return false; }
			const FEvoPlanetEntry* Entry = Planets->Find(Page->GetChosen());
			const FEvoMomentCard* Card = Entry ? Entry->FindMoment(Page->GetMoment()) : nullptr;
			const FString Kind = Page->GetMoment() == FEvoWayBack::Now ? TEXT("Now") : Page->GetMoment() == FEvoWayBack::FirstDay ? TEXT("FirstDay") : Card ? StaticEnum<EEvoMomentKind>()->GetNameStringByValue(int64(Card->Kind)) : TEXT("nothing");
			if (Kind != First) { Fail(FString::Printf(TEXT("%s is chosen"), *Kind)); }
			if (Card && !TextOf(*Page, TEXT("FactsText")).Contains(FText::AsNumber(Card->Individuals).ToString())) { Fail(TEXT("its inhabitants are not told")); }
		}
		else if (Mode == TEXT("newworld"))
		{
			// The planet in the middle is the one described, empty and still, and its code gives it back.
			const UEvoMainMenuWidget* Menu = Open<UEvoMainMenuWidget>(World);
			UEvoNewWorldPageWidget* Maker = Menu ? Menu->GetNewWorldPage() : nullptr;
			const FEvoWorldChoice* One = Maker && Maker->IsOpen() ? Maker->GetChosen() : nullptr;
			if (!One || !Sim) { Why = TEXT("the page is not open"); return false; }
			if (!First.IsEmpty() && !One->GetKey().Contains(First)) { Fail(FString::Printf(TEXT("%s is chosen"), *One->GetKey())); }
			if (!Maker->IsSettled()) { Fail(TEXT("still being painted")); }
			const FEvoGameSetup Setup = Maker->GetSetup();
			const uint32 Print = One->IsModel() ? One->Model.Print : Setup.GetPrint();
			const UEvoSimulation* Shown = Maker->GetShown();
			if (!Shown) { Why = TEXT("no planet"); return false; }
			if (Shown->GetSeed() != Maker->GetSeed() || Shown->GetSetup().GetPrint() != Print || Shown->GetSetup().World != Setup.World) { Fail(TEXT("another planet is shown")); }
			if (!Shown->GetCreatures().IsEmpty() || !UEvoSimulationSubsystem::Get(Sim)->IsBackdrop() || Planets->CanKeep(World) || (Maker->bRealPlanet && !UEvoSimulationSubsystem::Get(Sim)->IsPaused())) { Fail(TEXT("it is not only a planet to look at")); }
			const UEvoGlobeDisc* Middle = Cast<UEvoGlobeDisc>(EvoFormer::Find(*Maker, TEXT("Globe")));
			if (!Maker->bRealPlanet && (!Middle || !Middle->IsVisible() || !Middle->HasMap())) { Fail(TEXT("the planet is not painted")); }
			if (!One->IsModel())
			{
				const FString Code = Maker->GetCode();
				if (!Maker->ReadCode(Code) || Maker->GetCode() != Code || Maker->GetSetup().GetPrint() != Print || Maker->GetSetup().Seed != Setup.Seed) { Fail(FString::Printf(TEXT("the code %s gives another planet"), *Code)); }
				if (Maker->ReadCode(TEXT("Nowhere-12")) || Maker->ReadCode(TEXT("")) || Maker->ReadCode(TEXT("Plain-0")) || Maker->ReadCode(TEXT("Plain-5-w200")) || Maker->GetCode() != Code) { Fail(TEXT("a wrong code is taken")); }
				if (TextOf(*Maker, TEXT("WaterWord")) != FEvoPlanetSliders::GetWaterWord(Maker->GetSliders().Water).ToString() || TextOf(*Maker, TEXT("WarmthWord")) != FEvoPlanetSliders::GetWarmthWord(Maker->GetSliders().Warmth).ToString()
					|| TextOf(*Maker, TEXT("ReliefWord")) != FEvoPlanetSliders::GetReliefWord(Maker->GetSliders().Relief).ToString()) { Fail(TEXT("the words are not those of the sliders")); }
			}
			int32 Tiles = 0;
			for (int32 I = 0; I < UEvoNewWorldPageWidget::MaxTiles; ++I)
			{
				const UWidget* Box = EvoFormer::Find(*Maker, FString::Printf(TEXT("TileBox%d"), I));
				if (!Box || !Box->IsVisible()) { continue; }
				++Tiles;
				const UEvoGlobeDisc* Globe = Cast<UEvoGlobeDisc>(EvoFormer::Find(*Maker, FString::Printf(TEXT("TileGlobe%d"), I)));
				if (!Globe || !Globe->HasMap() || TextOf(*Maker, *FString::Printf(TEXT("TileName%d"), I)).IsEmpty()) { Fail(FString::Printf(TEXT("tile %d is empty"), I)); }
			}
			Made = { ReliefOf(*Shown), Print, Maker->GetSeed(), Setup.bWithLife, Setup.bFreeEvolution };
			UE_LOG(LogEvolution, Display, TEXT("  new world: %s, %s / %s / %s; %s, %s | %s, %s | %s; \"%s\" %s; %d of %d tiles, changed %d times, %.1f ms the last"), *Maker->GetCode(), *TextOf(*Maker, TEXT("WaterWord")), *TextOf(*Maker, TEXT("WarmthWord")), *TextOf(*Maker, TEXT("ReliefWord")),
				*TextOf(*Maker, TEXT("LifeName")), *TextOf(*Maker, TEXT("LifeCount")), *TextOf(*Maker, TEXT("LikesText")), *TextOf(*Maker, TEXT("FearsText")), *TextOf(*Maker, TEXT("LifePlace")), *TextOf(*Maker, TEXT("StartText")), *TextOf(*Maker, TEXT("RecordText")),
				Tiles, Maker->GetChoices().Num(), Maker->GetNumShaped(), Maker->GetShapeMs());
		}
		else if (Mode == TEXT("made"))
		{
			const UEvoMainMenuWidget* Menu = Open<UEvoMainMenuWidget>(World);
			const UEvoNewWorldPageWidget* Maker = Menu ? Menu->GetNewWorldPage() : nullptr;
			if (!Maker || Maker->GetCode() != First) { Fail(FString::Printf(TEXT("%s instead"), Maker ? *Maker->GetCode() : TEXT("nothing"))); }
		}
		else if (Mode == TEXT("begun"))
		{
			// The game started on the very planet that was looked at, with the choices made there, and it is kept as a planet of its own.
			if (Game->IsTravelling()) { Fail(TEXT("the screen of the journey is still there")); }
			if (!Sim || !Sim->HasWorld() || Sim->GetSeed() != Made.Seed || Sim->GetSetup().GetPrint() != Made.Print || ReliefOf(*Sim) != Made.Relief) { Fail(TEXT("another planet")); }
			else if (Sim->GetCreatures().IsEmpty() == Made.bLife || Sim->GetSetup().bFreeEvolution != Made.bFree || UEvoSimulationSubsystem::Get(Sim)->IsBackdrop()) { Fail(TEXT("not what was chosen")); }
			else { UE_LOG(LogEvolution, Display, TEXT("  begun: seed %d, print %08x, %d animals, free %d, second %.0f"), Sim->GetSeed(), Made.Print, Sim->GetTotalPopulation(), Made.bFree, Sim->GetSimTime()); }
		}
		else if (Mode == TEXT("challenges"))
		{
			// Each poster says what its asset asks, what was done and whether it is under way.
			const UEvoMainMenuWidget* Menu = Open<UEvoMainMenuWidget>(World);
			const UEvoChallengesPageWidget* All = Menu ? Menu->GetChallengesPage() : nullptr;
			if (!All || !All->IsOpen()) { Why = TEXT("the page is not open"); return false; }
			if (!All->IsSettled()) { Fail(TEXT("still being painted")); }
			int32 Shown = 0;
			for (int32 I = 0; I < All->GetCards().Num(); ++I)
			{
				const UEvoChallengeCardWidget* Card = All->GetCards()[I];
				if (!Card || !Card->IsVisible()) { continue; }
				++Shown;
				const UEvoLevelDefinition* Level = Card->GetLevel();
				const TArray<FEvoFact> Facts = Level ? EvoGameTell::Facts(*Level) : TArray<FEvoFact>();
				if (!Level || TextOf(*Card, TEXT("TitleText")) != Level->Title.ToString() || Facts.IsEmpty()) { Fail(FString::Printf(TEXT("card %d says nothing"), I)); continue; }
				for (int32 F = 0; F < Facts.Num(); ++F) { if (TextOf(*Card, *FString::Printf(TEXT("FactText%d"), F)) != Facts[F].Text.ToString()) { Fail(FString::Printf(TEXT("card %d: another fact"), I)); } }
				UE_LOG(LogEvolution, Display, TEXT("  challenge: %s | %s | %s | \"%s\" %s | poster %d"), *TextOf(*Card, TEXT("TitleText")), *TextOf(*Card, TEXT("BriefText")), *FString::JoinBy(Facts, TEXT(", "), [](const FEvoFact& F) { return F.Text.ToString(); }),
					*TextOf(*Card, TEXT("GoText")), *TextOf(*Card, TEXT("RecordText")), !Level->Poster.IsNull());
			}
			if (Shown != FMath::Min(All->GetNumShown(), UEvoProjectSettings::Get().Challenges.Num())) { Fail(FString::Printf(TEXT("%d cards"), Shown)); }
		}
		else if (Mode == TEXT("card"))
		{
			// evo.CheckMenu card <challenge> <new|again|running>: the word on its button.
			const UEvoMainMenuWidget* Menu = Open<UEvoMainMenuWidget>(World);
			const UEvoChallengesPageWidget* All = Menu ? Menu->GetChallengesPage() : nullptr;
			const UEvoChallengeCardWidget* Found = nullptr;
			for (int32 I = 0; All && I < All->GetCards().Num(); ++I) { const UEvoChallengeCardWidget* Card = All->GetCards()[I]; if (Card && Card->IsVisible() && Card->GetLevel() && Card->GetLevel()->GetName().Contains(First)) { Found = Card; } }
			const FString State = Args.IsValidIndex(2) ? Args[2] : FString();
			if (!Found) { Why = TEXT("it is not on the screen"); return false; }
			const FString Word = TextOf(*Found, TEXT("GoText"));
			const FText Wanted = State == TEXT("running") ? NSLOCTEXT("EvoChallenges", "Resume", "Resume") : State == TEXT("again") ? NSLOCTEXT("EvoChallenges", "TryAgain", "Try again") : NSLOCTEXT("EvoChallenges", "TakeUp", "Take it up");
			if (Word != Wanted.ToString() || (Found->GetPlanet() != 0) != (State == TEXT("running"))) { Fail(FString::Printf(TEXT("\"%s\", \"%s\""), *Word, *TextOf(*Found, TEXT("RecordText")))); }
		}
		else if (Mode == TEXT("chosen"))
		{
			// An option as it is kept, and as the page shows it when it is open.
			const UEvoOptionsPageWidget* Options = Open<UEvoOptionsPageWidget>(World);
			const int32 Asked2 = Args.IsValidIndex(2) ? FCString::Atoi(*Args[2]) : 0, Now = Options ? Options->GetChoice(FName(*First)) : INDEX_NONE;
			if (Now != Asked2) { Fail(FString::Printf(TEXT("%s is at %d instead of %d"), *First, Now, Asked2)); }
		}
		else if (Mode == TEXT("key"))
		{
			// The key of an action, and whether the page is waiting for another one.
			const UEvoOptionsPageWidget* Options = Open<UEvoOptionsPageWidget>(World);
			const FKey Wanted = Args.IsValidIndex(2) ? FKey(*Args[2]) : EKeys::Invalid;
			if (!Options || !Options->IsOpen()) { Fail(TEXT("the options are not open")); }
			else if (Options->GetListening() != (Args.IsValidIndex(3) ? FName(*First) : NAME_None)) { Fail(FString::Printf(TEXT("waits for \"%s\""), *Options->GetListening().ToString())); }
			if (UEvoInputSettings::Get(World)->GetKey(FName(*First)) != Wanted) { Fail(FString::Printf(TEXT("%s has %s"), *First, *UEvoInputSettings::Get(World)->GetKey(FName(*First)).ToString())); }
		}
		else if (Mode == TEXT("world") || Mode == TEXT("observing"))
		{
			// The planet and its instruments, or the planet alone.
			const AEvoPlayerController* Player = Cast<AEvoPlayerController>(World->GetFirstPlayerController());
			const UEvoHUDWidget* HUD = Player ? Player->GetHUDWidget() : nullptr;
			if (!HUD || Player->IsPauseMenuOpen() || HUD->IsPageOpen()) { Fail(TEXT("something stands over the planet")); }
			else if (HUD->IsObserving() != (Mode == TEXT("observing"))) { Fail(HUD->IsObserving() ? TEXT("the interface is hidden") : TEXT("the interface is shown")); }
		}
		else if (Mode == TEXT("options"))
		{
			// One tab, its choices lit as they are kept, its keys written as they are read by the game.
			const UEvoOptionsPageWidget* Options = Open<UEvoOptionsPageWidget>(World);
			if (!Options || !Options->IsOpen()) { Why = TEXT("the options are not open"); return false; }
			const int32 Tab = First.IsEmpty() ? Options->GetTab() : FCString::Atoi(*First);
			if (Options->GetTab() != Tab) { Fail(FString::Printf(TEXT("tab %d is open"), Options->GetTab())); }
			FString Line;
			for (const UEvoOptionRow* Row : Options->GetOptions())
			{
				if (!Row->IsVisible() || !Row->GetParent()->IsVisible()) { continue; }
				const FName Name = Row->Option;
				const int32 Chosen = Options->GetChoice(Name);
				if (Chosen < 0 || Chosen >= Row->NumAnswers()) { Fail(FString::Printf(TEXT("%s has no choice"), *Name.ToString())); continue; }
				const FString Word = TextOf(*Options, *FString::Printf(TEXT("%sText%d"), *Name.ToString(), Chosen));
				Line += FString::Printf(TEXT("%s %s, "), *Name.ToString(), Word == TEXT("?") ? (Chosen > 0 ? TEXT("on") : TEXT("off")) : *Word);
			}
			if (Tab == UEvoOptionsPageWidget::Keys)
			{
				const UEvoInputSettings* Mine = UEvoInputSettings::Get(World);
				static const TCHAR* Actions[] = { TEXT("TogglePause"), TEXT("NextHerd"), TEXT("Follow"), TEXT("CycleHeatmap"), TEXT("Book"), TEXT("Undo"), TEXT("Observe"), TEXT("SpeedUp"), TEXT("SpeedDown") };
				for (int32 I = 0; I < UE_ARRAY_COUNT(Actions); ++I)
				{
					const FString Word = UEvoInputSettings::Word(World, Actions[I]).ToString();
					if (TextOf(*Options, *FString::Printf(TEXT("KeyText%d"), I)) != Word || TextOf(*Options, *FString::Printf(TEXT("KeyDoes%d"), I)) != Mine->Does(Actions[I]).ToString() || Word.IsEmpty()) { Fail(FString::Printf(TEXT("the key of %s is not the one written"), Actions[I])); }
					Line += Word + TEXT(" ");
				}
			}
			if (Tab == UEvoOptionsPageWidget::Image && (!Options->HasPreview() || TextOf(*Options, TEXT("FramesText")).Len() < 12)) { Fail(TEXT("no picture of the world")); }
			UE_LOG(LogEvolution, Display, TEXT("  options %d: %s\"%s\""), Tab, *Line, *TextOf(*Options, TEXT("SaidText")));
		}
		else if (Mode == TEXT("words"))
		{
			// Whatever page or menu stands there: every word whole, on the screen, over no other.
			int32 Words = 0;
			const UUserWidget* Read = Page;
			if (const UEvoOptionsPageWidget* Options = Open<UEvoOptionsPageWidget>(World); Options && Options->IsOpen()) { Read = Options; }
			if (const UEvoMainMenuWidget* Menu = Open<UEvoMainMenuWidget>(World); Menu && Menu->GetPage()) { Read = Menu->GetPage(); }
			for (TObjectIterator<UUserWidget> It; It && !Read; ++It) { if (It->GetWorld() == World && It->IsInViewport() && It->IsVisible()) { Read = *It; } }
			FVector2D Size;
			World->GetGameViewport()->GetViewportSize(Size);
			const FSlateRect Whole = Read ? Read->GetCachedGeometry().GetRenderBoundingRect() : FSlateRect();
			if (!Read || !EvoInterfaceTests::CheckWords(*Read, Whole, Words)) { Fail(TEXT("words cut, lost or one over another")); }
			if (Words < 4) { Fail(FString::Printf(TEXT("%d words"), Words)); }
		}
		else if (Mode == TEXT("question"))
		{
			if (!Page || Page->IsAsking() != (First != TEXT("none"))) { Fail(TEXT("the question is not there, or stays")); }
		}
		else if (Mode == TEXT("trash"))
		{
			if (Planets->GetPlanets(true).Num() != FCString::Atoi(*First)) { Fail(FString::Printf(TEXT("%d planets taken away"), Planets->GetPlanets(true).Num())); }
		}
		else if (Mode == TEXT("named"))
		{
			const FEvoPlanetEntry* Entry = Page ? Planets->Find(Page->GetChosen()) : nullptr;
			FString Name = First;
			for (int32 I = 2; I < Args.Num(); ++I) { Name += TEXT(" ") + Args[I]; }
			if (!Entry || Planets->GetName(*Entry).ToString() != Name) { Fail(FString::Printf(TEXT("it is called %s"), Entry ? *Planets->GetName(*Entry).ToString() : TEXT("nothing"))); }
		}
		else if (Mode == TEXT("says"))
		{
			if (!Page || TextOf(*Page, TEXT("StatusText")).IsEmpty()) { Fail(TEXT("nothing is said")); }
			else { UE_LOG(LogEvolution, Display, TEXT("  says: \"%s\""), *TextOf(*Page, TEXT("StatusText"))); }
		}
		else if (Mode == TEXT("loading"))
		{
			// On the way: the name, a sentence, a picture or a globe, a line that is neither empty nor full.
			const UEvoLoadingWidget* Way = Game->GetJourneyScreen();
			if (!Way || !Way->IsInViewport()) { Why = TEXT("no journey"); return false; }
			const FString Place = TextOf(*Way, TEXT("PlaceText")), Sentence = TextOf(*Way, TEXT("SentenceText"));
			if (!Place.Contains(Asked.Name) || Sentence.Len() < 10) { Fail(FString::Printf(TEXT("it says \"%s\", \"%s\""), *Place, *Sentence)); }
			if (!First.IsEmpty() && Way->ShowsPicture() != (First == TEXT("picture"))) { Fail(FString::Printf(TEXT("no %s"), *First)); }
			if (Way->GetRenderOpacity() < 0.99f) { Fail(FString::Printf(TEXT("it covers %.2f of the screen"), Way->GetRenderOpacity())); }
			UE_LOG(LogEvolution, Display, TEXT("  loading: \"%s\", \"%s\", line at %.2f"), *Place, *Sentence, Way->GetShare());
		}
		else if (Mode == TEXT("there"))
		{
			// The world asked for, at the moment asked for, seen from where it was left, and nothing over it any more.
			if (Game->IsTravelling()) { Fail(TEXT("the screen of the journey is still there")); }
			if (!Sim || !Sim->HasWorld() || Sim->GetSeed() != Asked.Seed) { Fail(TEXT("another planet")); }
			else if (Sim->GetSimTime() < Asked.Seconds - 0.05f || Sim->GetSimTime() > Asked.Seconds + 20.f) { Fail(FString::Printf(TEXT("second %.0f instead of %.0f"), Sim->GetSimTime(), Asked.Seconds)); }
			if (!Planets->GetCurrent() || Planets->GetCurrent()->Id != Asked.Planet) { Fail(TEXT("its moments would go to another planet")); }
			const TSharedPtr<const FEvoPlanetFace> Face = Asked.Moment > 0 ? Faces->GetFace(Asked.Planet, Asked.Moment) : nullptr;
			const auto* Camera = World->GetFirstPlayerController() ? Cast<AEvoOrbitCameraPawn>(World->GetFirstPlayerController()->GetPawn()) : nullptr;
			if (Face && Face->ViewAltitude > 0.f && Camera && (Camera->GetPlace().Orientation.AngularDistance(Face->View) > 0.02 || !FMath::IsNearlyEqual(Camera->GetPlace().Altitude, Face->ViewAltitude, 0.02f * Face->ViewAltitude + 0.01f)))
			{
				Fail(FString::Printf(TEXT("seen from elsewhere (%.2f rad, altitude %.2f instead of %.2f)"), Camera->GetPlace().Orientation.AngularDistance(Face->View), Camera->GetPlace().Altitude, Face->ViewAltitude));
			}
		}
		else if (Mode == TEXT("stays"))
		{
			// The journey was refused: the same world, the page and its reason.
			if (Game->IsTravelling()) { Fail(TEXT("still on the way")); }
			if (!Page || TextOf(*Page, TEXT("StatusText")).IsEmpty()) { Fail(TEXT("no reason is given")); }
			else { UE_LOG(LogEvolution, Display, TEXT("  stays: \"%s\""), *TextOf(*Page, TEXT("StatusText"))); }
		}
		else { Fail(TEXT("unknown check")); }
		return Why.IsEmpty();
	}

	static FAutoConsoleCommandWithWorldAndArgs CheckCommand(TEXT("evo.CheckMenu"), TEXT("evo.CheckMenu menu [first]|planets [n]|moment <kind>|words|question [none]|trash <n>|named <name>|says|options [tab]|chosen <option> <choice>|key <action> <key> [waits]|world|observing|newworld [key]|made <code>|begun|challenges|card <challenge> new|again|running|loading [picture|globe]|there|stays"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FString Why;
			const bool bOK = World && Check(World, Args, Why);
			if (!Why.IsEmpty()) { UE_LOG(LogEvolution, Warning, TEXT("  menu %s: %s"), Args.IsEmpty() ? TEXT("") : *Args[0], *Why); }
			UE_LOG(LogEvolution, Display, TEXT("evo.CheckMenu %s: %s"), Args.IsEmpty() ? TEXT("") : *Args[0], bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));

	static FAutoConsoleCommand HoldCommand(TEXT("evo.HoldJourney"), TEXT("evo.HoldJourney 1|0: the screen of the loading stays before it changes worlds, or goes on"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args) { UEvoLoadingWidget::bHold = Args.IsEmpty() || Args[0] != TEXT("0"); }));

	/** One byte of the file of the moment chosen, or its end: in the folder of a script only. */
	/** The gestures of the page of a new planet. */
	static FAutoConsoleCommandWithWorldAndArgs NewWorldCommand(TEXT("evo.NewWorld"), TEXT("evo.NewWorld move <water> <warmth> <relief> (below 0: as it is)|slide <water|warmth|relief> <to> <seconds>|seed <n>|code <text>|life 0|1|free 0|1|real 0|1"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const UEvoMainMenuWidget* Menu = World ? Open<UEvoMainMenuWidget>(World) : nullptr;
			UEvoNewWorldPageWidget* Page = Menu ? Menu->GetNewWorldPage() : nullptr;
			if (!Page || !Page->IsOpen() || Args.Num() < 2) { UE_LOG(LogEvolution, Error, TEXT("evo.NewWorld: the page is not open")); return; }
			if (Args[0] == TEXT("move") && Args.Num() > 3) { Page->Move(FCString::Atof(*Args[1]), FCString::Atof(*Args[2]), FCString::Atof(*Args[3])); }
			else if (Args[0] == TEXT("slide") && Args.Num() > 3)
			{
				// As a hand does: a little further at each frame. What it cost is written at the end.
				struct FSlide { TWeakObjectPtr<UEvoNewWorldPageWidget> Page; int32 Which = 0; float From = 0.f, To = 0.f, Seconds = 1.f; double Start = 0., Last = 0.; TArray<float> Frames; int32 Before = 0; };
				TSharedRef<FSlide> Slide = MakeShared<FSlide>();
				const FEvoPlanetSliders Now = Page->GetSliders();
				*Slide = { Page, Args[1] == TEXT("water") ? 0 : Args[1] == TEXT("warmth") ? 1 : 2, Args[1] == TEXT("water") ? Now.Water : Args[1] == TEXT("warmth") ? Now.Warmth : Now.Relief, FCString::Atof(*Args[2]), FMath::Max(FCString::Atof(*Args[3]), 0.1f), FPlatformTime::Seconds(), FPlatformTime::Seconds(), {}, Page->GetNumShaped() };
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Slide](float)
				{
					if (!Slide->Page.IsValid()) { return false; }
					const double Time = FPlatformTime::Seconds();
					Slide->Frames.Add(float(1000. * (Time - Slide->Last)));
					Slide->Last = Time;
					const float T = FMath::Clamp(float(Time - Slide->Start) / Slide->Seconds, 0.f, 1.f), At = FMath::Lerp(Slide->From, Slide->To, T);
					Slide->Page->Move(Slide->Which == 0 ? At : -1.f, Slide->Which == 1 ? At : -1.f, Slide->Which == 2 ? At : -1.f);
					if (T < 1.f) { return true; }
					Slide->Frames.Sort();
					UE_LOG(LogEvolution, Display, TEXT("evo.NewWorld slide: %d planets in %.1f s; frames %.1f ms p50, %.1f p95, %.1f worst"), Slide->Page->GetNumShaped() - Slide->Before, Slide->Seconds, Slide->Frames[Slide->Frames.Num() / 2], Slide->Frames[Slide->Frames.Num() * 95 / 100], Slide->Frames.Last());
					return false;
				}));
			}
			else if (Args[0] == TEXT("seed")) { Page->SetSeed(FCString::Atoi(*Args[1])); }
			else if (Args[0] == TEXT("code")) { UE_LOG(LogEvolution, Display, TEXT("evo.NewWorld code %s: %s"), *Args[1], Page->ReadCode(Args[1]) ? TEXT("read") : TEXT("refused")); }
			else if (Args[0] == TEXT("life")) { Page->SetLife(Args[1] != TEXT("0")); }
			else if (Args[0] == TEXT("free")) { Page->SetFree(Args[1] != TEXT("0")); }
			else if (Args[0] == TEXT("real")) { Page->SetReal(Args[1] != TEXT("0")); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs DamageCommand(TEXT("evo.DamageMoment"), TEXT("evo.DamageMoment [cut]: the file of the moment chosen on the page is changed, or cut (scripted runs only)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const UEvoPlanetsPageWidget* Page = Open<UEvoPlanetsPageWidget>(World);
			UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
			if (!Page || !Planets || !UEvoProjectSettings::IsScriptedRun() || !Planets->GetRoot().Contains(TEXT("EvoScript"))) { return; }
			Planets->Settle();
			const FString Path = Planets->GetPath(Page->GetChosen(), Page->GetMoment());
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() < 1000) { return; }
			if (Args.IsEmpty()) { Bytes[Bytes.Num() - 500] ^= 0x5A; } else { Bytes.SetNum(Bytes.Num() / 2); }
			FFileHelper::SaveArrayToFile(Bytes, *Path);
		}));

	static FAutoConsoleCommandWithWorldAndArgs GestureCommand(TEXT("evo.MyPlanets"), TEXT("evo.MyPlanets pick <n>|moment <kind|n>|name <name>|ask: clicks on the page of the planets as the player does; ask: remembers what is chosen, for evo.CheckMenu there"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UEvoPlanetsPageWidget* Page = Open<UEvoPlanetsPageWidget>(World);
			const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(World);
			if (!Page || !Page->IsOpen() || Args.IsEmpty() || !Planets) { UE_LOG(LogEvolution, Error, TEXT("evo.MyPlanets: the page is not open")); return; }
			const FEvoPlanetEntry* Entry = Planets->Find(Page->GetChosen());
			auto Tile = [Page](int32 I) { return Cast<UEvoPlanetTileWidget>(EvoFormer::Find(*Page, FString::Printf(TEXT("Tile%d"), I))); };
			if (Args[0] == TEXT("pick") && Args.IsValidIndex(1)) { if (UEvoPlanetTileWidget* One = Tile(FCString::Atoi(*Args[1])); One && One->IsVisible()) { One->GetButton()->OnClicked.Broadcast(); return; } }
			else if (Args[0] == TEXT("moment") && Args.IsValidIndex(1) && Entry)
			{
				const TArray<int32> Marks = Page->GetMarks();
				for (int32 I = 0; I < Marks.Num(); ++I)
				{
					const FEvoMomentCard* Card = Entry->FindMoment(Marks[I]);
					const FString Kind = Marks[I] == FEvoWayBack::Now ? TEXT("Now") : !Card ? TEXT("FirstDay") : StaticEnum<EEvoMomentKind>()->GetNameStringByValue(int64(Card->Kind));
					auto* Mark = Kind == Args[1] || (Args[1].IsNumeric() && FCString::Atoi(*Args[1]) == I) ? Cast<UButton>(EvoFormer::Find(*Page, FString::Printf(TEXT("Mark%d"), I))) : nullptr;
					if (Mark) { Mark->OnClicked.Broadcast(); return; }
				}
			}
			else if (Args[0] == TEXT("name"))
			{
				FString Name;
				for (int32 I = 1; I < Args.Num(); ++I) { Name += (I > 1 ? TEXT(" ") : TEXT("")) + Args[I]; }
				for (int32 I = 0; I < UEvoPlanetsPageWidget::MaxTiles; ++I)
				{
					if (!Tile(I) || Tile(I)->GetPlanet() != Page->GetChosen()) { continue; }
					Tile(I)->GetRenameButton()->OnClicked.Broadcast();
					Tile(I)->GetNameBox()->SetText(FText::FromString(Name));
					Tile(I)->GetNameBox()->OnTextCommitted.Broadcast(FText::FromString(Name), ETextCommit::OnEnter);
					return;
				}
			}
			else if (Args[0] == TEXT("ask") && Entry)
			{
				const FEvoMomentCard* Card = Entry->FindMoment(Page->GetMoment());
				Asked = { Entry->Id, Page->GetMoment(), Card ? Card->Seconds : 0.f, Entry->Seed, UEvoPlanetsPageWidget::NameOf(*Planets, *Entry).ToString() };
				return;
			}
			UE_LOG(LogEvolution, Error, TEXT("evo.MyPlanets: nothing to click for %s"), *FString::Join(Args, TEXT(" ")));
		}));
}
#endif
