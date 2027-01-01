// Evolution — what is laid over the planet: the card of a place, the marks of the herds, the news. And a camera that watches without changing anything.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/MaxElement.h"
#include "Core/EvoOptions.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Game/EvoPlayerController.h"
#include "Materials/Material.h"
#include "Planet/EvoSelectionComponent.h"
#include "Planet/EvoFieldArrowsComponent.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoVegetationComponent.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoRegions.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "TextureResource.h"
#include "UI/EvoBannerWidget.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoMarksWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoNewsThreadWidget.h"
#include "UI/EvoObserveWidget.h"
#include "UI/EvoPlaceCardWidget.h"
#include "UI/EvoWorldLayerWidget.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoScreenWorldSpec, "Evolution.Interface.Monde", EvoScreen::Flags)
	TUniquePtr<FEvoScreen> Screen;

	/** Degrees between the ground in the middle of the screen and a cell. */
	static double GetGap(int32 Cell)
	{
		const AEvoPlayerController& Player = *FEvoScreen::GetPlayer();
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Player.GetSelection().GetCamera()->GetFocusDirection() | Player.GetSelection().GetPlanet()->GetCellNormal(Cell), -1., 1.)));
	}
	static FBox2D GetRect(const UWidget& Widget)
	{
		const FSlateRect Rect = Widget.GetCachedGeometry().GetRenderBoundingRect();
		return FBox2D(FVector2D(Rect.Left, Rect.Top), FVector2D(Rect.Right, Rect.Bottom));
	}
	/** Dry ground with a mild climate, and another one a quarter of the planet away. */
	static FIntPoint FindGrounds()
	{
		const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
		FIntPoint Out(INDEX_NONE);
		for (int32 Cell = 0; Cell < Sim.GetNumCells() && Out.Y == INDEX_NONE; ++Cell)
		{
			if (Sim.GetAltitudes()[Cell] < 0.05f || FMath::Abs(Sim.GetGrid().GetLatitude(Cell)) > 35.f) { continue; }
			if (Out.X == INDEX_NONE) { Out.X = Cell; }
			else if (const float Near = Sim.GetGrid().GetCellCenter(Cell) | Sim.GetGrid().GetCellCenter(Out.X); Near < 0.5f && Near > -0.5f) { Out.Y = Cell; }
		}
		return Out;
	}
	/** News as the simulation tells them, about a place. */
	static void TellNews(EEvoNewsSize Size, int32 Cell)
	{
		FEvoNews One;
		One.Size = Size;
		One.Kicker = FText::AsCultureInvariant(TEXT("Essai"));
		One.Title = FText::AsCultureInvariant(TEXT("Une forêt pousse"));
		One.Line = FText::AsCultureInvariant(TEXT("Loin d'ici"));
		One.Sign = UEvoNewsSubsystem::GetSigns()[0];
		One.Cell = Cell;
		UEvoNewsSubsystem::Get(FEvoScreen::GetWorld())->Tell(MoveTemp(One));
	}
END_DEFINE_SPEC(FEvoScreenWorldSpec)

void FEvoScreenWorldSpec::Define()
{
	BeforeEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		Screen = MakeUnique<FEvoScreen>(*this);
		Screen->OpenPlanet(1000, 4.f, true);
	});

	It(TEXT("Sous une carte du monde, la fiche d'un lieu suit la souris, se lit, ne le cache pas et ne retient aucun clic"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		const int32 Cell = S.InGame([]() { const int32 Out = FindGrounds().X; FEvoScreen::LookAt(Out, 0.6f); return Out; });
		S.Press(EKeys::H);
		S.Wait(0.5);
		const TOptional<FVector2D> Place = S.InGame([Cell]() { return FEvoScreen::LocateCell(Cell); });
		if (!TestTrue(TEXT("Le lieu est visible"), Place.IsSet())) { return; }
		S.MoveTo(*Place);
		if (!S.ExpectShown(TEXT("WBP_PlaceCard/TitleText"))) { return; }
		S.Wait(0.5);
		const TArray<FString> Faults = S.InGame([Place]()
		{
			TArray<FString> Out;
			UEvoHUDWidget& Hud = *FEvoScreen::GetHUD();
			const FBox2D Card = GetRect(*Hud.GetLayer()->GetPlaceCard()), Window = GetRect(Hud);
			if (Hud.GetLayer()->GetPlaceCard()->GetCell() != FEvoScreen::GetPlayer()->GetHoveredCell()) { Out.Add(TEXT("Elle parle d'un autre lieu")); }
			if (!Window.IsInsideOrOn(Card.Min) || !Window.IsInsideOrOn(Card.Max)) { Out.Add(TEXT("Elle sort de la fenêtre")); }
			if (Card.IsInside(Window.Min + *Place * Window.GetSize())) { Out.Add(TEXT("Elle cache le lieu")); }
			if (Hud.BlocksPlanetAt(Card.GetCenter())) { Out.Add(TEXT("Elle retient les clics")); }
			for (const TCHAR* Part : { TEXT("WBP_PlaceCard/WhereText"), TEXT("WBP_PlaceCard/GaugePart[0]/ValueText"), TEXT("WBP_PlaceCard/GaugePart[1]/ValueText"), TEXT("WBP_PlaceCard/GaugePart[2]/ValueText"), TEXT("WBP_PlaceCard/GaugePart[0]/WordText") })
			{
				if (FEvoScreen::GetText(Part).IsEmpty()) { Out.Add(FString::Printf(TEXT("%s ne dit rien"), Part)); }
			}
			return Out;
		});
		for (const FString& One : Faults) { AddError(One); }
		S.Hover(TEXT("WBP_TimePanel/Speeds"));
		S.ExpectHidden(TEXT("WBP_PlaceCard"));
	});

	It(TEXT("Chaque troupeau de l'espèce montrée a sa marque au-dessus de lui, ou se compte au bord de l'écran"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.Click(TEXT("WBP_SpeciesStrip/CellBox[0]/Button"));
		if (!S.ExpectShown(TEXT("WBP_FindTray"))) { return; }
		S.Wait(1.5);
		const TArray<FString> Faults = S.InGame([]()
		{
			TArray<FString> Out;
			UEvoHUDWidget& Hud = *FEvoScreen::GetHUD();
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			const FEvoHexGrid& Grid = Sim.GetGrid();
			const TConstArrayView<FEvoHerd> Herds = UEvoHerdSubsystem::Get(&Hud)->GetHerds(Hud.GetChosenSpecies());
			const TArray<FEvoHerdMark>& Marks = Hud.GetLayer()->GetMarks()->GetMarks();
			int32 All = 0, Told = 0, Chosen = 0, Living = 0;
			for (const FEvoCreature& C : Sim.GetCreatures()) { Living += C.SpeciesId == Hud.GetChosenSpecies(); }
			for (const FEvoHerd& Herd : Herds)
			{
				All += Herd.Count;
				const bool bAmong = Sim.GetCreatures().ContainsByPredicate([&](const FEvoCreature& C) { return C.SpeciesId == Herd.SpeciesId && (Grid.GetCellCenter(C.Cell) | Herd.Middle) >= FMath::Cos(2.2f * Grid.GetMeanCellAngle()); });
				if (!bAmong) { Out.Add(FString::Printf(TEXT("Personne au milieu d'un troupeau de %d"), Herd.Count)); }
			}
			if (Herds.IsEmpty() || Marks.IsEmpty()) { Out.Add(TEXT("Aucun troupeau, ou aucune marque")); }
			if (All > Living || All < 0.7f * Living) { Out.Add(FString::Printf(TEXT("%d animaux en troupeau sur %d vivants"), All, Living)); }
			for (int32 I = 0; I < Marks.Num(); ++I)
			{
				const FEvoHerdMark& Mark = Marks[I];
				if (!Herds.IsValidIndex(Mark.Herd)) { Out.Add(TEXT("Une marque sans troupeau")); continue; }
				Told += Herds[Mark.Herd].Count;
				Chosen += Mark.bChosen;
				if (Mark.Number.ToString() != FText::AsNumber(Herds[Mark.Herd].Count).ToString()) { Out.Add(FString::Printf(TEXT("Une marque dit %s pour %d animaux"), *Mark.Number.ToString(), Herds[Mark.Herd].Count)); }
				// The foot of the mark, against where the camera sees the middle of the herd: its closest animal may graze further.
				const TOptional<FVector2D> Seen = FEvoScreen::LocateCell(Grid.FindNearestCell(Herds[Mark.Herd].Middle));
				const FVector2D Size = Hud.GetCachedGeometry().GetLocalSize();
				if (Seen && FVector2D::Distance(*Seen * Size, Mark.Foot) > 40.) { Out.Add(FString::Printf(TEXT("Une marque à %.0f pixels de son troupeau"), FVector2D::Distance(*Seen * Size, Mark.Foot))); }
				for (int32 J = 0; J < I; ++J) { if (Marks[J].Pill.Intersect(Mark.Pill)) { Out.Add(FString::Printf(TEXT("Les marques %s et %s se recouvrent"), *Mark.Number.ToString(), *Marks[J].Number.ToString())); } }
			}
			FString Hidden = FEvoScreen::GetText(TEXT("WBP_EdgeCard/CountText"));
			Hidden.RemoveSpacesInline();
			for (const TCHAR* Space : { TEXT("\u202F"), TEXT("\u00A0"), TEXT(",") }) { Hidden.ReplaceInline(Space, TEXT("")); }
			if (Told + FCString::Atoi(*Hidden) != All) { Out.Add(FString::Printf(TEXT("%d animaux sur les marques et « %s » au bord, sur %d"), Told, *Hidden, All)); }
			if (Chosen > 1) { Out.Add(FString::Printf(TEXT("%d marques choisies"), Chosen)); }
			return Out;
		});
		for (const FString& One : Faults) { AddError(One); }
	});

	It(TEXT("Une annonce se clique et mène à son lieu ; elle se fait petite quand le joueur est occupé"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		const FIntPoint Places = S.InGame([]()
		{
			const FIntPoint Out = FindGrounds();
			UEvoNewsSubsystem::Get(FEvoScreen::GetWorld())->Clear();
			FEvoScreen::LookAt(Out.X, 1.f);
			TellNews(EEvoNewsSize::Medium, Out.Y);
			return Out;
		});
		if (!TestNotEqual(TEXT("Case d'un second lieu"), Places.Y, int32(INDEX_NONE))) { return; }
		// The game may have something to say as well: the card that tells this very news.
		FString Card;
		static auto FindCard = [](int32 Cell)
		{
			const UEvoNewsSubsystem& News = *UEvoNewsSubsystem::Get(FEvoScreen::GetWorld());
			for (const UEvoNewsCardWidget* One : FEvoScreen::GetHUD()->GetNews()->GetCards()) { if (const FEvoNews* Told = News.Find(One->GetNews()); Told && Told->Cell == Cell) { return One->GetName(); } }
			return FString();
		};
		if (!S.Expect(TEXT("Une carte dit la nouvelle"), [&Card, Places]() { Card = FindCard(Places.Y); return !Card.IsEmpty(); }) || !S.Click(*FString::Printf(TEXT("WBP_NewsThread/%s/Button"), *Card))) { return; }
		S.Expect(TEXT("Un clic sur la carte mène au lieu"), [Places]() { return GetGap(Places.Y) < 4.; });

		S.InGame([Places]() { UEvoNewsSubsystem::Get(FEvoScreen::GetWorld())->Clear(); TellNews(EEvoNewsSize::Large, Places.X); });
		S.Expect(TEXT("Une grande annonce prend sa place quand rien n'occupe le joueur"), []() { const UEvoBannerWidget& Banner = *FEvoScreen::GetHUD()->GetBanner(); return Banner.HasAppeared() && !Banner.IsCompact(); });
		// A map on: the player is looking at something.
		S.Press(EKeys::H);
		S.Expect(TEXT("Elle devient une bande qui laisse passer la souris"), []() { const UEvoBannerWidget& Banner = *FEvoScreen::GetHUD()->GetBanner(); return Banner.IsCompact() && !Banner.CoversPoint(GetRect(Banner).GetCenter()); });
		S.InGame([]() { FEvoScreen::GetPlayer()->SetHeatmap(0); });
		S.Expect(TEXT("Et reprend sa place"), []() { return !FEvoScreen::GetHUD()->GetBanner()->IsCompact(); });
		// The name of the map stood above it for a moment.
		S.ExpectHidden(TEXT("WBP_HUD/StatusPill"));
		if (!S.Click(TEXT("WBP_Banner/GoButton"))) { return; }
		S.Expect(TEXT("Son bouton mène au lieu"), [Places]() { return GetGap(Places.X) < 4.; });
	});

	It(TEXT("Au repos, la planète répond partout entre les deux bords, et les bords ne laissent rien passer"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.InGame([]() { UEvoNewsSubsystem::Get(FEvoScreen::GetWorld())->Clear(); });
		S.Expect(TEXT("Aucune annonce à l'écran"), []() { return !FEvoScreen::GetHUD()->GetBanner()->IsVisible(); });
		const TArray<FString> Faults = S.InGame([]()
		{
			TArray<FString> Out;
			const UEvoHUDWidget& Hud = *FEvoScreen::GetHUD();
			const FBox2D Window = GetRect(Hud);
			auto Blocks = [&](double X, double Y) { return Hud.BlocksPlanetAt(Window.Min + FVector2D(X, Y) * Window.GetSize()); };
			int32 Closed = 0, Points = 0;
			// The goal stands on the left, the news on the right.
			for (double X = 0.24; X < 0.76; X += 0.04) { for (double Y = 0.16; Y < 0.76; Y += 0.04) { ++Points; Closed += Blocks(X, Y); } }
			if (Closed) { Out.Add(FString::Printf(TEXT("%d points du milieu sur %d ne répondent pas"), Closed, Points)); }
			for (const FVector2D& Edge : { FVector2D(0.05, 0.05), FVector2D(0.5, 0.075), FVector2D(0.97, 0.04), FVector2D(0.15, 0.95), FVector2D(0.73, 0.95), FVector2D(0.93, 0.85) })
			{
				if (!Blocks(Edge.X, Edge.Y)) { Out.Add(FString::Printf(TEXT("Un clic en %.2f, %.2f traverse l'interface"), Edge.X, Edge.Y)); }
			}
			return Out;
		});
		for (const FString& One : Faults) { AddError(One); }
	});

	It(TEXT("Sur la carte du vent, une flèche pour chaque case où il souffle ; ailleurs, aucune"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		const int32 Map = S.InGame([]() { return FEvoScreen::GetSimulation()->GetHeatmapLayers().IndexOfByPredicate([](const FEvoHeatmapLayer& One) { return One.Source == EEvoHeatmapSource::WorldField && One.FactorIndex / 16 == static_cast<int32>(EEvoFieldMap::Wind); }); });
		if (!TestNotEqual(TEXT("Rang de la carte du vent"), Map, int32(INDEX_NONE))) { return; }
		S.InGame([Map]() { FEvoScreen::GetPlayer()->SetHeatmap(Map); });
		S.Expect(TEXT("Une flèche par case où il souffle"), []()
		{
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			const UEvoFieldArrowsComponent& Arrows = *FEvoScreen::GetPlayer()->GetSelection().GetPlanet()->GetFieldArrows();
			int32 Windy = 0;
			for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { Windy += Sim.GetWind(Cell).Size() >= Arrows.CalmSpeed; }
			return Windy > 0 && Arrows.GetArrowCount() == Windy;
		});
		S.InGame([]() { FEvoScreen::GetPlayer()->SetHeatmap(0); });
		S.Expect(TEXT("Plus aucune flèche"), []() { return FEvoScreen::GetPlayer()->GetSelection().GetPlanet()->GetFieldArrows()->GetArrowCount() == 0; });
	});

	It(TEXT("Une plante lit le vent de la case où elle pousse, et de loin elle ne bouge plus"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.InGame([]()
		{
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			FEvoScreen::LookAt(int32(Algo::MaxElement(Sim.GetTreeCover()) - Sim.GetTreeCover().GetData()), 0.15f);
		});
		S.Wait(2.);
		struct FSeen { int32 Plants = 0, Elsewhere = 0, Models = 0, Restless = 0, Whole = 0; float Gap = 0.f; };
		const FSeen Seen = S.InGame([]()
		{
			FSeen Out;
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			const AEvoPlanet& Planet = *FEvoScreen::GetPlayer()->GetSelection().GetPlanet();
			const UEvoVegetationComponent& Plants = *Planet.GetVegetation();
			TInlineComponentArray<UEvoInstancedMeshComponent*> Meshes(&Planet);
			for (const UEvoInstancedMeshComponent* Mesh : Meshes)
			{
				UMaterialInterface* Material = Mesh->GetMaterial(0);
				const FString Kind = Material ? GetNameSafe(Material->GetBaseMaterial()) : FString();
				// What flies over the plants is made of the same material, but wears no cell: nothing of it sways.
				if (Kind != TEXT("M_Foliage") || Mesh->GetFamily() == EEvoInstanceFamily::Particles) { continue; }
				int32 Near = 0;
				for (int32 Index = 0; Index < Mesh->PerInstanceSMData.Num(); ++Index)
				{
					const FMatrix& Place = Mesh->PerInstanceSMData[Index].Transform;
					if (Place.GetScaleVector().IsNearlyZero()) { continue; }
					Near = Sim.GetGrid().FindNearestCell(FVector3f(Place.GetOrigin().GetSafeNormal()), Near);
					++Out.Plants;
					Out.Elsewhere += Near != int32(Mesh->PerInstanceSMCustomData[Index * Mesh->NumCustomDataFloats + 3]);
				}
				++Out.Models;
				// The carpet is drawn around the camera only, never from afar.
				Out.Restless += Mesh->GetFamily() == EEvoInstanceFamily::Flora && Mesh->WorldPositionOffsetDisableDistance <= 0;
				Out.Whole += !Mesh->GetStaticMesh()->IsNaniteEnabled();
			}
			// What the graphics card holds, against what the plants must feel.
			TArray<FFloat16Color> Points;
			Plants.Flora->WindMap->GameThread_GetRenderTargetResource()->ReadFloat16Pixels(Points);
			for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell)
			{
				const FVector3f Held(Points[Cell].R.GetFloat(), Points[Cell].G.GetFloat(), Points[Cell].B.GetFloat());
				Out.Gap = FMath::Max(Out.Gap, FVector3f::Dist(Held, Plants.GetWind().Get()[Cell]));
			}
			return Out;
		});
		AddInfo(FString::Printf(TEXT("%d plantes, %d modèles de Blender"), Seen.Plants, Seen.Models));
		TestGreaterThan(TEXT("Plantes dessinées"), Seen.Plants, 5000);
		// On the edge between two cells, the nearest centre may be the other one.
		TestLessThan(TEXT("Part des plantes qui lisent une autre case que la leur"), float(Seen.Elsewhere) / FMath::Max(Seen.Plants, 1), 0.02f);
		TestLessThan(TEXT("Écart entre la carte graphique et le vent des cases"), Seen.Gap, 0.01f);
		TestGreaterThan(TEXT("Modèles de Blender"), Seen.Models, 100);
		TestEqual(TEXT("Modèles de Blender que le vent fait bouger à toute distance"), Seen.Restless, 0);
		TestEqual(TEXT("Modèles de Blender que Nanite n'allège pas"), Seen.Whole, 0);
	});

	It(TEXT("Un fruit pend au bout d'une feuille d'un arbre de sa case, un saule ne pousse qu'au bord d'un lac, et la caméra ne traverse aucun arbre"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.InGame([]()
		{
			// Woods on every land, shores included.
			UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			TArray<int32> Every;
			for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { Every.Add(Cell); }
			Sim.GrowTrees(Every, {}, 1.f);
		});
		S.Wait(3.);
		struct FSeen { int32 Fruit = 0, Loose = 0, Left = 0, Willows = 0, Dry = 0, Trees = 0, Through = 0; };
		auto Look = []()
		{
			FSeen Out;
			const FVector Eye = FEvoScreen::GetPlayer()->PlayerCameraManager->GetCameraLocation();
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			const AEvoPlanet& Planet = *FEvoScreen::GetPlayer()->GetSelection().GetPlanet();
			const FEvoRegions Waters = FEvoRegions::Find(Sim.GetGrid(), [&Sim](int32 Cell) { return Sim.GetAltitudes()[Cell] < 0.f; });
			const FEvoFloraType& Fruit = *Planet.GetVegetation()->Flora->Types.FindByPredicate([](const FEvoFloraType& One) { return One.Anchor == EEvoFloraAnchor::TreeCrown; });
			TMultiMap<int32, FVector> Places, Tops;
			TInlineComponentArray<UEvoInstancedMeshComponent*> Meshes(&Planet);
			for (const UEvoInstancedMeshComponent* Mesh : Meshes)
			{
				const UStaticMesh* Model = Mesh->GetStaticMesh();
				const FString Name = GetNameSafe(Model);
				const bool bTree = Model && Model->GetPathName().StartsWith(TEXT("/Game/Meshes/Trees/")), bFruit = Fruit.Mesh == Model || Fruit.Variants.Contains(Model) || Fruit.Eaten.Contains(Model);
				if (!bTree && !bFruit) { continue; }
				for (int32 Index = 0; Index < Mesh->PerInstanceSMData.Num(); ++Index)
				{
					const FTransform Place(Mesh->PerInstanceSMData[Index].Transform);
					if (Place.GetScale3D().IsNearlyZero()) { continue; }
					const int32 Cell = int32(Mesh->PerInstanceSMCustomData[Index * Mesh->NumCustomDataFloats + 3]);
					if (bFruit) { Tops.Add(Cell, Place.TransformPosition(FVector(0., 0., Fruit.MeshHeight))); continue; }
					++Out.Trees;
					const FBox Box = Model->GetBoundingBox();
					Out.Through += FVector::Dist(Eye, Place.TransformPosition(FVector(Box.GetCenter().X, Box.GetCenter().Y, 0.6 * Box.Max.Z))) < 0.5 * Box.GetSize().X * Place.GetScale3D().X;
					for (const UStaticMeshSocket* Socket : Model->Sockets) { if (Socket->SocketName.GetPlainNameString() == TEXT("Fruit")) { Places.Add(Cell, Place.TransformPosition(Socket->RelativeLocation)); } }
					if (!Name.StartsWith(TEXT("SM_Willow"))) { continue; }
					++Out.Willows;
					Out.Dry += !Sim.GetGrid().GetNeighbors(Cell).ContainsByPredicate([&](int32 Near) { const int32 Size = Waters.GetSizeAround(Near); return Size > 0 && Size <= Planet.GetVegetation()->Flora->LargestLake; });
				}
			}
			for (const TPair<int32, FVector>& Top : Tops)
			{
				double Nearest = UE_BIG_NUMBER;
				for (auto Place = Places.CreateConstKeyIterator(Top.Key); Place; ++Place) { Nearest = FMath::Min(Nearest, FVector::Dist(Place.Value(), Top.Value)); }
				++Out.Fruit;
				Out.Loose += Nearest > 2.;
				// Beside the camera, where trees step aside.
				Out.Left += Nearest > 2. && FVector::Dist(Eye, Top.Value) < 600.;
			}
			return Out;
		};
		const FSeen Seen = S.InGame(Look);
		AddInfo(FString::Printf(TEXT("%d fruits, %d saules"), Seen.Fruit, Seen.Willows));
		TestGreaterThan(TEXT("Fruits dessinés"), Seen.Fruit, 100);
		// Where only dead wood stands, there is no leaf to hang from.
		TestLessThan(TEXT("Part des fruits qui ne tiennent à aucune feuille"), float(Seen.Loose) / FMath::Max(Seen.Fruit, 1), 0.02f);
		TestGreaterThan(TEXT("Saules dessinés"), Seen.Willows, 10);
		TestEqual(TEXT("Saules loin d'un lac"), Seen.Dry, 0);

		// Then among the crowns, in several woods: a tree that steps aside takes its fruit with it.
		FSeen Low;
		for (int32 Stop = 0; Stop < 6; ++Stop)
		{
			S.InGame([Stop]()
			{
				const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
				TArray<int32> Woods;
				for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell) { if (Sim.GetTreeCover()[Cell] > 0.7f) { Woods.Add(Cell); } }
				if (!Woods.IsEmpty()) { FEvoScreen::LookAt(Woods[Woods.Num() * Stop / 6], 0.07f); }
			});
			S.Wait(1.);
			const FSeen Here = S.InGame(Look);
			Low.Trees += Here.Trees;
			Low.Through += Here.Through;
			Low.Left += Here.Left;
		}
		TestGreaterThan(TEXT("Arbres dessinés, sur six arrêts"), Low.Trees, 12000);
		TestEqual(TEXT("Arbres où se trouve la caméra"), Low.Through, 0);
		TestEqual(TEXT("Fruits restés en l'air près de la caméra, sans leur arbre"), Low.Left, 0);
	});

	It(TEXT("Un corail ne pousse qu'en mer et reste sous l'eau, un nénuphar ne pousse que sur un lac"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.Wait(2.);
		struct FSeen { int32 Corals = 0, InLakes = 0, Above = 0, Lilies = 0, AtSea = 0; };
		const FSeen Seen = S.InGame([]()
		{
			FSeen Out;
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			const AEvoPlanet& Planet = *FEvoScreen::GetPlayer()->GetSelection().GetPlanet();
			const UEvoFloraSet& Flora = *Planet.GetVegetation()->Flora;
			const FEvoRegions Waters = FEvoRegions::Find(Sim.GetGrid(), [&Sim](int32 Cell) { return Sim.GetAltitudes()[Cell] < 0.f; });
			auto Is = [&Flora](const TCHAR* Name, const UStaticMesh* Mesh)
			{
				const FEvoFloraType* Type = Flora.Types.FindByPredicate([Name](const FEvoFloraType& One) { return One.Name == Name; });
				return Type && Mesh && (Type->Mesh == Mesh || Type->Variants.Contains(Mesh));
			};
			TInlineComponentArray<UEvoInstancedMeshComponent*> Meshes(&Planet);
			for (const UEvoInstancedMeshComponent* Mesh : Meshes)
			{
				const bool bCoral = Is(TEXT("Coral"), Mesh->GetStaticMesh()) || Is(TEXT("SeaGarden"), Mesh->GetStaticMesh()), bLily = Is(TEXT("WaterLily"), Mesh->GetStaticMesh());
				if (!bCoral && !bLily) { continue; }
				for (int32 Index = 0; Index < Mesh->PerInstanceSMData.Num(); ++Index)
				{
					const FMatrix& Place = Mesh->PerInstanceSMData[Index].Transform;
					if (Place.GetScaleVector().IsNearlyZero()) { continue; }
					const bool bLake = Waters.GetSizeAround(int32(Mesh->PerInstanceSMCustomData[Index * Mesh->NumCustomDataFloats + 3])) <= Flora.LargestLake;
					Out.Corals += bCoral;
					Out.InLakes += bCoral && bLake;
					Out.Above += bCoral && Place.GetOrigin().Size() + Mesh->GetStaticMesh()->GetBoundingBox().Max.Z * Place.GetScaleVector().Z > Planet.GetWaterRadius();
					Out.Lilies += bLily;
					Out.AtSea += bLily && !bLake;
				}
			}
			return Out;
		});
		AddInfo(FString::Printf(TEXT("%d coraux, %d nénuphars"), Seen.Corals, Seen.Lilies));
		TestGreaterThan(TEXT("Coraux dessinés"), Seen.Corals, 100);
		TestEqual(TEXT("Coraux dans un lac"), Seen.InLakes, 0);
		TestEqual(TEXT("Coraux qui sortent de l'eau"), Seen.Above, 0);
		TestGreaterThan(TEXT("Nénuphars dessinés"), Seen.Lilies, 100);
		TestEqual(TEXT("Nénuphars en mer"), Seen.AtSea, 0);
	});

	It(TEXT("Une plaque qui couvre le sol s'enfonce sur une bosse au lieu de flotter"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.InGame([]()
		{
			// One plant in every cell, and nothing else: a disc two metres wide, as flat as the ground can be.
			const AEvoPlanet& Planet = *FEvoScreen::GetPlayer()->GetSelection().GetPlanet();
			UEvoVegetationComponent& Plants = *Planet.GetVegetation();
			UEvoFloraSet* Flora = DuplicateObject<UEvoFloraSet>(Plants.Flora, GetTransientPackage());
			FEvoFloraType Disc;
			Disc.Name = TEXT("Disc");
			Disc.Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			for (float& Weight : Disc.BiomeWeights) { Weight = 1.f; }
			Disc.OwnSlots = 1;
			Disc.Density = 2.f;
			Disc.bFollowsPlants = false;
			Disc.AlignToGround = 1.f;
			Disc.Size = 200.f / Planet.GetCellSpacing();
			Disc.SizeJitter = FVector2D(1.f, 1.f);
			Disc.TiltDegrees = Disc.Sink = 0.f;
			Flora->Types = { Disc };
			Plants.SetFlora(Flora);
		});
		S.Wait(3.);
		struct FSeen { int32 Discs = 0, Afloat = 0; };
		const FSeen Seen = S.InGame([]()
		{
			FSeen Out;
			const AEvoPlanet& Planet = *FEvoScreen::GetPlayer()->GetSelection().GetPlanet();
			TInlineComponentArray<UEvoInstancedMeshComponent*> Meshes(&Planet);
			for (const UEvoInstancedMeshComponent* Mesh : Meshes)
			{
				if (GetNameSafe(Mesh->GetStaticMesh()) != TEXT("Cylinder")) { continue; }
				for (int32 Index = 0; Index < Mesh->PerInstanceSMData.Num(); ++Index)
				{
					const FTransform Place(Mesh->PerInstanceSMData[Index].Transform);
					if (Place.GetScale3D().IsNearlyZero()) { continue; }
					const int32 Cell = int32(Mesh->PerInstanceSMCustomData[Index * Mesh->NumCustomDataFloats + 3]);
					int32 Hanging = 0;
					for (int32 Side = 0; Side < 8; ++Side)
					{
						const FVector Edge = Place.GetLocation() + Place.GetRotation().RotateVector(FVector(100., 0., 0.).RotateAngleAxis(45. * Side, FVector::UpVector));
						Hanging += Edge.Size() - Planet.GetSurfaceRadius(Edge.GetSafeNormal(), Cell) > 5.;
					}
					++Out.Discs;
					// At the top of a cliff one side hangs, whatever is done: a disc that floats does so nearly all around.
					Out.Afloat += Hanging > 5;
				}
			}
			return Out;
		});
		AddInfo(FString::Printf(TEXT("%d plaques, %d qui flottent"), Seen.Discs, Seen.Afloat));
		TestGreaterThan(TEXT("Plaques posées"), Seen.Discs, 1000);
		TestLessThan(TEXT("Part des plaques dont le bord est en l'air presque tout autour, à plus de 5 cm"), float(Seen.Afloat) / FMath::Max(Seen.Discs, 1), 0.005f);
	});

	It(TEXT("Regarder ne change rien : de loin, de près, à la suite d'un animal, sous les cartes, en photographiant, la partie finit comme sans écran"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		struct FReplay { FEvoSimulationSnapshot Start; int64 End = 0; uint32 World = 0; };
		const TSharedRef<FReplay> Replay = MakeShared<FReplay>();
		S.InGame([Replay]()
		{
			// The same steps twice from the same state: here without a frame, then on the screen.
			UEvoOptions::Get().Change([](FEvoOptionValues& Values) { Values.bStopTime = false; });
			UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			Sim.CaptureSnapshot(Replay->Start);
			Sim.RestoreSnapshot(Sim.GetLevel(), Replay->Start);
			Sim.RunFor(60.f);
			Replay->World = Sim.ComputeStateChecksum();
			Replay->End = Sim.GetStepCount();
			Sim.RestoreSnapshot(Sim.GetLevel(), Replay->Start);
			UEvoSimulationSubsystem& Clock = *UEvoSimulationSubsystem::Get(&Sim);
			Clock.PauseAtStep(Replay->End);
			Clock.SetTimeSpeed(EEvoTimeSpeed::Fast);
		});
		int32 Moves = 0;
		for (; Moves < 60 && !S.WaitUntil([Replay]() { return FEvoScreen::GetSimulation()->GetStepCount() >= Replay->End; }, 0.4); ++Moves)
		{
			S.InGame([Moves]()
			{
				const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
				AEvoPlayerController& Player = *FEvoScreen::GetPlayer();
				AEvoOrbitCameraPawn& Camera = *Player.GetSelection().GetCamera();
				UEvoHUDWidget& Hud = *FEvoScreen::GetHUD();
				const FEvoCreature& Animal = Sim.GetCreatures()[(Moves * 7919) % Sim.GetCreatures().Num()];
				const FVector There = Player.GetSelection().GetPlanet()->GetCellNormal(Animal.Cell);
				switch (Moves % 6)
				{
				case 0: Camera.StopFollowing(); Camera.JumpTo(-There, 2.f); break;
				case 1: Camera.JumpTo(There, 0.08f); break;
				case 2: Camera.FollowCreature(Animal.Id); break;
				case 3: Player.SetHeatmap(1 + Moves % (Sim.GetHeatmapLayers().Num() - 1)); Camera.Zoom(3.f); break;
				case 4: Player.SetHeatmap(0); Camera.StopFollowing(); if (!Hud.IsObserving()) { Hud.ToggleObservation(); } break;
				default: Hud.GetObserve()->SetHour(float(Moves * 5 % 24)); Hud.GetObserve()->Shoot(); Hud.ToggleObservation(); break;
				}
			});
		}
		TestGreaterThan(TEXT("Regards posés sur la planète"), Moves, 5);
		TestEqual(TEXT("Pas joués"), S.InGame([]() { return FEvoScreen::GetSimulation()->GetStepCount(); }), Replay->End);
		TestEqual(TEXT("État du monde, contre les mêmes pas sans écran"), S.InGame([]() { return FEvoScreen::GetSimulation()->ComputeStateChecksum(); }), Replay->World);
	});

	AfterEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen.Reset(); });
}

#endif
