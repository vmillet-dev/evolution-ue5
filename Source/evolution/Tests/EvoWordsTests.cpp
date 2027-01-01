// Evolution — what the interface says and arranges, before any screen: names, announcements, seasons, the maps, the places, the tree of life, who does better.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Genetics/EvoInnovationDefinition.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Narrative/EvoNames.h"
#include "Planet/EvoLensSet.h"
#include "Research/EvoResearchTree.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationLab.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoCompareTell.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoPlaceReading.h"
#include "UI/EvoResearchTell.h"
#include "UI/EvoSpeciesStripWidget.h"
#include "UI/EvoTreeOfLife.h"
#include "UI/EvoUIStyle.h"
#include "UI/EvoYearCardWidget.h"

BEGIN_DEFINE_SPEC(FEvoWordsSpec, "Evolution.Rapide.Mots", EvoTest::Quick)
	static FEvoSpeciesReading Living(int32 Id, int32 Count, bool bDanger = false)
	{
		FEvoSpeciesReading Out;
		Out.SpeciesId = Id;
		Out.Count = Count;
		Out.bDanger = bDanger;
		return Out;
	}
END_DEFINE_SPEC(FEvoWordsSpec)

void FEvoWordsSpec::Define()
{
	It(TEXT("Vingt mille animaux ont un nom court, toujours le même, et deux voisins ne sonnent pas pareil"), [this]()
	{
		TSet<FString> Names;
		int32 Wrong = 0, Alike = 0;
		FString Before;
		for (int32 Id = 0; Id < 20000; ++Id)
		{
			const FString Name = EvoNames::Of(Id).ToString();
			Wrong += Name.Len() < 3 || Name.Len() > 9 || Name != EvoNames::Of(Id).ToString();
			Alike += Name.Left(3) == Before;
			Before = Name.Left(3);
			Names.Add(Name);
		}
		TestEqual(TEXT("Noms trop courts, trop longs ou changeants"), Wrong, 0);
		TestGreaterThan(TEXT("Noms différents"), Names.Num(), 8000);
		TestLessThan(TEXT("Voisins qui commencent pareil"), Alike, 200);
	});

	It(TEXT("Vingt mille planètes ont un nom court, toujours le même, qui n'est pas un mot courant"), [this]()
	{
		static const TSet<FString> Common = { TEXT("urine"), TEXT("marine"), TEXT("sardine"), TEXT("aurore"), TEXT("argile"), TEXT("isère"), TEXT("elelle"), TEXT("omgaine") };
		TSet<FString> Names;
		for (int32 Seed = 1; Seed <= 20000; ++Seed)
		{
			const FString Name = EvoNames::OfPlanet(Seed).ToString();
			if (Name.Len() < 5 || Name.Len() > 10 || Common.Contains(Name.ToLower()) || Name != EvoNames::OfPlanet(Seed).ToString()) { AddError(FString::Printf(TEXT("La planète %d s'appelle %s"), Seed, *Name)); return; }
			Names.Add(Name);
		}
		TestGreaterThan(TEXT("Noms différents"), Names.Num(), 2500);
	});

	It(TEXT("Entre deux populations, un gagnant n'est nommé que si l'écart et le temps le prouvent"), [this]()
	{
		struct FCase { int32 A, B, Events; float Seconds; int32 Winner; float Times; };
		for (const FCase& C : { FCase{ 2, 9, 22, 120.f, 1, 4.5f }, { 0, 18, 42, 120.f, 1, 0.f }, { 14, 23, 60, 120.f, 1, 23.f / 14.f }, { 7, 0, 20, 65.f, 0, 0.f }, { 40, 4, 90, 300.f, 0, 10.f },
			{ 10, 10, 0, 6.f, INDEX_NONE, 1.f }, { 12, 14, 40, 200.f, INDEX_NONE, 14.f / 12.f }, { 0, 0, 40, 200.f, INDEX_NONE, 1.f }, { 3, 5, 40, 200.f, INDEX_NONE, 5.f / 3.f }, { 30, 9, 5, 200.f, INDEX_NONE, 30.f / 9.f } })
		{
			float Times = -1.f;
			const FString Case = FString::Printf(TEXT("%d contre %d après %d naissances et morts en %.0f s"), C.A, C.B, C.Events, C.Seconds);
			TestEqual(Case + TEXT(" : gagnant"), EvoCompareTell::Judge(C.A, C.B, C.Events, C.Seconds, Times), C.Winner);
			TestNearlyEqual(Case + TEXT(" : combien de fois plus"), Times, C.Times, 0.01f);
		}
	});

	It(TEXT("Deux cents arbres de vie tirés au hasard : chaque espèce a sa branche, aucune n'en croise une autre"), [this]()
	{
		FRandomStream Draw(20261223);
		for (int32 Case = 0; Case < 200; ++Case)
		{
			const int32 Num = 1 + Draw.RandHelper(60);
			TArray<FEvoBranch> All;
			for (int32 I = 0; I < Num; ++I)
			{
				// A daughter is born of someone who lives then, and at most eighteen live together.
				const float Born = I == 0 ? 0.f : 3000.f * I / Num + Draw.FRandRange(0.f, 20.f);
				TArray<int32> Alive;
				for (int32 K = 0; K < All.Num(); ++K) { if (All[K].End < 0.f || All[K].End > Born) { Alive.Add(K); } }
				if (I > 0 && (Alive.IsEmpty() || Alive.Num() >= 18)) { continue; }
				FEvoBranch& One = All.AddDefaulted_GetRef();
				One.SpeciesId = I;
				One.Parent = I == 0 ? INDEX_NONE : Alive[Draw.RandHelper(Alive.Num())];
				One.Born = Born;
				One.End = Draw.FRand() < 0.45f ? Born + Draw.FRandRange(30.f, 1500.f) : -1.f;
				if (One.End > 3100.f) { One.End = -1.f; }
			}
			FEvoTreeLayout Layout;
			Layout.From = 0.f;
			Layout.Now = 3200.f;
			Layout.Build(All);
			int32 Crossings = 0, Outside = 0;
			for (float X = Layout.X0; X <= Layout.GetRight(); X += 7.f)
			{
				const float Time = Layout.ToTime(X);
				float Last = -1.e6f;
				for (const int32 I : Layout.Order)
				{
					if (All[I].Born > Time || (All[I].End >= 0.f && All[I].End < Time)) { continue; }
					const float Y = Layout.GetY(I, X);
					Crossings += Y < Last - 0.01f;
					Outside += Y < Layout.Top - 0.5f || Y > Layout.Top + Layout.Height + 0.5f;
					Last = Y;
				}
			}
			if (Layout.Order.Num() != All.Num() || Crossings || Outside) { AddError(FString::Printf(TEXT("Arbre %d : %d branches sur %d, %d croisements, %d points hors du cadre"), Case, Layout.Order.Num(), All.Num(), Crossings, Outside)); }
		}
	});

	It(TEXT("La ligne des espèces ne bouge pas pour quelques animaux, et fait passer celles en danger devant de plus nombreuses"), [this]()
	{
		struct FCase { const TCHAR* Name; TArray<FEvoSpeciesReading> Living; TArray<int32> Before, Wanted; };
		const FCase All[] = {
			{ TEXT("Par nombre"), { Living(1, 90), Living(2, 50), Living(0, 20) }, {}, { 1, 2, 0 } },
			{ TEXT("Quelques-uns de plus ne changent rien"), { Living(1, 104), Living(0, 100) }, { 0, 1 }, { 0, 1 } },
			{ TEXT("Nettement plus change l'ordre"), { Living(1, 130), Living(0, 100) }, { 0, 1 }, { 1, 0 } },
			{ TEXT("Une espèce en danger entre"), { Living(0, 90), Living(1, 80), Living(2, 70), Living(3, 60), Living(4, 50), Living(5, 7, true) }, {}, { 0, 1, 2, 3, 5 } },
			{ TEXT("Trois places restent aux plus nombreuses"), { Living(0, 90), Living(1, 80), Living(2, 70), Living(3, 6, true), Living(4, 5, true), Living(5, 4, true), Living(6, 3, true) }, {}, { 0, 1, 2, 3, 4 } },
			{ TEXT("Une nouvelle prend sa place"), { Living(0, 90), Living(2, 60), Living(1, 40) }, { 0, 1 }, { 0, 2, 1 } } };
		auto Write = [](const TArray<int32>& Ids) { return FString::JoinBy(Ids, TEXT(" "), [](int32 Id) { return FString::FromInt(Id); }); };
		for (const FCase& C : All) { TestEqual(C.Name, Write(UEvoSpeciesStripWidget::Arrange(C.Living, C.Before, 5)), Write(C.Wanted)); }
	});
}

BEGIN_DEFINE_SPEC(FEvoNewsSpec, "Evolution.Gameplay.Annonces", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	/** An event as the simulation writes them, about its most numerous species. */
	FEvoEvent MakeEvent(EEvoEventType Type) const
	{
		FEvoEvent Out;
		Out.Type = Type;
		Out.Id = Sim().GetEvents().Last().Id;
		Out.Importance = EEvoEventImportance::Notable;
		Out.Time = Sim().GetSimTime();
		const FEvoCreature& Animal = Sim().GetCreatures()[0];
		Out.Species = { { Animal.SpeciesId, EEvoEventRole::Subject, 14 }, { Animal.SpeciesId, EEvoEventRole::Parent, 0 } };
		Out.Context.Cell = Animal.Cell;
		Out.Context.Generation = 34;
		Out.Cause.Kind = EEvoEventCauseKind::Pressure;
		Out.Cause.Pressure = EEvoSelectionPressure::Food;
		Out.Cause.Value = 15.f;
		FEvoEventConsequence& Result = Out.Consequence;
		Result.Count = 14;
		Result.Before = 72.f;
		Result.After = 24.f;
		Result.Duration = 180.f;
		switch (Type)
		{
		case EEvoEventType::Innovation: Result.Trait = Sim().GetConfig()->Gliding ? Sim().GetConfig()->Gliding->Id : NAME_None; break;
		case EEvoEventType::NewTrait: case EEvoEventType::TraitSpread: Result.Trait = TEXT("Horns"); Result.Before = 0.f; Result.After = Type == EEvoEventType::NewTrait ? 1.f : 0.12f; break;
		case EEvoEventType::BodyMilestone: Result.Trait = TEXT("Upright"); Result.Count = 0; Out.Cause.Value = Animal.Id; break;
		case EEvoEventType::Adaptation: Result.Trait = Sim().GetGenomeConfig()->Genes[0].Id; Result.Before = 0.25f; Result.After = 0.62f; break;
		case EEvoEventType::NewFood: Result.Trait = Sim().GetFood(Sim().GetNumFoods() - 1)->Id; Result.After = 0.12f; break;
		case EEvoEventType::ClimateShift: Out.Species.Reset(); Out.Context.Cell = INDEX_NONE; Result.Before = 0.f; Result.After = -3.f; break;
		case EEvoEventType::Outbreak: case EEvoEventType::PressureShift: Out.Context.Cell = INDEX_NONE; break;
		case EEvoEventType::DivinePower: case EEvoEventType::ResearchMilestone: case EEvoEventType::ResearchNode: Out.Cause.SourceName = FText::AsCultureInvariant(TEXT("Meteor")); break;
		case EEvoEventType::HistoricFirst: Out.Cause.Source = TEXT("Desert"); break;
		case EEvoEventType::Era: Out.Cause.Source = Sim().GetChronicleDefinition()->Eras.Last().Id; Result.After = 0.3f; break;
		case EEvoEventType::Migration: Result.Before = Sim().GetGrid().GetNeighbors(Animal.Cell)[0]; Result.After = Animal.Cell; break;
		default: break;
		}
		return Out;
	}
	void ExpectWords(const FEvoEvent& Event, const FEvoNews& News)
	{
		const FString Kind = StaticEnum<EEvoEventType>()->GetNameStringByValue(static_cast<int64>(Event.Type)), Title = News.Title.ToString(), Line = News.Line.ToString(), All = Title + TEXT(" ") + Line;
		TestTrue(FString::Printf(TEXT("%s : un titre court, une ligne courte (« %s »)"), *Kind, *All), !Title.IsEmpty() && Title.Len() <= 62 && Line.Len() <= 110);
		TestFalse(FString::Printf(TEXT("%s : un trou ou un nom interne dans « %s »"), *Kind, *All), All.Contains(TEXT("{")) || All.Contains(TEXT("?")) || All.Contains(TEXT("None")));
		TestTrue(FString::Printf(TEXT("%s : un animal ou un pictogramme"), *Kind), News.SpeciesId != INDEX_NONE || UEvoUIStyle::Get().FindSign(News.Sign));
		TestTrue(FString::Printf(TEXT("%s : une grande annonce dit de quoi il s'agit"), *Kind), News.Size != EEvoNewsSize::Large || !News.Kicker.IsEmpty());
	}
END_DEFINE_SPEC(FEvoNewsSpec)

void FEvoNewsSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start(EvoTest::Sandbox, 8919);
		Sim().RunFor(900.f);
	});

	It(TEXT("Chaque sorte d'événement a ses mots et son image, et l'histoire de cette planète aussi"), [this]()
	{
		int32 Silent = 0, Told = 0;
		for (int32 Type = 0; Type <= static_cast<int32>(EEvoEventType::BodyMilestone); ++Type)
		{
			FEvoNews News;
			const FEvoEvent Event = MakeEvent(static_cast<EEvoEventType>(Type));
			if (UEvoNewsSubsystem::Write(Sim(), Event, News)) { ExpectWords(Event, News); } else { ++Silent; }
		}
		// A gesture of the player is told by the chronicle.
		TestEqual(TEXT("Sortes d'événements jamais annoncées"), Silent, 1);
		for (const FEvoEvent& Event : Sim().GetEvents()) { FEvoNews News; if (UEvoNewsSubsystem::Write(Sim(), Event, News)) { ++Told; ExpectWords(Event, News); } }
		TestGreaterThan(TEXT("Événements de la planète annoncés"), Told, 0);
	});

	It(TEXT("Une capacité observée pour la première fois dit d'où elle vient, un trait ou la forme du corps"), [this]()
	{
		for (const FEvoAdaptationRule& Rule : Sim().GetConfig()->Adaptations)
		{
			FEvoEvent Event = MakeEvent(EEvoEventType::Innovation);
			Event.Consequence.Trait = StaticEnum<EEvoAdaptation>()->GetNameByValue(static_cast<int64>(Rule.Ability));
			Event.Cause.Source = Rule.Module;
			Event.Cause.Value = Rule.Module.IsNone() ? 0.f : Rule.Level;
			const FString Sentence = UEvoJournalSubsystem::DescribeSimulationEvent(Sim(), Event).ToString();
			TestFalse(FString::Printf(TEXT("Un trou, ou un nom interne, dans « %s »"), *Sentence), Sentence.Contains(TEXT("{")) || Sentence.Contains(TEXT("None")));
		}
	});

	It(TEXT("Un titre par sorte d'événement, et une dernière extinction ne se lit pas comme les autres"), [this]()
	{
		auto GetTitle = [this](EEvoEventType Type) { FEvoEvent E; E.Type = Type; E.Importance = EEvoEventImportance::Major; return UEvoJournalSubsystem::GetEventTitle(Sim(), E).ToString(); };
		TSet<FString> Titles = { FString(), GetTitle(EEvoEventType::PopulationCrash) };
		for (const EEvoEventType Type : { EEvoEventType::Speciation, EEvoEventType::Extinction, EEvoEventType::ClimateShift, EEvoEventType::Outbreak, EEvoEventType::Migration, EEvoEventType::Colonization, EEvoEventType::PressureShift,
			EEvoEventType::NewFood, EEvoEventType::PopulationBoom, EEvoEventType::ResearchMilestone, EEvoEventType::ResearchNode, EEvoEventType::Era })
		{
			bool bKnown = false;
			Titles.Add(GetTitle(Type), &bKnown);
			TestFalse(FString::Printf(TEXT("%s porte le titre d'un autre : « %s »"), *UEnum::GetValueAsString(Type), *GetTitle(Type)), bKnown);
		}
		const FString One = GetTitle(EEvoEventType::Extinction);
		TArray<int32> All;
		for (const FEvoCreature& C : Sim().GetCreatures()) { All.Add(C.Id); }
		for (const int32 Id : All) { FEvoSimulationLab(Sim()).Kill(Id); }
		Sim().RunFor(2.f);
		TestEqual(TEXT("Animaux vivants"), Sim().GetTotalPopulation(), 0);
		TestNotEqual(TEXT("Titre de la dernière extinction"), GetTitle(EEvoEventType::Extinction), One);
	});

	It(TEXT("Quand tout arrive à la fois, on n'annonce que ce qui se lit, jamais deux fois le même sujet"), [this]()
	{
		UEvoNewsSubsystem& News = *UEvoNewsSubsystem::Get(Game->GetWorld());
		News.Clear();
		for (int32 Round = 0; Round < 5; ++Round) { for (int32 Type = 0; Type <= static_cast<int32>(EEvoEventType::BodyMilestone); ++Type) { News.TellEvent(MakeEvent(static_cast<EEvoEventType>(Type))); } }
		News.Advance(0.1f, false, true);
		const FEvoNewsTiming& Limits = UEvoUIStyle::Get().News;
		TestTrue(TEXT("Quelque chose est annoncé"), !News.GetThread().IsEmpty());
		TestLessEqual(TEXT("Cartes à l'écran"), News.GetThread().Num(), Limits.MaxCards);
		TestLessEqual(TEXT("Annonces en attente"), News.GetNumWaiting(), Limits.MaxWaiting + 2 * Limits.MaxCards);
		TSet<int64> Topics;
		for (const FEvoNews& One : News.GetThread()) { bool bTwice = false; Topics.Add(One.Topic, &bTwice); TestFalse(FString::Printf(TEXT("« %s » est dit deux fois"), *One.Title.ToString()), bTwice); }
	});

	It(TEXT("Une année a douze moments dans l'ordre, l'autre hémisphère une demi-année de décalage, et changer sa durée ne la fait pas sauter"), [this]()
	{
		const TArray<float>& Sides = Sim().GetWorldFields().SeasonLatitude;
		const int32 North = Sides.IndexOfByKey(FMath::Max(Sides)), South = Sides.IndexOfByKey(FMath::Min(Sides));
		const int32 Year = Sim().GetYear();
		const FString Before = Sim().DescribeSeason(North).ToString();
		Sim().SetSky(20.f, 0.f, 60.f);
		TestTrue(TEXT("Une nouvelle durée garde l'année et la saison"), Sim().GetYear() == Year && Sim().DescribeSeason(North).ToString() == Before);
		TArray<FString> Names;
		for (int32 I = 0; I < 24; ++I)
		{
			Sim().RunFor(5.f);
			Names.Add(Sim().DescribeSeason(North).ToString());
			if (I >= 6) { TestEqual(TEXT("Le sud, une demi-année après le nord"), Sim().DescribeSeason(South).ToString(), Names[I - 6]); }
			if (I >= 12) { TestEqual(TEXT("Le même moment, un an plus tard"), Names[I], Names[I - 12]); }
		}
		TestEqual(TEXT("Moments différents dans une année"), TSet<FString>(Names).Num(), 12);
		TestEqual(TEXT("Année, deux ans plus tard"), Sim().GetYear(), Year + 2);
		Sim().SetSky(0.f, 0.f, 0.f);
		TestTrue(TEXT("Une planète qui ne penche pas n'a pas de saison"), Sim().DescribeSeason(North).IsEmpty());
	});

	It(TEXT("Le premier porteur d'un trait que le joueur guettait est annoncé en grand, et c'est bien lui"), [this]()
	{
		FEvoSimulationLab(Sim()).GrantChoices(1);
		const FEvoResearchNode* Node = Sim().GetResearchTree()->Nodes.FindByPredicate([this](const FEvoResearchNode& One) { return Sim().CanChooseNode(One.Id) && !One.Genes.IsEmpty(); });
		if (!TestNotNull(TEXT("Une piste qui ouvre un gène"), Node) || !TestTrue(TEXT("Elle s'ouvre"), Sim().ChooseNode(Node->Id))) { return; }
		const FName Trait = EvoResearchTell::GetTraits(*Node)[0];
		UEvoNewsSubsystem& News = *UEvoNewsSubsystem::Get(Game->GetWorld());
		News.Clear();
		News.Watch(Trait);
		const auto GetSpread = [this, Trait]() { return Sim().GetResearch().Traits.FindByPredicate([Trait](const FEvoTraitSpread& One) { return One.Trait == Trait; }); };
		for (int32 I = 0; I < 180 && (!GetSpread() || GetSpread()->AppearedTime < 0.f); ++I) { Sim().RunFor(10.f); }
		if (!TestTrue(FString::Printf(TEXT("%s apparaît en moins de trente minutes"), *Trait.ToString()), GetSpread() && GetSpread()->AppearedTime >= 0.f)) { return; }
		const FString Asked = NSLOCTEXT("EvoNews", "YouAsked", "You asked to be told").ToString();
		bool bTold = false;
		for (int32 I = 0; I < 14 && !bTold; ++I)
		{
			News.Advance(I == 0 ? 0.1f : 10.f, false, false);
			bTold = News.GetLarge() && News.GetLarge()->Kicker.ToString() == Asked;
			if (!bTold) { News.DismissLarge(); }
		}
		if (!TestTrue(TEXT("Une grande annonce le dit au joueur qui l'a demandé"), bTold)) { return; }
		TestFalse(TEXT("Elle serait dite deux fois"), News.IsWatched(Trait));
		const FEvoCreature* First = Sim().FindCreature(GetSpread()->FirstCreature);
		if (First && First->bAlive) { TestEqual(TEXT("Animal montré"), News.GetLarge()->CreatureId, First->Id); }
	});

	It(TEXT("Toute la planète se lit case par case, sous chaque carte, et les animaux vivent là où leur espèce pourrait vivre"), [this]()
	{
		const uint32 World = Sim().ComputeStateChecksum();
		const TArray<FEvoHeatmapLayer> Maps = Sim().GetHeatmapLayers();
		TSet<FString> Titles;
		int32 Silent = 0;
		for (int32 Cell = 0; Cell < Sim().GetNumCells(); Cell += 3)
		{
			const FEvoPlaceReading Place = EvoPlace::Read(Sim(), Cell, &Maps[Cell % Maps.Num()]);
			Titles.Add(Place.Title.ToString());
			Silent += Place.Title.IsEmpty() || Place.Where.IsEmpty() || Place.Gauges.Num() != 3 || Place.Gauges.ContainsByPredicate([](const FEvoPlaceReading::FGauge& One) { return One.Value.IsEmpty() || One.Word.IsEmpty(); });
		}
		TestEqual(TEXT("Lieux auxquels il manque une phrase ou une mesure"), Silent, 0);
		TestGreaterEqual(TEXT("Phrases différentes sur la planète"), Titles.Num(), 6);
		// The card names the species that could live there: most animals are where one of their own could.
		TMap<int32, const FEvoCreature*> Models;
		int32 Possible = 0;
		for (const FEvoCreature& C : Sim().GetCreatures()) { Possible += Sim().CouldLive(*Models.FindOrAdd(C.SpeciesId, &C), C.Cell); }
		TestGreaterThan(TEXT("Animaux vivants"), Sim().GetCreatures().Num(), 20);
		TestGreaterEqual(TEXT("Animaux là où un des leurs pourrait vivre, contre la moitié"), 2 * Possible, Sim().GetCreatures().Num());
		TestEqual(TEXT("Le monde après cette lecture"), Sim().ComputeStateChecksum(), World);
	});

	It(TEXT("L'année à venir : la même récolte quel que soit l'axe, un hiver plus dur quand il penche, rien à l'équateur"), [this]()
	{
		auto GetGrowth = [this](int32 Month, float Side, float Tilt) { return UEvoYearCardWidget::GetGrowth(Sim(), Month, Side, Tilt); };
		for (const float Tilt : { 0.f, 10.f, 33.f })
		{
			float Year = 0.f;
			for (int32 Month = 0; Month < 12; ++Month) { Year += GetGrowth(Month, 0.95f, Tilt); }
			TestNearlyEqual(FString::Printf(TEXT("Récolte d'une année, axe à %.0f degrés"), Tilt), Year, 12.f, 0.01f);
			TestNearlyEqual(TEXT("À l'équateur, l'hiver vaut les autres mois"), GetGrowth(0, 0.f, Tilt), 1.f);
		}
		TestLessThan(TEXT("Hiver d'un axe penché, contre un axe presque droit"), GetGrowth(0, 0.95f, 33.f), GetGrowth(0, 0.95f, 10.f));
		TestLessThan(TEXT("Hiver contre été"), GetGrowth(0, 0.95f, 33.f), GetGrowth(6, 0.95f, 33.f));
	});

	It(TEXT("Chaque carte du monde est décrite : une famille, un mot, une phrase, un pictogramme"), [this]()
	{
		const TArray<FEvoHeatmapLayer> Maps = Sim().GetHeatmapLayers();
		const UEvoLensSet& Lenses = UEvoLensSet::Get();
		const TArray<FEvoLens> All = Lenses.Arrange(Maps);
		TestEqual(TEXT("Cartes rangées, contre celles du monde"), All.Num(), Maps.Num());
		TSet<FName> Names;
		for (const FEvoLens& Lens : All)
		{
			const FString Name = Maps[Lens.Map].Id.ToString();
			Names.Add(Maps[Lens.Map].Id);
			TestTrue(Name + TEXT(" est décrite dans DA_Lenses"), Lenses.Find(Maps[Lens.Map].Id) != nullptr);
			TestTrue(Name + TEXT(" a son image, son mot et sa phrase"), Lens.Picture && Lens.Picture != Lenses.OtherPicture && !Lens.Word.IsEmpty() && !Lens.Note.IsEmpty());
		}
		TestEqual(TEXT("Cartes différentes"), Names.Num(), Maps.Num());
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
