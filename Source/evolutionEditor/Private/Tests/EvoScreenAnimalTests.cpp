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
#include "UI/EvoAimWidget.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoBannerWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoFindTrayWidget.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoMiniPlanetWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoPagesWidget.h"
#include "UI/EvoPortraitSubsystem.h"
#include "UI/EvoProjector.h"
#include "UI/EvoWorldLayerWidget.h"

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
			// An announcement would stand over the animals.
			UEvoNewsSubsystem::Get(&Sim)->Clear();
		});
		Screen->Expect(TEXT("Aucune annonce à l'écran"), []() { return !FEvoScreen::GetHUD()->GetBanner()->IsVisible(); });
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

	It(TEXT("Sa carte est entière, reliée à lui, et ne le cache pas ; sorti du cadre, elle l'attend au bord"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		const int32 Id = ClickAnimal();
		if (Id == INDEX_NONE) { return; }
		struct FSeen { bool bFront = false, bInside = false, bWhole = false, bHides = false, bThread = false; };
		static auto Look = [](int32 Animal)
		{
			const UEvoHUDWidget& Hud = *FEvoScreen::GetHUD();
			const FGeometry& View = Hud.GetCachedGeometry();
			FSeen Out;
			FVector2D Body;
			float Reach = 0.f;
			Out.bFront = Hud.GetLayer()->LocateAnimal(FEvoProjector(*FEvoScreen::GetPlayer(), View), Animal, Body, Reach);
			Out.bInside = FSlateRect(FVector2f::ZeroVector, View.GetLocalSize()).ContainsPoint(FVector2f(Body));
			const UWidget* Card = FEvoScreen::Find(TEXT("WBP_AnimalCard"));
			if (!Card) { return Out; }
			const FSlateRect Place = Card->GetCachedGeometry().GetRenderBoundingRect(), Whole = View.GetRenderBoundingRect();
			Out.bWhole = Place.Left >= Whole.Left - 0.5f && Place.Top >= Whole.Top - 0.5f && Place.Right <= Whole.Right + 0.5f && Place.Bottom <= Whole.Bottom + 0.5f;
			Out.bHides = Place.ContainsPoint(FVector2f(View.LocalToAbsolute(Body)));
			// The thread: three points, the last one against the card.
			Out.bThread = CastChecked<UEvoAimWidget>(Hud.GetLayer()->GetWidgetFromName(TEXT("Aim")))->GetLines().ContainsByPredicate([](const FEvoAimLine& One) { return One.Points.Num() == 3; });
			return Out;
		};
		S.Expect(TEXT("La carte se pose à côté de lui, entière, un fil les relie"), [Id]() { const FSeen Now = Look(Id); return Now.bFront && Now.bInside && Now.bWhole && !Now.bHides && Now.bThread; });
		S.InGame([Id]()
		{
			// Turned sideways until it leaves the frame, without going round the planet.
			const FVector Up = FEvoScreen::GetPlayer()->GetPlanet()->GetCellNormal(FEvoScreen::GetSimulation()->FindCreature(Id)->Cell);
			const FVector East = FVector::CrossProduct(Up, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			FEvoScreen::GetPlayer()->GetCameraPawn()->JumpTo(Up.RotateAngleAxis(30., FVector::CrossProduct(East, Up).GetSafeNormal()), 0.5f);
		});
		S.Expect(TEXT("Il est sorti du cadre, sa carte est au bord, entière, un fil part vers lui"), [Id]() { const FSeen Now = Look(Id); return Now.bFront && !Now.bInside && Now.bWhole && Now.bThread; });
	});

	It(TEXT("La souris trouve chaque animal en vue, et le sol nu n'en montre aucun"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		if (ClickAnimal() == INDEX_NONE) { return; }
		S.Press(EKeys::Escape);
		S.ExpectHidden(TEXT("WBP_AnimalCard"));
		struct FTarget { int32 Id; FVector2D At; };
		const TArray<FTarget> All = S.InGame([]()
		{
			TArray<FTarget> Out;
			for (const FEvoCreature& C : FEvoScreen::GetSimulation()->GetCreatures()) { if (const TOptional<FVector2D> At = FEvoScreen::LocateAnimal(C.Id)) { Out.Add({ C.Id, *At }); } }
			// From the middle of the screen: near the horizon, the relief hides some of them.
			Out.Sort([](const FTarget& A, const FTarget& B) { return FVector2D::DistSquared(A.At, FVector2D(0.5)) < FVector2D::DistSquared(B.At, FVector2D(0.5)); });
			return Out;
		});
		if (!TestGreaterThan(TEXT("Animaux en vue"), All.Num(), 1)) { return; }
		for (int32 I = 0; I < FMath::Min(All.Num(), 12); ++I)
		{
			S.MoveTo(All[I].At);
			// That one, or another drawn at the same place.
			S.Expect(*FString::Printf(TEXT("La souris sur l'animal %d en trouve un"), All[I].Id), [&All, I]()
			{
				const int32 Found = FEvoScreen::GetHUD()->GetLayer()->GetHot().X;
				const TOptional<FVector2D> There = FEvoScreen::LocateAnimal(Found);
				return Found == All[I].Id || (There && FVector2D::Distance(*There, All[I].At) < 0.03);
			}, 3.);
		}
		const TOptional<FVector2D> Bare = S.InGame([&All]()
		{
			for (double X = 0.3; X < 0.7; X += 0.05) { for (double Y = 0.3; Y < 0.7; Y += 0.05) { const FVector2D At(X, Y); if (!All.ContainsByPredicate([&At](const FTarget& One) { return FVector2D::Distance(One.At, At) < 0.12; })) { return TOptional<FVector2D>(At); } } }
			return TOptional<FVector2D>();
		});
		if (!Bare) { return; }
		S.MoveTo(*Bare);
		S.Expect(TEXT("Sur le sol nu, aucun animal"), []() { return FEvoScreen::GetHUD()->GetLayer()->GetHot().X == INDEX_NONE; }, 3.);
	});

	It(TEXT("Chaque espèce a son portrait, différent des autres, et pris une seule fois tant que rien ne bouge"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.InGame([]() { FEvoScreen::AddSpecies(4); FEvoScreen::GetHUD()->RefreshNow(); });
		static auto ListLiving = []() { TSet<int32> Out; for (const FEvoCreature& C : FEvoScreen::GetSimulation()->GetCreatures()) { Out.Add(C.SpeciesId); } return Out; };
		auto CountPictures = []()
		{
			TSet<const UTexture*> Out;
			for (const int32 Id : ListLiving()) { if (const UTexture* One = UEvoPortraitSubsystem::Get(FEvoScreen::GetWorld())->GetSpeciesPortrait(Id)) { Out.Add(One); } }
			return Out.Num();
		};
		const int32 Living = S.InGame([]() { return ListLiving().Num(); });
		TestGreaterEqual(TEXT("Espèces vivantes"), Living, 5);
		if (!S.Expect(TEXT("Un portrait par espèce, tous différents"), [Living, CountPictures]() { return CountPictures() == Living; }, 20.)) { return; }
		// The first picture of a material may be dark: it is taken once more, then kept.
		S.WaitUntil([CountPictures]() { CountPictures(); return false; }, 4.);
		const int32 Taken = S.InGame([]() { return UEvoPortraitSubsystem::Get(FEvoScreen::GetWorld())->GetPicturesTaken(); });
		S.WaitUntil([CountPictures]() { CountPictures(); return false; }, 2.);
		TestEqual(TEXT("Photographies, deux secondes plus tard"), S.InGame([]() { return UEvoPortraitSubsystem::Get(FEvoScreen::GetWorld())->GetPicturesTaken(); }), Taken);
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
