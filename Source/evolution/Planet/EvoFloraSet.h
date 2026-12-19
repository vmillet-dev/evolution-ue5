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

/** Where a flora type or a particle effect stands in its cell. */
UENUM(BlueprintType)
enum class EEvoFloraAnchor : uint8
{
	/** On the terrain (the seabed under water). */
	Ground			UMETA(DisplayName = "Ground (terrain or seabed)"),
	/** Floating on the sea surface (water cells only). */
	WaterSurface	UMETA(DisplayName = "Water surface"),
	/** Around the crowns of the trees drawn in the cell (nothing where no tree stands). */
	TreeCrown		UMETA(DisplayName = "Tree crowns")
};

/** What a flora type following a food resource shows of its stock. */
UENUM(BlueprintType)
enum class EEvoFoodDisplay : uint8
{
	/** More items where the stock is higher (bones, fruit): an eaten cell empties, a growing one fills. */
	Stock,
	/** Items where the cell can grow the food; each one shrinks and fades as the stock is eaten, and ripens again as it grows back. */
	Ripeness
};

/** A quantity of a cell that a visual reads (visuals never write it back). Values are brought to 0..1. */
UENUM(BlueprintType)
enum class EEvoCellSignal : uint8
{
	None,
	/** Stock of a food resource relative to its display maximum. */
	FoodStock,
	/** Transient heat of fires and eruptions (fades with the simulation's half-life). */
	Fire,
	/** Mutation boost of cosmic rays (fades with the simulation's half-life). */
	Mutation,
	/** Seeds carried there by animals, fading over a minute of simulated time. */
	Seeding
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

	/** How a food type shows its stock (more items, or items ripening and wasting away). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (EditCondition = "FoodResource != None"))
	EEvoFoodDisplay FoodDisplay = EEvoFoodDisplay::Stock;

	/** Follows another quantity of the cell (seedlings where seeds were carried...). Ignored when FoodResource is set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	EEvoCellSignal Signal = EEvoCellSignal::None;

	/** Where it stands: on the ground, floating on the sea or among the tree crowns. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	EEvoFloraAnchor Anchor = EEvoFloraAnchor::Ground;

	/** Distance from the crown centre (TreeCrown anchor), relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (EditCondition = "Anchor == EEvoFloraAnchor::TreeCrown"))
	float AnchorSpread = 0.05f;

	/** Slots of its own in every cell (0 = shares the slots of its layer with the other types). Food types use their own slots so every food of a cell shows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0", ClampMax = "12"))
	int32 OwnSlots = 0;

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

	/** Ripeness display: colour of an item whose stock is eaten (bare stalks, stripped twigs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color", meta = (EditCondition = "FoodDisplay == EEvoFoodDisplay::Ripeness"))
	FLinearColor DepletedColor = FLinearColor(0.32f, 0.26f, 0.16f);

	/** Ripeness display: size of an item whose stock is eaten, relative to a ripe one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0", ClampMax = "1", EditCondition = "FoodDisplay == EEvoFoodDisplay::Ripeness"))
	float DepletedScale = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rendering")
	bool bCastShadow = true;

	/** Hidden beyond this camera distance (0 = always drawn). Small plants fade out far away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rendering")
	float CullDistance = 0.f;
};

/** How the particles of a cell effect move. */
UENUM(BlueprintType)
enum class EEvoParticleStyle : uint8
{
	/** Tangled loops around the cell (insects, flies). */
	Swarm,
	/** Rise while shrinking, then start again (embers, smoke, spores). */
	Rise,
	/** Twinkle in place (sparkles of cosmic rays). */
	Twinkle
};

/**
 * Animated specks drawn over the cells where a quantity of the simulation is high: insects of the
 * undergrowth, swarms in the air (over the sea too), flies on carcasses, embers of a fire... Only the
 * cells facing the camera with the strongest signal are drawn, so the cost stays capped. Rendering only.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoCellParticles
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	TObjectPtr<UStaticMesh> Mesh;

	/** Must read per-instance custom data 0..2 for its colour (M_Speck does). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	TObjectPtr<UMaterialInterface> Material;

	/** Size of the mesh in its own units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	float MeshSize = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Signal")
	EEvoCellSignal Signal = EEvoCellSignal::FoodStock;

	/** Food resource read by the FoodStock signal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Signal")
	FName FoodResource;

	/** Cells below this signal (0..1) show nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Signal", meta = (ClampMin = "0", ClampMax = "1"))
	float MinSignal = 0.15f;

	/** Height above the ground (or the sea surface), relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion")
	float Height = 0.05f;

	/** Vertical range of the motion (rise height for Rise), relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion")
	float HeightSpread = 0.03f;

	/** Horizontal radius around the cell centre, relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion")
	float Radius = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion")
	EEvoParticleStyle Style = EEvoParticleStyle::Swarm;

	/** Animation speed (cycles per second for Rise). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion")
	float Speed = 1.f;

	/** Particles of a cell at full signal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Budget", meta = (ClampMin = "1", ClampMax = "64"))
	int32 ParticlesPerCell = 12;

	/** Most cells drawn at once (the strongest facing the camera, nearest first). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Budget", meta = (ClampMin = "1", ClampMax = "400"))
	int32 MaxCells = 60;

	/** Share of the particles kept when the camera is far from the planet (fewer, bigger specks). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Budget", meta = (ClampMin = "0", ClampMax = "1"))
	float FarParticleShare = 0.4f;

	/** Speck size relative to the cell spacing, close to the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	float Size = 0.012f;

	/** Size multiplier when the camera is far from the planet, so swarms still read as clouds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	float FarSizeScale = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FLinearColor Color = FLinearColor(0.9f, 0.75f, 0.3f);

	/** Second colour mixed per particle (sparks among the smoke...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FLinearColor SecondColor = FLinearColor(0.6f, 0.5f, 0.2f);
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
		// Seven tree slots spread over the cell: forests read as a closed carpet of crowns, creatures of the canopy sit among them.
		SlotsPerLayer[0] = 7; SlotsPerLayer[1] = 2; SlotsPerLayer[2] = 10; SlotsPerLayer[3] = 2; SlotsPerLayer[4] = 3; SlotsPerLayer[5] = 3;
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora", meta = (TitleProperty = "Name"))
	TArray<FEvoFloraType> Types;

	/** Slots per cell for each layer (canopy, understory, ground, rocks, aquatic, remains). */
	UPROPERTY(EditAnywhere, Category = "Flora", meta = (ArraySizeEnum = "/Script/evolution.EEvoFloraLayer", ClampMin = "0", ClampMax = "12"))
	int32 SlotsPerLayer[6];

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor LushLeafColor = FLinearColor(0.07f, 0.38f, 0.025f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor DryLeafColor = FLinearColor(0.36f, 0.36f, 0.07f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor ColdLeafColor = FLinearColor(0.03f, 0.20f, 0.09f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor HotLeafColor = FLinearColor(0.28f, 0.44f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	TArray<FLinearColor> FlowerColors;

	/** Animated specks over the cells (insects, swarms, flies on carcasses, embers, sparkles). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles", meta = (TitleProperty = "Name"))
	TArray<FEvoCellParticles> Particles;

	/** Camera altitude (fraction of the planet radius) from which particles use their far budget and size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	float FarAltitude = 1.6f;

	/** Camera altitude (fraction of the planet radius) under which particles use their near budget and size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	float NearAltitude = 0.25f;
};
