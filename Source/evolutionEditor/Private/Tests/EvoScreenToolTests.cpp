// Evolution — the tools in the hands of the player: two digits, a brush that slides, what is announced, what asks twice, and an interface that lets no click through.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/TextBlock.h"
#include "Core/EvoOptions.h"
#include "Game/EvoPlayerController.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoChronicleTypes.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoLensLegendWidget.h"
#include "UI/EvoLensTrayWidget.h"
#include "UI/EvoPickWidget.h"
#include "UI/EvoSettingWidget.h"
#include "UI/EvoToolTrayWidget.h"

BEGIN_DEFINE_SPEC(FEvoScreenToolSpec, "Evolution.Interface.Outils", EvoScreen::Flags)
	TUniquePtr<FEvoScreen> Screen;

	static UEvoPowerSubsystem& Powers() { return *UEvoPowerSubsystem::Get(FEvoScreen::GetWorld()); }
	static int32 FindTool(const TCHAR* Name)
	{
		for (int32 I = 0; I < Powers().GetAvailablePowers().Num(); ++I) { if (Powers().GetToolKey(I).EndsWith(FString::Printf(TEXT(".%s"), Name))) { return I; } }
		return INDEX_NONE;
	}
	/** Takes a tool with its two digits, like a player who knows them. */
	bool TakeTool(const TCHAR* Name)
	{
		static const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero };
		const FIntPoint Keys = FEvoScreen::InGame([Name]()
		{
			for (int32 F = 0; F < EvoShelf::Families; ++F)
			{
				const int32 Place = UEvoToolTrayWidget::GetTools(Powers(), static_cast<EEvoShelf>(static_cast<int32>(EEvoShelf::Land) + F)).IndexOfByKey(FindTool(Name));
				if (Place != INDEX_NONE) { return FIntPoint(F, Place); }
			}
			return FIntPoint(INDEX_NONE);
		});
		if (!TestTrue(FString::Printf(TEXT("%s a sa place dans une famille"), Name), Keys.X != INDEX_NONE)) { return false; }
		Screen->Press(Digits[Keys.X]);
		Screen->Press(Digits[Keys.Y]);
		const FString Wanted = Name;
		return Screen->Expect(*FString::Printf(TEXT("%s est en main"), Name), [Wanted]() { return FEvoScreen::GetPlayer()->GetSelectedPowerIndex() == FindTool(*Wanted); });
	}
	/** Dry ground under the camera, and another cell of it a few steps away. */
	FIntPoint LookAtGround()
	{
		return FEvoScreen::InGame([]()
		{
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			int32 Cell = 0;
			while (Cell < Sim.GetNumCells() && !(Sim.GetAltitudes()[Cell] > 0.05f && Sim.GetAltitudes()[Cell] < 0.3f && FMath::Abs(Sim.GetGrid().GetLatitude(Cell)) < 30.f && Sim.GetLandSize(Cell) > 200)) { ++Cell; }
			int32 Far = Cell;
			for (int32 Step = 0; Step < 4; ++Step)
			{
				int32 Next = Far;
				for (const int32 N : Sim.GetGrid().GetNeighbors(Far)) { if ((Sim.GetGrid().GetCellCenter(N) | Sim.GetGrid().GetCellCenter(Cell)) < (Sim.GetGrid().GetCellCenter(Next) | Sim.GetGrid().GetCellCenter(Cell))) { Next = N; } }
				Far = Next;
			}
			FEvoScreen::LookAt(Cell, 0.6f);
			return FIntPoint(Cell, Far);
		});
	}
	bool MoveToCell(int32 Cell)
	{
		const TOptional<FVector2D> Place = FEvoScreen::InGame([Cell]() { return FEvoScreen::LocateCell(Cell); });
		if (!TestTrue(FString::Printf(TEXT("La case %d est visible"), Cell), Place.IsSet())) { return false; }
		Screen->MoveTo(*Place);
		return true;
	}
	static TArray<float> GetRelief() { return FEvoScreen::InGame([]() { return TArray<float>(FEvoScreen::GetSimulation()->GetAltitudes()); }); }
END_DEFINE_SPEC(FEvoScreenToolSpec)

void FEvoScreenToolSpec::Define()
{
	BeforeEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		Screen = MakeUnique<FEvoScreen>(*this);
		Screen->OpenPlanet(64352, 0.f, true);
	});

	It(TEXT("Deux chiffres prennent un outil, un trait couvre tout ce qu'il traverse, et le bouton Annuler rend le relief"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		const FIntPoint Ground = LookAtGround();
		if (!TakeTool(TEXT("DA_Power_Raise")) || !MoveToCell(Ground.X)) { return; }
		const TArray<float> Before = GetRelief();
		// A fast hand: the mouse is seen on two cells only.
		Screen->Hold(EMouseButtons::Left, true);
		MoveToCell(Ground.Y);
		Screen->Wait(0.3);
		Screen->Hold(EMouseButtons::Left, false);
		const TArray<float> After = GetRelief();
		const TArray<int32> Path = FEvoScreen::InGame([Ground]()
		{
			// The cells between the two, along the straight line.
			const FEvoHexGrid& Grid = FEvoScreen::GetSimulation()->GetGrid();
			TArray<int32> Out;
			for (int32 I = 0; I <= 20; ++I) { Out.AddUnique(Grid.FindNearestCell(FMath::Lerp(Grid.GetCellCenter(Ground.X), Grid.GetCellCenter(Ground.Y), I / 20.f).GetSafeNormal())); }
			return Out;
		});
		TestGreaterThan(TEXT("Cases traversées"), Path.Num(), 3);
		for (const int32 Cell : Path) { TestTrue(FString::Printf(TEXT("La case %d du trait s'est élevée"), Cell), After[Cell] > Before[Cell]); }
		Screen->Click(TEXT("WBP_ToolTray/UndoButton"));
		Screen->Expect(TEXT("Un clic sur Annuler défait tout le trait"), [Before]() { return TArray<float>(FEvoScreen::GetSimulation()->GetAltitudes()) == Before; });
	});

	It(TEXT("Un clic sur l'interface ne traverse jamais jusqu'à la planète, outil en main"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		LookAtGround();
		if (!TakeTool(TEXT("DA_Power_Raise"))) { return; }
		const TArray<float> Before = GetRelief();
		for (const FVector2D& Edge : { FVector2D(0.05, 0.05), FVector2D(0.5, 0.075), FVector2D(0.97, 0.04), FVector2D(0.5, 0.88), FVector2D(0.35, 0.985), FVector2D(0.93, 0.87) }) { Screen->ClickAt(Edge); }
		TestTrue(TEXT("Le relief est intact"), GetRelief() == Before);
	});

	It(TEXT("Un prodige dangereux demande un second clic, sauf si le joueur ne veut plus de question"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		const FIntPoint Ground = LookAtGround();
		if (!TakeTool(TEXT("DA_Power_Meteor")) || !MoveToCell(Ground.X)) { return; }
		// On its way, or already told by the chronicle.
		auto CountMeteors = []() { return FEvoScreen::InGame([]() { int32 Out = Powers().GetPendingImpacts().Num(); for (const FEvoIntervention& One : FEvoScreen::GetSimulation()->GetChronicle().Interventions) { Out += One.Strokes; } return Out; }); };
		Screen->Expect(TEXT("La carte des enjeux dit ce que l'outil va faire, avant le clic"), []() { return FEvoScreen::GetPlayer()->HasStakes() && !FEvoScreen::GetText(TEXT("WBP_StakesCard/TitleText")).IsEmpty(); });
		auto Click = [this]() { Screen->Hold(EMouseButtons::Left, true); Screen->Hold(EMouseButtons::Left, false); };
		// The card of the stakes takes its place beside the zone.
		Screen->Wait(0.4);
		Click();
		TestEqual(TEXT("Météorites après le premier clic"), CountMeteors(), 0);
		Click();
		TestEqual(TEXT("Météorites après le second"), CountMeteors(), 1);
		FEvoScreen::InGame([]() { UEvoOptions::Get().Change([](FEvoOptionValues& Values) { Values.bConfirm = false; }); });
		if (!MoveToCell(Ground.Y)) { return; }
		Screen->Wait(0.4);
		FEvoScreen::InGame([]() { Powers().AddEnergy(500.f); });
		Click();
		TestEqual(TEXT("Météorites après un seul clic, sans confirmation demandée"), CountMeteors(), 2);
	});

	It(TEXT("Chaque outil a une seule place ; en main, ses réglages tiennent dans le tiroir et ne touchent pas au monde"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		const TArray<FString> Faults = FEvoScreen::InGame([]()
		{
			TArray<FString> Out;
			UEvoHUDWidget& Hud = *FEvoScreen::GetHUD();
			AEvoPlayerController& Player = *FEvoScreen::GetPlayer();
			UEvoToolTrayWidget& Tray = *Hud.GetTray();
			const TArray<UEvoPowerDefinition*>& Tools = Powers().GetAvailablePowers();
			const uint32 World = FEvoScreen::GetSimulation()->ComputeStateChecksum();
			TMap<int32, int32> Places;
			for (int32 F = 0; F < EvoShelf::Families; ++F)
			{
				const TArray<int32> Here = UEvoToolTrayWidget::GetTools(Powers(), static_cast<EEvoShelf>(static_cast<int32>(EEvoShelf::Land) + F));
				if (Here.Num() > EvoShelf::MaxTools) { Out.Add(FString::Printf(TEXT("La famille %d a %d outils"), F + 1, Here.Num())); }
				for (int32 Place = 0; Place < Here.Num(); ++Place)
				{
					const FString Name = Tools[Here[Place]]->GetName();
					++Places.FindOrAdd(Here[Place]);
					Hud.PressDigit(F);
					Hud.PressDigit(Place);
					if (Player.GetSelectedPowerIndex() != Here[Place]) { Out.Add(FString::Printf(TEXT("%d puis %d ne prennent pas %s"), F + 1, (Place + 1) % 10, *Name)); continue; }
					Tray.RefreshNow();
					Tray.ForceLayoutPrepass();
					float Used = 0.f;
					for (const TCHAR* Part : { TEXT("SettingBox"), TEXT("WordsPart"), TEXT("PlateauPart"), TEXT("UndoPart"), TEXT("PricePart"), TEXT("GlobalPart") })
					{
						const UWidget* Piece = Tray.GetWidgetFromName(Part);
						if (Piece && Piece->IsVisible()) { Used += Piece->GetDesiredSize().X + (Used > 0.f ? 20.f : 0.f); }
					}
					if (Used > Tray.SettingsRoom + 0.5f) { Out.Add(FString::Printf(TEXT("%s demande %.0f pixels de réglages sur %.0f"), *Name, Used, Tray.SettingsRoom)); }
					for (int32 I = 0; I < Tray.GetSettings().Num(); ++I)
					{
						// To one end, to the other, then back.
						const FEvoToolSetting Before = Tray.GetSettings()[I]->GetSetting();
						if (Before.Name.IsEmpty() || (Before.Choices.IsEmpty() && Before.Reading.IsEmpty())) { Out.Add(FString::Printf(TEXT("%s : le réglage %d ne dit rien"), *Name, I + 1)); }
						for (const float Value : { Before.Min, Before.Max, Before.Value })
						{
							if (Tray.GetSettings().IsValidIndex(I)) { Tray.GetSettings()[I]->MoveTo(Value); }
							if (!Tray.GetSettings().IsValidIndex(I) || !FMath::IsNearlyEqual(Tray.GetSettings()[I]->GetSetting().Value, Value, 0.02f)) { Out.Add(FString::Printf(TEXT("%s : %s ne va pas à %.2f"), *Name, *Before.Name.ToString(), Value)); }
						}
					}
				}
			}
			for (int32 I = 0; I < Tools.Num(); ++I) { if (Places.FindRef(I) != 1) { Out.Add(FString::Printf(TEXT("%s est à %d places"), *Tools[I]->GetName(), Places.FindRef(I))); } }
			Player.ClearPower();
			if (FEvoScreen::GetSimulation()->ComputeStateChecksum() != World) { Out.Add(TEXT("Régler les outils a changé le monde")); }
			return Out;
		});
		for (const FString& One : Faults) { AddError(One); }
	});

	It(TEXT("H montre chaque carte du monde une fois puis rend la planète, un clic sur une tuile l'allume et l'éteint, et chaque légende se lit"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		const int32 Num = FEvoScreen::InGame([]() { return FEvoScreen::GetSimulation()->GetHeatmapLayers().Num(); });
		TSet<int32> Seen;
		for (int32 I = 0; I < Num; ++I)
		{
			Screen->Press(EKeys::H);
			Seen.Add(FEvoScreen::InGame([]() { return FEvoScreen::GetPlayer()->GetHeatmap(); }));
		}
		TestEqual(TEXT("Cartes montrées par H"), Seen.Num(), Num);
		TestEqual(TEXT("Carte après un tour complet"), FEvoScreen::InGame([]() { return FEvoScreen::GetPlayer()->GetHeatmap(); }), 0);

		FEvoScreen::InGame([]() { FEvoScreen::GetHUD()->OpenShelf(EEvoShelf::Lenses); FEvoScreen::GetHUD()->GetLensTray()->ShowFamily(EEvoLensFamily::Air); });
		Screen->ExpectShown(TEXT("WBP_LensTray"));
		const TArray<FString> Faults = FEvoScreen::InGame([]()
		{
			TArray<FString> Out;
			AEvoPlayerController& Player = *FEvoScreen::GetPlayer();
			UEvoLensTrayWidget& Tray = *FEvoScreen::GetHUD()->GetLensTray();
			const int32 Map = Tray.GetTiles()[0]->GetIndex();
			Tray.GetTiles()[0]->OnPicked.Broadcast(Map);
			if (Player.GetHeatmap() != Map) { Out.Add(TEXT("Une tuile n'allume pas sa carte")); }
			Tray.GetTiles()[0]->OnPicked.Broadcast(Map);
			if (Player.GetHeatmap() != 0) { Out.Add(TEXT("La même tuile ne rend pas la planète")); }
			UEvoLensLegendWidget& Legend = *CastChecked<UEvoLensLegendWidget>(FEvoScreen::GetHUD()->GetWidgetFromName(TEXT("Legend")));
			auto Says = [&Legend](const TCHAR* Name) { return CastChecked<UTextBlock>(Legend.GetWidgetFromName(Name))->GetText().ToString(); };
			const TArray<FEvoHeatmapLayer> Maps = FEvoScreen::GetSimulation()->GetHeatmapLayers();
			for (int32 I = 1; I < Maps.Num(); ++I)
			{
				Player.SetHeatmap(I);
				Legend.RefreshNow();
				const FString Name = Maps[I].Id.ToString();
				if (Says(TEXT("NameText")).IsEmpty() || Says(TEXT("NoteText")).IsEmpty()) { Out.Add(Name + TEXT(" : ni nom ni phrase")); }
				if (Legend.GetWidgetFromName(TEXT("ScalePart"))->IsVisible() && (Says(TEXT("LowText")).IsEmpty() || Says(TEXT("LowText")) == Says(TEXT("HighText")))) { Out.Add(FString::Printf(TEXT("%s va de « %s » à « %s »"), *Name, *Says(TEXT("LowText")), *Says(TEXT("HighText")))); }
			}
			Player.SetHeatmap(0);
			return Out;
		});
		for (const FString& One : Faults) { AddError(One); }
	});

	AfterEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen.Reset(); });
}

#endif
