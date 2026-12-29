// Evolution — what can be asked of the planet, its species and its animals.

#include "Simulation/EvoSimulation.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

FEvoEvent* UEvoSimulation::FindMutableEvent(int32 EventId)
{
	return Events.FindByPredicate([EventId](const FEvoEvent& E) { return E.Id == EventId; });
}

int32 UEvoSimulation::GetNumCells() const
{
	return Grid.IsValid() ? Grid->Num() : 0;
}

float UEvoSimulation::GetMaxBiomass() const
{
	return Config ? Config->MaxBiomass : 100.f;
}

float UEvoSimulation::GetTargetTemperature(int32 Cell) const
{
	if (!Temperature.IsValidIndex(Cell))
	{
		return 0.f;
	}
	const float GlobalOffset = PlanetParams.GlobalTemperatureOffset + GlobalTemperatureDrift;
	return BaseTemperature[Cell] + GlobalOffset + TemperatureOffset[Cell] + TransientTemperature[Cell] + ZoneTemperature[Cell];
}

FEvoCellInfo UEvoSimulation::GetCellInfo(int32 Cell) const
{
	FEvoCellInfo Info;
	if (!Temperature.IsValidIndex(Cell))
	{
		return Info;
	}
	Info.Cell = Cell;
	Info.Biome = static_cast<EEvoBiome>(Biome[Cell]);
	Info.bIsWater = Altitude[Cell] < 0.f;
	Info.Altitude = Altitude[Cell];
	Info.Latitude = Grid->GetLatitude(Cell);
	Info.Temperature = Temperature[Cell];
	Info.Fertility = Fertility[Cell];
	Info.MutationBoost = MutationBoost[Cell];
	Info.PredatorCount = PredatorCount[Cell];
	for (const TArray<float>& Values : FactorValues)
	{
		Info.FactorValues.Add(Values[Cell]);
	}
	Info.TargetTemperature = GetTargetTemperature(Cell);
	Info.Humidity = Humidity[Cell];
	Info.Food = Biomass[Cell] / GetMaxBiomass();
	Info.CreatureCount = CreatureCount[Cell];
	return Info;
}

int32 UEvoSimulation::GetSpeciesPopulation(int32 SpeciesId) const
{
	const FEvoSpecies* Found = FindSpecies(SpeciesId);
	return Found ? Found->Population : 0;
}

int32 UEvoSimulation::GetLivingSpeciesCount(int32 MinPopulation) const
{
	int32 Count = 0;
	for (const FEvoSpecies& S : Species)
	{
		Count += (!S.bExtinct && S.Population >= MinPopulation) ? 1 : 0;
	}
	return Count;
}

TArray<int32> UEvoSimulation::GetSpeciesIds(bool bIncludeExtinct) const
{
	TArray<int32> Ids;
	for (const FEvoSpecies& S : Species)
	{
		if (bIncludeExtinct || !S.bExtinct)
		{
			Ids.Add(S.Id);
		}
	}
	return Ids;
}

const FEvoSpecies* UEvoSimulation::FindSpecies(int32 SpeciesId) const
{
	return Species.IsValidIndex(SpeciesId) ? &Species[SpeciesId] : nullptr;
}

bool UEvoSimulation::GetSpecies(int32 SpeciesId, FEvoSpecies& OutSpecies) const
{
	if (const FEvoSpecies* Found = FindSpecies(SpeciesId))
	{
		OutSpecies = *Found;
		return true;
	}
	return false;
}

TArray<int32> UEvoSimulation::GetSpeciesAncestry(int32 SpeciesId) const
{
	TArray<int32> Ancestry;
	// A parent is always older (smaller id) than its daughters: the walk ends at the root.
	for (int32 Id = SpeciesId; Species.IsValidIndex(Id) && (Ancestry.Num() == 0 || Id < Ancestry.Last()); Id = Species[Id].ParentSpeciesId)
	{
		Ancestry.Add(Id);
	}
	return Ancestry;
}

TArray<int32> UEvoSimulation::GetDaughterSpecies(int32 SpeciesId) const
{
	TArray<int32> Daughters;
	for (const FEvoSpecies& S : Species)
	{
		if (S.ParentSpeciesId == SpeciesId && S.Id != SpeciesId)
		{
			Daughters.Add(S.Id);
		}
	}
	return Daughters;
}

const FEvoCreature* UEvoSimulation::FindCreature(int32 CreatureId) const
{
	const int32 Index = FindCreatureIndex(CreatureId);
	return Index != INDEX_NONE ? &Creatures[Index] : nullptr;
}

bool UEvoSimulation::GetCreatureView(int32 CreatureId, FEvoCreatureView& OutView) const
{
	const FEvoCreature* C = FindCreature(CreatureId);
	if (!C)
	{
		return false;
	}
	OutView.Id = C->Id;
	OutView.SpeciesId = C->SpeciesId;
	OutView.Generation = C->Generation;
	OutView.ParentId = C->ParentId;
	OutView.OtherParentId = C->OtherParentId;
	OutView.BirthTime = static_cast<float>(SimTime) - C->Age;
	OutView.MutationDistance = C->MutationDistance;
	OutView.LineageId = Species.IsValidIndex(C->SpeciesId) ? Species[C->SpeciesId].LineageId : INDEX_NONE;
	OutView.Traits.Append(C->Phenotype.Traits, GenomeConfig ? GenomeConfig->NumTraits() : 0);
	OutView.Layer = static_cast<EEvoHabitatLayer>(C->Layer);
	OutView.Climbing = C->Phenotype.Climbing;
	OutView.Body = C->Phenotype.Body;
	OutView.BodyMass = C->Phenotype.BodyMass;
	OutView.Speed = C->Phenotype.Speed;
	OutView.Diet = C->Diet;
	OutView.Archetype = C->Archetype;
	OutView.LitterSize = C->Phenotype.LitterSize;
	OutView.Genome = C->Genome;
	OutView.EnergyRatio = C->Energy / FMath::Max(C->Phenotype.MaxEnergy, 1.f);
	OutView.Health = C->Health;
	OutView.Age = C->Age;
	OutView.Lifespan = C->Phenotype.Lifespan;
	if (TemperatureFactor != INDEX_NONE)
	{
		OutView.ColdLimit = C->Phenotype.Tolerance[TemperatureFactor].Low;
		OutView.HeatLimit = C->Phenotype.Tolerance[TemperatureFactor].High;
	}
	OutView.Cell = C->Cell;
	OutView.State = C->State;
	return true;
}

int32 UEvoSimulation::CountTolerantIndividuals(float InTemperature, bool bCold, int32& OutSpeciesId) const
{
	return CountFactorTolerantIndividuals(TEXT("Temperature"), InTemperature, bCold, OutSpeciesId);
}

int32 UEvoSimulation::CountFactorTolerantIndividuals(FName FactorId, float Value, bool bLowSide, int32& OutSpeciesId) const
{
	OutSpeciesId = INDEX_NONE;
	const int32 FactorIndex = FindFactor(FactorId);
	if (FactorIndex == INDEX_NONE)
	{
		return 0;
	}
	TArray<int32> Counts;
	Counts.Init(0, Species.Num());
	for (const FEvoCreature& C : Creatures)
	{
		const FEvoToleranceWindow& Range = C.Phenotype.Tolerance[FactorIndex];
		const bool bTolerant = bLowSide ? (Range.Low <= Value) : (Range.High >= Value);
		if (bTolerant && Counts.IsValidIndex(C.SpeciesId))
		{
			++Counts[C.SpeciesId];
		}
	}
	int32 Best = 0;
	OutSpeciesId = INDEX_NONE;
	for (int32 Index = 0; Index < Counts.Num(); ++Index)
	{
		if (Counts[Index] > Best)
		{
			Best = Counts[Index];
			OutSpeciesId = Index;
		}
	}
	return Best;
}

int32 UEvoSimulation::GetPopulationByDiet(EEvoDiet Diet) const
{
	int32 Count = 0;
	for (const FEvoCreature& C : Creatures)
	{
		Count += (C.bAlive && C.Diet == Diet) ? 1 : 0;
	}
	return Count;
}

FText UEvoSimulation::GetDeathCauseName(int32 CauseIndex) const
{
	static const FText Fixed[] = {
		NSLOCTEXT("EvoUI", "CauseStarvation", "hunger"), NSLOCTEXT("EvoUI", "CauseOldAge", "old age"), NSLOCTEXT("EvoUI", "CausePredation", "predators"),
		NSLOCTEXT("EvoUI", "CauseCatastrophe", "catastrophes"), NSLOCTEXT("EvoUI", "CauseDisease", "disease") };
	if (CauseIndex >= 0 && CauseIndex < EvoFixedDeathCauses)
	{
		return Fixed[CauseIndex];
	}
	if (CauseIndex == EvoDeath::Development())
	{
		return NSLOCTEXT("EvoUI", "CauseDevelopment", "failed development");
	}
	if (!EvoDeath::IsEnvironment(CauseIndex))
	{
		return FText::GetEmpty();
	}
	const int32 FactorIndex = (CauseIndex - EvoFixedDeathCauses) / 2;
	if (const UEvoEnvironmentFactor* Factor = GetFactor(FactorIndex))
	{
		return ((CauseIndex - EvoFixedDeathCauses) % 2 == 0) ? Factor->LowStressName : Factor->HighStressName;
	}
	return FText::GetEmpty();
}

TArray<FName> UEvoSimulation::MakeFactorLayout() const
{
	TArray<FName> Out;
	for (const UEvoEnvironmentFactor* Factor : Factors) { Out.Add(Factor ? Factor->Id : NAME_None); }
	return Out;
}

int32 UEvoSimulation::FindFactor(FName FactorId) const
{
	return Factors.IndexOfByPredicate([FactorId](const UEvoEnvironmentFactor* Factor) { return Factor && Factor->Id == FactorId; });
}

float UEvoSimulation::GetFactorValue(int32 FactorIndex, int32 Cell) const
{
	return (FactorValues.IsValidIndex(FactorIndex) && FactorValues[FactorIndex].IsValidIndex(Cell)) ? FactorValues[FactorIndex][Cell] : 0.f;
}

TArray<FEvoHeatmapLayer> UEvoSimulation::GetHeatmapLayers() const
{
	TArray<FEvoHeatmapLayer> Layers;
	auto Add = [&Layers, this](const FText& Name, const FText& Legend, EEvoHeatmapSource Source, int32 FactorIndex = INDEX_NONE)
	{
		FEvoHeatmapLayer& Layer = Layers.AddDefaulted_GetRef();
		Layer.Name = Name;
		Layer.Legend = Legend;
		Layer.Source = Source;
		Layer.FactorIndex = FactorIndex;
		// What tools and the interface ask for, whatever the order of the list.
		if (Source == EEvoHeatmapSource::Factor) { Layer.Id = Factors[FactorIndex]->Id; }
		else if (Source == EEvoHeatmapSource::FoodResource) { Layer.Id = Foods[FactorIndex]->Id; }
		else if (Source == EEvoHeatmapSource::WorldField)
		{
			const EEvoFieldMap Map = static_cast<EEvoFieldMap>(FactorIndex / 16);
			const FString Field = StaticEnum<EEvoFieldMap>()->GetNameStringByValue(static_cast<int64>(Map));
			Layer.Id = Map == EEvoFieldMap::Scent ? FName(*FString::Printf(TEXT("%s.%s"), *Field, *Config->Fields.Scent.Channels[FactorIndex % 16].Id.ToString())) : FName(*Field);
		}
		else { Layer.Id = FName(*StaticEnum<EEvoHeatmapSource>()->GetNameStringByValue(static_cast<int64>(Source))); }
	};
	Add(NSLOCTEXT("EvoUI", "HeatBiomes", "Biomes"), NSLOCTEXT("EvoUI", "LegendBiomes", "Biomes (H: next map)"), EEvoHeatmapSource::Biomes);
	for (int32 F = 0; F < Factors.Num(); ++F)
	{
		if (Factors[F] && Factors[F]->bShowHeatmap)
		{
			Add(Factors[F]->DisplayName, Factors[F]->HeatmapLegend, EEvoHeatmapSource::Factor, F);
		}
	}
	Add(NSLOCTEXT("EvoUI", "HeatFood", "Plants"), NSLOCTEXT("EvoUI", "LegendFood", "Food: brown none  >  green plenty"), EEvoHeatmapSource::Food);
	Add(NSLOCTEXT("EvoUI", "HeatTrees", "Forests"), NSLOCTEXT("EvoUI", "LegendTrees", "Tree cover: bare  >  dark green canopy (climbers live there)"), EEvoHeatmapSource::Trees);
	Add(NSLOCTEXT("EvoUI", "HeatDensity", "Density"), NSLOCTEXT("EvoUI", "LegendDensity", "Density: dark empty  >  yellow crowded"), EEvoHeatmapSource::Density);
	Add(NSLOCTEXT("EvoUI", "HeatPredators", "Predators"), NSLOCTEXT("EvoUI", "LegendPredators", "Predators: dark none  >  red many"), EEvoHeatmapSource::Predators);
	Add(NSLOCTEXT("EvoUI", "HeatMutation", "Mutations"), NSLOCTEXT("EvoUI", "LegendMutation", "Mutation rate: dark normal  >  violet boosted by cosmic rays"), EEvoHeatmapSource::Mutation);
	// Food resources last: the maps above keep their numbers (scripts use them).
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		if (Foods[F]->bShowHeatmap && !Foods[F]->bPlanted)
		{
			Add(Foods[F]->DisplayName, Foods[F]->HeatmapLegend, EEvoHeatmapSource::FoodResource, F);
		}
	}
	Add(NSLOCTEXT("EvoUI", "Routes", "Migrations"), NSLOCTEXT("EvoUI", "PathKey", "Latest routes · blue departure to gold arrival"), EEvoHeatmapSource::Migration);
	Add(NSLOCTEXT("EvoUI", "Health", "Health"), NSLOCTEXT("EvoUI", "HealthKey", "Red · fever   Violet · parasites"), EEvoHeatmapSource::Health);
	Add(NSLOCTEXT("EvoUI", "PotentialMap", "Potentials"), NSLOCTEXT("EvoUI", "PotentialKey", "Best open layer · food or prey after crowding and costs · dark low, gold high"), EEvoHeatmapSource::Potential);
	Add(NSLOCTEXT("EvoUI", "Refuges", "Refuges"), NSLOCTEXT("EvoUI", "RefugesKey", "Where prey escape hunters: dark none  >  green trees, burrows, water, sanctuaries"), EEvoHeatmapSource::Refuges);
	Add(NSLOCTEXT("EvoUI", "Famine", "Famine"), NSLOCTEXT("EvoUI", "FamineKey", "For hunters before a release: green prey within reach  >  red famine"), EEvoHeatmapSource::Famine);
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		if (Foods[F]->bShowHeatmap && Foods[F]->bPlanted)
		{
			Add(Foods[F]->DisplayName, Foods[F]->HeatmapLegend, EEvoHeatmapSource::FoodResource, F);
		}
	}
	// Fields of the world (phase 7E), after every other map: the numbers used by the scripts do not move.
	auto AddField = [&Add](const FText& Name, const FText& Legend, EEvoFieldMap Map, int32 Channel = 0)
	{
		Add(Name, Legend, EEvoHeatmapSource::WorldField, static_cast<int32>(Map) * 16 + Channel);
	};
	AddField(NSLOCTEXT("EvoUI", "FieldDaylight", "Daylight"), NSLOCTEXT("EvoUI", "FieldDaylightKey", "Light of the sky: black night  >  white full sun (clouds dim it)"), EEvoFieldMap::Daylight);
	AddField(NSLOCTEXT("EvoUI", "FieldPhotoperiod", "Day length"), NSLOCTEXT("EvoUI", "FieldPhotoperiodKey", "Share of the day in sunlight: dark long nights  >  bright long days"), EEvoFieldMap::Photoperiod);
	AddField(NSLOCTEXT("EvoUI", "FieldWind", "Wind"), NSLOCTEXT("EvoUI", "FieldWindArrowsKey", "Wind speed: dark calm  >  bright strong; the arrows show where it blows"), EEvoFieldMap::Wind);
	AddField(NSLOCTEXT("EvoUI", "FieldWeather", "Weather"), NSLOCTEXT("EvoUI", "FieldWeatherKey", "Grey fog · blue rain · violet storm"), EEvoFieldMap::Weather);
	AddField(NSLOCTEXT("EvoUI", "FieldNoise", "Animal noise"), NSLOCTEXT("EvoUI", "FieldNoiseKey", "Steps and calls: dark silence  >  bright loud"), EEvoFieldMap::NoiseEmitted);
	AddField(NSLOCTEXT("EvoUI", "FieldAmbient", "Ambient noise"), NSLOCTEXT("EvoUI", "FieldAmbientKey", "Waves, rain and thunder that cover other sounds: dark quiet  >  bright loud"), EEvoFieldMap::NoiseAmbient);
	const TArray<FEvoScentChannel>& Scents = Config->Fields.Scent.Channels;
	for (int32 C = 0; C < FMath::Min(Scents.Num(), FEvoWorldFields::MaxScentChannels); ++C)
	{
		AddField(FText::Format(NSLOCTEXT("EvoUI", "FieldScent", "Scent · {0}"), Scents[C].DisplayName), NSLOCTEXT("EvoUI", "FieldScentKey", "Left by its sources, carried by the wind, washed by rain: dark none  >  bright strong"), EEvoFieldMap::Scent, C);
	}
	TArray<FText> Grounds;
	for (const FEvoSubstrateKind& Kind : Config->Fields.Substrate.Kinds) { Grounds.Add(Kind.DisplayName); }
	AddField(NSLOCTEXT("EvoUI", "FieldGround", "Ground"), FText::Join(FText::FromString(TEXT(" · ")), Grounds), EEvoFieldMap::Substrate);
	AddField(NSLOCTEXT("EvoUI", "FieldFelt", "Felt temperature"), NSLOCTEXT("EvoUI", "FieldFeltKey", "Temperature with wind, rain and sun: blue cold  >  red hot"), EEvoFieldMap::FeltTemperature);
	AddField(NSLOCTEXT("EvoUI", "FieldBodyHeat", "Body heat"), NSLOCTEXT("EvoUI", "FieldBodyHeatKey", "Heat given off by the animals: dark none  >  bright many warm bodies"), EEvoFieldMap::BodyHeat);
	return Layers;
}

int32 UEvoSimulation::FindArchetype(const UEvoSpeciesArchetype* Archetype) const
{
	return Archetype ? Archetypes.IndexOfByKey(Archetype) : INDEX_NONE;
}

int32 UEvoSimulation::FindCreatureNearCell(int32 Cell, int32 MaxRings) const
{
	if (!Grid.IsValid() || !Grid->IsValidCell(Cell))
	{
		return INDEX_NONE;
	}

	TArray<int32> Cells, Rings, FirstSteps;
	Grid->GatherRings(Cell, MaxRings, Cells, Rings, FirstSteps);
	TMap<int32, int32> RingOfCell;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		RingOfCell.Add(Cells[Index], Rings[Index]);
	}

	int32 BestId = INDEX_NONE;
	int32 BestRing = MAX_int32;
	for (const FEvoCreature& C : Creatures)
	{
		if (const int32* Ring = RingOfCell.Find(C.Cell))
		{
			if (*Ring < BestRing)
			{
				BestRing = *Ring;
				BestId = C.Id;
			}
		}
	}
	return BestId;
}

void UEvoSimulation::ConsumeDeathRecords(TArray<FEvoDeathRecord>& OutRecords)
{
	OutRecords = MoveTemp(PendingDeaths);
	PendingDeaths.Reset();
}

void UEvoSimulation::ConsumeActionRecords(TArray<FEvoActionRecord>& OutRecords)
{
	OutRecords = MoveTemp(PendingActions);
	PendingActions.Reset();
}
