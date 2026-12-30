// Evolution — what the living read in the fields: wind, fire, seasons, ground, heat, fog. One controlled experiment each, on a plain and one adult.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Accumulate.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Powers/EvoPowerAction.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "Simulation/EvoWorldFields.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoFieldReadingSpec, "Evolution.Environnement.Effets", EvoTest::Quick)
	static constexpr uint8 Ground = static_cast<uint8>(EEvoHabitatLayer::Ground);

	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	/** An adult, at its best. */
	FEvoCreature Body;
	/** A land cell among land cells, and one of its neighbours. */
	int32 Plain = INDEX_NONE, Next = INDEX_NONE;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	const UEvoSimulationConfig& Config() const { return *Sim().GetConfig(); }
	const FEvoHexGrid& Grid() const { return Sim().GetGrid(); }
	FEvoWorldFields& Fields() const { return FEvoSimulationLab(Sim()).Fields(); }
	FVector3f GetWay(int32 From, int32 Side = 0) const { return Fields().EdgeDirections[Fields().EdgeOffsets[From] + Side]; }

	/** A wind towards the east over the whole planet. */
	void Blow(float East) { for (int32 Cell = 0; Cell < Grid().Num(); ++Cell) { Fields().Wind[Cell] = FVector3f::CrossProduct(FVector3f::UnitZ(), Grid().GetCellCenter(Cell)).GetSafeNormal() * East; } }

	void MakeBrush(TArray<int32>& Cells, TArray<float>& Weights) const
	{
		Cells = { Plain };
		Weights = { 1.f };
		for (const int32 Near : Grid().GetNeighbors(Plain)) { Cells.Add(Near); Weights.Add(0.6f); }
	}
	/** How far east of the plain a fire lit there burns, in cells, and how many cells. */
	float FindFire(int32& OutCells) const
	{
		TArray<int32> Brush, Cells;
		TArray<float> Weights, Strengths;
		MakeBrush(Brush, Weights);
		Sim().ComputeFireZone(Brush, Weights, Cells, Strengths);
		OutCells = Cells.Num();
		FVector3f Middle = FVector3f::ZeroVector;
		for (int32 I = 0; I < Cells.Num(); ++I) { Middle += Grid().GetCellCenter(Cells[I]) * Strengths[I]; }
		const FVector3f Home = Grid().GetCellCenter(Plain);
		return FVector3f::DotProduct(Middle.GetSafeNormal() - Home, FVector3f::CrossProduct(FVector3f::UnitZ(), Home).GetSafeNormal()) / Grid().GetMeanCellAngle();
	}

	/** The same animal with another gene of regulation: 0 follows the air, 0.5 is the founders, 1 makes its own heat. */
	FEvoPhenotype Regulate(float Gene) const
	{
		FEvoGenome G = Body.Genome;
		G.Set(Sim().GetGenomeConfig()->FindGene(TEXT("Thermoregulation")), Gene);
		return Sim().ComputePhenotype(G, Body.Archetype);
	}
	/** Makes the plain feel that warm. */
	void Feel(float Degrees) { Fields().FeltTemperature[Plain] = Sim().GetTemperatures()[Plain] + Degrees - Sim().GetFactorValues(Sim().FindFactor(TEXT("Temperature")))[Plain]; }
END_DEFINE_SPEC(FEvoFieldReadingSpec)

void FEvoFieldReadingSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
		Sim().RunFor(120.f);
		const FEvoCreature* Adult = Sim().GetCreatures().FindByPredicate([](const FEvoCreature& C) { return C.bAlive && C.Layer == Ground && C.Age >= C.Phenotype.MaturityAge; });
		Plain = INDEX_NONE;
		auto FromThirty = [this](int32 Cell) { return FMath::Abs(FMath::Abs(Grid().GetLatitude(Cell)) - 30.f); };
		for (int32 Cell = 0; Cell < Grid().Num(); ++Cell)
		{
			bool bLand = Sim().GetAltitudes()[Cell] >= 0.05f;
			for (const int32 Near : Grid().GetNeighbors(Cell)) { bLand &= Sim().GetAltitudes()[Near] > 0.02f; }
			if (bLand && (Plain == INDEX_NONE || FromThirty(Cell) < FromThirty(Plain))) { Plain = Cell; }
		}
		if (!TestTrue(TEXT("La planète a un adulte au sol et une plaine"), Adult && Plain != INDEX_NONE)) { return; }
		Next = Grid().GetNeighbors(Plain)[0];
		Body = *Adult;
		Body.Activity = 1.f;
		Body.ThermalUpkeep = 0.f;
		Body.Cell = Plain;
		Body.TargetCell = Next;
	});

	Describe(TEXT("Le vent"), [this]()
	{
		It(TEXT("allonge un vol plané dans le dos, le raccourcit de face, et permet seul de se poser plus haut"), [this]()
		{
			const FEvoWindSettings& Wind = Config().Fields.Wind;
			Body.State = EEvoCreatureState::Gliding;
			auto Rate = [this](float Along) { Fields().Wind[Plain] = GetWay(Plain) * Along; return Sim().GetCreatureMoveRate(Body); };
			auto Expected = [&](float Along) { return FMath::Clamp(1.f + Wind.GlideWind * Along / FMath::Max(0.1f, Config().GlideSpeed), Wind.GlideWindRange.X, Wind.GlideWindRange.Y); };
			const float Calm = Rate(0.f);
			TestNearlyEqual(TEXT("Vitesse avec 0,3 case/s dans le dos, contre l'air calme"), Rate(0.3f) / Calm, Expected(0.3f), 1e-3f);
			TestNearlyEqual(TEXT("Vitesse avec le même vent de face"), Rate(-0.3f) / Calm, Expected(-0.3f), 1e-3f);
			TestTrue(TEXT("Il aide dans le dos et gêne de face"), Expected(0.3f) > 1.f && Expected(-0.3f) < 1.f);

			// A neighbour a little higher than a glide reaches in calm air.
			const float Extra = Wind.GlideWindHeight * 0.3f;
			for (int32 From = 0; From < Grid().Num(); ++From)
			{
				const TConstArrayView<int32> Neighbors = Grid().GetNeighbors(From);
				for (int32 Side = 0; Side < Neighbors.Num() && Sim().GetAltitudes()[From] >= 0.02f; ++Side)
				{
					const float Rise = Sim().GetAltitudes()[Neighbors[Side]] - Sim().GetAltitudes()[From];
					if (Rise <= Config().GlideHeight + 0.2f * Extra || Rise >= Config().GlideHeight + 0.8f * Extra || !Sim().IsCellLayerOpen(Neighbors[Side], Ground)) { continue; }
					Body.Cell = From;
					Body.TargetCell = Neighbors[Side];
					auto Lands = [&](float Along) { Fields().Wind[From] = GetWay(From, Side) * Along; return FEvoSimulationLab(Sim()).CanLandGlide(Body, Neighbors[Side], Ground); };
					TestTrue(FString::Printf(TEXT("Un relief %.3f plus haut est atteint vent dans le dos"), Rise), Lands(0.3f));
					TestFalse(TEXT("Il l'est sans vent, ou de face"), Lands(0.f) || Lands(-0.3f));
					return;
				}
			}
			AddInfo(TEXT("Aucune pente de la bonne hauteur sur cette planète : l'atterrissage plus haut n'est pas vérifié"));
		});

		It(TEXT("pousse un feu dans son sens, d'autant qu'il l'aurait poussé dans l'autre"), [this]()
		{
			int32 Calm = 0, East = 0, West = 0;
			Blow(0.f);
			const float Still = FindFire(Calm);
			Blow(0.3f);
			const float Down = FindFire(East) - Still;
			Blow(-0.3f);
			const float Back = FindFire(West) - Still;
			TestEqual(TEXT("Cases brûlées sans vent, contre celles du pinceau"), Calm, 1 + Grid().GetNeighbors(Plain).Num());
			TestGreaterThan(TEXT("Cases brûlées par vent d'est"), East, Calm);
			TestGreaterThan(TEXT("Déplacement du feu, en cases"), Down, 0.2f);
			TestNearlyEqual(TEXT("Déplacement par le vent contraire"), Back, -Down, 0.35f * Down);
		});
	});

	It(TEXT("L'aperçu d'un feu montre exactement les cases qu'il brûle"), [this]()
	{
		Blow(0.3f);
		UEvoAction_AddPlants* Fire = NewObject<UEvoAction_AddPlants>(GetTransientPackage());
		Fire->CapacityFraction = 0.f;
		Fire->BurnFraction = 1.f;
		FEvoPowerContext Context;
		Context.Simulation = &Sim();
		MakeBrush(Context.Cells, Context.Weights);
		Context.CenterCell = Plain;
		Context.Strength = 1.f;
		FEvoStakes Stakes;
		Stakes.Cells = Context.Cells;
		Stakes.Weights = Context.Weights;
		Fire->DescribeStakes(Context, Stakes);
		const TArray<float> Plants = Sim().GetBiomass(), Trees = Sim().GetTreeCover();
		Fire->Apply(Context);
		TSet<int32> Burnt, Shown;
		for (int32 Cell = 0; Cell < Grid().Num(); ++Cell) { if (Sim().GetBiomass()[Cell] < Plants[Cell] - 1e-5f || Sim().GetTreeCover()[Cell] < Trees[Cell] - 1e-6f) { Burnt.Add(Cell); } }
		for (int32 I = 0; I < Stakes.Cells.Num(); ++I) { if (Stakes.Weights[I] > 0.f && (Plants[Stakes.Cells[I]] > 1e-3f || Trees[Stakes.Cells[I]] > 1e-4f)) { Shown.Add(Stakes.Cells[I]); } }
		TestGreaterThan(TEXT("Cases brûlées"), Burnt.Num(), Context.Cells.Num() / 2);
		TestEqual(TEXT("Cases brûlées sans être annoncées"), Burnt.Difference(Shown).Num(), 0);
		TestEqual(TEXT("Cases annoncées et épargnées"), Shown.Difference(Burnt).Num(), 0);
	});

	It(TEXT("Les saisons déplacent la pousse et le jour sans changer la moyenne de l'année, et disparaissent sans inclinaison"), [this]()
	{
		const FEvoCalendarSettings& Calendar = Config().Fields.Calendar;
		FEvoSimulationLab Lab(Sim());
		int32 High = 0, Low = 0;
		for (int32 Cell = 1; Cell < Grid().Num(); ++Cell)
		{
			if (FMath::Abs(Fields().SeasonLatitude[Cell] - 0.87f) < FMath::Abs(Fields().SeasonLatitude[High] - 0.87f)) { High = Cell; }
			if (FMath::Abs(Fields().SeasonLatitude[Cell]) < FMath::Abs(Fields().SeasonLatitude[Low])) { Low = Cell; }
		}
		const int64 Year = FMath::Max<int64>(4, FMath::RoundToInt64(Calendar.YearSeconds * FMath::Max(1, Config().StepsPerSecond)));
		constexpr int32 Dates = 48;
		double Growth = 0., Fruit = 0.;
		float Summer = 0.f, Winter = 0.f, Coldest = 0.f, Middle = 0.f;
		for (int32 K = 0; K < Dates; ++K)
		{
			Lab.SetCalendar(Year * K / Dates);
			const float Season = Sim().GetSeason(High);
			Growth += FMath::Max(0.05f, 1.f + Calendar.GrowthSwing * Season) / Dates;
			Fruit += FMath::Max(0.05f, 1.f + Calendar.FruitSwing * Season) / Dates;
			Coldest = FMath::Min(Coldest, Season);
			Middle = FMath::Max(Middle, FMath::Abs(Sim().GetSeason(Low)));
			if (K == Dates / 4) { Summer = Sim().GetPhotoperiod(High); }
			if (K == 3 * Dates / 4) { Winter = Sim().GetPhotoperiod(High); }
		}
		TestNearlyEqual(TEXT("Pousse moyenne sur l'année"), Growth, 1., 1e-3);
		TestNearlyEqual(TEXT("Fruits en moyenne sur l'année"), Fruit, 1., 1e-3);
		TestGreaterThan(TEXT("Jour d'été, contre le jour d'hiver"), Summer, Winter + 0.1f);
		TestLessThan(TEXT("Saison à l'équateur du soleil"), Middle, 0.06f);
		TestGreaterThan(TEXT("Réserve demandée pour un petit au cœur de l'hiver"), 1.f + Calendar.WinterBreeding * -Coldest, 1.f, 0.f);

		TGuardValue<float> Straight(Sim().GetConfig()->Fields.Calendar.SeasonTilt, 0.f);
		Lab.SetCalendar(Year / 4);
		TestEqual(TEXT("Saison sans inclinaison"), Sim().GetSeason(High), 0.f);
		TestEqual(TEXT("Hauteur du soleil sans inclinaison"), Fields().Declination, Calendar.BaseDeclination);
	});

	It(TEXT("Chaque sol donne la marche, la fatigue, le creusement et la durée des pistes écrits dans ses réglages"), [this]()
	{
		const FEvoWorldFieldSettings& S = Config().Fields;
		FEvoSimulationLab Lab(Sim());
		const int32 Kinds = FMath::Min(Fields().Substrate.Num(), S.Substrate.Kinds.Num());
		const int32 Trail = S.Scent.Channels.IndexOfByPredicate([](const FEvoScentChannel& C) { return C.bTrail; });
		TestNotEqual(TEXT("Rang de l'odeur qui fait les pistes"), Trail, int32(INDEX_NONE));
		Body.State = EEvoCreatureState::Walking;
		Body.TargetLayer = Ground;
		auto Pave = [&](int32 Kind) { for (int32 K = 0; K < Kinds; ++K) { Fields().Substrate[K][Plain] = K == Kind ? 1.f : 0.f; } Lab.RemixGround(); };
		// The last kind is the firm ground the others are measured against.
		Pave(Kinds - 1);
		const float Firm = Sim().GetCreatureMoveRate(Body);
		for (int32 Kind = 0; Kind < Kinds; ++Kind)
		{
			const FEvoSubstrateKind& Def = S.Substrate.Kinds[Kind];
			const FString Name = Def.Id.ToString();
			auto Scale = [&S](float Value) { return FMath::Lerp(1.f, Value, S.Substrate.EffectScale); };
			Pave(Kind);
			float Speed = Scale(Def.WalkSpeed);
			if (Speed < 1.f) { Speed = 1.f - (1.f - Speed) * (1.f - FMath::Clamp(S.Substrate.TractionGrip * Body.Phenotype.Body.Traction, 0.f, 1.f)); }
			TestNearlyEqual(Name + TEXT(" : vitesse contre le sol ferme"), Sim().GetCreatureMoveRate(Body) / Firm, Speed, 1e-3f);
			TestNearlyEqual(Name + TEXT(" : fatigue de la marche"), Sim().GetWalkBurn(Plain), Scale(Def.WalkBurn), 1e-4f);
			TestNearlyEqual(Name + TEXT(" : facilité à creuser"), Sim().GetDigEase(Plain), Scale(Def.DigEase), 1e-4f);

			FEvoWorldFields Copy = Fields();
			FEvoScentSettings Scents = S.Scent;
			Scents.Floor = 0.f;
			const float Keep = FMath::Max(0.05f, Scale(Def.TrackKeep));
			Copy.Wind.Init(FVector3f::ZeroVector, Grid().Num());
			Copy.Rain.Init(0.f, Grid().Num());
			Copy.TrackInverse.Init(1.f / Keep, Grid().Num());
			for (int32 C = 0; C < Copy.Scent.Num(); ++C) { Copy.Scent[C].Init(0.f, Grid().Num()); Copy.ScentSources[C].Init(0.f, Grid().Num()); }
			Copy.ScentSources[Trail][Plain] = 50.f;
			for (int32 I = FMath::Max(1, FMath::RoundToInt(Scents.Channels[Trail].HalfLife * Keep / 0.2f)); I > 0; --I) { Copy.AdvanceScent(Grid(), Scents, 0.2f); }
			TestNearlyEqual(Name + TEXT(" : reste d'une piste de 50 après sa demi-vie"), Algo::Accumulate(Copy.Scent[Trail], 0.), 25., 0.75);
		}
	});

	Describe(TEXT("La chaleur du corps"), [this]()
	{
		It(TEXT("coûte à qui la produit, et rend actif au froid : chaque choix a son milieu"), [this]()
		{
			const FEvoPhenotype Follows = Regulate(0.f), Founder = Regulate(0.5f), Makes = Regulate(1.f);
			const FEvoToleranceWindow Range = Founder.Tolerance[Sim().FindFactor(TEXT("Temperature"))];
			struct FThree { FEvoThermalResponse Follows, Founder, Makes; };
			auto Read = [&]() { return FThree{ Sim().EvaluateThermal(Follows, Plain, Ground), Sim().EvaluateThermal(Founder, Plain, Ground), Sim().EvaluateThermal(Makes, Plain, Ground) }; };
			Feel(Range.Low - 0.5f * Config().Thermal.ColdSpan);
			const FThree Cold = Read();
			const FEvoThermalResponse Burrow = Sim().EvaluateThermal(Follows, Plain, static_cast<uint8>(EEvoHabitatLayer::Burrow));
			Feel(FMath::IsFinite(Range.High) && Range.High < 1e6f ? 0.5f * (Range.Low + Range.High) : Range.Low + 5.f);
			const FThree Mild = Read();

			TestTrue(TEXT("Au froid, plus un corps se chauffe, plus il reste actif"), Cold.Follows.Activity < Cold.Founder.Activity && Cold.Founder.Activity < Cold.Makes.Activity && FMath::IsNearlyEqual(Cold.Makes.Activity, 1.f));
			TestTrue(TEXT("Au doux, tous sont actifs"), Mild.Follows.Activity == 1.f && Mild.Founder.Activity == 1.f && Mild.Makes.Activity == 1.f);
			TestTrue(TEXT("Se chauffer coûte, suivre l'air épargne, les fondateurs ne changent pas"), Cold.Follows.Upkeep < 0.f && Cold.Founder.Upkeep == 0.f && Cold.Makes.Upkeep > 0.f && Mild.Follows.Upkeep < 0.f && Mild.Founder.Upkeep == 0.f && Mild.Makes.Upkeep > 0.f);
			TestGreaterThan(TEXT("Écart de dépense au froid, contre l'écart au doux"), Cold.Makes.Upkeep - Cold.Follows.Upkeep, Mild.Makes.Upkeep - Mild.Follows.Upkeep, 0.f);
			TestTrue(TEXT("Un corps chaud craint moins le froid et plus la chaleur"), Cold.Follows.ColdStress > 1.f && Cold.Makes.ColdStress < 1.f && FMath::IsNearlyEqual(Cold.Founder.ColdStress, 1.f) && Cold.Makes.HeatStress > Cold.Follows.HeatStress);
			TestNearlyEqual(TEXT("Chaleur dégagée par un corps froid, contre un corps chaud"), Cold.Follows.BodyHeat / Cold.Makes.BodyHeat, Config().Thermal.EctothermHeat, 1e-3f);
			const float Air = Sim().GetFactorValues(Sim().FindFactor(TEXT("Temperature")))[Plain];
			TestNearlyEqual(TEXT("Écart ressenti au terrier, contre celui du sol"), Burrow.Felt - Air, (1.f - Config().Thermal.BurrowBuffer) * (Cold.Follows.Felt - Air), 1e-3f);

			// Energy left per second, for a food worth so many times the upkeep of the body.
			auto Left = [](const FEvoPhenotype& P, const FEvoThermalResponse& R, float Food) { return (Food * R.Activity - 1.f) * P.BaseBurn - R.Upkeep; };
			TestGreaterThan(TEXT("Bilan d'un corps chaud au froid avec beaucoup à manger, contre un corps froid"), Left(Makes, Cold.Makes, 3.f), Left(Follows, Cold.Follows, 3.f), 0.f);
			TestGreaterThan(TEXT("Bilan d'un corps froid au froid avec peu à manger, contre un corps chaud"), Left(Follows, Cold.Follows, 1.f), Left(Makes, Cold.Makes, 1.f), 0.f);
			TestGreaterThan(TEXT("Le même au doux"), Left(Follows, Mild.Follows, 1.f), Left(Makes, Mild.Makes, 1.f), 0.f);
		});

		It(TEXT("décide du froid qui blesse, sur une terre plus froide que son confort"), [this]()
		{
			const int32 Factor = Sim().FindFactor(TEXT("Temperature"));
			const FEvoPhenotype Follows = Regulate(0.f), Founder = Regulate(0.5f), Makes = Regulate(1.f);
			int32 Cold = 0;
			while (Cold < Grid().Num() && !(Sim().GetAltitudes()[Cold] > 0.f && Sim().GetFactorValues(Factor)[Cold] < Founder.Tolerance[Factor].Low - 2.f)) { ++Cold; }
			if (!TestLessThan(TEXT("Rang d'une terre trop froide"), Cold, Grid().Num())) { return; }
			auto Stress = [&](const FEvoPhenotype& P) { for (const FEvoFactorFit& Fit : Sim().GetFactorFit(P, Cold)) { if (Fit.Factor == Factor) { return Fit.Stress; } } return 0.f; };
			const FEvoThermalSettings& T = Config().Thermal;
			TestTrue(TEXT("Il blesse moins qui se chauffe"), Stress(Follows) > Stress(Founder) && Stress(Founder) > Stress(Makes));
			const float Expected = (1.f + T.ColdRelief * T.Neutral) / (1.f - T.ColdRelief * (1.f - T.Neutral));
			TestNearlyEqual(TEXT("Rapport entre les deux extrêmes"), Stress(Follows) / Stress(Makes), Expected, 1e-2f * Expected);
		});

		It(TEXT("suit le soleil : la nuit est plus froide que le jour de ce que disent les réglages"), [this]()
		{
			auto Read = [this](float Light) { Fields().Daylight[Plain] = Light; FEvoSimulationLab(Sim()).RefreshHeat(); return Fields().FeltTemperature[Plain]; };
			const float Day = Read(1.f), Night = Read(0.f);
			TestNearlyEqual(TEXT("Écart entre le jour et la nuit"), Day - Night, Config().Fields.Heat.SunWarmth, 1e-3f);
		});

		It(TEXT("se voit : fourrure épaisse et claire, peau nue et sombre, extrémités rouges à la chaleur"), [this]()
		{
			const FEvoRegulationLook Look;
			const FLinearColor Base(0.5f, 0.35f, 0.2f);
			struct FSeen { FLinearColor Body, Ends; float Girth = 0.f; };
			auto See = [&](float Regulation, float Cold, float Heat) { FSeen Out; Look.Apply(Base, Regulation, Cold, Heat, Out.Body, Out.Ends, Out.Girth); return Out; };
			auto Red = [](const FLinearColor& C) { return C.R - C.G; };
			const FSeen Founder = See(Look.Neutral, 0.f, 0.f), Coat = See(1.f, 0.f, 0.f), Bare = See(0.f, 0.f, 0.f), Hot = See(1.f, 0.f, 1.f), BareHot = See(0.f, 0.f, 1.f), Cold = See(1.f, 1.f, 0.f);
			TestTrue(TEXT("Les fondateurs au repos ne changent pas"), Founder.Body == Base && Founder.Ends == Base && Founder.Girth == 1.f);
			TestTrue(TEXT("Une fourrure est plus claire et plus épaisse"), Coat.Body.GetLuminance() > Base.GetLuminance() && Coat.Girth > 1.f);
			TestTrue(TEXT("Une peau nue est plus sombre et plus fine"), Bare.Body.GetLuminance() < Base.GetLuminance() && Bare.Girth < 1.f);
			TestGreaterThan(TEXT("Rouge des extrémités à la chaleur, contre le corps"), Red(Hot.Ends), Red(Hot.Body) + 0.1f);
			TestTrue(TEXT("Un corps froid ne rougit pas"), BareHot.Ends == Bare.Body);
			TestGreaterThan(TEXT("Épaisseur de la fourrure hérissée au froid"), Cold.Girth, Coat.Girth);
		});
	});

	It(TEXT("Le brouillard et la pluie raccourcissent la vue d'un chasseur, un brouillard épais celle d'une marche"), [this]()
	{
		const FEvoWeatherSettings& Weather = Config().Fields.Weather;
		auto Set = [this](float Fog, float Rain) { Fields().Fog[Plain] = Fog; Fields().Rain[Plain] = Rain; };
		Set(0.f, 0.f);
		const float Clear = Sim().GetHuntSight(Body);
		const int32 Rings = Sim().GetViewRings(Body);
		if (!TestGreaterThan(TEXT("Vue d'un chasseur par temps clair"), Clear, 0.f)) { return; }
		Set(1.f, 0.f);
		TestNearlyEqual(TEXT("Part gardée dans le brouillard"), Sim().GetHuntSight(Body) / Clear, FMath::Max(Weather.MinSight, 1.f - Weather.FogSight), 1e-4f);
		TestEqual(TEXT("Cases vues en marchant dans un brouillard épais"), Sim().GetViewRings(Body), Weather.FogBlind > 1.f ? Rings : FMath::Max(1, Rings - 1));
		Set(0.f, 1.f);
		TestNearlyEqual(TEXT("Part gardée sous la pluie"), Sim().GetHuntSight(Body) / Clear, FMath::Max(Weather.MinSight, 1.f - Weather.RainSight), 1e-4f);
	});

	It(TEXT("Chaque carte des champs se lit en couleurs et en mots, sans rien changer"), [this]()
	{
		const uint32 Before = Sim().ComputeFieldChecksum();
		int32 Maps = 0;
		for (const FEvoHeatmapLayer& Layer : Sim().GetHeatmapLayers())
		{
			if (Layer.Source != EEvoHeatmapSource::WorldField) { continue; }
			++Maps;
			const float Value = Sim().GetFieldMapValue(Layer.FactorIndex, Plain);
			TestTrue(FString::Printf(TEXT("La carte « %s » donne une valeur entre 0 et 1 (%.3f) et une lecture"), *Layer.Name.ToString(), Value), Value >= 0.f && Value <= 1.f && !Sim().DescribeFieldMap(Layer.FactorIndex, Plain, &Body).IsEmpty());
		}
		TestGreaterThan(TEXT("Cartes des champs"), Maps, 0);
		TestEqual(TEXT("État des champs après la lecture"), Sim().ComputeFieldChecksum(), Before);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
