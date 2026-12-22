// Evolution — reading of a place.

#include "UI/EvoPlaceReading.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Planet/EvoHexGrid.h"
#include "Powers/EvoPowerWords.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoTell.h"

#define LOCTEXT_NAMESPACE "EvoPlace"

namespace
{
	FText Dots() { return FText::FromString(TEXT(" · ")); }
	FText Lines(const TArray<FText>& Parts) { return FText::Join(FText::FromString(TEXT("\n")), Parts); }

	/** Now, and where it is heading when that is somewhere else. */
	FText Trending(float Now, float Towards)
	{
		return FMath::Abs(Now - Towards) < 0.06f ? FText::AsPercent(Now) : FText::Format(LOCTEXT("TrendTo", "{0} → {1}"), FText::AsPercent(Now), FText::AsPercent(Towards));
	}

	bool IsAquatic(const UEvoFoodResource& Food) { return Food.Layer == EEvoHabitatLayer::Water || Food.Layer == EEvoHabitatLayer::Seabed; }

	/** The conclusion: what grows here, or what keeps it from growing (the same terms as UEvoSimulationSubsystem::ComputePlantCapacity). */
	FText Conclude(const UEvoSimulationSubsystem& Simulation, int32 Cell)
	{
		const UEvoSimulationConfig* Config = Simulation.GetConfig();
		const float Altitude = Simulation.GetAltitudes()[Cell], Temperature = Simulation.GetTemperatures()[Cell];
		if (Simulation.GetTransientTemperatures()[Cell] > 25.f) { return LOCTEXT("OnFire", "The ground is burning"); }
		if (Altitude < 0.f)
		{
			// The sea: what it feeds.
			float Best = 0.f;
			const UEvoFoodResource* Rich = nullptr;
			for (int32 F = 0; F < Simulation.GetNumFoods(); ++F)
			{
				const UEvoFoodResource* Food = Simulation.GetFood(F);
				const float Share = Food && IsAquatic(*Food) ? Simulation.GetFoodPotential(F, Cell) / FMath::Max(Simulation.GetFoodDisplayMax(F), 1.f) : 0.f;
				if (Share > Best) { Best = Share; Rich = Food; }
			}
			if (Rich && Best > 0.5f) { return FText::Format(LOCTEXT("SeaRich", "{0} in plenty"), Rich->DisplayName); }
			if (Best < 0.12f) { return Temperature < Config->PlantOptimalTemperature ? LOCTEXT("SeaCold", "Too cold for algae") : LOCTEXT("SeaPoor", "Hardly anything grows in this sea"); }
			return LOCTEXT("SeaSome", "A little food in this sea");
		}
		const float Most = FMath::Max(1.f, Simulation.GetMaxBiomass()), Capacity = Simulation.GetBiomassCapacity()[Cell] / Most, Grass = Simulation.GetBiomass()[Cell] / Most;
		const float Trees = Simulation.GetTreeCover().IsValidIndex(Cell) ? Simulation.GetTreeCover()[Cell] : 0.f;
		if (Trees >= Config->MinCanopyCover) { return LOCTEXT("Woods", "Dense forest"); }
		if (Capacity < 0.12f)
		{
			// The term that takes the most away.
			const float Off = (Temperature - Config->PlantOptimalTemperature) / FMath::Max(Config->PlantTemperatureTolerance, 1.f);
			const float Heat = FMath::Exp(-Off * Off), Moisture = FMath::SmoothStep(Config->PlantMinHumidity, Config->PlantIdealHumidity, Simulation.GetHumidities()[Cell]);
			const float Soil = 0.4f + 0.6f * Simulation.GetFertility()[Cell], Place = Simulation.GetBiomeSet() ? Simulation.GetBiomeSet()->Get(static_cast<EEvoBiome>(Simulation.GetBiomes()[Cell])).CapacityMultiplier : 1.f;
			const float Least = FMath::Min(FMath::Min(Heat, Moisture), FMath::Min(Soil, Place));
			return Least == Moisture ? LOCTEXT("TooDry", "Too dry for grass") : Least == Heat ? (Off < 0.f ? LOCTEXT("TooCold", "Too cold for grass") : LOCTEXT("TooHot", "Too hot for grass"))
				: Least == Soil ? LOCTEXT("TooPoor", "Soil too poor for grass") : LOCTEXT("TooHarsh", "Nothing but rock and sand");
		}
		if (Grass < 0.35f * Capacity) { return LOCTEXT("Grazed", "Grass almost all eaten"); }
		return Capacity > 0.5f ? LOCTEXT("Pasture", "Grass in plenty") : LOCTEXT("Sparse", "Thin grass");
	}

	/** A field of the world in a few plain words (the whole reading with every number, for the checks: UEvoSimulationSubsystem::DescribeFieldMap). */
	FText ReadField(const UEvoSimulationSubsystem& Simulation, int32 Cell, int32 MapCode)
	{
		const FEvoWorldFields& W = Simulation.GetWorldFields();
		if (!W.Daylight.IsValidIndex(Cell)) { return FText::GetEmpty(); }
		const FEvoWorldFieldSettings& Fields = Simulation.GetConfig()->Fields;
		// On the scale of the legend: the words go with the colours.
		const float Share = Simulation.GetFieldMapValue(MapCode, Cell);
		auto Grade = [Share](const FText& None, const FText& Little, const FText& Some, const FText& Much) { return Share < 0.04f ? None : Share < 0.3f ? Little : Share < 0.65f ? Some : Much; };
		TArray<FText> Parts;
		switch (static_cast<EEvoFieldMap>(MapCode / 16))
		{
		case EEvoFieldMap::Daylight:
			return FText::Format(LOCTEXT("FieldLight", "{0} of full daylight"), FText::AsPercent(W.Daylight[Cell]));
		case EEvoFieldMap::Photoperiod:
		{
			const FText Season = Simulation.DescribeSeason(Cell), Day = FText::Format(LOCTEXT("FieldDay", "Daylight {0} of the time"), FText::AsPercent(Simulation.GetPhotoperiod(Cell)));
			Parts.Add(Season.IsEmpty() ? Day : FText::Format(LOCTEXT("FieldSeason", "{0}, {1}"), EvoTell::Capital(Season), EvoTell::Small(Day)));
			if (Simulation.GetSeasonTilt() > 0.f)
			{
				const float Swing = Simulation.GetSeason(Cell);
				Parts.Add(FText::Format(LOCTEXT("FieldGrowth", "Grass grows {0}, fruit {1}"), EvoPowerWords::Times(FMath::Max(0.05f, 1.f + Fields.Calendar.GrowthSwing * Swing)), EvoPowerWords::Times(FMath::Max(0.05f, 1.f + Fields.Calendar.FruitSwing * Swing))));
			}
			break;
		}
		case EEvoFieldMap::Wind:
		{
			const FVector3f V = W.Wind[Cell];
			if (V.Size() < 0.01f || W.East[Cell].IsNearlyZero()) { return LOCTEXT("FieldCalm", "Calm air"); }
			// Where it blows to, from the east and the north of the place.
			static const FText Towards[] = { LOCTEXT("ToEast", "east"), LOCTEXT("ToNorthEast", "north-east"), LOCTEXT("ToNorth", "north"), LOCTEXT("ToNorthWest", "north-west"),
				LOCTEXT("ToWest", "west"), LOCTEXT("ToSouthWest", "south-west"), LOCTEXT("ToSouth", "south"), LOCTEXT("ToSouthEast", "south-east") };
			const float Turn = FMath::RadiansToDegrees(FMath::Atan2(FVector3f::DotProduct(V, W.North[Cell]), FVector3f::DotProduct(V, W.East[Cell])));
			const FText& Side = Towards[(FMath::RoundToInt(Turn / 45.f) % 8 + 8) % 8];
			Parts.Add(FText::Format(Share < 0.3f ? LOCTEXT("FieldBreeze", "Light wind, towards the {0}") : Share < 0.65f ? LOCTEXT("FieldWind", "Wind towards the {0}") : LOCTEXT("FieldGale", "Strong wind, towards the {0}"), Side));
			const float Chill = Fields.Heat.WindChill * V.Size();
			if (Chill >= 0.5f) { Parts.Add(FText::Format(LOCTEXT("FieldChill", "It feels {0} colder"), EvoPowerWords::Degrees(Chill))); }
			break;
		}
		case EEvoFieldMap::Weather:
		{
			TArray<FText> Sky;
			if (W.Fog[Cell] >= 0.05f) { Sky.Add(FText::Format(LOCTEXT("FieldFog", "fog {0}"), FText::AsPercent(W.Fog[Cell]))); }
			if (W.Rain[Cell] >= 0.05f) { Sky.Add(FText::Format(LOCTEXT("FieldRain", "rain {0}"), FText::AsPercent(W.Rain[Cell]))); }
			if (W.Storm[Cell] >= 0.05f) { Sky.Add(FText::Format(LOCTEXT("FieldStorm", "storm {0}"), FText::AsPercent(W.Storm[Cell]))); }
			if (Sky.IsEmpty()) { return LOCTEXT("FieldClear", "Clear sky"); }
			Parts.Add(EvoTell::Capital(FText::Join(Dots(), Sky)));
			const float Sight = FMath::Max(Fields.Weather.MinSight, 1.f - Fields.Weather.FogSight * W.Fog[Cell] - Fields.Weather.RainSight * W.Rain[Cell]);
			if (Sight < 0.97f) { Parts.Add(FText::Format(LOCTEXT("FieldSight", "Sight of the hunters: {0}"), EvoPowerWords::Times(Sight))); }
			break;
		}
		case EEvoFieldMap::NoiseEmitted:
			return Grade(LOCTEXT("NoiseNone", "Nobody can be heard"), LOCTEXT("NoiseLittle", "A few steps"), LOCTEXT("NoiseSome", "Steps and calls"), LOCTEXT("NoiseMuch", "Many animals can be heard"));
		case EEvoFieldMap::NoiseAmbient:
			return Grade(LOCTEXT("AmbientNone", "Silence: every step is heard"), LOCTEXT("AmbientLittle", "A little noise in the background"), LOCTEXT("AmbientSome", "A noise that covers light steps"), LOCTEXT("AmbientMuch", "A din that covers the steps"));
		case EEvoFieldMap::Scent:
		{
			const int32 Channel = MapCode % 16;
			if (!Fields.Scent.Channels.IsValidIndex(Channel)) { return FText::GetEmpty(); }
			Parts.Add(Grade(LOCTEXT("ScentNone", "No such scent here"), LOCTEXT("ScentLittle", "A faint scent"), LOCTEXT("ScentSome", "A clear scent"), LOCTEXT("ScentMuch", "A strong scent")));
			if (Fields.Scent.Channels[Channel].bTrail && W.TrackInverse.IsValidIndex(Cell) && Share >= 0.04f)
			{
				Parts.Add(FText::Format(LOCTEXT("ScentTrail", "Tracks last {0} s on this ground"), FText::AsNumber(FMath::RoundToInt(Fields.Scent.Channels[Channel].HalfLife / FMath::Max(0.05f, W.TrackInverse[Cell])))));
			}
			break;
		}
		case EEvoFieldMap::Substrate:
		{
			TArray<FText> Grounds, Effects;
			for (int32 K = 0; K < FMath::Min(W.Substrate.Num(), Fields.Substrate.Kinds.Num()); ++K)
			{
				if (W.Substrate[K][Cell] >= 0.05f) { Grounds.Add(FText::Format(LOCTEXT("LayerScore", "{0} {1}"), Fields.Substrate.Kinds[K].DisplayName, FText::AsPercent(W.Substrate[K][Cell]))); }
			}
			Parts.Add(EvoTell::Capital(FText::Join(Dots(), Grounds)));
			auto Add = [&Effects](const FText& Text, float Value) { if (FMath::Abs(Value - 1.f) >= 0.05f) { Effects.Add(FText::Format(Text, EvoPowerWords::Times(Value))); } };
			Add(LOCTEXT("GroundWalk", "walking {0}"), Simulation.GetWalkSpeed(Cell));
			Add(LOCTEXT("GroundEffort", "effort {0}"), Simulation.GetWalkBurn(Cell));
			Add(LOCTEXT("GroundDig", "digging {0}"), Simulation.GetDigEase(Cell));
			Add(LOCTEXT("GroundTracks", "tracks {0}"), W.TrackInverse.IsValidIndex(Cell) ? 1.f / FMath::Max(0.05f, W.TrackInverse[Cell]) : 1.f);
			if (!Effects.IsEmpty()) { Parts.Add(EvoTell::Capital(FText::Join(Dots(), Effects))); }
			break;
		}
		case EEvoFieldMap::FeltTemperature:
			return FText::Format(LOCTEXT("FieldFelt", "Feels like {0}, the air is at {1}"), EvoPowerWords::Degrees(W.FeltTemperature[Cell]), EvoPowerWords::Degrees(Simulation.GetTemperatures()[Cell]));
		case EEvoFieldMap::BodyHeat:
			return Grade(LOCTEXT("BodyNone", "No warm body here"), LOCTEXT("BodyLittle", "A little warmth"), LOCTEXT("BodySome", "Bodies warm the place"), LOCTEXT("BodyMuch", "Many bodies warm the place"));
		default: break;
		}
		return Lines(Parts);
	}

	/** The map shown, in one or two lines. */
	FText ReadLens(const UEvoSimulationSubsystem& Simulation, int32 Cell, const FEvoHeatmapLayer& Map)
	{
		const FEvoCellInfo Info = Simulation.GetCellInfo(Cell);
		switch (Map.Source)
		{
		case EEvoHeatmapSource::Food:
			return Info.bIsWater ? FText::GetEmpty() : FText::Format(LOCTEXT("LensGrass", "Grass: {0}"), Trending(Info.Food, Simulation.GetBiomassCapacity()[Cell] / FMath::Max(1.f, Simulation.GetMaxBiomass())));
		case EEvoHeatmapSource::Trees:
			return Info.bIsWater ? FText::GetEmpty() : FText::Format(LOCTEXT("LensTrees", "Trees: {0}"), Trending(Simulation.GetTreeCover().IsValidIndex(Cell) ? Simulation.GetTreeCover()[Cell] : 0.f, Simulation.GetTreeCapacity(Cell)));
		case EEvoHeatmapSource::Mutation:
			return Info.MutationBoost > 0.05f ? FText::Format(LOCTEXT("LensMutation", "Mutations {0}"), EvoPowerWords::Times(1.f + Info.MutationBoost)) : LOCTEXT("LensNoRays", "Mutations as everywhere");
		case EEvoHeatmapSource::FoodResource:
		{
			const UEvoFoodResource* Food = Simulation.GetFood(Map.FactorIndex);
			if (!Food) { return FText::GetEmpty(); }
			const float Amount = Simulation.GetFoodAmount(Map.FactorIndex, Cell), Potential = Simulation.GetFoodPotential(Map.FactorIndex, Cell);
			if (Potential < 0.5f && Amount < 0.5f) { return FText::Format(LOCTEXT("LensNoFood", "{0}: nothing here"), Food->DisplayName); }
			const FText Stock = Food->Source == EEvoFoodSource::Produced ? FText::Format(LOCTEXT("LensFoodOf", "{0}: {1} of {2}"), Food->DisplayName, FText::AsNumber(FMath::RoundToInt(Amount)), FText::AsNumber(FMath::RoundToInt(Potential)))
				: FText::Format(LOCTEXT("LensFood", "{0}: {1}"), Food->DisplayName, FText::AsNumber(FMath::RoundToInt(Amount)));
			return Simulation.HasConsumer(Map.FactorIndex) ? Stock : FText::Format(LOCTEXT("LensNoConsumer", "{0}. Nobody eats it yet"), Stock);
		}
		case EEvoHeatmapSource::Migration:
			return Simulation.GetEcologyMap(Map.Source)[Cell] > 0.f ? LOCTEXT("LensJourney", "A herd went through here") : LOCTEXT("LensNoJourney", "No journey through here lately");
		case EEvoHeatmapSource::Health:
		{
			const float Ill = Simulation.GetEcologyMap(Map.Source)[Cell];
			return Ill <= 0.f ? LOCTEXT("LensHealthy", "Nobody is ill here") : Ill == 1.f ? LOCTEXT("LensFever", "Fever among those who live here") : LOCTEXT("LensParasites", "Parasites on those who live here");
		}
		case EEvoHeatmapSource::Potential:
		{
			TArray<FText> Parts;
			for (uint8 L = 0; L < EvoLayerCount; ++L)
			{
				const FEvoHabitat* Habitat = Simulation.Habitat(L);
				if (Habitat && Simulation.IsCellLayerOpen(Cell, L)) { Parts.Add(FText::Format(LOCTEXT("LayerScore", "{0} {1}"), Habitat->Name, FText::AsPercent(Simulation.LayerPotential(Cell, L)))); }
			}
			return FText::Join(Dots(), Parts);
		}
		case EEvoHeatmapSource::Refuges:
			return FText::Format(LOCTEXT("LensRefuge", "Refuge for prey: {0}"), FText::AsPercent(FMath::Clamp(Simulation.GetEcologyMap(Map.Source)[Cell], 0.f, 1.f)));
		case EEvoHeatmapSource::Famine:
			return Info.bIsWater ? FText::GetEmpty() : Simulation.HuntingOpportunity(Cell) < 0.5f ? LOCTEXT("LensLowPrey", "Few prey within reach: hunters would go hungry") : LOCTEXT("LensPrey", "Prey within reach of hunters");
		case EEvoHeatmapSource::WorldField:
			return ReadField(Simulation, Cell, Map.FactorIndex);
		default:
			return FText::GetEmpty();
		}
	}
}

FEvoPlaceReading EvoPlace::Read(const UEvoSimulationSubsystem& Simulation, int32 Cell, const FEvoHeatmapLayer* Map)
{
	FEvoPlaceReading Out;
	if (!Simulation.HasWorld() || !Simulation.GetGrid().IsValidCell(Cell)) { return Out; }
	const FEvoCellInfo Info = Simulation.GetCellInfo(Cell);
	Out.Title = Conclude(Simulation, Cell);

	// ---- Where: the biome, the island, what is changing
	const UEvoBiomeSet* Biomes = Simulation.GetBiomeSet();
	Out.Where = Biomes ? Biomes->GetBiomeName(Info.Biome) : FText::GetEmpty();
	const int32 Land = Info.bIsWater ? 0 : Simulation.GetLandSize(Cell);
	if (Land > 0 && Land <= 80) { Out.Where = FText::Format(LOCTEXT("OnIsland", "{0}, on an island of {1} {1}|plural(one=cell,other=cells)"), Out.Where, Land); }
	const float Delta = Info.TargetTemperature - Info.Temperature;
	if (FMath::Abs(Delta) >= 0.5f) { Out.Where = FText::Format(Delta < 0.f ? LOCTEXT("Cooling", "{0}, and it is cooling down") : LOCTEXT("Warming", "{0}, and it is warming up"), Out.Where); }

	// ---- Three gauges
	for (int32 F = 0; F < Simulation.GetNumFactors() && F < Info.FactorValues.Num() && Out.Gauges.Num() < 3; ++F)
	{
		const UEvoEnvironmentFactor* Factor = Simulation.GetFactor(F);
		if (!Factor) { continue; }
		const float Value = Info.FactorValues[F];
		FEvoPlaceReading::FGauge& Gauge = Out.Gauges.AddDefaulted_GetRef();
		Gauge.Factor = Factor->Id;
		Gauge.Value = Factor->FormatValue(Value);
		Gauge.Place = (Value - Factor->HeatmapRamp.Min) / FMath::Max(Factor->HeatmapRamp.Max - Factor->HeatmapRamp.Min, KINDA_SMALL_NUMBER);
		if (Factor->IsA<UEvoTemperatureFactor>()) { Gauge.Scale = EEvoReadingScale::Heat; Gauge.Word = EvoPowerWords::HeatWord(Value); }
		else if (Factor->IsA<UEvoHumidityFactor>()) { Gauge.Scale = EEvoReadingScale::Moisture; Gauge.Word = Info.bIsWater ? LOCTEXT("Sea", "the sea") : EvoPowerWords::MoistureWord(Value); }
		else if (Factor->IsA<UEvoAltitudeFactor>())
		{
			// The scale of the relief goes from the sea floor to the peaks, its shore at two fifths.
			const float Altitude = Simulation.GetAltitudes()[Cell];
			Gauge.Scale = EEvoReadingScale::Relief;
			Gauge.Place = Altitude < 0.f ? 0.4f * FMath::Max(0.f, 1.f + Altitude) : 0.4f + 0.6f * FMath::Min(Altitude, 1.f);
			Gauge.Word = EvoPowerWords::ReliefWord(Altitude);
		}
	}

	if (Map) { Out.Lens = ReadLens(Simulation, Cell, *Map); }

	// ---- What can be eaten, the most energy first
	struct FStock { int32 Food; float Energy; };
	TArray<FStock> Stocks;
	for (int32 F = 0; F < Simulation.GetNumFoods(); ++F)
	{
		const UEvoFoodResource* Food = Simulation.GetFood(F);
		const float Amount = Food ? Simulation.GetFoodAmount(F, Cell) : 0.f;
		if (Food && Amount >= 0.06f * Simulation.GetFoodDisplayMax(F) && Simulation.IsCellLayerOpen(Cell, static_cast<uint8>(Food->Layer))) { Stocks.Add({ F, Amount * Food->EnergyValue }); }
	}
	Stocks.StableSort([](const FStock& A, const FStock& B) { return A.Energy > B.Energy; });
	for (const FStock& Stock : Stocks)
	{
		const UEvoFoodResource* Food = Simulation.GetFood(Stock.Food);
		const FEvoHabitat* Habitat = Simulation.Habitat(static_cast<uint8>(Food->Layer));
		const bool bPlain = !Habitat || Food->Layer == EEvoHabitatLayer::Ground || Food->Layer == EEvoHabitatLayer::Understory || Info.bIsWater;
		Out.Foods.Add({ Food->Id, bPlain ? Food->DisplayName : FText::Format(LOCTEXT("FoodIn", "{0} ({1})"), Food->DisplayName, Habitat->Name.ToLower()) });
	}

	if (Info.CreatureCount > 0)
	{
		Out.Living = Info.PredatorCount > 0 ? FText::Format(LOCTEXT("LivingHunters", "{0} {0}|plural(one=animal,other=animals) here, {1} {1}|plural(one=hunter,other=hunters)"), Info.CreatureCount, Info.PredatorCount)
			: FText::Format(LOCTEXT("Living", "{0} {0}|plural(one=animal,other=animals) here"), Info.CreatureCount);
	}
	Out.Effects = DescribeEffects(Simulation, Cell);
	return Out;
}

bool EvoPlace::CouldLive(const UEvoSimulationSubsystem& Simulation, const FEvoCreature& Animal, int32 Cell)
{
	const FEvoHabitatPerformance Ground = Simulation.EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Cell);
	if (Ground.HealthDamage > 0.f) { return false; }
	const bool bHunts = Animal.Diet != EEvoDiet::Herbivore;
	for (uint8 L = 0; L < EvoLayerCount; ++L)
	{
		if (!Simulation.CanOccupy(Animal, Cell, L) || (L == static_cast<uint8>(EEvoHabitatLayer::Ground) && !Ground.bWalkable)) { continue; }
		if (bHunts && Simulation.HuntingOpportunity(Cell) >= 0.3f) { return true; }
		float Intake = L == static_cast<uint8>(EEvoHabitatLayer::Ground) ? Ground.FoodIntake : 0.f;
		for (const int32 Food : Simulation.GetLayerFoods(L))
		{
			if (Simulation.GetFoodAmount(Food, Cell) >= 0.08f * Simulation.GetFoodDisplayMax(Food)) { Intake = FMath::Max(Intake, Animal.Phenotype.EatRate * Simulation.GetFoodValue(Animal.Phenotype, Animal.Archetype, Food)); }
		}
		const FEvoHabitat* Habitat = Simulation.Habitat(L);
		if (Intake > Ground.EnergyBurn * (Habitat ? FMath::Max(Habitat->BurnScale, 0.1f) : 1.f)) { return true; }
	}
	return false;
}

FText EvoPlace::Describe(const UEvoSimulationSubsystem& Simulation, int32 Cell)
{
	const FEvoPlaceReading Reading = Read(Simulation, Cell);
	if (Reading.Title.IsEmpty()) { return FText::GetEmpty(); }
	const FEvoCellInfo Info = Simulation.GetCellInfo(Cell);
	TArray<FText> Out = { Reading.Title, Reading.Where };
	TArray<FText> Values;
	for (int32 F = 0; F < Simulation.GetNumFactors() && F < Info.FactorValues.Num(); ++F)
	{
		if (const UEvoEnvironmentFactor* Factor = Simulation.GetFactor(F)) { Values.Add(FText::Format(LOCTEXT("LayerScore", "{0} {1}"), Factor->DisplayName, Factor->FormatValue(Info.FactorValues[F]))); }
	}
	Out.Add(FText::Join(Dots(), Values));
	// Where the plants are heading: the delayed effects of a new relief, a new climate or rain.
	Out.Add(FText::Format(LOCTEXT("PlantsLine", "Grass {0} · trees {1} · {2} animals, {3} hunters · mutations {4}"), Trending(Info.Food, Simulation.GetBiomassCapacity()[Cell] / FMath::Max(1.f, Simulation.GetMaxBiomass())),
		Trending(Simulation.GetTreeCover().IsValidIndex(Cell) ? Simulation.GetTreeCover()[Cell] : 0.f, Simulation.GetTreeCapacity(Cell)), FText::AsNumber(Info.CreatureCount), FText::AsNumber(Info.PredatorCount), EvoPowerWords::Times(1.f + Info.MutationBoost)));

	// Every food of the cell: how much is left, in which layer, and what it takes to reach it.
	TArray<FText> Foods;
	for (int32 F = 0; F < Simulation.GetNumFoods(); ++F)
	{
		const UEvoFoodResource* Food = Simulation.GetFood(F);
		if (!Food) { continue; }
		const float Amount = Simulation.GetFoodAmount(F, Cell), Potential = Simulation.GetFoodPotential(F, Cell), Shown = 0.04f * Simulation.GetFoodDisplayMax(F);
		if (Amount < Shown && (Food->Source != EEvoFoodSource::Produced || Potential < Shown)) { continue; }
		const uint8 Layer = static_cast<uint8>(Food->Layer);
		const FEvoHabitat* Habitat = Simulation.Habitat(Layer);
		FText Access;
		if (!Simulation.IsCellLayerOpen(Cell, Layer)) { Access = LOCTEXT("AccessClosed", "closed here"); }
		else if (Habitat && Habitat->Requires != EEvoAdaptation::None)
		{
			const FEvoAdaptationRule* Rule = Simulation.GetConfig()->Adaptations.FindByPredicate([Habitat](const FEvoAdaptationRule& R) { return R.Ability == Habitat->Requires; });
			Access = Rule ? FText::Format(LOCTEXT("AccessNeeds", "needs {0}"), Rule->Name) : FText::GetEmpty();
		}
		else if (Food->Layer == EEvoHabitatLayer::Canopy) { Access = LOCTEXT("AccessClimb", "needs climbing"); }
		else if (Habitat && Habitat->MaxMass < 5.f) { Access = LOCTEXT("AccessSmall", "small bodies only"); }
		// Planted or natural, a food nobody can digest yet says so (who will adopt it, if anyone, is not foretold).
		if (!Simulation.HasConsumer(F)) { Access = Access.IsEmpty() ? LOCTEXT("NoConsumer", "no consumer for now") : FText::Format(LOCTEXT("AccessAndConsumer", "{0}, no consumer for now"), Access); }
		const FText Stock = Potential > 0.f && Food->Source == EEvoFoodSource::Produced ? FText::Format(LOCTEXT("StockOf", "{0}/{1}"), FText::AsNumber(FMath::RoundToInt(Amount)), FText::AsNumber(FMath::RoundToInt(Potential))) : FText::AsNumber(FMath::RoundToInt(Amount));
		Foods.Add(Access.IsEmpty() ? FText::Format(LOCTEXT("FoodEntry", "{0} {1}"), Food->DisplayName, Stock) : FText::Format(LOCTEXT("FoodEntryAccess", "{0} {1} ({2})"), Food->DisplayName, Stock, Access));
	}
	if (!Foods.IsEmpty()) { Out.Add(FText::Join(Dots(), Foods)); }
	if (!Reading.Effects.IsEmpty()) { Out.Add(Reading.Effects); }
	return Lines(Out);
}

FText EvoPlace::DescribeEffects(const UEvoSimulationSubsystem& Simulation, int32 Cell)
{
	// Three readings kept apart: what the player set for good, what will fade by itself, what the Lab is testing.
	const FEvoCellSettings S = Simulation.GetCellSettings(Cell);
	const UEvoSimulationConfig* Config = Simulation.GetConfig();
	auto Signed = [](float Value) { return EvoPowerWords::Signed(Value); };
	TArray<FText> Out, Parts;
	if (FMath::Abs(S.Temperature) >= 0.5f) { Parts.Add(FText::Format(LOCTEXT("SetHeat", "{0} °C"), Signed(S.Temperature))); }
	if (FMath::Abs(S.Humidity) >= 0.01f) { Parts.Add(FText::Format(LOCTEXT("SetMoisture", "moisture {0} points"), Signed(S.Humidity * 100.f))); }
	for (const FEvoPlanting& Planting : Simulation.GetPlantings())
	{
		const float Cover = Simulation.GetPlantingCover(Planting.Id, Cell);
		if (Cover >= 0.01f) { Parts.Add(FText::Format(LOCTEXT("SetPlanted", "{0} planted {1}"), Simulation.GetPlantingName(Planting), FText::AsPercent(Cover))); }
	}
	if (Simulation.GetWindSetting(Cell) != 1.f) { Parts.Add(FText::Format(LOCTEXT("SetWind", "wind {0}"), EvoPowerWords::Times(Simulation.GetWindSetting(Cell)))); }
	if (const float Sky = Simulation.GetWeatherSetting(Cell); Sky != 0.f) { Parts.Add(FText::Format(Sky > 0.f ? LOCTEXT("SetWetter", "wetter skies {0}") : LOCTEXT("SetClearer", "clearer skies {0}"), FText::AsPercent(FMath::Abs(Sky)))); }
	for (int32 K = 0; K < Config->Fields.Substrate.Kinds.Num(); ++K)
	{
		if (Simulation.GetGroundPaint(K, Cell) >= 0.05f) { Parts.Add(FText::Format(LOCTEXT("SetGround", "{0} laid {1}"), Config->Fields.Substrate.Kinds[K].DisplayName, FText::AsPercent(Simulation.GetGroundPaint(K, Cell)))); }
	}
	if (!Parts.IsEmpty()) { Out.Add(FText::Format(LOCTEXT("EffectsLasting", "Set for good: {0}"), FText::Join(Dots(), Parts))); }

	Parts.Reset();
	if (FMath::Abs(S.Rain) >= 0.01f) { Parts.Add(FText::Format(S.Rain > 0.f ? LOCTEXT("PassingRain", "rain {0} points, half gone in {1} s") : LOCTEXT("PassingDrought", "drought {0} points, half gone in {1} s"), Signed(S.Rain * 100.f), FText::AsNumber(FMath::RoundToInt(Config->HumidityOffsetHalfLife)))); }
	if (FMath::Abs(S.Heat) >= 0.5f) { Parts.Add(FText::Format(LOCTEXT("PassingHeat", "fire {0} °C, half gone in {1} s"), Signed(S.Heat), FText::AsNumber(FMath::RoundToInt(Config->TransientTemperatureHalfLife)))); }
	if (FMath::Abs(S.Soil) >= 0.03f) { Parts.Add(FText::Format(LOCTEXT("PassingSoil", "soil {0} points, half gone in {1} min"), Signed(S.Soil * 100.f), FText::AsNumber(FMath::RoundToInt(UE_LN2 / FMath::Max(Config->FertilityRecovery, 1.e-5f) / 60.f)))); }
	if (S.Mutation >= 0.05f) { Parts.Add(FText::Format(LOCTEXT("PassingRays", "mutations, half gone in {0} s"), FText::AsNumber(FMath::RoundToInt(Config->MutationBoostHalfLife)))); }
	TArray<FText> Tests;
	for (const FEvoExperimentZone& Zone : Simulation.GetExperimentZones())
	{
		if (Zone.Cells.Contains(Cell)) { (Zone.bExperiment ? Tests : Parts).Add(FText::Format(LOCTEXT("ZoneLeft", "{0}, back to normal in {1} s"), Zone.Label, FText::AsNumber(FMath::CeilToInt(Zone.Remaining)))); }
	}
	const auto Local = Simulation.GetLocalEffects(Cell);
	if (Simulation.FindZoneAt(Cell))
	{
		TArray<FText>& Where = Tests.IsEmpty() ? Parts : Tests;
		if (FMath::Abs(Local.TemperatureOffset) >= 0.5f) { Where.Add(FText::Format(LOCTEXT("SetHeat", "{0} °C"), Signed(Local.TemperatureOffset))); }
		if (FMath::Abs(Local.HumidityOffset) >= 0.01f) { Where.Add(FText::Format(LOCTEXT("SetMoisture", "moisture {0} points"), Signed(Local.HumidityOffset * 100.f))); }
		if (Local.FoodGrowth != 1.f) { Where.Add(FText::Format(LOCTEXT("ZoneGrowthHere", "growth {0}"), EvoPowerWords::Times(Local.FoodGrowth))); }
		if (Local.HuntingFactor != 1.f) { Where.Add(FText::Format(LOCTEXT("ZoneHuntHere", "hunting {0}"), EvoPowerWords::Times(Local.HuntingFactor))); }
		if (Local.Competition != 1.f) { Where.Add(FText::Format(LOCTEXT("ZoneCrowdHere", "crowding {0}"), EvoPowerWords::Times(Local.Competition))); }
		if (Local.bDarkness) { Where.Add(LOCTEXT("ZoneNightHere", "night")); }
	}
	if (!Parts.IsEmpty()) { Out.Add(FText::Format(LOCTEXT("EffectsPassing", "Passing: {0}"), FText::Join(Dots(), Parts))); }
	if (!Tests.IsEmpty()) { Out.Add(FText::Format(LOCTEXT("EffectsLab", "Lab experiment: {0}"), FText::Join(Dots(), Tests))); }
	return Lines(Out);
}

#undef LOCTEXT_NAMESPACE
