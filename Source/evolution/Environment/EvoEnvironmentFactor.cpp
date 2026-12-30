// Evolution — environment factors.

#include "Environment/EvoEnvironmentFactor.h"
#include "Core/EvoDataCheck.h"

#define LOCTEXT_NAMESPACE "EvoEnvironment"

void UEvoEnvironmentFactor::ComputeLayer(const UEvoSimulation& Simulation, const FEvoClimateFields& Climate, TArrayView<float> Out) const
{
	for (int32 Cell = 0; Cell < Out.Num(); ++Cell)
	{
		Out[Cell] = ComputeCellValue(&Simulation, Cell);
	}
}

float UEvoEnvironmentFactor::ComputeCellValue_Implementation(const UEvoSimulation* Simulation, int32 Cell) const
{
	return 0.f;
}

FEvoToleranceWindow UEvoEnvironmentFactor::ComputeComfortRange(TFunctionRef<float(const FEvoGeneEffect&)> Read) const
{
	FEvoToleranceWindow Range;
	if (bHasLowLimit)
	{
		Range.Low = LowLimit;
		for (const FEvoGeneEffect& Effect : LowLimitGenes)
		{
			Range.Low += Effect.Amount * (Read(Effect) - Effect.Centre);
		}
	}
	if (bHasHighLimit)
	{
		Range.High = HighLimit;
		for (const FEvoGeneEffect& Effect : HighLimitGenes)
		{
			Range.High += Effect.Amount * (Read(Effect) - Effect.Centre);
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

void UEvoTemperatureFactor::ComputeLayer(const UEvoSimulation& Simulation, const FEvoClimateFields& Climate, TArrayView<float> Out) const
{
	FMemory::Memcpy(Out.GetData(), Climate.Temperatures.GetData(), FMath::Min(Out.Num(), Climate.Temperatures.Num()) * sizeof(float));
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

void UEvoHumidityFactor::ComputeLayer(const UEvoSimulation& Simulation, const FEvoClimateFields& Climate, TArrayView<float> Out) const
{
	FMemory::Memcpy(Out.GetData(), Climate.Humidities.GetData(), FMath::Min(Out.Num(), Climate.Humidities.Num()) * sizeof(float));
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

void UEvoAltitudeFactor::ComputeLayer(const UEvoSimulation& Simulation, const FEvoClimateFields& Climate, TArrayView<float> Out) const
{
	for (int32 Cell = 0; Cell < Out.Num() && Cell < Climate.Altitudes.Num(); ++Cell)
	{
		Out[Cell] = FMath::Max(0.f, Climate.Altitudes[Cell]) * MetersAtMaxAltitude;
	}
}

#if WITH_EDITOR
EDataValidationResult UEvoEnvironmentFactor::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Must(!Id.IsNone(), TEXT("Id"), TEXT("None"), TEXT("a stable name: powers and objectives find it by it"));
	Check.Filled(DisplayName, TEXT("DisplayName"));
	Check.Must(!bHasLowLimit || !bHasHighLimit || LowLimit < HighLimit, TEXT("LowLimit"), LowLimit, TEXT("below HighLimit"));
	Check.Must(!bShowHeatmap || !HeatmapLegend.IsEmpty(), TEXT("HeatmapLegend"), TEXT("empty"), TEXT("a legend for its map"));
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif

#undef LOCTEXT_NAMESPACE
