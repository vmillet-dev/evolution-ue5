// Evolution — how long the game waits while a page opens, for the first time then once more, and each time it reads the world again. The numbers join those of Evolution.Performances (Tests/EvoPerformanceTests.cpp).

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Simulation/EvoSimulation.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoPagesWidget.h"

BEGIN_DEFINE_SPEC(FEvoScreenCostSpec, "Evolution.Performances.Pages", EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter | EAutomationTestFlags::NonNullRHI)
	TUniquePtr<FEvoScreen> Screen;
END_DEFINE_SPEC(FEvoScreenCostSpec)

void FEvoScreenCostSpec::Define()
{
	// This name goes into a file of plain ASCII, as those of the pages below.
	It(TEXT("Ouvrir"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		SetTelemetryStorage(TEXT("Performances"));
		Screen = MakeUnique<FEvoScreen>(*this);
		if (!Screen->OpenPlanet(8919, 20.f)) { return; }
		struct FOpened { const TCHAR* Name; TFunction<void(UEvoHUDWidget&)> Show; };
		static auto First = []() -> const FEvoCreature& { return FEvoScreen::GetSimulation()->GetCreatures()[0]; };
		const FOpened Pages[] = {
			{ TEXT("Recherche"), [](UEvoHUDWidget& Hud) { Hud.ShowBook(EEvoBookPage::Research); } }, { TEXT("Chronique"), [](UEvoHUDWidget& Hud) { Hud.ShowBook(EEvoBookPage::Chronicle); } },
			{ TEXT("Collection"), [](UEvoHUDWidget& Hud) { Hud.ShowBook(EEvoBookPage::Collection); } }, { TEXT("Planete"), [](UEvoHUDWidget& Hud) { Hud.ShowBook(EEvoBookPage::Planet); } },
			{ TEXT("Animal"), [](UEvoHUDWidget& Hud) { Hud.ShowAnimal(First().Id); } }, { TEXT("Espece"), [](UEvoHUDWidget& Hud) { Hud.ShowSpecies(First().SpeciesId); } },
			{ TEXT("Arbre de vie"), [](UEvoHUDWidget& Hud) { Hud.ShowLineage(First().SpeciesId); } }, { TEXT("Comparaison"), [](UEvoHUDWidget& Hud) { Hud.ShowComparison(First().SpeciesId); } } };
		// Several times a second, whatever is open: the mean of many, in milliseconds.
		auto MeasureRefresh = [](TFunctionRef<UEvoUserWidget*()> Get)
		{
			return FEvoScreen::InGame([&Get]()
			{
				constexpr int32 Times = 40;
				const double Start = FPlatformTime::Seconds();
				for (int32 I = 0; I < Times; ++I)
				{
					Get()->RefreshNow();
				}
				return 1000. * (FPlatformTime::Seconds() - Start) / Times;
			});
		};
		const double AtRest = MeasureRefresh([]() -> UEvoUserWidget* { return FEvoScreen::GetHUD(); });
		AddTelemetryData(TEXT("Relire (ms)"), AtRest, TEXT("HUD"));
		AddInfo(FString::Printf(TEXT("HUD : %.2f ms pour relire le monde"), AtRest));
		TestLessThan(TEXT("HUD, relire le monde (ms)"), AtRest, 4.);
		for (const FOpened& Page : Pages)
		{
			double Waits[2], Again = 0.;
			for (double& Wait : Waits)
			{
				Wait = FEvoScreen::InGame([&Page]()
				{
					const double Start = FPlatformTime::Seconds();
					Page.Show(*FEvoScreen::GetHUD());
					return 1000. * (FPlatformTime::Seconds() - Start);
				});
				TestTrue(FString(Page.Name) + TEXT(" s'ouvre"), FEvoScreen::InGame([]() { return FEvoScreen::GetHUD()->IsPageOpen(); }));
				Screen->Wait(0.5);
				Again = MeasureRefresh([]() -> UEvoUserWidget* { return FEvoScreen::GetHUD()->GetPages()->GetOpen(); });
				FEvoScreen::InGame([]() { FEvoScreen::GetHUD()->ClosePages(); });
				Screen->Wait(0.3);
			}
			AddTelemetryData({ { TEXT("Premiere fois (ms)"), Waits[0] }, { TEXT("Ensuite (ms)"), Waits[1] }, { TEXT("Relire (ms)"), Again } }, Page.Name);
			AddInfo(FString::Printf(TEXT("%s : %.1f ms la première fois, %.1f ms ensuite, %.2f ms pour relire le monde"), Page.Name, Waits[0], Waits[1], Again));
			// A page is made when it is first asked for: a hitch no longer than a blink, then nothing anyone can see.
			TestLessThan(FString(Page.Name) + TEXT(", la première fois (ms)"), Waits[0], 100.);
			TestLessThan(FString(Page.Name) + TEXT(", ensuite (ms)"), Waits[1], 33.);
			TestLessThan(FString(Page.Name) + TEXT(", relire le monde (ms)"), Again, 16.);
		}
		Screen.Reset();
	});
}

#endif
