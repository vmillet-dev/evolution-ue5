// Evolution — environment factors: per-cell conditions creatures must tolerate (temperature, humidity...).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Core/EvoTypes.h"
#include "EvoEnvironmentFactor.generated.h"

class UEvoSimulation;

/** Contribution of a gene to one bound of a comfort range: Bound += Amount * gene value. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGeneEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gene effect", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetGenes"))
	FName Gene;

	/** Instead of a gene: a body structure, the amount applying per level above its minimum. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gene effect", meta = (GetOptions = "/Script/evolution.EvoGeneOptions.GetModules"))
	FName Module;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gene effect")
	float Amount = 0.f;

	/** Gene value where the effect is zero (a gene neutral at its usual value moves the limit both ways). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gene effect")
	float Centre = 0.f;
};

/** What the climate of the planet gives a factor to start from, one value per cell. */
struct FEvoClimateFields
{
	/** Degrees Celsius. */
	TConstArrayView<float> Temperatures;
	/** 0..1. */
	TConstArrayView<float> Humidities;
	/** Normalised, sea level is 0. */
	TConstArrayView<float> Altitudes;
};

/**
 * One environmental condition of the planet. Each factor:
 *  - fills a per-cell value layer (ComputeLayer, every climate update);
 *  - defines a comfort range for every genome (base bounds moved by genes: cold tolerance lowers
 *    the cold limit, drought tolerance lowers the minimum humidity...);
 *  - costs energy and health outside that range, and is avoided by creatures choosing where to go;
 *  - can be shown as a heatmap.
 *
 * Factors are instanced in UEvoSimulationConfig::EnvironmentFactors: add one there to give the
 * planet a new selection pressure. Subclass in C++ for a custom layer, or use
 * UEvoCustomFactor and override ComputeCellValue in Blueprint.
 */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, Blueprintable, CollapseCategories)
class EVOLUTION_API UEvoEnvironmentFactor : public UObject
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	// ---------------------------------------------------------------- Identity

	/** Stable name (objectives and powers find factors by Id). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Factor")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Factor")
	FText DisplayName;

	/** Unit appended to displayed values ("°C", "%", " m"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Factor")
	FText Unit;

	/** Displayed value = raw value * DisplayScale (humidity 0..1 shown as 0..100 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Factor")
	float DisplayScale = 1.f;

	// ---------------------------------------------------------------- Comfort range

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comfort")
	bool bHasLowLimit = true;

	/** Lowest comfortable value when every gene of LowLimitGenes is at 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comfort", meta = (EditCondition = "bHasLowLimit"))
	float LowLimit = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comfort", meta = (EditCondition = "bHasLowLimit"))
	TArray<FEvoGeneEffect> LowLimitGenes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comfort")
	bool bHasHighLimit = true;

	/** Highest comfortable value when every gene of HighLimitGenes is at 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comfort", meta = (EditCondition = "bHasHighLimit"))
	float HighLimit = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comfort", meta = (EditCondition = "bHasHighLimit"))
	TArray<FEvoGeneEffect> HighLimitGenes;

	/** No genome gets a range narrower than this (no creature is unviable everywhere). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Comfort", meta = (ClampMin = "0"))
	float MinComfortWidth = 0.f;

	// ---------------------------------------------------------------- Stress

	/** Extra basal burn proportional to the squared distance from the middle of the range (both limits only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress", meta = (ClampMin = "0"))
	float ComfortCurvature = 0.f;

	/** Energy per second lost per unit outside the comfort range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress", meta = (ClampMin = "0"))
	float StressBurnPerUnit = 0.1f;

	/** Health per second lost per unit outside the comfort range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress", meta = (ClampMin = "0"))
	float StressDamagePerUnit = 0.005f;

	/** How strongly creatures avoid stressful cells when they choose where to go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress", meta = (ClampMin = "0"))
	float AvoidanceWeight = 2.5f;

	/** Cause of death below the range, as displayed ("cold", "thirst"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress")
	FText LowStressName;

	/** Cause of death above the range ("heat", "thin air"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress")
	FText HighStressName;

	/** Said before a gesture of the animals that would stand below or above their range ("too cold"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress")
	FText TooLow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stress")
	FText TooHigh;

	// ---------------------------------------------------------------- Heatmap

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heatmap")
	bool bShowHeatmap = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heatmap", meta = (EditCondition = "bShowHeatmap"))
	FEvoColorRamp HeatmapRamp;

	/** Seas keep a neutral colour (the factor only matters on land). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heatmap", meta = (EditCondition = "bShowHeatmap"))
	bool bNeutralOverWater = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heatmap", meta = (EditCondition = "bShowHeatmap", MultiLine = true))
	FText HeatmapLegend;

	// ---------------------------------------------------------------- Local offsets (powers)

	/** Powers can push the factor up or down locally; the push fades with this half-life (0 = permanent). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Offsets", meta = (ClampMin = "0"))
	float OffsetHalfLife = 120.f;

	// ---------------------------------------------------------------- API

	/** Fills Out (one value per cell). Called every climate update. Simulation: only handed over to ComputeCellValue. */
	virtual void ComputeLayer(const UEvoSimulation& Simulation, const FEvoClimateFields& Climate, TArrayView<float> Out) const;

	/** True if the simulation adds a decaying offset layer (driven by powers) on top of ComputeLayer. */
	virtual bool UsesOffsetLayer() const { return true; }

	/** Value of one cell; the default ComputeLayer calls it for every cell. Override in Blueprint. */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Evolution|Environment")
	float ComputeCellValue(const UEvoSimulation* Simulation, int32 Cell) const;

	/** Comfort range of a body. Read: what an effect is worth in it (UEvoGenomeConfig::ReadEffect). */
	FEvoToleranceWindow ComputeComfortRange(TFunctionRef<float(const FEvoGeneEffect&)> Read) const;

	/** Distance outside the comfort range (0 inside); bOutAbove tells which side. */
	FORCEINLINE float ComputeStress(const FEvoToleranceWindow& Range, float Value, bool& bOutAbove) const
	{
		bOutAbove = false;
		if (bHasLowLimit && Value < Range.Low)
		{
			return Range.Low - Value;
		}
		if (bHasHighLimit && Value > Range.High)
		{
			bOutAbove = true;
			return Value - Range.High;
		}
		return 0.f;
	}

	/** Squared distance to the middle of the range in half-widths (0 when ComfortCurvature is unused). */
	FORCEINLINE float ComputeComfortOffset(const FEvoToleranceWindow& Range, float Value) const
	{
		if (ComfortCurvature <= 0.f || !bHasLowLimit || !bHasHighLimit)
		{
			return 0.f;
		}
		const float Center = 0.5f * (Range.Low + Range.High);
		const float HalfWidth = FMath::Max(MinComfortWidth * 0.5f, 0.5f * (Range.High - Range.Low));
		const float Offset = FMath::Clamp((Value - Center) / FMath::Max(HalfWidth, KINDA_SMALL_NUMBER), -1.5f, 1.5f);
		return Offset * Offset;
	}

	/** "23°C", "45 %"... */
	UFUNCTION(BlueprintPure, Category = "Evolution|Environment")
	FText FormatValue(float Value) const;
};

/** Temperature (°C): the simulation's climate model (latitude, altitude, water, powers, global drift). */
UCLASS(meta = (DisplayName = "Temperature"))
class EVOLUTION_API UEvoTemperatureFactor : public UEvoEnvironmentFactor
{
	GENERATED_BODY()

public:
	UEvoTemperatureFactor();
	virtual void ComputeLayer(const UEvoSimulation& Simulation, const FEvoClimateFields& Climate, TArrayView<float> Out) const override;
	virtual bool UsesOffsetLayer() const override { return false; }
};

/** Humidity (0..1): water nearby, rain and drought. Seas count as fully humid. */
UCLASS(meta = (DisplayName = "Humidity"))
class EVOLUTION_API UEvoHumidityFactor : public UEvoEnvironmentFactor
{
	GENERATED_BODY()

public:
	UEvoHumidityFactor();
	virtual void ComputeLayer(const UEvoSimulation& Simulation, const FEvoClimateFields& Climate, TArrayView<float> Out) const override;
	virtual bool UsesOffsetLayer() const override { return false; }
};

/** Altitude (metres above sea level): thin air on high mountains. */
UCLASS(meta = (DisplayName = "Altitude"))
class EVOLUTION_API UEvoAltitudeFactor : public UEvoEnvironmentFactor
{
	GENERATED_BODY()

public:
	UEvoAltitudeFactor();
	virtual void ComputeLayer(const UEvoSimulation& Simulation, const FEvoClimateFields& Climate, TArrayView<float> Out) const override;
	virtual bool UsesOffsetLayer() const override { return false; }

	/** Metres represented by the highest altitude (1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Factor")
	float MetersAtMaxAltitude = 6000.f;
};

/**
 * Generic factor for designers: a base value (or a Blueprint ComputeCellValue) plus local offsets
 * added by powers (see UEvoAction_ModifyFactor). Example: toxicity spread by volcanoes.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Custom factor"))
class EVOLUTION_API UEvoCustomFactor : public UEvoEnvironmentFactor
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Factor")
	float BaseValue = 0.f;

	virtual float ComputeCellValue_Implementation(const UEvoSimulation* Simulation, int32 Cell) const override { return BaseValue; }
};
