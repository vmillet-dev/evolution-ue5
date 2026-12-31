// Evolution — what a planet is made from.

#pragma once

#include "CoreMinimal.h"
#include "EvoPlanetGenParams.generated.h"

/** Procedural planet parameters. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoPlanetGenParams
{
	GENERATED_BODY()

	/** Icosahedron subdivisions: 16 = 2 562 cells (prototype), 32 = 10 242 cells. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grid", meta = (ClampMin = "4", ClampMax = "64"))
	int32 GridSubdivisions = 16;

	/** Fraction of cells below sea level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0", ClampMax = "1"))
	float OceanCoverage = 0.35f;

	/** Multiplies the altitude of the land (below 1: plains; the sea floor does not change). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0.02", ClampMax = "1"))
	float LandHeight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0.1"))
	float NoiseFrequency = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "1", ClampMax = "8"))
	int32 NoiseOctaves = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0", ClampMax = "1"))
	float NoisePersistence = 0.5f;

	/** Amount of ridged noise (mountain chains). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0", ClampMax = "1"))
	float RidgeStrength = 0.35f;

	/** Land altitude curve exponent (> 1 = flatter lowlands, sharper peaks). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief", meta = (ClampMin = "0.3", ClampMax = "4"))
	float LandExponent = 1.6f;

	/** Starting vegetation as a fraction of each cell's capacity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0", ClampMax = "1"))
	float InitialPlantFraction = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0", ClampMax = "1"))
	float BaseFertility = 0.5f;

	/** Added to every cell's temperature (deg C). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate")
	float GlobalTemperatureOffset = 0.f;

	/** Slow global climate change (deg C per simulated minute), e.g. "the great cold". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate")
	float TemperatureDriftPerMinute = 0.f;

	/** Global drift stops at this total offset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate")
	float MaxTemperatureDrift = 15.f;

	/** Multiplier on the global humidity (arid planets < 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0", ClampMax = "2"))
	float HumidityScale = 1.f;

	/**
	 * How unevenly it rains: the wettest region of the planet gets this much more humidity than the sea gives it, the driest as much less. Forests then grow far from the
	 * water and some coasts stay bare. 0: the sea alone, and every forest is a ring around the water.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climate", meta = (ClampMin = "0", ClampMax = "1"))
	float RainContrast = 0.f;

	/** The same number for the same planet. */
	uint32 Print() const;
};
