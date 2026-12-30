// Evolution — the game played by a test.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Core/EvoSettings.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/UserInterfaceSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Game/EvoGameInstance.h"
#include "Game/EvoPlayerController.h"
#include "Genetics/EvoGenomeConfig.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "IAutomationDriver.h"
#include "IAutomationDriverModule.h"
#include "IDriverSequence.h"
#include "Misc/Guid.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "PlayInEditorDataTypes.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Types/ReflectionMetadata.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SViewport.h"

// ------------------------------------------------------------------------------------------------ One launch of the game

bool FEvoScreen::Start(const TCHAR* Map, FIntPoint Size)
{
	const bool bFree = InGame([this, Map, Size]()
	{
		if (GEditor->IsPlaySessionInProgress()) { return false; }
		if (!Profile)
		{
			// No font of the game or of the engine holds the thin space of French numbers: it is drawn as a space, and the engine sometimes says so.
			Test.AddExpectedMessage(TEXT("codepoint U\\+202f"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
			Quality = Scalability::GetQualityLevels();
			InterfaceScale = GetDefault<UUserInterfaceSettings>()->ApplicationScale;
			Profile = MakeUnique<FEvoProfile::FScope>(TEXT("EvoTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(12) + TEXT("_"));
			// The messages of the editor (shaders being compiled) rise over the corner of the game.
			FSlateNotificationManager::Get().SetAllowNotifications(false);
			IAutomationDriverModule::Get().Enable();
			Driver = IAutomationDriverModule::Get().CreateDriver();
		}
		// Without a window on the desktop the engine leaves its mouse anywhere, and looks for what is clicked in the window it happens to be over: over none, it finds the game.
		FSlateApplication::Get().SetCursorPos(FVector2D(-100000.));
		ULevelEditorPlaySettings* Settings = NewObject<ULevelEditorPlaySettings>();
		Settings->NewWindowWidth = Size.X;
		Settings->NewWindowHeight = Size.Y;
		Settings->CenterNewWindow = true;
		Settings->EnableGameSound = false;
		Settings->GameGetsMouseControl = true;
		Settings->ShowMouseControlLabel = false;
		Settings->LastExecutedPlayModeType = PlayMode_InEditorFloating;
		Settings->SetPlayNetMode(PIE_Standalone);
		Settings->SetPlayNumberOfClients(1);
		FRequestPlaySessionParams Request;
		Request.EditorPlaySettings = Settings;
		Request.GlobalMapOverride = Map;
		GEditor->RequestPlaySession(Request);
		return true;
	});
	if (!Test.TestTrue(TEXT("Aucune partie n'est déjà ouverte dans l'éditeur"), bFree) || !Expect(TEXT("La fenêtre du jeu s'ouvre"), []() { return GetWorld() && GetWorld()->GetGameViewport() && GetWorld()->GetFirstPlayerController(); }, 60.)) { return false; }
	// The shortcuts of the editor while it plays: Escape would close the game before reaching it.
	InGame([]()
	{
		GetWorld()->GetGameViewport()->OnGameViewportInputKey().Unbind();
		// Each moment kept is one a test asked for.
		UEvoPlanetSubsystem::Get(GetWorld())->bLandmarks = false;
	});
	return true;
}

bool FEvoScreen::OpenMenu(FIntPoint Size)
{
	return Start(TEXT("/Game/Maps/L_MainMenu"), Size) && Expect(TEXT("Le menu principal est prêt"), []() { return IsShown(TEXT("WBP_MainMenu/OptionsButton")); }, 60.);
}

bool FEvoScreen::OpenPlanet(int32 Seed, float Minutes, bool bFreeEvolution, FIntPoint Size)
{
	if (!OpenMenu(Size)) { return false; }
	InGame([=]()
	{
		FEvoGameSetup Setup;
		Setup.Seed = Seed;
		Setup.bFreeEvolution = bFreeEvolution;
		GetGame()->StartGame(UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous(), Setup);
	});
	if (!ExpectPlanet()) { return false; }
	InGame([Minutes]()
	{
		UEvoSimulationSubsystem::Get(GetWorld())->SetTimeSpeed(EEvoTimeSpeed::Paused);
		if (Minutes > 0.f) { GetSimulation()->RunFor(60.f * Minutes); }
	});
	// The game has things to say of these minutes (a goal, a food nobody eats): said before the test begins.
	Wait(0.5);
	return true;
}

bool FEvoScreen::ExpectPlanet()
{
	return Expect(TEXT("La planète est prête, et les touches vont au jeu"), []()
	{
		return GetHUD() && IsShown(TEXT("WBP_HUD")) && !IsShown(TEXT("WBP_Loading")) && !GetGame()->IsTravelling() && GetWorld()->GetGameViewport()->GetGameViewportWidget()->HasAnyUserFocusOrFocusedDescendants();
	}, 60.);
}

void FEvoScreen::Quit()
{
	if (!InGame([]() { const bool bOpen = GEditor->IsPlaySessionInProgress(); if (bOpen) { GEditor->RequestEndPlayMap(); } return bOpen; })) { return; }
	Expect(TEXT("La fenêtre du jeu se ferme"), []() { return !GEditor->IsPlaySessionInProgress(); }, 60.);
}

void FEvoScreen::Close()
{
	if (!Profile) { return; }
	Quit();
	InGame([this]()
	{
		Driver.Reset();
		IAutomationDriverModule::Get().Disable();
		FSlateNotificationManager::Get().SetAllowNotifications(true);
		Profile.Reset();
		Scalability::SetQualityLevels(Quality);
		GetMutableDefault<UUserInterfaceSettings>()->ApplicationScale = InterfaceScale;
	});
}

// ------------------------------------------------------------------------------------------------ The game

UWorld* FEvoScreen::GetWorld() { return GEditor ? GEditor->PlayWorld.Get() : nullptr; }
AEvoPlayerController* FEvoScreen::GetPlayer() { return GetWorld() ? Cast<AEvoPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr; }
UEvoHUDWidget* FEvoScreen::GetHUD() { return GetPlayer() ? GetPlayer()->GetHUDWidget() : nullptr; }
UEvoSimulation* FEvoScreen::GetSimulation() { return UEvoSimulation::Get(GetWorld()); }
UEvoGameInstance* FEvoScreen::GetGame() { return GetWorld() ? GetWorld()->GetGameInstance<UEvoGameInstance>() : nullptr; }

namespace
{
	/** Neither it nor anything around it is hidden, up to the window. */
	bool CanBeSeen(const UWidget* Widget)
	{
		while (Widget)
		{
			if (!Widget->IsVisible() || Widget->GetRenderOpacity() <= 0.f) { return false; }
			if (const UPanelWidget* Panel = Widget->GetParent()) { Widget = Panel; continue; }
			const UUserWidget* Around = Widget->GetTypedOuter<UUserWidget>();
			if (!Around) { const UUserWidget* Root = Cast<UUserWidget>(Widget); return Root && Root->IsInViewport(); }
			Widget = Around;
		}
		return false;
	}
	/** The rows of a part of a page, in order, whatever box each one stands in: as the page itself collects them. */
	TArray<UUserWidget*> ListRows(UWidget* Part)
	{
		TArray<UUserWidget*> Out;
		if (const UPanelWidget* Panel = Cast<UPanelWidget>(Part))
		{
			for (UWidget* Child : Panel->GetAllChildren())
			{
				if (UUserWidget* Row = Cast<UUserWidget>(Child)) { Out.Add(Row); }
				else { Out.Append(ListRows(Child)); }
			}
		}
		return Out;
	}
	/** Follows the names from a screen. OutWhy: the first one that leads nowhere, and what stands there. */
	UWidget* FindPiece(const UUserWidget& Screen, const TArray<FString>& Path, FString* OutWhy = nullptr)
	{
		UWidget* At = const_cast<UUserWidget*>(&Screen);
		for (int32 I = 1; At && I < Path.Num(); ++I)
		{
			const UUserWidget* In = Cast<UUserWidget>(At);
			FString Name = Path[I], Row;
			Name.Split(TEXT("["), &Name, &Row);
			UWidget* Piece = In && In->WidgetTree ? In->WidgetTree->FindWidget(FName(*Name)) : nullptr;
			if (!Piece && OutWhy) { *OutWhy = FString::Printf(TEXT("%s n'a pas de pièce nommée %s"), *Path[I - 1], *Name); }
			At = Piece;
			if (!Piece || Row.IsEmpty()) { continue; }
			const TArray<UUserWidget*> Rows = ListRows(Piece);
			At = Rows.IsValidIndex(FCString::Atoi(*Row)) ? Rows[FCString::Atoi(*Row)] : nullptr;
			if (!At && OutWhy) { *OutWhy = FString::Printf(TEXT("%s a %d rangées"), *Name, Rows.Num()); }
		}
		return At;
	}
}

FString FEvoScreen::Explain(const FString& Path)
{
	TArray<FString> Parts;
	Path.ParseIntoArray(Parts, TEXT("/"));
	const FString Class = Parts[0] + TEXT("_C");
	FString Out = Parts[0] + TEXT(" n'existe pas dans cette partie");
	for (TObjectIterator<UUserWidget> It; It; ++It)
	{
		if (It->GetWorld() != GetWorld() || !GetWorld() || It->IsTemplate() || It->GetClass()->GetName() != Class) { continue; }
		const UWidget* Piece = FindPiece(**It, Parts, &Out);
		if (!Piece) { continue; }
		if (!CanBeSeen(Piece)) { Out = TEXT("il est masqué, ou ce qui l'entoure l'est"); continue; }
		const FGeometry& Place = Piece->GetCachedGeometry();
		return FString::Printf(TEXT("il est là%s, mais un clic à sa place touche %s"), Piece->GetIsEnabled() ? TEXT("") : TEXT(", désactivé"), *DescribeUnder(FVector2D(Place.LocalToAbsolute(Place.GetLocalSize() * 0.5f))));
	}
	return Out;
}

namespace
{
	/** What the mouse meets at a point of the desktop, from the window to the last piece: whatever window of the editor stands there. */
	FWidgetPath FindUnder(const FVector2D& Point) { return FSlateApplication::Get().LocateWindowUnderMouse(Point, FSlateApplication::Get().GetInteractiveTopLevelWindows(), false); }
}

FString FEvoScreen::DescribeUnder(const FVector2D& Point)
{
	const FWidgetPath Path = FindUnder(Point);
	return Path.IsValid() ? FReflectionMetaData::GetWidgetDebugInfo(Path.GetLastWidget().Get()) : FString(TEXT("rien"));
}

UWidget* FEvoScreen::Find(const FString& Path)
{
	TArray<FString> Parts;
	Path.ParseIntoArray(Parts, TEXT("/"));
	const FString Class = Parts[0] + TEXT("_C");
	for (TObjectIterator<UUserWidget> It; It; ++It)
	{
		if (It->GetWorld() != GetWorld() || !GetWorld() || It->IsTemplate() || It->GetClass()->GetName() != Class) { continue; }
		UWidget* Piece = FindPiece(**It, Parts);
		if (Piece && Piece->GetCachedWidget().IsValid() && CanBeSeen(Piece) && !Piece->GetCachedGeometry().GetLocalSize().IsZero()) { return Piece; }
	}
	return nullptr;
}

FString FEvoScreen::GetText(const TCHAR* Path)
{
	const UTextBlock* Text = Cast<UTextBlock>(Find(Path));
	return Text ? Text->GetText().ToString() : FString();
}

bool FEvoScreen::Says(const TCHAR* Path, const FString& Words)
{
	UWidget* Part = Find(Path);
	if (!Part) { return false; }
	bool bFound = false;
	TFunction<void(UWidget*)> Look = [&](UWidget* Widget)
	{
		if (bFound || !Widget || !CanBeSeen(Widget)) { return; }
		if (const UTextBlock* Text = Cast<UTextBlock>(Widget)) { bFound = Text->GetText().ToString().Contains(Words); }
		if (const UUserWidget* Inside = Cast<UUserWidget>(Widget)) { Look(Inside->GetRootWidget()); }
		if (const UPanelWidget* Panel = Cast<UPanelWidget>(Widget)) { for (UWidget* Child : Panel->GetAllChildren()) { Look(Child); } }
	};
	Look(Part);
	return bFound;
}

bool FEvoScreen::HasKeys(const FString& Path)
{
	const UWidget* Widget = Find(Path);
	return Widget && (Widget->HasKeyboardFocus() || Widget->HasFocusedDescendants());
}

void FEvoScreen::LookAt(int32 Cell, float Altitude)
{
	const AEvoPlanet& Planet = *GetPlayer()->GetPlanet();
	GetPlayer()->GetCameraPawn()->JumpTo((Planet.GetCellWorldPosition(Cell) - Planet.GetPlanetCenter()).GetSafeNormal(), Altitude);
}

namespace
{
	/** A place of the world in the window, if the planet itself or the interface does not hide it. */
	TOptional<FVector2D> LocatePlace(const FVector& Place)
	{
		const AEvoPlayerController& Player = *FEvoScreen::GetPlayer();
		const FVector Up = (Place - Player.GetPlanet()->GetPlanetCenter()).GetSafeNormal();
		FVector2D Pixel, Size;
		FEvoScreen::GetWorld()->GetGameViewport()->GetViewportSize(Size);
		if ((Up | (Player.PlayerCameraManager->GetCameraLocation() - Place).GetSafeNormal()) < 0.2 || !Player.ProjectWorldLocationToScreen(Place, Pixel)) { return {}; }
		const FVector2D Share = Pixel / Size;
		const FGeometry& View = FEvoScreen::GetWorld()->GetGameViewport()->GetGameViewportWidget()->GetCachedGeometry();
		if (Share.X <= 0. || Share.X >= 1. || Share.Y <= 0. || Share.Y >= 1. || FEvoScreen::GetHUD()->BlocksPlanetAt(FVector2D(View.LocalToAbsolute(Share * View.GetLocalSize())))) { return {}; }
		return Share;
	}
}

TOptional<FVector2D> FEvoScreen::LocateCell(int32 Cell) { return LocatePlace(GetPlayer()->GetPlanet()->GetCellWorldPosition(Cell)); }

TOptional<FVector2D> FEvoScreen::LocateAnimal(int32 CreatureId)
{
	const AEvoPlanet& Planet = *GetPlayer()->GetPlanet();
	FVector Feet;
	float Half = 0.f, Middle = 0.f;
	if (!Planet.GetCreatureLocation(CreatureId, Feet) || !Planet.GetCreatureRenderer()->GetCreatureSize(CreatureId, Half, Middle)) { return {}; }
	return LocatePlace(Feet + (Feet - Planet.GetPlanetCenter()).GetSafeNormal() * Middle);
}

void FEvoScreen::AddSpecies(int32 Count, int32 Animals)
{
	UEvoSimulation& Sim = *GetSimulation();
	const UEvoGenomeConfig& Genes = *Sim.GetGenomeConfig();
	FRandomStream Draw(5);
	TArray<int32> Land;
	for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { if (Sim.GetAltitudes()[Cell] > 0.03f && Sim.GetAltitudes()[Cell] < 0.5f) { Land.Add(Cell); } }
	for (int32 I = 0; I < Count; ++I)
	{
		const int32 Archetype = I % 4 == 3 && Sim.GetNumArchetypes() > 1 ? 1 : 0;
		FEvoGenome Genome = Sim.MakeFounderGenome(Archetype);
		Genome.Hue = FMath::Frac(0.92f + 0.618f * I);
		for (int32 Gene = 0; Gene < Genes.NumGenes(); ++Gene) { if (Draw.FRand() < 0.5f) { Genome.Genes[Gene] = FMath::Clamp(Genome.Genes[Gene] + Draw.FRandRange(-0.6f, 0.6f), 0.f, 1.f); } }
		for (int32 Module = 0; Module < Genes.NumModules(); ++Module) { if (Draw.FRand() < 0.35f) { Genome.SetModule(Module, Draw.RandRange(0, Genes.Modules[Module].MaxLevel)); } }
		Sim.SpawnCreatures(Sim.CreateSpecies(FText::GetEmpty(), Genome, Archetype), Genome, Land[Draw.RandHelper(Land.Num())], FMath::Max(3, FMath::RoundToInt(Animals * FMath::Pow(0.78f, float(I)))), 3.f);
	}
}

// ------------------------------------------------------------------------------------------------ The player

bool FEvoScreen::Play(TFunctionRef<void(IActionSequence&)> Steps)
{
	// The driver plays one gesture at a time: the last one must have left the game thread.
	InGame([]() {});
	const FDriverSequenceRef Sequence = Driver->CreateSequence();
	Steps(Sequence->Actions());
	const bool bDone = Sequence->Perform();
	Wait(0.);
	return bDone;
}

/** A piece that has not moved since then has stopped. */
static bool IsStill(double Since) { return FPlatformTime::Seconds() - Since > 0.08; }

TOptional<FVector2D> FEvoScreen::Reach(const TCHAR* Path, const FVector2D& Share)
{
	const FString Name = Path;
	FVector2D At(-1.), Before(-2.);
	double Still = 0.;
	// Pages slide in and lists fill up: at the same place for a moment, however many images that makes, and nothing over it.
	const bool bThere = WaitUntil([&]()
	{
		const UWidget* Widget = Find(Name);
		if (!Widget || !Widget->GetIsEnabled()) { return false; }
		const FGeometry &Place = Widget->GetCachedGeometry(), &View = GetWorld()->GetGameViewport()->GetGameViewportWidget()->GetCachedGeometry();
		const FVector2D Point(Place.LocalToAbsolute(Share * Place.GetLocalSize()));
		At = FVector2D(View.AbsoluteToLocal(Point) / View.GetLocalSize());
		if (!At.Equals(Before, 0.0005)) { Before = At; Still = FPlatformTime::Seconds(); }
		// While something holds the mouse (the window that has just opened, a drag), every click goes to it.
		return IsStill(Still) && !FSlateApplication::Get().HasAnyMouseCaptor() && FindUnder(Point).ContainsWidget(Widget->GetCachedWidget().Get());
	}, 10.);
	if (bThere) { return At; }
	const bool bMoving = At.X >= 0. && !IsStill(Still);
	Test.AddError(FString::Printf(TEXT("%s ne peut pas être atteint par la souris : %s"), Path, bMoving ? *FString::Printf(TEXT("il bouge encore, de %s à %s"), *Before.ToString(), *At.ToString()) : *InGame([&Name]() { return Explain(Name); })));
	return {};
}

bool FEvoScreen::Click(const TCHAR* Path) { return ClickIn(Path, FVector2D(0.5)); }

bool FEvoScreen::ClickIn(const TCHAR* Path, const FVector2D& Share)
{
	if (!Aim(Path, Share)) { return false; }
	Hold(EMouseButtons::Left, true);
	Hold(EMouseButtons::Left, false);
	return true;
}

bool FEvoScreen::Hover(const TCHAR* Path) { return Aim(Path, FVector2D(0.5)); }

bool FEvoScreen::Aim(const TCHAR* Path, const FVector2D& Share)
{
	const FString Name = Path;
	// It may go elsewhere while the mouse is on its way: a message leaves, and what stood below takes its place. Aimed at again, as anyone would.
	for (int32 Try = 0; Try < 5; ++Try)
	{
		const TOptional<FVector2D> At = Reach(Path, Share);
		if (!At) { return false; }
		MoveTo(*At);
		if (InGame([&Name]() { const UWidget* Widget = Find(Name); return Widget && FindUnder(FVector2D(FSlateApplication::Get().GetCursorPos())).ContainsWidget(Widget->GetCachedWidget().Get()); })) { return true; }
	}
	Test.AddError(FString::Printf(TEXT("%s se dérobe à la souris"), Path));
	return false;
}

void FEvoScreen::MoveTo(const FVector2D& Share)
{
	const FVector2D Point = InGame([Share]()
	{
		const TSharedPtr<SViewport> View = GetWorld()->GetGameViewport()->GetGameViewportWidget();
		return FVector2D(View->GetCachedGeometry().LocalToAbsolute(Share * View->GetCachedGeometry().GetLocalSize()));
	});
	Play([&Point](IActionSequence& Steps) { Steps.MoveToPosition(Point); });
}

void FEvoScreen::Hold(EMouseButtons::Type Button, bool bDown)
{
	InGame([Button, bDown]()
	{
		if (!bDown) { FSlateApplication::Get().OnMouseUp(Button); return; }
		const TSharedPtr<SWindow> Window = GetWorld()->GetGameViewport()->GetWindow();
		FSlateApplication::Get().OnMouseDown(Window->GetNativeWindow(), Button);
	});
	Wait(0.06);
}

void FEvoScreen::ClickAt(const FVector2D& Share, EMouseButtons::Type Button)
{
	MoveTo(Share);
	Hold(Button, true);
	Hold(Button, false);
}

void FEvoScreen::Wheel(float Notches)
{
	InGame([Notches]() { FSlateApplication::Get().OnMouseWheel(Notches); });
	Wait(0.06);
}

void FEvoScreen::Press(const FKey& Key)
{
	Test.TestTrue(FString::Printf(TEXT("Touche %s"), *Key.ToString()), Play([&Key](IActionSequence& Steps) { Steps.Type(Key); }));
}

void FEvoScreen::Type(const TCHAR* Text)
{
	Test.TestTrue(FString::Printf(TEXT("« %s » est tapé"), Text), Play([Text](IActionSequence& Steps) { Steps.TypeChord(EKeys::LeftControl, EKeys::A).Type(Text); }));
}

bool FEvoScreen::WalkTo(const TCHAR* Path, const FKey& Key, int32 Most)
{
	const FString Name = Path;
	for (int32 I = 0; I <= Most; ++I)
	{
		if (InGame([&Name]() { return HasKeys(Name); })) { return true; }
		if (Key.IsGamepadKey()) { PressPad(Key); } else { Press(Key); }
	}
	Test.AddError(FString::Printf(TEXT("La touche %s ne mène pas à %s"), *Key.ToString(), Path));
	return false;
}

void FEvoScreen::PressPad(const FKey& Key)
{
	auto Send = [this, Key](bool bDown)
	{
		InGame([Key, bDown]()
		{
			const FPlatformUserId User = IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser();
			const FInputDeviceId Pad = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
			if (bDown) { FSlateApplication::Get().OnControllerButtonPressed(Key.GetFName(), User, Pad, false); }
			else { FSlateApplication::Get().OnControllerButtonReleased(Key.GetFName(), User, Pad, false); }
		});
		Wait(0.06);
	};
	Send(true);
	Send(false);
}

// ------------------------------------------------------------------------------------------------ What they wait for

bool FEvoScreen::WaitUntil(TFunctionRef<bool()> IsTrue, double Seconds)
{
	for (const double End = FPlatformTime::Seconds() + Seconds; ; Wait(0.03))
	{
		if (InGame([&IsTrue]() { return IsTrue(); })) { return true; }
		if (FPlatformTime::Seconds() > End) { return false; }
	}
}

bool FEvoScreen::Expect(const TCHAR* What, TFunctionRef<bool()> IsTrue, double Seconds) { return Test.TestTrue(What, WaitUntil(IsTrue, Seconds)); }

bool FEvoScreen::ExpectShown(const TCHAR* Path, double Seconds)
{
	const FString Name = Path;
	if (WaitUntil([&Name]() { return Find(Name) != nullptr; }, Seconds)) { return true; }
	Test.AddError(FString::Printf(TEXT("%s n'est pas à l'écran : %s"), Path, *InGame([&Name]() { return Explain(Name); })));
	return false;
}

bool FEvoScreen::ExpectHidden(const TCHAR* Path, double Seconds)
{
	const FString Name = Path;
	return Expect(*FString::Printf(TEXT("%s a quitté l'écran"), Path), [Name]() { return Find(Name) == nullptr; }, Seconds);
}

void FEvoScreen::Wait(double Seconds)
{
	// Some frames too, for a busy machine that draws none in a few hundredths of a second: what is pressed in one is read in the next, and the same key pressed
	// again in the one after would be the first one, held.
	const uint64 Frame = GFrameCounter + 3;
	FPlatformProcess::Sleep(static_cast<float>(Seconds));
	for (const double End = FPlatformTime::Seconds() + 10.; GFrameCounter < Frame && FPlatformTime::Seconds() < End; ) { FPlatformProcess::Sleep(0.002f); }
}

#endif
