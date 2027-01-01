// Evolution — meeting the animals: a click on one of them, its card, its herd, the small planet, and the numbers at the edges of the screen.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Engine/World.h"
#include "Game/EvoPlayerController.h"
#include "Misc/App.h"
#include "Narrative/EvoNames.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSelectionComponent.h"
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
			// Over the animal, not over its cell: when few live there, it may graze at the edge of the view.
			const FEvoCreature* Animal = Sim.GetCreatures().FindByPredicate([Crowded](const FEvoCreature& C) { return C.Cell == Crowded; });
			const AEvoPlanet& Planet = *FEvoScreen::GetPlayer()->GetSelection().GetPlanet();
			FVector Feet;
			if (Animal && Planet.GetCreatureLocation(Animal->Id, Feet))
			{
				FEvoScreen::GetPlayer()->GetSelection().GetCamera()->JumpTo((Feet - Planet.GetPlanetCenter()).GetSafeNormal(), 0.16f);
			}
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
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Player.GetSelection().GetCamera()->GetFocusDirection() | Player.GetSelection().GetPlanet()->GetActorTransform().TransformVectorNoScale(FVector(Direction)), -1., 1.)));
	}
END_DEFINE_SPEC(FEvoScreenAnimalSpec)

void FEvoScreenAnimalSpec::Define()
{
	BeforeEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		Screen = MakeUnique<FEvoScreen>(*this);
		Screen->OpenPlanet(8919, 4.f, true);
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

	It(TEXT("D'une image à l'autre, les animaux partent et s'arrêtent en douceur, et gardent leur cap une fois arrêtés"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		/** An animal on the ground as it is drawn: where, how far it went since the last image, how far it goes at its pace, and the way it faced when it stopped. */
		struct FSeen { FVector Place = FVector::ZeroVector, Move = FVector::ZeroVector, Faced = FVector::ZeroVector; double Pace = 0.; int32 Images = 0, Rested = 0; };
		struct FWatch
		{
			TMap<int32, FSeen> Animals;
			FDelegateHandle Handle;
			/** Most of its pace that an animal won or lost from one image to the next, and most degrees it turned with nowhere to go. */
			double Surge = 0., Turned = 0.;
			int32 Images = 0, Walked = 0, Rests = 0;
			/** The clock of the engine as it was. */
			bool bFixed = false;
			double Step = 0.;
		};
		const TSharedRef<FWatch> Watch = MakeShared<FWatch>();
		FEvoScreen::InGame([Watch]()
		{
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			int32 Crowded = 0;
			for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { if (Sim.GetCreatureCounts()[Cell] > Sim.GetCreatureCounts()[Crowded]) { Crowded = Cell; } }
			FEvoScreen::LookAt(Crowded, 0.16f);
			UEvoSimulationSubsystem::Get(&Sim)->SetTimeSpeed(EEvoTimeSpeed::Normal);
			// An image every sixtieth of a second, however long it takes to draw.
			Watch->bFixed = FApp::UseFixedTimeStep();
			Watch->Step = FApp::GetFixedDeltaTime();
			FApp::SetFixedDeltaTime(1. / 60.);
			FApp::SetUseFixedTimeStep(true);
			Watch->Handle = FWorldDelegates::OnWorldPostActorTick.AddLambda([Watch](UWorld* World, ELevelTick, float)
			{
				if (World != FEvoScreen::GetWorld() || !FEvoScreen::GetPlayer()) { return; }
				++Watch->Images;
				const AEvoPlanet& Planet = *FEvoScreen::GetPlayer()->GetSelection().GetPlanet();
				const UEvoSimulation& Life = *FEvoScreen::GetSimulation();
				const FVector Focus = FEvoScreen::GetPlayer()->GetSelection().GetCamera()->GetFocusDirection();
				constexpr uint8 Ground = static_cast<uint8>(EEvoHabitatLayer::Ground);
				for (const FEvoCreature& C : Life.GetCreatures())
				{
					const bool bGoes = C.TargetCell != INDEX_NONE;
					FVector Place, Ahead;
					if (!C.bAlive || C.CarrierId != INDEX_NONE || C.Layer != Ground || (bGoes && C.TargetLayer != Ground) || (Planet.GetCellNormal(C.Cell) | Focus) < 0.98
						|| !Planet.GetCreatureLocation(C.Id, Place) || !Planet.GetCreatureRenderer()->GetCreatureHeading(C.Id, Ahead)) { Watch->Animals.Remove(C.Id); continue; }
					FSeen& One = Watch->Animals.FindOrAdd(C.Id);
					const FVector Move = Place - One.Place;
					if (bGoes) { One.Pace = FVector::Dist(Planet.GetCellWorldPosition(C.TargetCell), Planet.GetCellWorldPosition(C.Cell)) * Life.GetCreatureMoveRate(C) / 60.; }
					if (++One.Images > 2 && One.Pace > 0.)
					{
						Watch->Surge = FMath::Max(Watch->Surge, FVector::Dist(Move, One.Move) / One.Pace);
						Watch->Walked += bGoes;
					}
					One.Place = Place;
					One.Move = Move;
					One.Rested = !bGoes && C.FacingCell == C.Cell ? One.Rested + 1 : 0;
					if (One.Rested == 1) { One.Faced = Ahead; }
					else if (One.Rested > 1) { Watch->Turned = FMath::Max(Watch->Turned, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Ahead | One.Faced, -1., 1.)))); }
					Watch->Rests += One.Rested == 30;
				}
			});
		});
		Screen->Expect(TEXT("Huit secondes de leur vie ont passé"), [Watch]() { return Watch->Images >= 480; }, 90.);
		FEvoScreen::InGame([Watch]()
		{
			FWorldDelegates::OnWorldPostActorTick.Remove(Watch->Handle);
			FApp::SetUseFixedTimeStep(Watch->bFixed);
			FApp::SetFixedDeltaTime(Watch->Step);
		});
		AddInfo(FString::Printf(TEXT("%d images d'animaux en marche, %d arrêts d'une demi-seconde ; à-coup %.3f de leur allure, %.1f degrés tournés à l'arrêt"), Watch->Walked, Watch->Rests, Watch->Surge, Watch->Turned));
		TestGreaterThan(TEXT("Images d'animaux en marche"), Watch->Walked, 500);
		TestGreaterThan(TEXT("Arrêts d'une demi-seconde"), Watch->Rests, 3);
		TestLessThan(TEXT("Part de son allure qu'un animal gagne ou perd d'une image à l'autre"), Watch->Surge, 0.15);
		TestLessThan(TEXT("Degrés tournés par un animal arrêté"), Watch->Turned, 20.);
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
			const FVector Up = FEvoScreen::GetPlayer()->GetSelection().GetPlanet()->GetCellNormal(FEvoScreen::GetSimulation()->FindCreature(Id)->Cell);
			const FVector East = FVector::CrossProduct(Up, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			FEvoScreen::GetPlayer()->GetSelection().GetCamera()->JumpTo(Up.RotateAngleAxis(30., FVector::CrossProduct(East, Up).GetSafeNormal()), 0.5f);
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
			// The place furthest from them all: seen from so close, a body reaches far from its middle.
			TOptional<FVector2D> Out;
			double Most = 0.12;
			for (double X = 0.3; X < 0.7; X += 0.05)
			{
				for (double Y = 0.3; Y < 0.7; Y += 0.05)
				{
					double Closest = 1.;
					for (const FTarget& One : All) { Closest = FMath::Min(Closest, FVector2D::Distance(One.At, FVector2D(X, Y))); }
					if (Closest > Most)
					{
						Most = Closest;
						Out = FVector2D(X, Y);
					}
				}
			}
			return Out;
		});
		if (!TestTrue(TEXT("Un endroit du sol est nu"), Bare.IsSet())) { return; }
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
		// The first pictures of a scene may be dark: they are taken again, the last time three seconds later, then kept.
		int32 Taken = 0;
		double Last = 0.;
		S.Expect(TEXT("Tant que rien ne bouge, plus aucune photographie pendant quatre secondes"), [CountPictures, &Taken, &Last]()
		{
			CountPictures();
			const double Now = FPlatformTime::Seconds();
			if (const int32 All = UEvoPortraitSubsystem::Get(FEvoScreen::GetWorld())->GetPicturesTaken(); All != Taken) { Taken = All; Last = Now; }
			return Now - Last > 4.;
		}, 30.);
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
		// A place on the side it shows, away from its middle and from its rim. The globe turns with the camera, which flies to the herd at first: read once both are still.
		static auto Globe = []() -> const UEvoMiniPlanetWidget& { return *CastChecked<UEvoMiniPlanetWidget>(FEvoScreen::Find(TEXT("WBP_HUD/MiniPlanet"))); };
		const FVector2D Place(148., 72.);
		int32 Target = INDEX_NONE, Still = 0;
		S.Expect(TEXT("Le globe est au repos"), [&Target, &Still, Place]()
		{
			const int32 Now = Globe().GetCellAt(Place);
			Still = Now == Target ? Still + 1 : 0;
			Target = Now;
			return Target != INDEX_NONE && Still >= 5 && !FEvoScreen::GetPlayer()->GetSelection().GetCamera()->GetPlace().bFocus;
		});
		S.ClickIn(TEXT("WBP_HUD/MiniPlanet"), Place / S.InGame([]() { return FVector2D(Globe().GetCachedGeometry().GetLocalSize()); }));
		S.Expect(TEXT("La case cliquée arrive au milieu de l'écran"), [Target]() { return GetGap(FEvoScreen::GetSimulation()->GetGrid().GetCellCenter(Target)) < 4.; });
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
