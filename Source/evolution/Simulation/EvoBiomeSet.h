// Evolution — biome definitions (plant growth, colours, classification thresholds).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/EvoTypes.h"
#include "EvoBiomeSet.generated.h"

USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBiomeDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** Ground colour with no vegetation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FLinearColor BareColor = FLinearColor(0.6f, 0.5f, 0.35f);

	/** Ground colour with full vegetation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	FLinearColor LushColor = FLinearColor(0.25f, 0.55f, 0.2f);

	/** Multiplier on plant growth rate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants", meta = (ClampMin = "0"))
	float GrowthMultiplier = 1.f;

	/** Multiplier on biomass capacity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plants", meta = (ClampMin = "0"))
	float CapacityMultiplier = 1.f;
};

/**
 * Data asset holding every biome. Biomes are computed each climate update from temperature,
 * humidity and altitude using the thresholds below.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoBiomeSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UEvoBiomeSet();

	UPROPERTY(EditAnywhere, Category = "Biomes", meta = (ArraySizeEnum = "/Script/evolution.EEvoBiome"))
	FEvoBiomeDefinition Biomes[8];

	/** Sea-floor colour near the coast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ocean")
	FLinearColor ShallowSeabedColor = FLinearColor(0.58f, 0.56f, 0.38f);

	/** Sea-floor colour in the abyss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ocean")
	FLinearColor DeepSeabedColor = FLinearColor(0.03f, 0.13f, 0.17f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
	float IceTemperature = -9.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
	float TundraTemperature = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
	float DesertMaxHumidity = 0.24f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
	float DesertMinTemperature = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
	float ForestMinHumidity = 0.5f;

	/** Tree cover (0..1) a cell needs to count as forest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
	float ForestMinTreeCover = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
	float MountainAltitude = 0.62f;

	/** Land below this altitude next to water is a beach. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
	float CoastAltitude = 0.06f;

	EEvoBiome Classify(float Altitude, float Temperature, float Humidity, float TreeCover, bool bNextToWater) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Biomes")
	FText GetBiomeName(EEvoBiome Biome) const { return Biomes[static_cast<int32>(Biome)].DisplayName; }

	const FEvoBiomeDefinition& Get(EEvoBiome Biome) const { return Biomes[static_cast<int32>(Biome)]; }
};
