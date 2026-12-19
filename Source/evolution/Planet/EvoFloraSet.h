// Evolution — data-driven decorative flora (trees, grass, flowers, rocks, seaweed...).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/EvoTypes.h"
#include "EvoFloraSet.generated.h"

class UStaticMesh;
class UMaterialInterface;

/** Vertical layer of a cell: each cell owns a few slots per layer, each slot shows one plant type. */
UENUM(BlueprintType)
enum class EEvoFloraLayer : uint8
{
	Canopy		UMETA(DisplayName = "Canopy (trees)"),
	Understory	UMETA(DisplayName = "Understory (bushes, cactus)"),
	Ground		UMETA(DisplayName = "Ground cover (grass, flowers)"),
	Rocks		UMETA(DisplayName = "Rocks"),
	Aquatic		UMETA(DisplayName = "Aquatic (seaweed, coral)"),
	/** Types that show a food resource of the simulation (bones where carcasses lie...). */
	Remains		UMETA(DisplayName = "Remains (food resources)"),
	Count		UMETA(Hidden)
};

/** Colour sent to the material (per-instance custom data 0..2). */
UENUM(BlueprintType)
enum class EEvoFloraTint : uint8
{
	/** Dry to lush with the cell's plants, darker in the cold, yellower in the heat. */
	Leaves,
	/** One colour picked per slot from FlowerColors. */
	Flowers,
	/** The biome's bare ground colour (rocks blend with the terrain). */
	Ground,
	/** FixedColor, slightly varied per slot. */
	Fixed
};

/** One kind of decorative plant or mineral. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoFloraType
{
	GENERATED_BODY()

	FEvoFloraType() { FMemory::Memzero(BiomeWeights); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora")
	TObjectPtr<UStaticMesh> Mesh;

	/** Optional override (must read per-instance custom data 0..2 for its colour). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora")
	TObjectPtr<UMaterialInterface> Material;

	/** Height of the mesh in its own units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora")
	float MeshHeight = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	EEvoFloraLayer Layer = EEvoFloraLayer::Ground;

	/** Share of the layer's slots given to this type in each biome (0 = never). Below a total of 1 the other slots stay empty. */
	UPROPERTY(EditAnywhere, Category = "Placement", meta = (ArraySizeEnum = "/Script/evolution.EEvoBiome", ClampMin = "0"))
	float BiomeWeights[8];

	/** Only grows between these temperatures (deg C). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector2D TemperatureRange = FVector2D(-100.f, 100.f);

	/** Underwater types: altitude range below sea level (e.g. -0.2 to -0.01 for shallow seas). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector2D DepthRange = FVector2D(-0.25f, -0.005f);

	/** Grows and withers with the cell's plants; minerals and seaweed only depend on Density. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	bool bFollowsPlants = true;

	/** Follows the stock of this food resource of the simulation instead of the plants (carcasses...): full at its heatmap maximum. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FName FoodResource;

	/** Fraction of slots showing it at full plants (or always, for minerals). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0", ClampMax = "2"))
	float Density = 1.f;

	/** World height relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	float Size = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FVector2D SizeJitter = FVector2D(0.75f, 1.25f);

	/** Random tilt (degrees) for a less regular look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	float TiltDegrees = 6.f;

	/** Pushed this far into the ground (fraction of its height) so it never floats. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	float Sink = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	EEvoFloraTint Tint = EEvoFloraTint::Leaves;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor FixedColor = FLinearColor(0.5f, 0.5f, 0.5f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rendering")
	bool bCastShadow = true;

	/** Hidden beyond this camera distance (0 = always drawn). Small plants fade out far away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rendering")
	float CullDistance = 0.f;
};

/**
 * The planet's decorative flora: replace meshes, add types or change biome weights here.
 * It only reflects the simulation (plants layer, biomes, temperature): it never feeds back.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoFloraSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UEvoFloraSet()
	{
		// Four tree slots: dense forests look closed, and creatures living in the canopy sit among the crowns.
		SlotsPerLayer[0] = 4; SlotsPerLayer[1] = 2; SlotsPerLayer[2] = 10; SlotsPerLayer[3] = 2; SlotsPerLayer[4] = 3; SlotsPerLayer[5] = 3;
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora", meta = (TitleProperty = "Name"))
	TArray<FEvoFloraType> Types;

	/** Slots per cell for each layer (canopy, understory, ground, rocks, aquatic, remains). */
	UPROPERTY(EditAnywhere, Category = "Flora", meta = (ArraySizeEnum = "/Script/evolution.EEvoFloraLayer", ClampMin = "0", ClampMax = "12"))
	int32 SlotsPerLayer[6];

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor LushLeafColor = FLinearColor(0.10f, 0.42f, 0.10f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor DryLeafColor = FLinearColor(0.55f, 0.50f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor ColdLeafColor = FLinearColor(0.08f, 0.26f, 0.20f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor HotLeafColor = FLinearColor(0.45f, 0.55f, 0.12f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	TArray<FLinearColor> FlowerColors;
};
