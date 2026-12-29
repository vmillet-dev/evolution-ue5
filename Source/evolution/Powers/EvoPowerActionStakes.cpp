// Evolution — editing tools (climate, plantings), what each action is about to touch, and the values the player can set.
// Stakes are facts of the moment: what the cells hold, what the gesture brings them to, who lives there and what these animals bear.
// What may follow is worded as a possibility, never announced.

#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerWords.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Ecology/EvoLandFeature.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Simulation/EvoLevelDefinition.h"

#define LOCTEXT_NAMESPACE "EvoPowers"

namespace
{
	using namespace EvoPowerWords;

	/** The animals of the footprint are compared with the value each of their cells is brought to. */
	void Aim(const UEvoSimulationSubsystem& Sim, FEvoStakes& Stakes, FName Factor, TConstArrayView<int32> Cells, TFunctionRef<float(int32)> After)
	{
		const int32 Index = Sim.FindFactor(Factor);
		if (Index == INDEX_NONE) { return; }
		FEvoStakesAim& Out = Stakes.Aims.AddDefaulted_GetRef();
		Out.Factor = Index;
		for (int32 I = 0; I < Cells.Num(); ++I) { Out.Values.Add(Cells[I], After(I)); }
	}

	FText Lasting() { return LOCTEXT("ClimateLasting", "Lasts until you change it"); }
	FText HalfLife(float Seconds) { return FText::Format(LOCTEXT("HalfLife", "Fades by half in {0} s"), Number(Seconds)); }

	FEvoToolSetting DensitySetting(float Density)
	{
		return FEvoToolSetting(LOCTEXT("DensityName", "Density"), Percent(Density), Density, 0.1f, 1.f, 0.1f, 200.f);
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
	const float Target = Powers->GetSeaTarget() * Meters;
	FEvoToolSetting& Level = Out.Emplace_GetRef(LOCTEXT("SeaName", "Level of the sea"),
		FText::Format(LOCTEXT("SeaReading", "{0} m"), FMath::RoundToInt(Target) == 0 ? Number(0.f) : Signed(FMath::RoundToFloat(Target))), Target, -Limit, Limit, StepMeters, 360.f);
	Level.Neutral = Sim->GetSeaLevel() * Meters;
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
	const FEvoCellInfo Info = Sim->GetCellInfo(Context.CenterCell);
	if (bTemperature)
	{
		Stakes.Changes.Add(Heat(Info.Temperature, Temperature));
		Aim(*Sim, Stakes, TEXT("Temperature"), Context.Cells, [this](int32) { return Temperature; });
	}
	if (bHumidity)
	{
		if (Info.bIsWater) { Stakes.Facts.Add(LOCTEXT("ClimateSea", "The sea keeps its moisture")); }
		else { Stakes.Changes.Add(Moisture(Info.Humidity, Humidity)); }
		Aim(*Sim, Stakes, TEXT("Humidity"), Context.Cells, [&](int32 I) { return Sim->GetAltitudes()[Context.Cells[I]] < 0.f ? 1.f : Humidity; });
	}
	Stakes.Facts.Add(Lasting());
	Stakes.Possible.Add(LOCTEXT("ClimatePossible", "Grass, trees and food may move to another balance, and animals leave what they no longer tolerate."));
}

void UEvoAction_SetClimate::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	const FText Unchanged = LOCTEXT("AimUnchanged", "unchanged");
	FEvoToolSetting& Warmth = Out.Emplace_GetRef(LOCTEXT("TemperatureName", "Temperature"), bTemperature ? Degrees(Temperature) : Unchanged, Temperature, -30.f, 45.f, 1.f, 270.f);
	Warmth.Scale = EEvoReadingScale::Heat;
	Warmth.bOptional = true;
	Warmth.bOff = !bTemperature;
	FEvoToolSetting& Water = Out.Emplace_GetRef(LOCTEXT("MoistureName", "Moisture"), bHumidity ? Percent(Humidity) : Unchanged, Humidity, 0.f, 1.f, 0.05f, 220.f);
	Water.Scale = EEvoReadingScale::Moisture;
	Water.bOptional = true;
	Water.bOff = !bHumidity;
}

void UEvoAction_SetClimate::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	if (Index == 0) { Temperature = Value; bTemperature = true; }
	else if (Index == 1) { Humidity = Value; bHumidity = true; }
}

void UEvoAction_SetClimate::ToggleSetting(UEvoPowerSubsystem* Powers, int32 Index)
{
	// One of the two at least is set: a tool that changes nothing helps nobody.
	if (Index == 0) { bTemperature = !bTemperature; bHumidity |= !bTemperature; }
	else if (Index == 1) { bHumidity = !bHumidity; bTemperature |= !bHumidity; }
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
	int32 Alive = 0;
	for (const int32 Cell : Context.Cells) { Alive += Sim->GetPlantingSuitability(*P, Cell) >= 0.05f ? 1 : 0; }
	if (Alive == 0)
	{
		Stakes.Title = LOCTEXT("PlantNoRoot", "Nothing takes root here");
		Stakes.Facts.Add(LOCTEXT("PlantNoRootWhy", "The climate or the ground does not suit it"));
		return;
	}
	Stakes.Title = Alive < Context.Cells.Num() ? FText::Format(LOCTEXT("PlantSome", "Takes root on {0} of {1} cells"), Alive, Context.Cells.Num()) : LOCTEXT("PlantAll", "Takes root everywhere here");
	Stakes.Facts.Add(FText::Format(LOCTEXT("PlantCover", "Planted so far {0}, the place allows {1}"), Percent(Cover), Percent(Allowed)));
	if (const UEvoFoodResource* Food = Sim->GetFood(P->Food))
	{
		Stakes.Facts.Add(LOCTEXT("PlantSeedling", "Starts as seedlings, then grows back like the other foods"));
		Stakes.Possible.Add(Sim->HasConsumer(P->Food) ? LOCTEXT("PlantEaten", "Animals able to digest it may settle here.")
			: LOCTEXT("PlantNobody", "No animal can digest it for now: it feeds nobody until a body adapts, if one ever does."));
	}
	else if (const UEvoLandFeature* Feature = Sim->GetFeature(P->Feature))
	{
		if (Feature->HuntingFactor < 1.f)
		{
			Stakes.Facts.Add(FText::Format(LOCTEXT("PlantCoverHunt", "Hunts up to {0} less successful"), Percent(1.f - Feature->HuntingFactor)));
			Stakes.Possible.Add(LOCTEXT("PlantHungry", "Prey may gather here, and hunters go hungry."));
		}
		if (Feature->DiseaseFactor < 1.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("PlantHeal", "Fever and parasites up to {0} rarer"), Percent(1.f - Feature->DiseaseFactor))); }
		if (Feature->StressFactor < 1.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("PlantShelter", "Climate felt up to {0} less"), Percent(1.f - Feature->StressFactor))); }
		if (Feature->GrassFactor < 1.f) { Stakes.Possible.Add(FText::Format(LOCTEXT("PlantRoom", "It takes up to {0} of the room of the grass."), Percent(1.f - Feature->GrassFactor))); }
	}
}

// ------------------------------------------------------------------------------------------------
// Climate, plants and soil

void UEvoAction_ModifyTemperature::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	const float Delta = DeltaCelsius * Context.Strength;
	const TArray<float>& Now = Sim->GetTemperatures();
	// A passing heat is felt at once; a lasting change moves the temperature the place tends to.
	auto After = [&](int32 Cell, float Weight) { return (bTransient ? Now[Cell] : Sim->GetTargetTemperature(Cell)) + Delta * Weight; };
	Stakes.Changes.Add(Heat(Now[Context.CenterCell], After(Context.CenterCell, 1.f)));
	Aim(*Sim, Stakes, TEXT("Temperature"), Cells, [&](int32 I) { return After(Cells[I], Weights[I]); });
	if (bTransient) { Stakes.Facts.Add(FText::Format(LOCTEXT("PassingHeat", "Up to {0}, half gone in {1} s"), Degrees(Delta, true), Number(Sim->GetConfig()->TransientTemperatureHalfLife))); }
	else
	{
		Stakes.Facts.Add(LOCTEXT("ClimateSlow", "The land follows little by little, and stays so"));
		Stakes.Possible.Add(LOCTEXT("TemperaturePossible", "Plants follow the new climate slowly; animals outside their comfort may leave or weaken."));
	}
}

void UEvoAction_ModifyHumidity::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	const TArray<float>& Now = Sim->GetHumidities();
	auto After = [&](int32 Cell, float Weight) { return Sim->GetAltitudes()[Cell] < 0.f ? 1.f : FMath::Clamp(Now[Cell] + Delta * Context.Strength * Weight, 0.f, 1.f); };
	Stakes.Changes.Add(Moisture(Now[Context.CenterCell], After(Context.CenterCell, 1.f)));
	Aim(*Sim, Stakes, TEXT("Humidity"), Cells, [&](int32 I) { return After(Cells[I], Weights[I]); });
	Stakes.Facts.Add(HalfLife(Sim->GetConfig()->HumidityOffsetHalfLife));
	Stakes.Possible.Add(Delta > 0.f ? LOCTEXT("RainPossible", "Grass and trees may grow while the rain lasts.") : LOCTEXT("DroughtPossible", "Grass and trees may thin out; food may run short."));
}

void UEvoAction_ModifyFertility::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const float Now = Mean(Context.Cells, [Sim](int32 Cell) { return Sim->GetFertility()[Cell]; });
	const float After = FMath::Clamp(Now + Delta * Context.Strength, 0.f, 1.f);
	// Sowing leaves a little compost: said only when the soil is what the tool is for.
	if (FMath::Abs(Delta) < 0.1f) { return; }
	Stakes.Changes.Add(Change(LOCTEXT("SoilName", "Rich soil"), Percent(Now), Percent(After)));
	Stakes.Facts.Add(FText::Format(LOCTEXT("SoilBack", "The soil is halfway back to normal in {0}"), Minutes(UE_LN2 / FMath::Max(Sim->GetConfig()->FertilityRecovery, 1.e-5f))));
	if (Stakes.Possible.IsEmpty())
	{
		Stakes.Possible.Add(Delta > 0.f ? LOCTEXT("SoilRicher", "Grass, trees and tubers may do better for a while.") : LOCTEXT("SoilPoorer", "Grass and trees may thin out, and burrows close."));
	}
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
		Stakes.Changes.Add(Change(LOCTEXT("GrassName", "Grass"), Percent(Now), Percent(FMath::Max(Now, FMath::Min(Now + CapacityFraction * Context.Strength, Density)))));
		Stakes.Facts.Add(FText::Format(LOCTEXT("ClimateKeeps", "The climate keeps {0} of it"), Percent(Allowed)));
		if (Now + CapacityFraction * Context.Strength > Allowed + 0.05f) { Stakes.Possible.Add(LOCTEXT("GrassWither", "What the climate cannot keep withers.")); }
	}
	else
	{
		Stakes.Facts.Add(FText::Format(LOCTEXT("BurnStakes", "Up to {0} of the grass and trees lost"), Percent(FMath::Min(1.f, BurnFraction * Context.Strength))));
		// The footprint is the zone the fire really takes, spread downwind (phase 7E-2), the same Apply burns.
		TArray<int32> Cells, Fire;
		TArray<float> Weights, Strengths;
		GetZone(Context, Cells, Weights);
		Sim->ComputeFireZone(Cells, Weights, Fire, Strengths);
		if (Fire.Num() > Cells.Num() && Trees + Now > 0.01f)
		{
			Stakes.Facts.Add(FText::Format(LOCTEXT("BurnWind", "The wind carries it over {0} more {0}|plural(one=cell,other=cells)"), Fire.Num() - Cells.Num()));
		}
		Stakes.Cells = MoveTemp(Fire);
		Stakes.Weights = MoveTemp(Strengths);
	}
}

void UEvoAction_AddPlants::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	if (bAdjustableDensity) { Out.Add(DensitySetting(Density)); }
}

void UEvoAction_AddPlants::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) { Density = Value; }

void UEvoAction_GrowTrees::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const float Now = Mean(Context.Cells, [Sim](int32 Cell) { return Sim->GetTreeCover()[Cell]; });
	const float Allowed = Mean(Context.Cells, [Sim](int32 Cell) { return Sim->GetTreeCapacity(Cell); });
	Stakes.Changes.Add(Change(LOCTEXT("TreesName", "Trees"), Percent(Now), Percent(FMath::Max(Now, FMath::Min(Now + Amount * Context.Strength, Density)))));
	Stakes.Facts.Add(FText::Format(LOCTEXT("ClimateKeeps", "The climate keeps {0} of it"), Percent(Allowed)));
	Stakes.Possible.Add(LOCTEXT("TreePossible", "Shade may push the grass back; a dense cover opens the canopy to climbers."));
}

void UEvoAction_GrowTrees::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	if (bAdjustableDensity) { Out.Add(DensitySetting(Density)); }
}

void UEvoAction_GrowTrees::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value) { Density = Value; }

// ------------------------------------------------------------------------------------------------
// Life

void UEvoAction_MutationBoost::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const float Now = 1.f + Sim->GetMutationBoost()[Context.CenterCell];
	Stakes.Changes.Add(Change(LOCTEXT("MutationsName", "Mutations"), Times(FMath::RoundToFloat(Now * 10.f) / 10.f), Times(FMath::RoundToFloat((Now + Boost) * 10.f) / 10.f)));
	Stakes.Facts.Add(HalfLife(Sim->GetConfig()->MutationBoostHalfLife));
	Stakes.Possible.Add(LOCTEXT("MutationPossible", "Births here may vary more, for better or worse."));
}

void UEvoAction_Epidemic::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	Stakes.Title = FText::Format(LOCTEXT("EpidemicTitle", "Up to {0} of a herd"), Percent(Severity));
	Stakes.Facts.Add(LOCTEXT("EpidemicStakes", "That many die where the animals are crowded and all alike; fewer elsewhere"));
}

void UEvoAction_Cull::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	FEvoStakesDanger& Danger = Stakes.Dangers.AddDefaulted_GetRef();
	TArray<int32> Cells;
	TArray<float> Weights;
	GetZone(Context, Cells, Weights);
	Danger.Cells.Append(Cells);
	Danger.Reason = LOCTEXT("StrainReach", "within its reach");
}

void UEvoAction_Feed::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	Stakes.Title = LOCTEXT("FeedTitle", "A meal for all");
	Stakes.Facts.Add(FText::Format(LOCTEXT("FeedStakes", "Up to {0} of a full reserve, at once, hunters included"), Percent(EnergyFraction)));
}

void UEvoAction_IntroduceSpecies::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const UEvoSpeciesArchetype* Kind = Archetype.Get() ? Archetype.Get() : Sim->GetArchetype(0);
	const bool bHunter = Kind && Kind->Diet != EEvoDiet::Herbivore;
	Stakes.Title = FText::Format(bHunter ? LOCTEXT("ReleaseHunters", "{0} hunters") : LOCTEXT("ReleaseGrazers", "{0} grazers"), Count);
	Stakes.Facts.Add(LOCTEXT("ReleaseNew", "A species of its own, never seen here"));
	if (Sim->GetAltitudes()[Context.CenterCell] < 0.f) { Stakes.Facts.Add(LOCTEXT("NeedLand", "Creatures need dry land.")); return; }
	if (bHunter)
	{
		// Read before releasing them: prey on open ground within a pounce (the famine map says the same everywhere).
		Stakes.Facts.Add(Sim->HuntingOpportunity(Context.CenterCell) < 0.5f ? LOCTEXT("LowPrey", "Few prey on open ground nearby: they could starve") : LOCTEXT("HighPrey", "Prey on open ground nearby"));
	}
	Stakes.Possible.Add(bHunter ? LOCTEXT("HuntersPossible", "The herds around may shrink, scatter, or adapt.") : LOCTEXT("GrazersPossible", "They share the grass with those already here."));
}

void UEvoAction_PairedRelease::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const bool bSecond = Context.Powers && Context.Powers->FirstSite != INDEX_NONE;
	Stakes.Title = bSecond ? LOCTEXT("PairSecond", "The second colony") : LOCTEXT("PairFirst", "The first colony");
	Stakes.Facts.Add(FText::Format(LOCTEXT("PairStakes", "{0} animals here and {0} on the other site, with the same genomes"), GroupSize));
	if (Sim->GetAltitudes()[Context.CenterCell] < 0.f) { Stakes.Facts.Add(LOCTEXT("NeedLand", "Creatures need dry land.")); }
	else if (bSecond && Sim->GetLandId(Context.CenterCell) == Sim->GetLandId(Context.Powers->FirstSite))
	{
		Stakes.Facts.Add(LOCTEXT("PairSameLand", "The same land as the first: they could meet"));
	}
	Stakes.Possible.Add(LOCTEXT("PairPossible", "Two places, one beginning: what differs later comes from the places and from chance."));
}

// ------------------------------------------------------------------------------------------------
// Impact

void UEvoAction_Impact::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	TArray<int32> Cells;
	TArray<float> Heights, Reach;
	// The crater the impact will really dig, with its rim and what burns around it.
	Sim->ComputeImpact(Context.CenterCell, Context.Power ? Context.Power->RadiusCells : 3.f, CraterDepth, Cells, Heights, Reach);
	if (Cells.IsEmpty()) { return; }
	Sim->DescribeRelief(Cells, Heights, Stakes);
	const int32 Centre = Cells.IndexOfByKey(Context.CenterCell);
	if (Centre != INDEX_NONE) { Stakes.CentreBefore = Sim->GetAltitudes()[Context.CenterCell]; Stakes.CentreAfter = Heights[Centre]; }
	Stakes.Title = LOCTEXT("ImpactTitle", "A crater");
	FEvoStakesDanger& Danger = Stakes.Dangers.AddDefaulted_GetRef();
	Danger.Reason = LOCTEXT("StrainImpact", "under the impact");
	Stakes.Cells = Cells;
	Stakes.Weights.Reset();
	for (int32 I = 0; I < Cells.Num(); ++I)
	{
		if (Reach[I] < 1.f) { Danger.Cells.Add(Cells[I]); }
		Stakes.Weights.Add(Reach[I] < 1.f ? 1.f : 0.35f);
	}
	Aim(*Sim, Stakes, TEXT("Temperature"), Cells, [&](int32 I) { return Sim->GetTemperatures()[Cells[I]] + UEvoSimulationSubsystem::ImpactHeat * FMath::Max(0.f, 1.f - Reach[I] / UEvoSimulationSubsystem::ImpactSpread); });
	Stakes.Facts.Add(FText::Format(LOCTEXT("ImpactFire", "Plants burn all around, up to {0} for a while"), Degrees(UEvoSimulationSubsystem::ImpactHeat, true)));
	Stakes.Possible.Add(LOCTEXT("ImpactPossible", "A lake if the bottom lies under the sea, ashes that enrich the ground, and room for other forms of life."));
}

// ------------------------------------------------------------------------------------------------
// Temporary zones and blessings

void UEvoAction_ExperimentZone::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	const UEvoSimulationSubsystem* Sim = Context.Simulation;
	const int32 Cell = Context.CenterCell;
	Stakes.Title = For(Duration);
	if (TemperatureOffset != 0.f)
	{
		const float Now = Sim->GetTemperatures()[Cell];
		Stakes.Changes.Add(Heat(Now, Now + TemperatureOffset));
		// The offset is whole at the centre and fades towards the edge, like the brush.
		Aim(*Sim, Stakes, TEXT("Temperature"), Context.Cells, [&](int32 I) { return Sim->GetTemperatures()[Context.Cells[I]] + TemperatureOffset * Context.Weights[I]; });
	}
	if (HumidityOffset != 0.f)
	{
		const float Now = Sim->GetHumidities()[Cell];
		Stakes.Changes.Add(Moisture(Now, FMath::Clamp(Now + HumidityOffset, 0.f, 1.f)));
		Aim(*Sim, Stakes, TEXT("Humidity"), Context.Cells, [&](int32 I) { return FMath::Clamp(Sim->GetHumidities()[Context.Cells[I]] + HumidityOffset * Context.Weights[I], 0.f, 1.f); });
	}
	if (FoodGrowth != 1.f) { Stakes.Facts.Add(FoodGrowth <= 0.f ? LOCTEXT("ZoneNoGrowth", "Nothing grows back") : FText::Format(LOCTEXT("ZoneGrowth", "Plants grow back {0}"), Times(FoodGrowth))); }
	if (HuntingFactor != 1.f) { Stakes.Facts.Add(HuntingFactor <= 0.f ? LOCTEXT("ZoneNoHunt", "No hunt succeeds inside") : FText::Format(LOCTEXT("ZoneHunt", "Hunts succeed {0}"), Times(HuntingFactor))); }
	if (Competition != 1.f) { Stakes.Facts.Add(FText::Format(LOCTEXT("ZoneCrowd", "Crowding weighs {0}"), Times(Competition))); }
	if (bDarkness) { Stakes.Facts.Add(LOCTEXT("ZoneDark", "Night inside: only night eyes see far")); }
	if (FrontStart > 0.f)
	{
		Stakes.Facts.Add(FText::Format(LOCTEXT("ZoneFront", "The front advances from {0} to {1} cells, then retreats"), Number(FrontStart), Number(Context.Power ? Context.Power->RadiusCells : 0.f)));
		Stakes.Possible.Add(LOCTEXT("FrontPossible", "Herds may flee ahead of the ice; the ground it leaves is more fertile."));
	}
	Stakes.Facts.Add(LOCTEXT("ZoneBack", "Then back to normal"));
}

bool UEvoAction_ExperimentZone::Asks(const FEvoLabQuestion& Q) const
{
	return TemperatureOffset == Q.TemperatureOffset && HumidityOffset == Q.HumidityOffset && FoodGrowth == Q.FoodGrowth && HuntingFactor == Q.HuntingFactor && Competition == Q.Competition;
}

void UEvoAction_ExperimentZone::Ask(const FEvoLabQuestion& Q)
{
	TemperatureOffset = Q.TemperatureOffset;
	HumidityOffset = Q.HumidityOffset;
	FoodGrowth = Q.FoodGrowth;
	HuntingFactor = Q.HuntingFactor;
	Competition = Q.Competition;
}

void UEvoAction_ExperimentZone::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	if (!bAdjustable) { return; }
	const FText Unchanged = LOCTEXT("AimUnchanged", "unchanged");
	auto Factor = [&](const FText& Name, float Value, const FText& Words)
	{
		FEvoToolSetting& Setting = Out.Emplace_GetRef(Name, Value == 1.f ? Unchanged : Words, Value, 0.f, 2.f, 0.5f, 298.f);
		Setting.Neutral = 1.f;
	};
	FEvoToolSetting& Warmth = Out.Emplace_GetRef(LOCTEXT("TemperatureName", "Temperature"), TemperatureOffset == 0.f ? Unchanged : Degrees(TemperatureOffset, true), TemperatureOffset, -30.f, 30.f, 5.f, 298.f);
	Warmth.Neutral = 0.f;
	FEvoToolSetting& Water = Out.Emplace_GetRef(LOCTEXT("MoistureName", "Moisture"), HumidityOffset == 0.f ? Unchanged
		: HumidityOffset < -0.3f ? LOCTEXT("MuchDrier", "much drier") : HumidityOffset < 0.f ? LOCTEXT("Drier", "drier") : HumidityOffset > 0.3f ? LOCTEXT("MuchWetter", "much wetter") : LOCTEXT("Wetter", "wetter"),
		HumidityOffset, -0.6f, 0.6f, 0.3f, 298.f);
	Water.Neutral = 0.f;
	Factor(LOCTEXT("RegrowthName", "Regrowth"), FoodGrowth, FoodGrowth <= 0.f ? LOCTEXT("RegrowthNone", "stopped") : FoodGrowth < 1.f ? LOCTEXT("RegrowthSlow", "slower") : FoodGrowth < 2.f ? LOCTEXT("RegrowthFast", "faster") : LOCTEXT("RegrowthDouble", "twice as fast"));
	Factor(LOCTEXT("HuntName", "Hunting"), HuntingFactor, HuntingFactor <= 0.f ? LOCTEXT("HuntNone", "impossible") : HuntingFactor < 1.f ? LOCTEXT("HuntHard", "harder") : HuntingFactor < 2.f ? LOCTEXT("HuntEasy", "easier") : LOCTEXT("HuntDouble", "twice as easy"));
	Factor(LOCTEXT("CrowdName", "Rivalry"), Competition, Competition <= 0.f ? LOCTEXT("CrowdNone", "absent") : Competition < 1.f ? LOCTEXT("CrowdLess", "milder") : Competition < 2.f ? LOCTEXT("CrowdMore", "harsher") : LOCTEXT("CrowdDouble", "twice as harsh"));
	Out.Emplace(LOCTEXT("DurationName", "Duration"), Minutes(Duration), Duration, 60.f, 600.f, 60.f, 298.f);
}

void UEvoAction_ExperimentZone::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	// The step of the sliders is not a round binary number: a value that means "unchanged" is exactly that.
	auto Clean = [](float V) { return FMath::Abs(V) < 0.01f ? 0.f : FMath::RoundToFloat(V * 100.f) / 100.f; };
	switch (Index)
	{
	case 0: TemperatureOffset = Clean(Value); break;
	case 1: HumidityOffset = Clean(Value); break;
	case 2: FoodGrowth = Clean(Value); break;
	case 3: HuntingFactor = Clean(Value); break;
	case 4: Competition = Clean(Value); break;
	case 5: Duration = Value; break;
	}
}

void UEvoAction_Blessing::DescribeStakes_Implementation(const FEvoPowerContext& Context, FEvoStakes& Stakes) const
{
	Stakes.Title = For(Duration);
	Stakes.Facts.Add(LOCTEXT("BlessingStakes", "In the most common lineage here, those above the average breed more easily"));
	Stakes.Possible.Add(LOCTEXT("BlessingPossible", "Only variation that already exists can spread."));
}

void UEvoAction_Blessing::GetSettings_Implementation(UEvoPowerSubsystem* Powers, TArray<FEvoToolSetting>& Out) const
{
	const auto* Sim = UEvoSimulationSubsystem::Get(Powers);
	const auto* Genome = Sim ? Sim->GetGenomeConfig() : nullptr;
	const int32 Index = Genome ? Genome->FindGene(Gene) : INDEX_NONE;
	if (Index != INDEX_NONE)
	{
		Out.Emplace(LOCTEXT("BlessName", "Trait favoured"), Genome->Genes[Index].DisplayName, float(Index), 0.f, float(Genome->NumGenes() - 1), 1.f, 480.f);
	}
}

void UEvoAction_Blessing::ChangeSetting_Implementation(UEvoPowerSubsystem* Powers, int32 Index, float Value)
{
	const auto* Sim = UEvoSimulationSubsystem::Get(Powers);
	const auto* Genome = Sim ? Sim->GetGenomeConfig() : nullptr;
	if (Genome && Genome->NumGenes() > 0) { Gene = Genome->Genes[FMath::Clamp(FMath::RoundToInt(Value), 0, Genome->NumGenes() - 1)].Id; }
}

#undef LOCTEXT_NAMESPACE
