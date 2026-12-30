// Evolution — meeting the animals: a click on one of them, its card, its herd, the small planet, and the numbers at the edges of the screen.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Game/EvoPlayerController.h"
#include "Narrative/EvoNames.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoFindTrayWidget.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoPagesWidget.h"

BEGIN_DEFINE_SPEC(FEvoScreenAnimalSpec, "Evolution.Interface.Animaux", EvoScreen::Flags)
	TUniquePtr<FEvoScreen> Screen;

	static int32 GetSelected() { return FEvoScreen::InGame([]() { return FEvoScreen::GetPlayer()->GetSelectedCreature(); }); }
	/** Goes down to the largest herd and clicks one of its animals. Gives the one that answered. */
	int32 ClickAnimal()
	{
		TOptional<FVector2D> Place;
		FEvoScreen::InGame([]()
		{
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			int32 Crowded = 0;
			for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { if (Sim.GetCreatureCounts()[Cell] > Sim.GetCreatureCounts()[Crowded]) { Crowded = Cell; } }
			FEvoScreen::LookAt(Crowded, 0.16f);
		});
		Screen->Wait(0.5);
		Place = FEvoScreen::InGame([]()
		{
			for (const FEvoCreature& C : FEvoScreen::GetSimulation()->GetCreatures()) { if (const TOptional<FVector2D> At = FEvoScreen::LocateAnimal(C.Id); At && FVector2D::Distance(*At, FVector2D(0.5)) < 0.25) { return At; } }
			return TOptional<FVector2D>();
		});
		if (!TestTrue(TEXT("Un animal est au milieu de l'écran"), Place.IsSet())) { return INDEX_NONE; }
		Screen->ClickAt(*Place);
		return Screen->ExpectShown(TEXT("WBP_AnimalCard")) ? GetSelected() : INDEX_NONE;
	}
	/** Degrees between the ground in the middle of the screen and a direction of the planet. */
	static double GetGap(const FVector3f& Direction)
	{
		const AEvoPlayerController& Player = *FEvoScreen::GetPlayer();
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Player.GetCameraPawn()->GetFocusDirection() | Player.GetPlanet()->GetActorTransform().TransformVectorNoScale(FVector(Direction)), -1., 1.)));
	}
END_DEFINE_SPEC(FEvoScreenAnimalSpec)

void FEvoScreenAnimalSpec::Define()
{
	BeforeEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		Screen = MakeUnique<FEvoScreen>(*this);
		Screen->OpenPlanet(1000, 4.f, true);
	});

	It(TEXT("Un clic sur un animal ouvre sa carte, on le suit, on lit sa fiche, et Échap revient pas à pas"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		const int32 Id = ClickAnimal();
		if (Id == INDEX_NONE) { return; }
		S.Expect(TEXT("La carte porte son nom"), [Id]() { return FEvoScreen::GetText(TEXT("WBP_AnimalCard/NameText")) == EvoNames::Of(Id).ToString(); });
		TestFalse(TEXT("La carte ne dit pas ce qu'il veut"), S.InGame([]() { return FEvoScreen::GetText(TEXT("WBP_AnimalCard/WantText")).IsEmpty(); }));
		S.Click(TEXT("WBP_AnimalCard/FollowButton"));
		S.Expect(TEXT("La caméra le suit"), [Id]() { return FEvoScreen::GetPlayer()->GetFollowedCreature() == Id; });
		S.Click(TEXT("WBP_AnimalCard/MoreButton"));
		S.ExpectShown(TEXT("WBP_AnimalPage"));
		TestEqual(TEXT("Animal de la fiche"), S.InGame([]() { return FEvoScreen::GetHUD()->GetPages()->Make<UEvoAnimalPageWidget>()->GetCreature(); }), Id);
		S.Press(EKeys::Escape);
		S.ExpectHidden(TEXT("WBP_AnimalPage"));
		TestEqual(TEXT("Animal suivi une fois la fiche fermée"), S.InGame([]() { return FEvoScreen::GetPlayer()->GetFollowedCreature(); }), Id);
		S.Press(EKeys::Escape);
		S.ExpectHidden(TEXT("WBP_AnimalCard"));
	});

	It(TEXT("La mort de l'animal ferme sa carte, et le jeu le dit"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		const int32 Id = ClickAnimal();
		if (Id == INDEX_NONE) { return; }
		FEvoScreen::InGame([Id]() { UEvoSimulation& Sim = *FEvoScreen::GetSimulation(); FEvoSimulationLab(Sim).Kill(Id); Sim.RunFor(Sim.GetStepDuration()); });
		Screen->ExpectHidden(TEXT("WBP_AnimalCard"));
		Screen->Expect(TEXT("Un message dit ce qui lui est arrivé"), []() { return !FEvoScreen::GetPlayer()->GetStatusMessage().IsEmpty(); });
	});

	It(TEXT("Un portrait mène à son espèce, Tab va de troupeau en troupeau, et la recherche trouve qui on demande"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.Click(TEXT("WBP_SpeciesStrip/CellBox[0]/Button"));
		if (!S.ExpectShown(TEXT("WBP_FindTray"))) { return; }
		const int32 Herds = S.InGame([]() { return UEvoHerdSubsystem::Get(FEvoScreen::GetWorld())->GetHerds(FEvoScreen::GetHUD()->GetChosenSpecies()).Num(); });
		if (!TestGreaterThan(TEXT("Troupeaux de l'espèce"), Herds, 1)) { return; }
		for (int32 I = 0; I < FMath::Min(Herds, 3); ++I)
		{
			S.Press(EKeys::Tab);
			S.Expect(TEXT("La caméra arrive sur le troupeau dont parle le tiroir"), []()
			{
				const TConstArrayView<FEvoHerd> All = UEvoHerdSubsystem::Get(FEvoScreen::GetWorld())->GetHerds(FEvoScreen::GetHUD()->GetChosenSpecies());
				const int32 Now = FEvoScreen::GetHUD()->GetFindTray()->GetHerd();
				return All.IsValidIndex(Now) && GetGap(All[Now].Middle) < 2.5 * FMath::RadiansToDegrees(FEvoScreen::GetSimulation()->GetGrid().GetMeanCellAngle());
			});
		}
		struct FAsked { const TCHAR* Button; EEvoSearch Search; };
		for (const FAsked& One : { FAsked{ TEXT("WBP_FindTray/HungryButton"), EEvoSearch::Hungry }, FAsked{ TEXT("WBP_FindTray/YoungButton"), EEvoSearch::Young } })
		{
			if (S.InGame([&One]() { return UEvoFindTrayWidget::Find(*FEvoScreen::GetSimulation(), One.Search).IsEmpty(); })) { continue; }
			S.Click(One.Button);
			S.Expect(*FString::Printf(TEXT("%s mène à un animal qui répond à la demande"), One.Button), [One]() { return UEvoFindTrayWidget::Find(*FEvoScreen::GetSimulation(), One.Search).Contains(FEvoScreen::GetPlayer()->GetSelectedCreature()); });
		}
	});

	It(TEXT("Un clic sur la petite planète y amène la caméra"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.ExpectShown(TEXT("WBP_HUD/MiniPlanet"));
		struct FTarget { int32 Cell = INDEX_NONE; FVector2D Share = FVector2D::ZeroVector; };
		const FTarget Target = S.InGame([]()
		{
			// On the side it shows, away from its middle and from its rim.
			const UEvoMiniPlanetWidget& Globe = *CastChecked<UEvoMiniPlanetWidget>(FEvoScreen::Find(TEXT("WBP_HUD/MiniPlanet")));
			const FGeometry &Place = Globe.GetCachedGeometry(), &View = FEvoScreen::GetHUD()->GetCachedGeometry();
			FTarget Out;
			for (int32 Cell = 0; Cell < FEvoScreen::GetSimulation()->GetNumCells() && Out.Cell == INDEX_NONE; ++Cell)
			{
				bool bFront = false;
				const FVector2D At = Globe.Project(FEvoScreen::GetSimulation()->GetGrid().GetCellCenter(Cell), bFront);
				const double Away = FVector2D::Distance(At, FVector2D(109.));
				if (bFront && Away > 45. && Away < 60. && At.X > 109. && At.Y < 109.) { Out.Cell = Globe.GetCellAt(At); Out.Share = View.AbsoluteToLocal(Place.LocalToAbsolute(At)) / FVector2D(View.GetLocalSize()); }
			}
			return Out;
		});
		if (!TestNotEqual(TEXT("Rang d'une case de la petite planète"), Target.Cell, int32(INDEX_NONE))) { return; }
		S.ClickAt(Target.Share);
		S.Expect(TEXT("La case cliquée arrive au milieu de l'écran"), [Target]() { return GetGap(FEvoScreen::GetSimulation()->GetGrid().GetCellCenter(Target.Cell)) < 4.; });
	});

	It(TEXT("La ligne des espèces et le but disent les nombres de la simulation"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		const TArray<FString> Faults = FEvoScreen::InGame([]()
		{
			TArray<FString> Out;
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			UEvoCensusSubsystem::Get(&Sim)->Recount();
			FEvoScreen::GetHUD()->RefreshNow();
			TMap<int32, int32> Living;
			for (const FEvoCreature& C : Sim.GetCreatures()) { Living.FindOrAdd(C.SpeciesId) += C.bAlive; }
			const TArray<FEvoSpeciesReading> Read = UEvoCensusSubsystem::Get(&Sim)->GetLiving();
			if (Read.Num() != Living.Num()) { Out.Add(FString::Printf(TEXT("%d espèces lues, %d vivantes"), Read.Num(), Living.Num())); }
			for (const FEvoSpeciesReading& One : Read) { if (One.Count != Living.FindRef(One.SpeciesId)) { Out.Add(FString::Printf(TEXT("Espèce %d : %d lus, %d vivants"), One.SpeciesId, One.Count, Living.FindRef(One.SpeciesId))); } }
			return Out;
		});
		for (const FString& One : Faults) { AddError(One); }
		Screen->Expect(TEXT("La première case de la ligne donne le nombre de l'espèce la plus nombreuse"), []()
		{
			const TArray<FEvoSpeciesReading> Read = UEvoCensusSubsystem::Get(FEvoScreen::GetWorld())->GetLiving();
			return !Read.IsEmpty() && FEvoScreen::GetText(TEXT("WBP_SpeciesStrip/CellBox[0]/CountText")) == FText::AsNumber(Read[0].Count).ToString();
		});
		Screen->Expect(TEXT("Le but donne le même"), []() { return FEvoScreen::GetText(TEXT("WBP_ObjectivePanel/ValueText")) == FEvoScreen::GetText(TEXT("WBP_SpeciesStrip/CellBox[0]/CountText")); });
	});

	It(TEXT("Observer ne laisse que la planète et l'appareil photo, puis tout revient"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.Press(EKeys::P);
		S.ExpectShown(TEXT("WBP_Observe"));
		for (const TCHAR* Piece : { TEXT("WBP_HUD/TimePanel"), TEXT("WBP_HUD/ObjectivePanel"), TEXT("WBP_HUD/TopRight"), TEXT("WBP_HUD/Line"), TEXT("WBP_HUD/MiniPlanet") }) { S.ExpectHidden(Piece); }
		S.Press(EKeys::P);
		S.ExpectHidden(TEXT("WBP_Observe"));
		for (const TCHAR* Piece : { TEXT("WBP_HUD/TimePanel"), TEXT("WBP_HUD/Line"), TEXT("WBP_HUD/MiniPlanet") }) { S.ExpectShown(Piece); }
	});

	AfterEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen.Reset(); });
}

#endif
