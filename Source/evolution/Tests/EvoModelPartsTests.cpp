// Evolution — parts of the model on their own, without a planet: its calendar, its connected lands, the levers of the player, the zones, the two groups of a species.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoSettings.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoCalendar.h"
#include "Simulation/EvoCellLevers.h"
#include "Simulation/EvoGameSetup.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoRegions.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSplit.h"
#include "Simulation/EvoZoneLayers.h"
#include "UObject/StrongObjectPtr.h"

BEGIN_DEFINE_SPEC(FEvoModelPartsSpec, "Evolution.Rapide.Modele", EvoTest::Quick)
	/** Rules of their own: ten steps a second, days of five minutes, years of half an hour, a tilt of twenty degrees. */
	TStrongObjectPtr<UEvoSimulationConfig> Rules;

	/** Members of a species with two genes: so many around each of two values. */
	static TArray<FEvoGeneVector> MakeMembers(int32 First, float FirstValue, int32 Second, float SecondValue)
	{
		TArray<FEvoGeneVector> Out;
		for (int32 I = 0; I < First + Second; ++I)
		{
			FEvoGeneVector& One = Out.AddZeroed_GetRef();
			One.Values[0] = (I < First ? FirstValue : SecondValue) + 0.01f * (I % 3 - 1);
			One.Values[1] = 0.5f;
		}
		return Out;
	}
	static FEvoPartition Cluster(const TArray<FEvoGeneVector>& Members)
	{
		TArray<const float*> Genes;
		FEvoGeneVector Mean = {};
		for (const FEvoGeneVector& One : Members)
		{
			Genes.Add(One.Values);
			for (int32 Gene = 0; Gene < 2; ++Gene)
			{
				Mean.Values[Gene] += One.Values[Gene] / Members.Num();
			}
		}
		return EvoSplit::Cluster(Genes, Mean.Values, 2, [](const float* A, const float* B) { return FMath::Sqrt(FMath::Square(A[0] - B[0]) + FMath::Square(A[1] - B[1])); });
	}
END_DEFINE_SPEC(FEvoModelPartsSpec)

void FEvoModelPartsSpec::Define()
{
	BeforeEach([this]()
	{
		Rules.Reset(NewObject<UEvoSimulationConfig>());
		Rules->StepsPerSecond = 10;
		Rules->DaySeconds = 300.f;
		Rules->Fields.Calendar.YearSeconds = 1800.f;
		Rules->Fields.Calendar.SeasonTilt = 20.f;
	});

	Describe(TEXT("Le calendrier"), [this]()
	{
		It(TEXT("change de durée sans déplacer ni le soleil, ni la saison, ni l'année"), [this]()
		{
			FEvoCalendar Sky;
			Sky.Follow(Rules.Get());
			// The third year, somewhere in it.
			const int64 Step = 41230;
			const float Time = Step / 10.f;
			TestEqual(TEXT("Année"), Sky.GetYear(Step), 3);
			const float Sun = Sky.GetSunAngle(Time), Phase = Sky.GetYearPhase(Step);
			for (const FVector2f& Lengths : { FVector2f(120.f, 900.f), FVector2f(700.f, 5000.f), FVector2f(0.f, 0.f) })
			{
				Sky.SetLevers(35.f, Lengths.X, Lengths.Y, Step, Time);
				const FString Case = FString::Printf(TEXT("Jour de %.0f s, année de %.0f s"), Sky.GetDaySeconds(), Sky.GetYearSeconds());
				TestNearlyEqual(Case + TEXT(" : soleil"), FMath::Abs(FMath::FindDeltaAngleDegrees(Sky.GetSunAngle(Time), Sun)), 0.f, 0.05f);
				TestNearlyEqual(Case + TEXT(" : moment de l'année"), Sky.GetYearPhase(Step), Phase, 0.001f);
				TestEqual(Case + TEXT(" : année"), Sky.GetYear(Step), 3);
			}
			TestEqual(TEXT("Rendues aux règles, les durées sont les leurs"), FVector2f(Sky.GetDaySeconds(), Sky.GetYearSeconds()), FVector2f(300.f, 1800.f));
		});

		It(TEXT("remis aux valeurs des règles, se lit comme intact, et borne ce qu'on lui demande"), [this]()
		{
			FEvoCalendar Sky;
			Sky.Follow(Rules.Get());
			TestFalse(TEXT("Rien n'est choisi au départ"), Sky.IsChosen());
			Sky.SetLevers(20.f, 300.f, 1800.f, 0, 0.f);
			TestFalse(TEXT("Choisir les valeurs des règles n'est pas un choix"), Sky.IsChosen() || Sky.GetLevers().IsSet());
			Sky.SetLevers(90.f, 1.f, 1.f, 0, 0.f);
			TestTrue(TEXT("Une inclinaison et des durées extrêmes sont ramenées dans leurs bornes"), Sky.GetTilt() == 40.f && Sky.GetDaySeconds() == 10.f && Sky.GetYearSeconds() == 60.f);
			TestEqual(TEXT("Un pas et son instant se répondent"), Sky.GetStepAt(static_cast<float>(Sky.GetTime(1234))), int64(1234));
		});
	});

	It(TEXT("Des cases reliées ne font qu'une région, une case isolée en fait une à elle seule"), [this]()
	{
		FEvoHexGrid Grid;
		Grid.Generate(8);
		// Everything but a belt around the equator, and one cell alone in the middle of it.
		auto IsBelt = [&Grid](int32 Cell) { return FMath::Abs(Grid.GetCellCenter(Cell).Z) < 0.35f; };
		int32 Alone = INDEX_NONE;
		for (int32 Cell = 0; Cell < Grid.Num() && Alone == INDEX_NONE; ++Cell)
		{
			bool bInside = FMath::Abs(Grid.GetCellCenter(Cell).Z) < 0.05f;
			for (const int32 Neighbor : Grid.GetNeighbors(Cell))
			{
				bInside &= IsBelt(Neighbor);
			}
			Alone = bInside ? Cell : INDEX_NONE;
		}
		if (!TestTrue(TEXT("Une case au milieu de la ceinture"), Alone != INDEX_NONE))
		{
			return;
		}
		const FEvoRegions Lands = FEvoRegions::Find(Grid, [&](int32 Cell) { return Cell == Alone || !IsBelt(Cell); });
		TestEqual(TEXT("Régions : deux calottes et la case seule"), Lands.Num(), 3);
		TestEqual(TEXT("Taille de la case seule"), Lands.GetSizeAround(Alone), 1);
		int32 Total = 0;
		for (int32 Region = 0; Region < Lands.Num(); ++Region)
		{
			Total += Lands.GetSize(Region);
		}
		int32 Outside = 0;
		for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
		{
			Outside += Lands.Of(Cell) == INDEX_NONE;
			if ((Lands.Of(Cell) != INDEX_NONE) != (Cell == Alone || !IsBelt(Cell)))
			{
				AddError(FString::Printf(TEXT("La case %d n'est pas du bon côté"), Cell));
				return;
			}
			for (const int32 Neighbor : Grid.GetNeighbors(Cell))
			{
				if (Lands.Of(Cell) != INDEX_NONE && Lands.Of(Neighbor) != INDEX_NONE && Lands.Of(Cell) != Lands.Of(Neighbor))
				{
					AddError(TEXT("Deux cases voisines sont dans deux régions"));
					return;
				}
			}
		}
		TestEqual(TEXT("Chaque case est dans une région ou dehors"), Total + Outside, Grid.Num());
		TestEqual(TEXT("Une planète sans terre n'a pas de région"), FEvoRegions::Find(Grid, [](int32) { return false; }).Num(), 0);
		TestEqual(TEXT("Une planète d'un seul tenant en a une"), FEvoRegions::Find(Grid, [](int32) { return true; }).GetSize(0), Grid.Num());
	});

	Describe(TEXT("Les réglages du joueur, case par case,"), [this]()
	{
		It(TEXT("n'existent que tant qu'ils disent quelque chose, et reviennent d'une sauvegarde par leur nom"), [this]()
		{
			TArray<FEvoSubstrateKind> Kinds;
			for (const TCHAR* Id : { TEXT("Rock"), TEXT("Sand"), TEXT("Mud") })
			{
				Kinds.AddDefaulted_GetRef().Id = Id;
			}
			FEvoCellLevers Levers;
			TArray<FEvoModelLayer> Kept;
			Levers.MoveWind(10, { 2, 3 }, { 1.f, 0.5f }, 2.f, 1.f);
			Levers.MoveWeather(10, { 4 }, {}, 5.f, 1.f);
			Levers.PaintGround(10, 3, { 1 }, {}, 1, 0.6f, 1.f);
			TestTrue(TEXT("Le vent suit le poids de chaque case"), Levers.GetWind(2) == 2.f && FMath::IsNearlyEqual(Levers.GetWind(3), 1.5f) && Levers.GetWind(0) == 1.f);
			TestEqual(TEXT("Une demande hors bornes s'arrête à la borne"), Levers.GetWeather(4), 1.f);
			Levers.Capture(Kinds, Kept);
			TestEqual(TEXT("Calques gardés : le vent, le temps, une seule sorte de sol"), Kept.Num(), 3);

			// The kinds of ground have changed places since, and one is gone.
			TArray<FEvoSubstrateKind> Later = { Kinds[1], Kinds[0] };
			FEvoCellLevers Back;
			Back.Restore(Later, Kept, 10);
			TestTrue(TEXT("Le sable est retrouvé par son nom"), FMath::IsNearlyEqual(Back.GetGround(0, 1), 0.6f, 0.001f) && Back.GetGround(1, 1) == 0.f && Back.GetWind(2) == 2.f);
			Back.Restore(Later, Kept, 12);
			TestTrue(TEXT("Une autre grille ne reprend rien"), Back.GetWindLayer().IsEmpty() && Back.GetGroundLayers().IsEmpty());

			Levers.MoveWind(10, { 2, 3 }, {}, 1.f, 1.f);
			Levers.MoveWeather(10, { 4 }, {}, 0.f, 1.f);
			Levers.PaintGround(10, 3, { 1 }, {}, INDEX_NONE, 0.f, 1.f);
			TestTrue(TEXT("Tout remis, il n'en reste aucune trace"), Levers.GetWindLayer().IsEmpty() && Levers.GetWeatherLayer().IsEmpty() && Levers.GetGroundLayers().IsEmpty());
		});

		It(TEXT("ne peignent jamais plus que la case entière"), [this]()
		{
			// Strokes over one another share the cell; layers read from a file that says too much are brought back to it by the next stroke.
			TArray<FEvoSubstrateKind> Kinds;
			TArray<FEvoModelLayer> TooMuch;
			for (const TCHAR* Id : { TEXT("Rock"), TEXT("Sand"), TEXT("Mud") })
			{
				Kinds.AddDefaulted_GetRef().Id = Id;
				FEvoModelLayer& Layer = TooMuch.AddDefaulted_GetRef();
				Layer.Id = *FString::Printf(TEXT("Ground.%s"), Id);
				Layer.Values.Init(1.f, 4);
			}
			for (const bool bFromFile : { false, true })
			{
				FEvoCellLevers Levers;
				if (bFromFile)
				{
					Levers.Restore(Kinds, TooMuch, 4);
				}
				Levers.PaintGround(4, 3, { 0 }, {}, 0, 0.7f, 0.5f);
				Levers.PaintGround(4, 3, { 0 }, {}, 2, 0.9f, 0.2f);
				float Total = 0.f;
				for (int32 Kind = 0; Kind < 3; ++Kind)
				{
					Total += Levers.GetGround(Kind, 0);
				}
				TestTrue(FString::Printf(TEXT("Parts peintes sur une case : %.3f"), Total), Total <= 1.0001f && Levers.GetGround(2, 0) > 0.1f);
			}
		});
	});

	It(TEXT("Les zones d'expérience s'additionnent case par case, et sans zone aucun calque ne dit rien"), [this]()
	{
		FEvoHexGrid Grid;
		Grid.Generate(8);
		TArray<FEvoExperimentZone> Zones;
		FEvoZoneLayers Layers;
		Layers.Rebuild(Grid, Zones, {});
		const FEvoExperimentZone Nothing = Layers.Describe(0);
		TestTrue(TEXT("Sans zone, une case ne subit rien"), Nothing.TemperatureOffset == 0.f && Nothing.FoodGrowth == 1.f && Nothing.HuntingFactor == 1.f && !Nothing.bDarkness && Layers.Noise.IsEmpty() && Layers.Heat.IsEmpty());
		for (int32 Id : { 7, 8 })
		{
			FEvoExperimentZone& Zone = Zones.AddDefaulted_GetRef();
			Zone.Id = Id;
			Zone.CenterCell = 100;
			Zone.RadiusCells = 2.f;
			Zone.Duration = Zone.Remaining = 60.f;
			Zone.TemperatureOffset = 5.f;
			Zone.FoodGrowth = 6.f;
			Zone.HuntingFactor = Id == 7 ? 0.f : 3.f;
			Zone.HeatEmission = Id == 7 ? 4.f : 0.f;
			Zone.bDarkness = Id == 8;
		}
		Layers.Rebuild(Grid, Zones, {});
		const FEvoExperimentZone Both = Layers.Describe(100);
		TestTrue(TEXT("Au centre, les degrés s'ajoutent et les facteurs se multiplient jusqu'à huit"), FMath::IsNearlyEqual(Both.TemperatureOffset, 10.f, 0.01f) && Both.FoodGrowth == 8.f);
		TestTrue(TEXT("Un refuge le reste, même sous une zone de chasse"), Both.HuntingFactor == 0.f && Both.bDarkness && FMath::IsNearlyEqual(Both.HeatEmission, 4.f, 0.01f));
		TestEqual(TEXT("La case est à la zone la plus récente"), Layers.Owner[100], 8);
		TestTrue(TEXT("Chaque zone connaît ses cases"), Zones[0].Cells.Num() > 1 && Zones[0].Cells.Difference(Zones[1].Cells).IsEmpty() && Zones[1].Cells.Num() == Zones[0].Cells.Num());
		int32 Reached = 0;
		for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
		{
			Reached += Layers.Owner[Cell] != INDEX_NONE;
		}
		TestEqual(TEXT("Rien ne change hors des zones"), Reached, Zones[0].Cells.Num());
		Zones.Reset();
		Layers.Rebuild(Grid, Zones, {});
		TestTrue(TEXT("Les zones finies, plus rien"), Layers.Describe(100).TemperatureOffset == 0.f && Layers.Heat.IsEmpty());
	});

	It(TEXT("Deux groupes de gènes se retrouvent quel que soit leur effectif, chacun avec son centre"), [this]()
	{
		for (const FIntPoint& Counts : { FIntPoint(30, 30), FIntPoint(50, 12), FIntPoint(9, 60) })
		{
			const FEvoPartition Groups = Cluster(MakeMembers(Counts.X, 0.2f, Counts.Y, 0.8f));
			const int32 First = Groups.InSecond[0];
			TestTrue(FString::Printf(TEXT("%d et %d : effectifs"), Counts.X, Counts.Y), Groups.Count[First] == Counts.X && Groups.Count[1 - First] == Counts.Y);
			TestTrue(TEXT("Centres"), FMath::IsNearlyEqual(Groups.Centre[First][0], 0.2f, 0.01f) && FMath::IsNearlyEqual(Groups.Centre[1 - First][0], 0.8f, 0.01f));
			for (int32 Member = 0; Member < Groups.InSecond.Num(); ++Member)
			{
				if ((Groups.InSecond[Member] == First) != (Member < Counts.X))
				{
					AddError(FString::Printf(TEXT("Le membre %d est dans l'autre groupe"), Member));
				}
			}
		}
		TestEqual(TEXT("Une espèce sans membre n'a pas de groupe"), Cluster({}).InSecond.Num(), 0);
	});

	It(TEXT("Ce qui sépare deux groupes est mesuré contre les seuils des règles, et eux seuls"), [this]()
	{
		const UEvoGenomeConfig& Genome = *UEvoProjectSettings::LoadRequired(UEvoProjectSettings::Get().GenomeConfig);
		FEvoPartition Groups;
		FEvoGroupProfile Same[2];
		Same[0].Diet[0] = Same[1].Diet[0] = 1.f;
		auto Compare = [&](TFunctionRef<void(FEvoGroupProfile&)> Change)
		{
			FEvoGroupProfile Profiles[2] = { Same[0], Same[1] };
			Change(Profiles[1]);
			return EvoSplit::Compare(Profiles, Groups, 3, *Rules, Genome);
		};
		const FEvoGroupGap None = Compare([](FEvoGroupProfile&) {});
		TestTrue(TEXT("Deux groupes pareils n'ont rien qui les sépare"), None.Shape == 0.f && !None.bClimate && !None.HasNiche());
		const float Gap = Rules->CanopyGap, Heat = Rules->ThermalGap;
		TestTrue(TEXT("Vivre dans les arbres sépare au seuil"), Compare([Gap](FEvoGroupProfile& P) { P.Canopy = Gap; }).bCanopyNiche && !Compare([Gap](FEvoGroupProfile& P) { P.Canopy = 0.99f * Gap; }).HasNiche());
		TestTrue(TEXT("Vivre sous terre aussi"), Compare([Gap](FEvoGroupProfile& P) { P.Access[static_cast<int32>(EEvoHabitatLayer::Burrow)] = Gap; }).bLayerNiche);
		TestTrue(TEXT("Manger autre chose aussi"), Compare([](FEvoGroupProfile& P) { P.Diet[0] = 0.f; P.Diet[1] = 1.f; }).bDietNiche);
		TestTrue(TEXT("Un climat plus chaud, mieux supporté, sépare"), Compare([Heat](FEvoGroupProfile& P) { P.Climate = Heat; P.Comfort = Heat; }).bClimate);
		TestFalse(TEXT("Un climat plus chaud que rien n'aide à supporter ne sépare pas"), Compare([Heat](FEvoGroupProfile& P) { P.Climate = Heat; }).bClimate);
		TestFalse(TEXT("S'il est mieux fait pour le froid non plus"), Compare([Heat](FEvoGroupProfile& P) { P.Climate = Heat; P.Comfort = -Heat; }).bClimate);
	});
}

#endif
