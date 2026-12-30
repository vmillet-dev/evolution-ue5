// Evolution — the pages tell the truth: what they say is what the simulation holds, and reading them changes nothing.

#include "Tests/EvoScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/TextBlock.h"
#include "Core/EvoSettings.h"
#include "UI/EvoJourneySubsystem.h"
#include "Game/EvoPlayerController.h"
#include "Planet/EvoSelectionComponent.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Narrative/EvoNames.h"
#include "Objectives/EvoObjective.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Research/EvoResearchTree.h"
#include "Simulation/EvoChronicleTypes.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationLab.h"
#include "UI/EvoAnimalPageWidget.h"
#include "UI/EvoBookWidget.h"
#include "UI/EvoChronicleTell.h"
#include "UI/EvoChronicleViewWidget.h"
#include "UI/EvoCollectionViewWidget.h"
#include "UI/EvoComparisonPageWidget.h"
#include "UI/EvoGameTell.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdeasPageWidget.h"
#include "UI/EvoLineagePageWidget.h"
#include "UI/EvoPagesWidget.h"
#include "UI/EvoPlanetViewWidget.h"
#include "UI/EvoResearchTell.h"
#include "UI/EvoResearchViewWidget.h"
#include "UI/EvoSpeciesPageWidget.h"
#include "UI/EvoTimeline.h"
#include "UI/EvoTreeOfLife.h"
#include "UI/Kit/EvoLayout.h"
#include "UI/Kit/EvoRows.h"

BEGIN_DEFINE_SPEC(FEvoScreenPageSpec, "Evolution.Interface.Pages", EvoScreen::Flags)
	TUniquePtr<FEvoScreen> Screen;
	uint32 World = 0;

	/** Works on the game, then gives what is wrong. */
	void Check(TFunctionRef<void(UEvoSimulation&, UEvoHUDWidget&, TArray<FString>&)> Read)
	{
		const TArray<FString> Faults = FEvoScreen::InGame([&Read]()
		{
			TArray<FString> Out;
			Read(*FEvoScreen::GetSimulation(), *FEvoScreen::GetHUD(), Out);
			return Out;
		});
		for (const FString& One : Faults) { AddError(One); }
	}
	static UEvoBookWidget& Book() { return *FEvoScreen::GetHUD()->GetPages()->Make<UEvoBookWidget>(); }
	static int32 CountLines(const TCHAR* Path)
	{
		TArray<FString> Lines;
		FEvoScreen::GetText(Path).ParseIntoArray(Lines, TEXT("\n"), false);
		return Lines.Num();
	}
	/** Nobody but the player changes the world. */
	void ExpectUntouched() { TestEqual(TEXT("Le monde après cette lecture"), FEvoScreen::InGame([]() { return FEvoScreen::GetSimulation()->ComputeStateChecksum(); }), World); }
	void Mark() { World = FEvoScreen::InGame([]() { return FEvoScreen::GetSimulation()->ComputeStateChecksum(); }); }
END_DEFINE_SPEC(FEvoScreenPageSpec)

void FEvoScreenPageSpec::Define()
{
	BeforeEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		Screen = MakeUnique<FEvoScreen>(*this);
		Screen->OpenPlanet(8919, 20.f);
		Mark();
	});

	It(TEXT("La fiche d'un animal dit son nom, son espèce, ses parents et ses petits, et ses chiffres listent chaque gène"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		// The one with the most relatives alive.
		const int32 Id = FEvoScreen::InGame([]()
		{
			const UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			int32 Best = INDEX_NONE, Most = -1;
			for (const FEvoCreature& C : Sim.GetCreatures())
			{
				const FEvoFamily Family = Sim.GetFamily(C.Id);
				const int32 Score = 40 * (Sim.FindCreature(C.ParentId) != nullptr) + 40 * (Sim.FindCreature(C.OtherParentId) != nullptr) + FMath::Min(Family.Children.Num(), 5);
				if (C.bAlive && Score > Most) { Most = Score; Best = C.Id; }
			}
			FEvoScreen::GetHUD()->ShowAnimal(Best);
			return Best;
		});
		if (!Screen->ExpectShown(TEXT("WBP_AnimalPage/NameText"))) { return; }
		Check([Id](UEvoSimulation& Sim, UEvoHUDWidget& Hud, TArray<FString>& Out)
		{
			UEvoAnimalPageWidget& Page = *Hud.GetPages()->Make<UEvoAnimalPageWidget>();
			const FEvoCreature& C = *Sim.FindCreature(Id);
			if (FEvoScreen::GetText(TEXT("WBP_AnimalPage/NameText")) != EvoNames::Of(Id).ToString()) { Out.Add(TEXT("La fiche porte un autre nom")); }
			if (!FEvoScreen::GetText(TEXT("WBP_AnimalPage/KindText")).Contains(Sim.FindSpecies(C.SpeciesId)->Name.ToString())) { Out.Add(TEXT("Son espèce n'est pas nommée")); }
			Page.ShowTab(EEvoAnimalTab::Family);
			const FEvoFamily Family = Sim.GetFamily(Id);
			const FEvoLifeRegistry& Life = Sim.GetLifeRegistry();
			const TArray<int32>& Shown = Page.GetRelatives();
			for (const int32 Parent : { Family.Mother, Family.Father }) { if (Parent != INDEX_NONE && !Shown.Contains(Life.Ids[Parent])) { Out.Add(FString::Printf(TEXT("%s manque à sa famille"), *EvoNames::Of(Life.Ids[Parent]).ToString())); } }
			int32 Young = 0;
			for (const int32 Child : Family.Children) { Young += Shown.Contains(Life.Ids[Child]); }
			if (Young != FMath::Min(Family.Children.Num(), 5)) { Out.Add(FString::Printf(TEXT("%d petits montrés sur %d"), Young, Family.Children.Num())); }
			Page.ShowTab(EEvoAnimalTab::Body);
			Page.SetNumbers(true);
		});
		Screen->ExpectShown(TEXT("WBP_AnimalPage/GeneNames"));
		Check([](UEvoSimulation& Sim, UEvoHUDWidget& Hud, TArray<FString>& Out)
		{
			const int32 All = Sim.GetGenomeConfig()->NumGenes() + Sim.GetGenomeConfig()->NumModules();
			for (const TCHAR* Column : { TEXT("WBP_AnimalPage/GeneNames"), TEXT("WBP_AnimalPage/GeneValues"), TEXT("WBP_AnimalPage/GeneMeans"), TEXT("WBP_AnimalPage/GeneFrom") })
			{
				if (CountLines(Column) != All) { Out.Add(FString::Printf(TEXT("%s a %d lignes pour %d gènes et structures"), Column, CountLines(Column), All)); }
			}
			Hud.GetPages()->Make<UEvoAnimalPageWidget>()->SetNumbers(false);
		});
		ExpectUntouched();
	});

	It(TEXT("Une fiche lue en chiffres le reste d'une planète à l'autre, jusqu'à la fermeture du jeu"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		auto Open = []()
		{
			FEvoScreen::GetHUD()->ShowAnimal(FEvoScreen::GetSimulation()->GetCreatures()[0].Id);
			return FEvoScreen::GetHUD()->GetPages()->Find<UEvoAnimalPageWidget>();
		};
		TestFalse(TEXT("La première fiche s'ouvre en mots"), FEvoScreen::InGame([&Open]() { return Open()->HasNumbers(); }));
		Screen->Click(TEXT("WBP_AnimalPage/NumbersButton"));
		Screen->Expect(TEXT("Un clic montre les chiffres"), []() { return FEvoScreen::GetHUD()->GetPages()->Find<UEvoAnimalPageWidget>()->HasNumbers(); });
		FEvoScreen::InGame([]() { FEvoGameSetup Setup; Setup.Seed = 5; FEvoScreen::GetJourneys()->StartGame(UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous(), Setup); });
		if (!Screen->ExpectPlanet())
		{
			return;
		}
		TestTrue(TEXT("Sur une autre planète, la fiche s'ouvre en chiffres"), FEvoScreen::InGame([&Open]() { return Open()->HasNumbers(); }));
		TestFalse(TEXT("La page d'une espèce, elle, s'ouvre en mots"), FEvoScreen::InGame([]() { FEvoScreen::GetHUD()->ShowSpecies(0); return FEvoScreen::GetHUD()->GetPages()->Find<UEvoSpeciesPageWidget>()->HasNumbers(); }));
		Screen->Quit();
		if (!Screen->OpenPlanet(8919))
		{
			return;
		}
		TestFalse(TEXT("Au lancement suivant, de nouveau en mots"), FEvoScreen::InGame([&Open]() { return Open()->HasNumbers(); }));
	});

	It(TEXT("La page d'une espèce compte ses vivants et raconte toute sa durée, et son nom se change au clavier"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.InGame([]() { FEvoScreen::GetHUD()->ShowSpecies(0); });
		if (!S.ExpectShown(TEXT("WBP_SpeciesPage/NameText"))) { return; }
		Check([](UEvoSimulation& Sim, UEvoHUDWidget& Hud, TArray<FString>& Out)
		{
			int32 Alive = 0;
			for (const FEvoCreature& C : Sim.GetCreatures()) { Alive += C.bAlive && C.SpeciesId == 0; }
			if (FEvoScreen::GetText(TEXT("WBP_SpeciesPage/AliveText")) != FText::AsNumber(Alive).ToString()) { Out.Add(FString::Printf(TEXT("La page dit %s vivants, il y en a %d"), *FEvoScreen::GetText(TEXT("WBP_SpeciesPage/AliveText")), Alive)); }
			for (const TCHAR* Text : { TEXT("WBP_SpeciesPage/OriginText"), TEXT("WBP_SpeciesPage/DeltaText") }) { if (FEvoScreen::GetText(Text).IsEmpty()) { Out.Add(FString(Text) + TEXT(" ne dit rien")); } }
		});
		ExpectUntouched();
		auto Rename = [&S](const TCHAR* Name, const FKey& End)
		{
			S.Click(TEXT("WBP_SpeciesPage/RenameButton"));
			S.ExpectShown(TEXT("WBP_SpeciesPage/NameBox"));
			S.Type(Name);
			S.Press(End);
			S.ExpectHidden(TEXT("WBP_SpeciesPage/NameBox"));
			return S.InGame([]() { return FEvoScreen::GetSimulation()->FindSpecies(0)->Name.ToString(); });
		};
		TestEqual(TEXT("Nom tapé puis validé par Entrée"), Rename(TEXT("Zoubi"), EKeys::Enter), FString(TEXT("Zoubi")));
		TestEqual(TEXT("Nom après une saisie abandonnée par Échap"), Rename(TEXT("Personne"), EKeys::Escape), FString(TEXT("Zoubi")));
	});

	It(TEXT("L'arbre de vie a une branche par espèce de la lignée, avec ses dates"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen::InGame([]() { FEvoScreen::GetHUD()->ShowLineage(0); });
		if (!Screen->ExpectShown(TEXT("WBP_LineagePage/Tree"))) { return; }
		Check([](UEvoSimulation& Sim, UEvoHUDWidget& Hud, TArray<FString>& Out)
		{
			const TArray<FEvoBranch>& Branches = Hud.GetPages()->Make<UEvoLineagePageWidget>()->GetTree()->GetBranches();
			int32 Expected = 0;
			for (const FEvoSpecies& One : Sim.GetAllSpecies())
			{
				if (One.LineageId != Sim.FindSpecies(0)->LineageId) { continue; }
				++Expected;
				const FEvoBranch* B = Branches.FindByPredicate([&One](const FEvoBranch& Other) { return Other.SpeciesId == One.Id; });
				if (!B) { Out.Add(One.Name.ToString() + TEXT(" n'a pas de branche")); continue; }
				if (FMath::Abs(B->Born - One.FoundedTime) > 0.1f || (B->End < 0.f) == One.bExtinct || (One.bExtinct && FMath::Abs(B->End - One.ExtinctTime) > 0.2f)) { Out.Add(One.Name.ToString() + TEXT(" a d'autres dates")); }
			}
			if (Branches.Num() != Expected) { Out.Add(FString::Printf(TEXT("%d branches pour %d espèces"), Branches.Num(), Expected)); }
		});
		ExpectUntouched();
	});

	It(TEXT("La comparaison donne les nombres de la simulation, l'écart le plus grand d'abord, et propose l'expérience quand il n'y a rien à comparer"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		// Twins far apart, then two minutes.
		FEvoScreen::InGame([]()
		{
			UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			const FEvoHexGrid& Grid = Sim.GetGrid();
			int32 Sites[2] = { INDEX_NONE, INDEX_NONE };
			for (int32 K = 0; K < 2; ++K)
			{
				float Best = -1.f;
				for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell)
				{
					if (!Sim.IsCellLayerOpen(Cell, 0) || (K && (Grid.GetCellCenter(Sites[0]) | Grid.GetCellCenter(Cell)) > 0.6f)) { continue; }
					if (Sim.GetBiomass()[Cell] > Best) { Best = Sim.GetBiomass()[Cell]; Sites[K] = Cell; }
				}
			}
			Sim.ReleasePair(0, Sites[0], Sites[1], 10);
			Sim.RunFor(120.f);
			FEvoScreen::GetHUD()->ShowComparison(0);
		});
		Mark();
		if (!Screen->Expect(TEXT("La comparaison est prête"), []() { const auto* Page = FEvoScreen::GetHUD()->GetPages()->Find<UEvoComparisonPageWidget>(); return Page && Page->IsOpen() && Page->IsReady(); })) { return; }
		Check([](UEvoSimulation& Sim, UEvoHUDWidget& Hud, TArray<FString>& Out)
		{
			const FEvoGapReading& R = Hud.GetPages()->Make<UEvoComparisonPageWidget>()->GetReading();
			FEvoPopulationComparison Now;
			Sim.ComparePopulations(0, Now);
			if (Now.A.Count != R.Pair.A.Count || Now.B.Count != R.Pair.B.Count) { Out.Add(FString::Printf(TEXT("La page compte %d et %d animaux, la simulation %d et %d"), R.Pair.A.Count, R.Pair.B.Count, Now.A.Count, Now.B.Count)); }
			const int32 Counts[2] = { Now.A.Count, Now.B.Count };
			if (R.Winner != INDEX_NONE && Counts[R.Winner] <= Counts[1 - R.Winner]) { Out.Add(TEXT("La moins nombreuse est donnée gagnante")); }
			for (int32 I = 0; I < R.Lines.Num(); ++I)
			{
				const FEvoGapLine& L = R.Lines[I];
				const FString Name = L.Id.ToString();
				if (I > 0 && L.Gap > R.Lines[I - 1].Gap) { Out.Add(Name + TEXT(" n'est pas à sa place : son écart est plus grand que celui d'avant")); }
				if (L.Name.IsEmpty() || L.Texts[0].IsEmpty() || L.Texts[1].IsEmpty()) { Out.Add(Name + TEXT(" ne dit rien")); }
				const bool bLess = L.Id == TEXT("Deaths") || L.Id == TEXT("Ill");
				if (L.Side != INDEX_NONE && (L.Values[L.Side] > L.Values[1 - L.Side]) == bLess) { Out.Add(Name + TEXT(" penche du mauvais côté")); }
			}
			if (R.Lines.Num() < 6) { Out.Add(FString::Printf(TEXT("%d lignes seulement"), R.Lines.Num())); }
		});
		ExpectUntouched();
		FEvoScreen::InGame([]() { FEvoScreen::AddSpecies(1, 12); FEvoScreen::GetHUD()->ShowComparison(FEvoScreen::GetSimulation()->GetAllSpecies().Last().Id); });
		Screen->ExpectShown(TEXT("WBP_ComparisonPage/SettleButton"));
	});

	It(TEXT("La chronique raconte chaque moment dans l'ordre, et la collection montre chaque espèce une seule fois"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen::InGame([]() { FEvoScreen::GetHUD()->ShowBook(EEvoBookPage::Chronicle); });
		if (!Screen->Expect(TEXT("La chronique est ouverte"), []() { return Book().IsOpen() && Book().GetPage() == EEvoBookPage::Chronicle && !Book().GetChronicle()->GetMoments().IsEmpty(); })) { return; }
		Check([](UEvoSimulation& Sim, UEvoHUDWidget& Hud, TArray<FString>& Out)
		{
			const TArray<FEvoStoryMoment>& Moments = Book().GetChronicle()->GetMoments();
			for (int32 I = 0; I < Moments.Num(); ++I)
			{
				FEvoStory Story;
				if (I > 0 && Moments[I].Time < Moments[I - 1].Time) { Out.Add(FString::Printf(TEXT("« %s » arrive avant le moment qui le précède"), *Moments[I].Title.ToString())); }
				if (!EvoChronicleTell::Read(&Hud, Sim, Moments[I].Id, Story) || Story.Title.IsEmpty() || Story.Facts.IsEmpty()) { Out.Add(FString::Printf(TEXT("Le moment %d ne raconte rien"), I)); }
			}
		});
		FEvoScreen::InGame([]() { FEvoScreen::GetHUD()->ShowBook(EEvoBookPage::Collection); });
		Screen->Expect(TEXT("La collection est ouverte"), []() { return Book().GetPage() == EEvoBookPage::Collection && !Book().GetCollection()->GetCases().IsEmpty(); });
		Check([](UEvoSimulation& Sim, UEvoHUDWidget&, TArray<FString>& Out)
		{
			UEvoCollectionViewWidget& View = *Book().GetCollection();
			TArray<int32> Seen;
			for (int32 Page = 0; Page < View.GetNumPages(); ++Page)
			{
				View.ShowEntry(Page);
				Book().RefreshNow();
				for (const UEvoCollectionViewWidget::FCase& Case : View.GetCases()) { if (Case.Species != INDEX_NONE) { Seen.Add(Case.Species); } }
			}
			if (Seen.Num() != Sim.GetAllSpecies().Num() || TSet<int32>(Seen).Num() != Seen.Num()) { Out.Add(FString::Printf(TEXT("%d cases, %d différentes, pour %d espèces"), Seen.Num(), TSet<int32>(Seen).Num(), Sim.GetAllSpecies().Num())); }
			int32 Come = 0;
			for (const FEvoFirstSeen& First : View.GetFirsts()) { Come += First.HasCome(); }
			if (Come != Sim.GetChronicle().Firsts.Num()) { Out.Add(FString::Printf(TEXT("%d premières montrées, %d dans la chronique"), Come, Sim.GetChronicle().Firsts.Num())); }
			for (const FEvoHero& Hero : View.GetHeroes())
			{
				for (const FEvoCreature& C : Sim.GetCreatures()) { if (C.bAlive && ((Hero.Kind == EEvoSpecimenKind::Oldest && C.Age > Hero.Value + 0.01f) || (Hero.Kind == EEvoSpecimenKind::Prolific && C.Offspring > Hero.Value))) { Out.Add(FString::Printf(TEXT("%s fait mieux que le héros %s"), *EvoNames::Of(C.Id).ToString(), *Hero.Name.ToString())); break; } }
			}
		});
		ExpectUntouched();
	});

	It(TEXT("Un clic sur une première fois de la collection mène à son moment dans la chronique"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen::InGame([]() { FEvoScreen::GetHUD()->ShowBook(EEvoBookPage::Collection); });
		if (!Screen->Expect(TEXT("La collection montre une première fois déjà venue"), []() { return Book().GetPage() == EEvoBookPage::Collection && Book().GetCollection()->GetFirsts().ContainsByPredicate([](const FEvoFirstSeen& One) { return One.HasCome(); }); }))
		{
			return;
		}
		// Where it stands among the rows of the panel it shares with the heroes, and what it tells.
		const FIntPoint First = FEvoScreen::InGame([]()
		{
			const UEvoCollectionViewWidget& View = *Book().GetCollection();
			const int32 Wanted = View.GetFirsts().IndexOfByPredicate([](const FEvoFirstSeen& One) { return One.HasCome(); });
			TArray<TObjectPtr<UUserWidget>> Rows;
			EvoRows::Find(View.WidgetTree->FindWidget(TEXT("SidePart")), Rows);
			for (int32 Row = 0, Seen = 0; Row < Rows.Num(); ++Row)
			{
				if (Rows[Row]->IsA<UEvoFirstRow>() && Seen++ == Wanted)
				{
					return FIntPoint(Row, View.GetFirsts()[Wanted].EventId);
				}
			}
			return FIntPoint(INDEX_NONE);
		});
		if (!Screen->Click(*FString::Printf(TEXT("WBP_CollectionView/SidePart[%d]/Button"), First.X)))
		{
			return;
		}
		Screen->Expect(TEXT("La chronique s'ouvre sur ce moment"), [First]() { return Book().GetPage() == EEvoBookPage::Chronicle && Book().GetChronicle()->GetEntry() == First.Y; });
		ExpectUntouched();
	});

	It(TEXT("La page de la planète la nomme, la compte et liste les buts du niveau dans l'ordre"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen::InGame([]() { FEvoScreen::GetHUD()->ShowBook(EEvoBookPage::Planet); });
		if (!Screen->ExpectShown(TEXT("WBP_PlanetView/NameText"))) { return; }
		Screen->Wait(0.3);
		Check([](UEvoSimulation& Sim, UEvoHUDWidget&, TArray<FString>& Out)
		{
			const FString Name = FEvoScreen::GetText(TEXT("WBP_PlanetView/NameText")), Wanted = EvoNames::OfPlanet(Sim.GetSeed(), Sim.GetSetup().World, Sim.GetSetup().GetPrint()).ToString();
			if (Name != Wanted) { Out.Add(FString::Printf(TEXT("Elle s'appelle « %s », pas « %s »"), *Name, *Wanted)); }
			if (!FEvoScreen::Says(TEXT("WBP_PlanetView/CountPart"), FText::AsNumber(Sim.GetTotalPopulation()).ToString())) { Out.Add(FString::Printf(TEXT("Ses %d habitants ne sont pas dits"), Sim.GetTotalPopulation())); }
			int32 Asked = 0;
			for (const FEvoGoalLine& Goal : Book().GetPlanetView()->GetGoals())
			{
				if (Goal.State == EEvoGoalState::Bonus) { continue; }
				if (!Sim.GetLevel()->Objectives.IsValidIndex(Asked) || !Goal.Title.EqualTo(Sim.GetLevel()->Objectives[Asked]->Description)) { Out.Add(FString::Printf(TEXT("Le but « %s » n'est pas à sa place"), *Goal.Title.ToString())); }
				++Asked;
			}
			if (Asked != Sim.GetLevel()->Objectives.Num()) { Out.Add(FString::Printf(TEXT("%d buts sur %d"), Asked, Sim.GetLevel()->Objectives.Num())); }
		});
		ExpectUntouched();
	});

	It(TEXT("Dans l'arbre de recherche, un clic montre une piste et un second l'ouvre"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		const int32 Node = FEvoScreen::InGame([]()
		{
			UEvoSimulation& Sim = *FEvoScreen::GetSimulation();
			FEvoSimulationLab(Sim).GrantChoices(1);
			FEvoScreen::GetHUD()->ShowBook(EEvoBookPage::Research);
			return Sim.GetResearchTree()->Nodes.IndexOfByPredicate([&Sim](const FEvoResearchNode& One) { return Sim.CanChooseNode(One.Id); });
		});
		Screen->Click(*FString::Printf(TEXT("WBP_ResearchView/NodeCanvas[%d]/Press"), Node));
		if (!Screen->Expect(TEXT("Sa carte s'ouvre"), [Node]() { return Book().GetResearch()->GetEntry() == Node && FEvoScreen::IsShown(TEXT("WBP_ResearchView/ChooseButton")); })) { return; }
		Screen->Click(TEXT("WBP_ResearchView/ChooseButton"));
		Screen->Expect(TEXT("La piste est ouverte"), [Node]() { const UEvoSimulation& Sim = *FEvoScreen::GetSimulation(); return Sim.GetResearch().Nodes.Contains(Sim.GetResearchTree()->Nodes[Node].Id); });
	});

	It(TEXT("Quand un choix attend, trois idées se proposent, la plus attendue au milieu ; en ouvrir une dit ce qu'elle change"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		static auto Ideas = []() -> UEvoIdeasPageWidget& { return *FEvoScreen::GetHUD()->GetPages()->Make<UEvoIdeasPageWidget>(); };
		S.InGame([]() { FEvoSimulationLab(*FEvoScreen::GetSimulation()).GrantChoices(1); });
		Mark();
		S.Click(TEXT("WBP_HUD/ResearchButton"));
		if (!S.ExpectShown(TEXT("WBP_IdeasPage/TitleText")) || !S.Expect(TEXT("Leurs images sont prises"), []() { return !Ideas().IsTaking(); }, 20.)) { return; }
		Check([](UEvoSimulation& Sim, UEvoHUDWidget& Hud, TArray<FString>& Out)
		{
			FEvoReasonReader Reader;
			const TArray<int32> Best = EvoResearchTell::GetIdeas(Sim, Reader, 3);
			const TArray<int32>& Shown = Ideas().GetIdeas();
			if (Best.IsEmpty() || !Shown.IsValidIndex(1) || Shown[1] != Best[0]) { Out.Add(TEXT("La plus attendue n'est pas au milieu")); }
			for (int32 I = 0; I < Shown.Num(); ++I)
			{
				if (Shown[I] == INDEX_NONE) { continue; }
				const FEvoResearchNode& Node = Sim.GetResearchTree()->Nodes[Shown[I]];
				const FString Card = FString::Printf(TEXT("WBP_IdeasPage/CardPart[%d]"), I), Name = FEvoScreen::GetText(*(Card + TEXT("/NameText")));
				if (Name != Node.DisplayName.ToString()) { Out.Add(FString::Printf(TEXT("La carte de %s s'appelle « %s »"), *Node.Id.ToString(), *Name)); }
				if (FEvoScreen::GetText(*(Card + TEXT("/WhyText"))).IsEmpty() || FEvoScreen::GetText(*(Card + TEXT("/PriceText"))).IsEmpty()) { Out.Add(Name + TEXT(" : ni raison ni prix")); }
			}
		});
		ExpectUntouched();
		const int32 Node = S.InGame([]() { return Ideas().GetIdeas()[1]; });
		S.Click(TEXT("WBP_IdeasPage/CardPart[1]/OpenButton"));
		if (!S.ExpectShown(TEXT("WBP_OpenedPage/TitleText"))) { return; }
		Check([Node](UEvoSimulation& Sim, UEvoHUDWidget&, TArray<FString>& Out)
		{
			const FEvoResearchNode& One = Sim.GetResearchTree()->Nodes[Node];
			if (!Sim.GetResearch().Nodes.Contains(One.Id)) { Out.Add(One.Id.ToString() + TEXT(" n'est pas ouverte")); }
			if (FEvoScreen::GetText(TEXT("WBP_OpenedPage/TitleText")) != One.Opened.ToString() || FEvoScreen::GetText(TEXT("WBP_OpenedPage/StoryText")).IsEmpty()) { Out.Add(TEXT("La page ne dit pas ce qu'elle change")); }
		});
	});

	It(TEXT("La page de la planète la montre entière, puis la caméra revient où elle était"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		static auto Camera = []() { return FEvoScreen::GetPlayer()->GetSelection().GetCamera()->GetPlace(); };
		S.InGame([]() { FEvoScreen::LookAt(FEvoScreen::GetSimulation()->GetCreatures()[0].Cell, 0.3f); });
		S.Wait(0.5);
		const AEvoOrbitCameraPawn::FPlace Before = S.InGame([]() { return Camera(); });
		S.InGame([]() { FEvoScreen::GetHUD()->ShowBook(EEvoBookPage::Planet); });
		S.Expect(TEXT("La planète est vue entière"), []() { return FMath::Abs(Camera().Altitude - Book().GetPlanetView()->WholeAltitude) < 0.1f; });
		S.Press(EKeys::Escape);
		S.Expect(TEXT("La caméra est revenue"), [Before]()
		{
			const AEvoOrbitCameraPawn::FPlace Now = Camera();
			return !Book().IsOpen() && FMath::Abs(Now.TargetAltitude - Before.TargetAltitude) < 0.02f * Before.TargetAltitude && (Now.Orientation.GetAxisX() | Before.Orientation.GetAxisX()) > FMath::Cos(FMath::DegreesToRadians(3.));
		});
	});

	It(TEXT("Un clic sur un moment de la frise le raconte, un clic sur une branche de l'arbre ouvre son espèce"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		struct FPlace { int32 Id = INDEX_NONE; FVector2D Share = FVector2D::ZeroVector; };
		S.InGame([]() { FEvoScreen::GetHUD()->ShowBook(EEvoBookPage::Chronicle); });
		S.ExpectShown(TEXT("WBP_ChronicleView/Line"));
		S.Wait(0.5);
		const FPlace Moment = S.InGame([]()
		{
			// Any moment but the one already told.
			const UEvoTimeline& Line = *CastChecked<UEvoTimeline>(FEvoScreen::Find(TEXT("WBP_ChronicleView/Line")));
			FPlace Out;
			for (int32 I = 0; I < Line.GetMoments().Num() && Out.Id == INDEX_NONE; ++I)
			{
				FVector2D Centre;
				float Size;
				if (Line.GetMoments()[I].Id != Line.GetChosen() && Line.GetDisc(I, Centre, Size)) { Out.Id = Line.GetMoments()[I].Id; Out.Share = Centre / FVector2D(Line.GetCachedGeometry().GetLocalSize()); }
			}
			return Out;
		});
		if (TestNotEqual(TEXT("Rang d'un moment de la frise"), Moment.Id, int32(INDEX_NONE)))
		{
			S.ClickIn(TEXT("WBP_ChronicleView/Line"), Moment.Share);
			S.Expect(TEXT("La chronique raconte le moment cliqué"), [&Moment]() { return Book().GetChronicle()->GetStory().Id == Moment.Id; });
		}

		S.InGame([]() { FEvoScreen::GetHUD()->ShowLineage(0); });
		S.ExpectShown(TEXT("WBP_LineagePage/Tree"));
		S.Wait(0.5);
		const FPlace Branch = S.InGame([]()
		{
			const UEvoTreeOfLife& Tree = *CastChecked<UEvoTreeOfLife>(FEvoScreen::Find(TEXT("WBP_LineagePage/Tree")));
			const FEvoTreeLayout& Layout = Tree.GetLayout();
			const FEvoBranch& Root = Tree.GetBranches()[Layout.Order[0]];
			const float X = FMath::Lerp(Layout.ToX(Root.Born), Layout.ToX(Root.End < 0.f ? Layout.Now : Root.End), 0.5f);
			return FPlace{ Root.SpeciesId, FVector2D(X, Layout.GetY(Layout.Order[0], X)) / FVector2D(Tree.GetCachedGeometry().GetLocalSize()) };
		});
		S.ClickIn(TEXT("WBP_LineagePage/Tree"), Branch.Share);
		S.Expect(TEXT("La page de l'espèce cliquée s'ouvre"), [&Branch]() { const auto* Page = FEvoScreen::GetHUD()->GetPages()->Find<UEvoSpeciesPageWidget>(); return Page && Page->IsOpen() && Page->GetSpecies() == Branch.Id; });
	});

	It(TEXT("D'une page à l'autre, le retour refait le chemin à l'envers jusqu'à la planète"), EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]()
	{
		FEvoScreen& S = *Screen;
		S.InGame([]() { FEvoScreen::GetHUD()->ShowAnimal(FEvoScreen::GetSimulation()->GetCreatures()[0].Id); });
		S.Click(TEXT("WBP_AnimalPage/SpeciesButton"));
		S.ExpectShown(TEXT("WBP_SpeciesPage"));
		S.Click(TEXT("WBP_SpeciesPage/LineageButton"));
		S.ExpectShown(TEXT("WBP_LineagePage"));
		S.Press(EKeys::Escape);
		S.ExpectShown(TEXT("WBP_SpeciesPage"));
		S.Press(EKeys::Escape);
		S.ExpectShown(TEXT("WBP_AnimalPage"));
		S.Press(EKeys::Escape);
		S.Expect(TEXT("Il ne reste que la planète"), []() { return !FEvoScreen::GetHUD()->IsPageOpen(); });
	});

	AfterEach(EAsyncExecution::ThreadPool, EvoScreen::Limit, [this]() { Screen.Reset(); });
}

#endif
