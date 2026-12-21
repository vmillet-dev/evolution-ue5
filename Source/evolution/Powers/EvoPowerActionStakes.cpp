// Evolution — editing tools (climate, plantings), what each action is about to touch, and the values the player can set.

#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Ecology/EvoLandFeature.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Objectives/EvoLevelDefinition.h"

#define LOCTEXT_NAMESPACE "EvoPowers"

namespace
{
	FText Whole(float Value) { return FText::AsNumber(FMath::RoundToInt(Value)); }
	FText Signed(float Value)
	{
		FNumberFormattingOptions Options;
		Options.AlwaysSign = true;
		return FText::AsNumber(FMath::RoundToInt(Value), &Options);
	}
	FText Percent(float Value) { return FText::AsPercent(FMath::RoundToFloat(Value * 100.f) / 100.f); }
	FText Minutes(float Seconds) { return FText::AsNumber(FMath::RoundToFloat(Seconds / 6.f) / 10.f); }

	/** Mean of a per-cell quantity over the zone. */
	float Mean(const TArray<int32>& Cells, TFunctionRef<float(int32)> Value)
	{
		float Sum = 0.f;
		for (const int32 Cell : Cells) { Sum += Value(Cell); }
		return Cells.IsEmpty() ? 0.f : Sum / Cells.Num();
	}
}

void UEvoPowerAction::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& OutSettings) const {}
void UEvoPowerAction::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) {}

// ------------------------------------------------------------------------------------------------
// Sea level

void UEvoAction_SeaLevel::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	const auto* Sim = UEvoSimulationSubsystem::Get(Powers);
	if (!Sim || !Sim->GetConfig()) { return; }
	const float Meters = Sim->GetMetersPerAltitude();
	const float Limit = Sim->GetConfig()->MaxSeaLevelChange * Meters;
	Out.Emplace(FText::Format(LOCTEXT("SeaTarget", "Sea level {0} m"), Signed(Powers->GetSeaTarget() * Meters)), Powers->GetSeaTarget() * Meters, -Limit, Limit, StepMeters);
}

void UEvoAction_SeaLevel::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	if (const auto* Sim = UEvoSimulationSubsystem::Get(Powers)) { Powers->SetSeaTarget(Value / Sim->GetMetersPerAltitude()); }
}

// ------------------------------------------------------------------------------------------------
// Local climate

bool UEvoAction_SetClimate::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	if (!bTemperature && !bHumidity)
	{
		OutReason = LOCTEXT("ClimateNothing", "Choose a temperature or a moisture to set.");
		return false;
	}
	return true;
}

void UEvoAction_SetClimate::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->SetClimateTowards(Cells, Weights, bTemperature ? &Temperature : nullptr, bHumidity ? &Humidity : nullptr, Share * Context.Strength);
}

void UEvoAction_SetClimate::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const int32 Cell = Context.CenterCell;
	const FEvoCellInfo Info = Sim->GetCellInfo(Cell);
	if (bTemperature)
	{
		Stakes.Facts.Add(FText::Format(LOCTEXT("ClimateTemperature", "{0} °C now, tends to {1} °C, aim {2} °C"),
			Whole(Info.Temperature), Whole(Sim->GetSettledTemperature(Cell)), Whole(Temperature)));
	}
	if (bHumidity)
	{
		Stakes.Facts.Add(Info.bIsWater ? LOCTEXT("ClimateSea", "the sea keeps its moisture")
			: FText::Format(LOCTEXT("ClimateHumidity", "moisture {0} now, tends to {1}, aim {2}"), Percent(Info.Humidity), Percent(Sim->GetSettledHumidity(Cell)), Percent(Humidity)));
	}
	Stakes.Facts.Add(LOCTEXT("ClimateLasting", "lasts until you change it"));
	Stakes.Possible.Add(LOCTEXT("ClimatePossible", "Grass, trees and food may move to another balance, and animals leave what they no longer tolerate."));
}

void UEvoAction_SetClimate::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	Out.Emplace(bTemperature ? FText::Format(LOCTEXT("AimTemperature", "Temperature {0} °C"), Whole(Temperature)) : LOCTEXT("AimTemperatureOff", "Temperature unchanged"), Temperature, -30.f, 45.f, 1.f);
	Out.Emplace(bHumidity ? FText::Format(LOCTEXT("AimHumidity", "Moisture {0}"), Percent(Humidity)) : LOCTEXT("AimHumidityOff", "Moisture unchanged"), Humidity, 0.f, 1.f, 0.05f);
	const FText Both = LOCTEXT("SetBoth", "Sets both"), Heat = LOCTEXT("SetHeat", "Sets temperature only"), Wet = LOCTEXT("SetWet", "Sets moisture only");
	const float Mode = bTemperature && bHumidity ? 0.f : bTemperature ? 1.f : 2.f;
	Out.Emplace(Mode == 0.f ? Both : Mode == 1.f ? Heat : Wet, Mode, 0.f, 2.f, 1.f, true);
}

void UEvoAction_SetClimate::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	if (Index == 0) { Temperature = Value; bTemperature = true; }
	else if (Index == 1) { Humidity = Value; bHumidity = true; }
	else { bTemperature = Value < 1.5f; bHumidity = Value != 1.f; }
}

// ------------------------------------------------------------------------------------------------
// Plantings

bool UEvoAction_Plant::CanApply_Implementation(const FEvoPowerContext& Context, FText& OutReason) const
{
	const FEvoPlanting* P = Context.Simulation->FindPlanting(Planting);
	if (!P)
	{
		OutReason = LOCTEXT("PlantUnknown", "This planet does not know this plant.");
		return false;
	}
	if (Amount < 0.f) { return true; }
	for (const int32 Cell : Context.Cells)
	{
		if (Context.Simulation->GetPlantingSuitability(*P, Cell) >= 0.05f) { return true; }
	}
	OutReason = FText::Format(LOCTEXT("PlantNowhere", "{0} cannot take root here: the climate or the ground does not suit it."), Context.Simulation->GetPlantingName(*P));
	return false;
}

void UEvoAction_Plant::Apply_Implementation(const FEvoPowerContext& Context) const
{
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Context.Simulation->Plant(Planting, Cells, Weights, Amount * Context.Strength);
}

void UEvoAction_Plant::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const FEvoPlanting* P = Sim->FindPlanting(Planting);
	if (!P) { return; }
	const float Cover = Mean(Context.Cells, [&](int32 Cell) { return Sim->GetPlantingCover(Planting, Cell); });
	const float Allowed = Mean(Context.Cells, [&](int32 Cell) { return Sim->GetPlantingSuitability(*P, Cell); });
	Stakes.Facts.Add(FText::Format(LOCTEXT("PlantCover", "{0}: planted {1}, the place allows {2}"), Sim->GetPlantingName(*P), Percent(Cover), Percent(Allowed)));
	if (const UEvoFoodResource* Food = Sim->GetFood(P->Food))
	{
		Stakes.Facts.Add(LOCTEXT("PlantSeedling", "starts as seedlings, grows and grows back like the other foods"));
		Stakes.Possible.Add(Sim->HasConsumer(P->Food) ? LOCTEXT("PlantEaten", "Animals able to digest it may settle here.")
			: LOCTEXT("PlantNobody", "No animal can digest it for now: it feeds nobody until a body adapts, if one ever does."));
	}
	else if (const UEvoLandFeature* Feature = Sim->GetFeature(P->Feature))
	{
		if (Feature->HuntingFactor < 1.f)
		{
			Stakes.Facts.Add(FText::Format(LOCTEXT("PlantCoverHunt", "hunts up to {0} less successful"), Percent(1.f - Feature->HuntingFactor)));
			Stakes.Possible.Add(LOCTEXT("PlantHungry", "Prey may gather here, and hunters go hungry."));
		}
		if (Feature->DiseaseFactor < 1.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("PlantHeal", "fever and parasites up to {0} rarer"), Percent(1.f - Feature->DiseaseFactor))); }
		if (Feature->StressFactor < 1.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("PlantShelter", "climate felt up to {0} less"), Percent(1.f - Feature->StressFactor))); }
		if (Feature->GrassFactor < 1.f) { Stakes.Possible.Add(FText::Format(LOCTEXT("PlantRoom", "It takes up to {0} of the room of the grass."), Percent(1.f - Feature->GrassFactor))); }
	}
}

// ------------------------------------------------------------------------------------------------
// Climate, plants and soil

void UEvoAction_ModifyTemperature::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const float Target = Sim->GetTargetTemperature(Context.CenterCell), Delta = DeltaCelsius * Context.Strength;
	Stakes.Facts.Add(FText::Format(LOCTEXT("TemperatureStakes", "{0} °C now, target {1} °C → {2} °C"),
		Whole(Sim->GetTemperatures()[Context.CenterCell]), Whole(Target), Whole(Target + Delta)));
	Stakes.Facts.Add(bTransient ? FText::Format(LOCTEXT("HalfLife", "fades by half in {0} s"), Whole(Sim->GetConfig()->TransientTemperatureHalfLife)) : LOCTEXT("ClimateLasting", "lasts until you change it"));
	if (!bTransient) { Stakes.Possible.Add(LOCTEXT("TemperaturePossible", "Plants follow the new climate slowly; animals outside their comfort may leave or weaken.")); }
}

void UEvoAction_ModifyHumidity::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const float Now = Sim->GetHumidities()[Context.CenterCell];
	Stakes.Facts.Add(FText::Format(LOCTEXT("HumidityStakes", "moisture {0} now, {1}{2} points"), Percent(Now), Delta > 0.f ? FText::FromString(TEXT("+")) : FText::GetEmpty(), Whole(Delta * Context.Strength * 100.f)));
	Stakes.Facts.Add(FText::Format(LOCTEXT("HalfLife", "fades by half in {0} s"), Whole(Sim->GetConfig()->HumidityOffsetHalfLife)));
	Stakes.Possible.Add(Delta > 0.f ? LOCTEXT("RainPossible", "Grass and trees may grow while the rain lasts.") : LOCTEXT("DroughtPossible", "Grass and trees may thin out; food may run short."));
}

void UEvoAction_ModifyFertility::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const float Now = Mean(Context.Cells, [Sim](int32 Cell) { return Sim->GetFertility()[Cell]; });
	Stakes.Facts.Add(FText::Format(LOCTEXT("FertilityStakes", "fertility {0} → {1}, back to normal by half in {2} min"),
		Percent(Now), Percent(FMath::Clamp(Now + Delta * Context.Strength, 0.f, 1.f)), Minutes(UE_LN2 / FMath::Max(Sim->GetConfig()->FertilityRecovery, 1.e-5f))));
}

void UEvoAction_AddPlants::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const float MaxGrass = FMath::Max(Sim->GetMaxBiomass(), 1.f);
	const float Now = Mean(Context.Cells, [&](int32 Cell) { return Sim->GetBiomass()[Cell] / MaxGrass; });
	const float Allowed = Mean(Context.Cells, [&](int32 Cell) { return Sim->GetBiomassCapacity()[Cell] / MaxGrass; });
	const float Trees = Mean(Context.Cells, [&](int32 Cell) { return Sim->GetTreeCover()[Cell]; });
	if (CapacityFraction > 0.f)
	{
		Stakes.Facts.Add(FText::Format(LOCTEXT("GrassStakes", "grass {0} → {1}, the climate keeps {2}"),
			Percent(Now), Percent(FMath::Max(Now, FMath::Min(Now + CapacityFraction * Context.Strength, Density))), Percent(Allowed)));
		if (Now + CapacityFraction * Context.Strength > Allowed + 0.05f) { Stakes.Possible.Add(LOCTEXT("GrassWither", "What the climate cannot keep withers.")); }
	}
	else
	{
		Stakes.Facts.Add(FText::Format(LOCTEXT("BurnStakes", "grass {0}, trees {1}: up to {2} lost"), Percent(Now), Percent(Trees), Percent(FMath::Min(1.f, BurnFraction * Context.Strength))));
		// The footprint is the zone the fire really takes, spread downwind (phase 7E-2), the same Apply burns.
		TArray<int32> Cells, Fire;
		TArray<float> Weights, Strengths;
		GetZone(Context, Cells, Weights);
		Sim->ComputeFireZone(Cells, Weights, Fire, Strengths);
		if (Fire.Num() > Cells.Num())
		{
			Stakes.Facts.Add(FText::Format(LOCTEXT("BurnWind", "the wind carries the fire over {0} more {0}|plural(one=cell,other=cells)"), Fire.Num() - Cells.Num()));
		}
		Stakes.Cells = MoveTemp(Fire);
		Stakes.Weights = MoveTemp(Strengths);
	}
}

void UEvoAction_AddPlants::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	if (bAdjustableDensity) { Out.Emplace(FText::Format(LOCTEXT("Density", "Density {0}"), Percent(Density)), Density, 0.1f, 1.f, 0.1f); }
}

void UEvoAction_AddPlants::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) { Density = Value; }

void UEvoAction_GrowTrees::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const float Now = Mean(Context.Cells, [Sim](int32 Cell) { return Sim->GetTreeCover()[Cell]; });
	const float Allowed = Mean(Context.Cells, [Sim](int32 Cell) { return Sim->GetTreeCapacity(Cell); });
	Stakes.Facts.Add(FText::Format(LOCTEXT("TreeStakes", "trees {0} → {1}, the climate keeps {2}"),
		Percent(Now), Percent(FMath::Max(Now, FMath::Min(Now + Amount * Context.Strength, Density))), Percent(Allowed)));
	Stakes.Possible.Add(LOCTEXT("TreePossible", "Shade may push the grass back; a dense cover opens the canopy to climbers."));
}

void UEvoAction_GrowTrees::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	if (bAdjustableDensity) { Out.Emplace(FText::Format(LOCTEXT("Density", "Density {0}"), Percent(Density)), Density, 0.1f, 1.f, 0.1f); }
}

void UEvoAction_GrowTrees::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) { Density = Value; }

// ------------------------------------------------------------------------------------------------
// Life

void UEvoAction_MutationBoost::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const float Now = 1.f + Sim->GetMutationBoost()[Context.CenterCell];
	Stakes.Facts.Add(FText::Format(LOCTEXT("MutationStakes", "mutations ×{0} → ×{1}, fades by half in {2} s"),
		FText::AsNumber(FMath::RoundToFloat(Now * 10.f) / 10.f), FText::AsNumber(FMath::RoundToFloat((Now + Boost) * 10.f) / 10.f), Whole(Sim->GetConfig()->MutationBoostHalfLife)));
	Stakes.Possible.Add(LOCTEXT("MutationPossible", "Births here may vary more, for better or worse."));
}

void UEvoAction_Epidemic::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	Stakes.Facts.Add(FText::Format(LOCTEXT("EpidemicStakes", "up to {0} of a crowded, uniform herd dies"), Percent(Severity)));
}

void UEvoAction_Cull::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	Stakes.Facts.Add(FText::Format(LOCTEXT("CullStakes", "kills up to {0} of the animals"), Percent(Fraction)));
}

void UEvoAction_IntroduceSpecies::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSpeciesArchetype* Kind = Archetype.Get() ? Archetype.Get() : Context.Simulation->GetArchetype(0);
	const bool bHunter = Kind && Kind->Diet != EEvoDiet::Herbivore;
	Stakes.Facts.Add(FText::Format(bHunter ? LOCTEXT("ReleaseHunters", "{0} hunters of a new species") : LOCTEXT("ReleaseGrazers", "{0} grazers of a new species"), Count));
	Stakes.Possible.Add(bHunter ? LOCTEXT("HuntersPossible", "The herds around may shrink, scatter, or adapt.") : LOCTEXT("GrazersPossible", "They share the grass with those already here."));
}

// ------------------------------------------------------------------------------------------------
// Temporary zones and blessings

void UEvoAction_ExperimentZone::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	Stakes.Facts.Add(FText::Format(LOCTEXT("ZoneDuration", "for {0} min, then back to normal"), Minutes(Duration)));
	if (TemperatureOffset != 0.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("ZoneHeat", "{0} °C at the centre"), Signed(TemperatureOffset))); }
	if (HumidityOffset != 0.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("ZoneWet", "moisture {0} points"), Signed(HumidityOffset * 100.f))); }
	if (FoodGrowth != 1.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("ZoneGrowth", "growth ×{0}"), FText::AsNumber(FoodGrowth))); }
	if (HuntingFactor != 1.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("ZoneHunt", "hunting ×{0}"), FText::AsNumber(HuntingFactor))); }
	if (Competition != 1.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("ZoneCrowd", "crowding ×{0}"), FText::AsNumber(Competition))); }
	if (bDarkness) { Stakes.Facts.Add(LOCTEXT("ZoneDark", "night inside")); }
	if (FrontStart > 0.f)
	{
		Stakes.Facts.Add(FText::Format(LOCTEXT("ZoneFront", "the front advances from {0} to {1} cells, then retreats"), Whole(FrontStart), Whole(Context.Power ? Context.Power->RadiusCells : 0.f)));
		Stakes.Possible.Add(LOCTEXT("FrontPossible", "Herds may flee ahead of the ice; the ground it leaves is more fertile."));
	}
}

void UEvoAction_ExperimentZone::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	if (!bAdjustable) { return; }
	const UEvoPowerDefinition* Tool = GetTypedOuter<UEvoPowerDefinition>();
	Out.Emplace(FText::Format(LOCTEXT("LabTemperature", "Heat Δ {0} °C"), Signed(TemperatureOffset)), TemperatureOffset, -15.f, 15.f, 5.f);
	Out.Emplace(FText::Format(LOCTEXT("LabHum", "Moisture Δ {0}"), Percent(HumidityOffset)), HumidityOffset, -0.6f, 0.6f, 0.3f);
	Out.Emplace(FText::Format(LOCTEXT("LabFood", "Growth ×{0}"), FText::AsNumber(FoodGrowth)), FoodGrowth, 0.f, 2.f, 0.5f);
	Out.Emplace(FText::Format(LOCTEXT("LabHunt", "Hunt ×{0}"), FText::AsNumber(HuntingFactor)), HuntingFactor, 0.f, 2.f, 0.5f);
	Out.Emplace(FText::Format(LOCTEXT("LabCrowd", "Crowding ×{0}"), FText::AsNumber(Competition)), Competition, 0.f, 2.f, 0.5f);
	Out.Emplace(FText::Format(LOCTEXT("LabTime", "{0} min"), FText::AsNumber(Duration / 60.f)), Duration, 60.f, 600.f, 60.f);
	if (Tool) { Out.Emplace(FText::Format(LOCTEXT("LabSize", "Radius {0}"), FText::AsNumber(Tool->RadiusCells)), Tool->RadiusCells, 1.f, 6.f, 1.f); }
}

void UEvoAction_ExperimentZone::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	switch (Index)
	{
	case 0: TemperatureOffset = Value; break;
	case 1: HumidityOffset = Value; break;
	case 2: FoodGrowth = Value; break;
	case 3: HuntingFactor = Value; break;
	case 4: Competition = Value; break;
	case 5: Duration = Value; break;
	case 6: if (UEvoPowerDefinition* Tool = GetTypedOuter<UEvoPowerDefinition>()) { Tool->RadiusCells = Value; } break;
	}
}

void UEvoAction_Blessing::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	Stakes.Facts.Add(FText::Format(LOCTEXT("BlessingStakes", "for {0} min, the most common lineage here"), Minutes(Duration)));
	Stakes.Possible.Add(LOCTEXT("BlessingPossible", "Only variation that already exists can spread."));
}

void UEvoAction_Blessing::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	const auto* Sim = UEvoSimulationSubsystem::Get(Powers);
	const auto* Genome = Sim ? Sim->GetGenomeConfig() : nullptr;
	const int32 Index = Genome ? Genome->FindGene(Gene) : INDEX_NONE;
	if (Index != INDEX_NONE)
	{
		Out.Emplace(FText::Format(LOCTEXT("LabBless", "Favour {0}  ›"), Genome->Genes[Index].DisplayName), float(Index), 0.f, float(Genome->NumGenes() - 1), 1.f, true);
	}
}

void UEvoAction_Blessing::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	const auto* Sim = UEvoSimulationSubsystem::Get(Powers);
	const auto* Genome = Sim ? Sim->GetGenomeConfig() : nullptr;
	if (Genome && Genome->NumGenes() > 0) { Gene = Genome->Genes[FMath::Clamp(FMath::RoundToInt(Value), 0, Genome->NumGenes() - 1)].Id; }
}

#undef LOCTEXT_NAMESPACE
