// Evolution — environment factors.

#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoEnvironment"

void UEvoEnvironmentFactor::ComputeLayer(const UEvoSimulationSubsystem& Simulation, TArrayView<float> Out) const
{
	for (int32 Cell = 0; Cell < Out.Num(); ++Cell)
	{
		Out[Cell] = ComputeCellValue(&Simulation, Cell);
	}
}

float UEvoEnvironmentFactor::ComputeCellValue_Implementation(const UEvoSimulationSubsystem* Simulation, int32 Cell) const
{
	return 0.f;
}

float UEvoEnvironmentFactor::EffectValue(const FEvoGeneEffect& Effect, const FEvoGenome& Genome, const UEvoGenomeConfig& GenomeConfig)
{
	if (!Effect.Module.IsNone())
	{
		const int32 Module = GenomeConfig.FindModule(Effect.Module);
		return Module != INDEX_NONE ? static_cast<float>(FMath::Max(0, GenomeConfig.GetModuleLevel(Genome, Effect.Module) - GenomeConfig.Modules[Module].MinLevel)) : 0.f;
	}
	return Genome.Get(GenomeConfig.FindGene(Effect.Gene));
}

FEvoToleranceWindow UEvoEnvironmentFactor::ComputeComfortRange(const FEvoGenome& Genome, const UEvoGenomeConfig& GenomeConfig) const
{
	FEvoToleranceWindow Range;
	if (bHasLowLimit)
	{
		Range.Low = LowLimit;
		for (const FEvoGeneEffect& Effect : LowLimitGenes)
		{
			Range.Low += Effect.Amount * (EffectValue(Effect, Genome, GenomeConfig) - Effect.Centre);
		}
	}
	if (bHasHighLimit)
	{
		Range.High = HighLimit;
		for (const FEvoGeneEffect& Effect : HighLimitGenes)
		{
			Range.High += Effect.Amount * (EffectValue(Effect, Genome, GenomeConfig) - Effect.Centre);
		}
	}
	if (bHasLowLimit && bHasHighLimit && Range.High < Range.Low + MinComfortWidth)
	{
		const float Mid = 0.5f * (Range.Low + Range.High);
		Range.Low = Mid - MinComfortWidth * 0.5f;
		Range.High = Mid + MinComfortWidth * 0.5f;
	}
	return Range;
}

FText UEvoEnvironmentFactor::FormatValue(float Value) const
{
	return FText::Format(LOCTEXT("FactorValue", "{0}{1}"), FText::AsNumber(FMath::RoundToInt(Value * DisplayScale)), Unit);
}

// ------------------------------------------------------------------------------------------------

UEvoTemperatureFactor::UEvoTemperatureFactor()
{
	Id = TEXT("Temperature");
	DisplayName = LOCTEXT("Temperature", "Temperature");
	Unit = LOCTEXT("Celsius", "\u00B0C");
	HeatmapRamp.Min = -30.f;
	HeatmapRamp.Max = 45.f;
	HeatmapRamp.Stops = {
		FLinearColor(0.05f, 0.10f, 0.55f), FLinearColor(0.10f, 0.45f, 0.90f), FLinearColor(0.55f, 0.85f, 0.85f),
		FLinearColor(0.95f, 0.90f, 0.45f), FLinearColor(0.95f, 0.45f, 0.10f), FLinearColor(0.65f, 0.05f, 0.05f) };
	HeatmapLegend = LOCTEXT("TemperatureLegend", "Temperature: blue -30\u00B0C  >  red +45\u00B0C");
	LowStressName = LOCTEXT("Cold", "cold");
	HighStressName = LOCTEXT("Heat", "heat");
	TooLow = LOCTEXT("TooCold", "too cold");
	TooHigh = LOCTEXT("TooHot", "too hot");
	OffsetHalfLife = 0.f;
}

void UEvoTemperatureFactor::ComputeLayer(const UEvoSimulationSubsystem& Simulation, TArrayView<float> Out) const
{
	const TArray<float>& Temperatures = Simulation.GetTemperatures();
	FMemory::Memcpy(Out.GetData(), Temperatures.GetData(), FMath::Min(Out.Num(), Temperatures.Num()) * sizeof(float));
}

UEvoHumidityFactor::UEvoHumidityFactor()
{
	Id = TEXT("Humidity");
	DisplayName = LOCTEXT("Humidity", "Humidity");
	Unit = LOCTEXT("Percent", " %");
	DisplayScale = 100.f;
	bHasHighLimit = false;
	HeatmapRamp.Stops = { FLinearColor(0.70f, 0.45f, 0.15f), FLinearColor(0.75f, 0.75f, 0.45f), FLinearColor(0.20f, 0.60f, 0.55f), FLinearColor(0.05f, 0.25f, 0.80f) };
	bNeutralOverWater = true;
	HeatmapLegend = LOCTEXT("HumidityLegend", "Humidity: ochre dry  >  blue wet");
	LowStressName = LOCTEXT("Thirst", "thirst");
	TooLow = LOCTEXT("TooDry", "too dry");
	OffsetHalfLife = 0.f;
}

void UEvoHumidityFactor::ComputeLayer(const UEvoSimulationSubsystem& Simulation, TArrayView<float> Out) const
{
	const TArray<float>& Humidities = Simulation.GetHumidities();
	FMemory::Memcpy(Out.GetData(), Humidities.GetData(), FMath::Min(Out.Num(), Humidities.Num()) * sizeof(float));
}

UEvoAltitudeFactor::UEvoAltitudeFactor()
{
	Id = TEXT("Altitude");
	DisplayName = LOCTEXT("Altitude", "Altitude");
	Unit = LOCTEXT("Meters", " m");
	bHasLowLimit = false;
	HeatmapRamp.Max = 6000.f;
	HeatmapRamp.Stops = { FLinearColor(0.15f, 0.45f, 0.20f), FLinearColor(0.75f, 0.70f, 0.35f), FLinearColor(0.55f, 0.35f, 0.25f), FLinearColor(0.95f, 0.95f, 1.00f) };
	bNeutralOverWater = true;
	HeatmapLegend = LOCTEXT("AltitudeLegend", "Altitude: green lowlands  >  white peaks (thin air)");
	HighStressName = LOCTEXT("ThinAir", "thin air");
	TooHigh = LOCTEXT("TooThin", "air too thin");
	OffsetHalfLife = 0.f;
}

void UEvoAltitudeFactor::ComputeLayer(const UEvoSimulationSubsystem& Simulation, TArrayView<float> Out) const
{
	const TArray<float>& Altitudes = Simulation.GetAltitudes();
	for (int32 Cell = 0; Cell < Out.Num() && Cell < Altitudes.Num(); ++Cell)
	{
		Out[Cell] = FMath::Max(0.f, Altitudes[Cell]) * MetersAtMaxAltitude;
	}
}

#undef LOCTEXT_NAMESPACE
