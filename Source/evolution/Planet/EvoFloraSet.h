// Evolution — data-driven decorative flora (trees, grass, flowers, rocks, seaweed...).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/EvoTypes.h"
#include "SceneTypes.h"
#include "EvoFloraSet.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UTextureRenderTarget2D;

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

/** Colour sent to the material (per-instance custom data 0..2). A model with its own colours takes it on what is green in it: the rest stays as in Blender. */
UENUM(BlueprintType)
enum class EEvoFloraTint : uint8
{
	/** Dry to lush with the cell's plants, darker in the cold, yellower in the heat. */
	Leaves,
	/** One colour picked per slot from FlowerColors. */
	Flowers,
	/** The biome's bare ground colour (rocks blend with the terrain). */
	Ground,
	/** FixedColor, slightly varied per slot. With LushLeafColor, a model with its own colours keeps its own green in a drought and in the cold (a cactus). */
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
	/** Around the crowns of the trees drawn in the cell (nothing where no tree stands): from the sockets Fruit_1, Fruit_2... of their models, where they have some. */
	TreeCrown		UMETA(DisplayName = "Tree crowns")
};

/** What a flora type following a food resource shows of its stock. */
UENUM(BlueprintType)
enum class EEvoFoodDisplay : uint8
{
	/** More items where the stock is higher (bones, fruit): an eaten cell empties, a growing one fills. */
	Stock,
	/** Items where the cell can grow the food: one after the other, they are eaten as the stock is, and whole again as it grows back (FEvoFloraType::Eaten). Without models for
	 *  that, each one shrinks and fades instead. */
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

	/** Other models of the same plant: each slot picks one of Mesh and these (the generated variants SM_<Name>_1, _2...,
	 *  or models of your own). Variants should share MeshHeight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora")
	TArray<TObjectPtr<UStaticMesh>> Variants;

	/** A food: what Mesh and each of its Variants look like once eaten, in the same order (bare straw, empty stalks). As many plants of a cell stay whole as it has of its food left,
	 *  the others are shown eaten. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora", meta = (EditCondition = "FoodDisplay == EEvoFoodDisplay::Ripeness"))
	TArray<TObjectPtr<UStaticMesh>> Eaten;

	/** A tree: what hangs from its crown, one of the models of the type that hangs there (Anchor = TreeCrown). None: any of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora", meta = (EditCondition = "Layer == EEvoFloraLayer::Canopy"))
	TObjectPtr<UStaticMesh> Fruit;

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

	/** Only grows on the shores of a lake: fresh water, enclosed in a land (LargestLake). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	bool bLakeside = false;

	/** A coral: never in a lake, nor on its shores (LargestLake), and always under the surface: the shallower the sea, the smaller it stays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	bool bReef = false;

	/** Underwater types: altitude range below sea level (e.g. -0.2 to -0.01 for shallow seas). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector2D DepthRange = FVector2D(-0.25f, -0.005f);

	/** Grows and withers with the cell's plants; minerals and seaweed only depend on Density. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	bool bFollowsPlants = true;

	/** Follows the stock of this food resource of the simulation instead of the plants (carcasses...): full at its heatmap maximum. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (GetOptions = "/Script/evolution.EvoWorldOptions.GetFoodsAndPlantings"))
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

	/** Distance from the crown centre (TreeCrown anchor), relative to the cell spacing. Only for trees whose models have no socket for it. */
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

	/** Width relative to the height, drawn per plant (min, max): slender or spreading individuals of the same model. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FVector2D WidthJitter = FVector2D(1.f, 1.f);

	/** Smaller where the plant barely grows (0: same size everywhere; 0.4: young trees at forest edges and in thin
	 *  woods, tall ones in dense old forests). Reads the same growth as the presence (tree cover, grass, food stock). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0", ClampMax = "0.9"))
	float SizeFromGrowth = 0.f;

	/** Random tilt (degrees) for a less regular look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	float TiltDegrees = 6.f;

	/** Pushed this far into the ground (fraction of its height) so it never floats. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	float Sink = 0.05f;

	/** Lies on the slope of the ground (1: patches of meadow) or stands upright (0: trees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0", ClampMax = "1"))
	float AlignToGround = 0.f;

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

	/** Still beyond this camera distance (0 = the wind moves it at any distance, 1 = never: a cactus). A plant that stands still keeps the shadows already drawn for it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rendering", meta = (ClampMin = "0"))
	float WindDistance = 0.f;

	/** Rigid: its shadow stays as it was first drawn, and does not follow the leaves in the wind. Auto: drawn again at every frame wherever the material moves something. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rendering")
	EShadowCacheInvalidationBehavior ShadowCache = EShadowCacheInvalidationBehavior::Auto;
};

/** What makes a ground cover type grow in a cell. */
UENUM(BlueprintType)
enum class EEvoGroundCoverSource : uint8
{
	/** The cell's grass (plants layer): lush meadows are carpeted, grazed or dry ground thins out. */
	Grass,
	/** The opposite of the grass: dry tufts and pebbles where little grows. */
	Dryness,
	/** The tree cover: ferns, leaf litter and moss of the forest floor. */
	Trees,
	/** Only the biome weights and the temperature. */
	Always,
	/** The water line: coastal cells only, items stand at sea level where the rendered ground meets the sea (spray of
	 *  the breakers). Ignores the beach, slope and snow limits; see ShoreBand. */
	Shore
};

/**
 * A small plant or mineral drawn densely around the camera when it is close to the ground (grass blades, clover, wild
 * flowers, leaf litter, small stones). Placed on the rendered terrain triangles, never on beaches, steep rock or snow.
 * Rendering only: it reads the cells (biome, grass, trees, temperature) and the terrain colour, never feeds back.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGroundCoverType
{
	GENERATED_BODY()

	FEvoGroundCoverType() { for (float& W : BiomeWeights) { W = 0.f; } }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover")
	FName Name;

	/** Each item picks one of these models. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover")
	TArray<TObjectPtr<UStaticMesh>> Meshes;

	/** Must read per-instance custom data 0..2 for its colour (M_Grass does). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover")
	TObjectPtr<UMaterialInterface> Material;

	/** Height of the models in their own units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover")
	float MeshHeight = 100.f;

	/** Density factor per biome (0 = never). */
	UPROPERTY(EditAnywhere, Category = "Placement", meta = (ArraySizeEnum = "/Script/evolution.EEvoBiome", ClampMin = "0"))
	float BiomeWeights[8];

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	EEvoGroundCoverSource Source = EEvoGroundCoverSource::Grass;

	/** Only grows between these temperatures (deg C). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector2D TemperatureRange = FVector2D(-100.f, 100.f);

	/** Items per cell at full presence, next to the camera (farther away they thin out). Shore: candidates per cell, of
	 *  which only those falling in ShoreBand are kept. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0", ClampMax = "2000"))
	float ItemsPerCell = 200.f;

	/** Shore: height of the ground around the sea level where items stand (relief units, below / above the water). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (EditCondition = "Source == EEvoGroundCoverSource::Shore"))
	FVector2D ShoreBand = FVector2D(-0.014f, 0.004f);

	/** Shore: cells whose altitude lies in this range are searched for the water line (relief units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (EditCondition = "Source == EEvoGroundCoverSource::Shore"))
	FVector2D ShoreCellAltitude = FVector2D(-0.3f, 0.3f);

	/** World height relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	float Size = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FVector2D SizeJitter = FVector2D(0.7f, 1.3f);

	/** Random tilt (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	float TiltDegrees = 12.f;

	/** Leaves: the terrain colour under the item, a little brighter (grass that blends into the ground far away). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	EEvoFloraTint Tint = EEvoFloraTint::Leaves;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor FixedColor = FLinearColor(0.5f, 0.5f, 0.5f);

	/** Brightness of Leaves items relative to the ground under them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	float GroundBrightness = 1.15f;

	/** Colour variation between items (brightness, and a shift towards yellow or blue for Leaves). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color", meta = (ClampMin = "0", ClampMax = "0.5"))
	float ColorVariation = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rendering")
	bool bCastShadow = false;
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

	/** None: the colours of the model. Else it must read per-instance custom data 0..2 for its own (M_Speck does). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	TObjectPtr<UMaterialInterface> Material;

	/** Size of the mesh in its own units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
	float MeshSize = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Signal")
	EEvoCellSignal Signal = EEvoCellSignal::FoodStock;

	/** Food resource read by the FoodStock signal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Signal", meta = (GetOptions = "/Script/evolution.EvoWorldOptions.GetFoodsAndPlantings"))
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
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UEvoFloraSet()
	{
		// Twenty tree slots spread over the cell: wooded cells read as a dense carpet of crowns, creatures of the canopy sit among them.
		SlotsPerLayer[0] = 20; SlotsPerLayer[1] = 4; SlotsPerLayer[2] = 12; SlotsPerLayer[3] = 3; SlotsPerLayer[4] = 3; SlotsPerLayer[5] = 3;
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora", meta = (TitleProperty = "Name"))
	TArray<FEvoFloraType> Types;

	/** Slots per cell for each layer (canopy, understory, ground, rocks, aquatic, remains). */
	UPROPERTY(EditAnywhere, Category = "Flora", meta = (ArraySizeEnum = "/Script/evolution.EEvoFloraLayer", ClampMin = "0", ClampMax = "32"))
	int32 SlotsPerLayer[6];

	/** Cells of the largest stretch of water that is a lake, and not the sea (FEvoFloraType::bLakeside, bReef). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora", meta = (ClampMin = "0"))
	int32 LargestLake = 60;

	/** A camera that flies through a wood does not see the trees whose crown is closer to it than this, and those that hide an animal it follows step aside further when
	 *  they are wide (world units, 0: neither). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora", meta = (ClampMin = "0"))
	float ClearAroundCamera = 0.f;

	/** Where the wind of the simulation is written for the materials, a point per cell (FEvoPlantWind). None: the plants sway by themselves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flora")
	TObjectPtr<UTextureRenderTarget2D> WindMap;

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

	/** Dense small plants around the camera close to the ground (grass blades, clover, flowers, litter, stones). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover", meta = (TitleProperty = "Name"))
	TArray<FEvoGroundCoverType> GroundCover;

	/** Camera altitude (fraction of the planet radius above the sea) above which no ground cover is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover")
	float GroundCoverMaxAltitude = 0.32f;

	/** Radius of the covered area in cell spacings: near the ground, then at the maximum altitude. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover")
	FVector2D GroundCoverRadius = FVector2D(2.4f, 4.f);

	/** Most items drawn at once (the density is lowered evenly beyond). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover", meta = (ClampMin = "1000"))
	int32 MaxGroundCoverItems = 60000;

	/** No cover below this height above the sea (fraction of the relief height): the beaches of M_Terrain (BeachHeight). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover")
	float GroundCoverBeachHeight = 0.03f;

	/** No cover on slopes steeper than this (1 - cos of the slope): the rock of M_Terrain starts at RockSlope. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover")
	float GroundCoverMaxSlope = 0.14f;

	/** No cover where the snow cover (terrain vertex alpha) passes this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover", meta = (ClampMin = "0", ClampMax = "1"))
	float GroundCoverMaxSnow = 0.4f;
};
