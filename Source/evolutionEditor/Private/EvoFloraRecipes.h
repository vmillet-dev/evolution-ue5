// Evolution — recipes of the procedural flora models: which generator, which variants, how detailed. Editor only.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvoFloraRecipes.generated.h"

/** Shape families of the flora generator (EvoFloraGenerator.cpp). */
UENUM()
enum class EEvoFloraGenerator : uint8
{
	Conifer			UMETA(ToolTip = "Spruce or fir: stacked tiers of hanging branches (Style Slender: a narrow fir)."),
	RoundTree		UMETA(ToolTip = "Round broadleaf: one or two leafy lobes with lumps, forked trunk."),
	BroadTree		UMETA(ToolTip = "Wide crowned tree: oak clumps on spreading limbs (Style Acacia: flat umbrella crown)."),
	Birch			UMETA(ToolTip = "One to three slender pale trunks with dark marks, small leaf clumps up high."),
	Palm			UMETA(ToolTip = "Coconut palm: bent ringed trunk, arching fronds (Style Double: two trunks)."),
	DeadTree		UMETA(ToolTip = "Grey snag with bare forking limbs."),
	Bush			UMETA(ToolTip = "Leafy bush (Styles Wide, Tall, Flowering)."),
	Fern			UMETA(ToolTip = "Arching fronds of paired leaflets (two sided grass material)."),
	Shrub			UMETA(ToolTip = "Dry scrub: twiggy branches with small leaf clusters."),
	Cactus			UMETA(ToolTip = "Styles Saguaro, Barrel, PricklyPear."),
	GrassTuft		UMETA(ToolTip = "Tuft of arching blades (Blades, TuftRadius, BladeHeight, BladeWidth, SeedHeads)."),
	Flowers			UMETA(ToolTip = "Flowers whose petals take the slot's flower colour (Styles Daisy, Cup, Spike)."),
	Mushrooms		UMETA(ToolTip = "A big toadstool and a small one (Style Cluster: several small caps)."),
	Reeds			UMETA(ToolTip = "Shore reeds with cattails."),
	Deadwood		UMETA(ToolTip = "Fallen mossy log (Style Stump: a stump with roots)."),
	Rock			UMETA(ToolTip = "Rock with flat fractures (Styles Default boulder, Slab, Cluster, Spire)."),
	Pebbles			UMETA(ToolTip = "Scatter of small flat stones."),
	Clover			UMETA(ToolTip = "Trefoil leaves on short stems."),
	TinyFlowers		UMETA(ToolTip = "Small wild flowers among the grass."),
	Litter			UMETA(ToolTip = "Fallen leaves and a twig."),
	Cloud			UMETA(ToolTip = "Soft cloud puff (100 units across)."),
	Fruit			UMETA(ToolTip = "Fruit hanging under a twig, taking the type colour (Style Default round fruits, Berries, Pod)."),
	Browse			UMETA(ToolTip = "Young leafy shoots arching from the ground (Style Tall: upright shoots)."),
	GrainEar		UMETA(ToolTip = "Ears of grain over a tuft of leaves (Style Default wheat with awns, Plume, Panicle)."),
	TuberPlant		UMETA(ToolTip = "Swollen root showing above the soil under leaves (Style Default rosette, Broad heart leaves, Spiky)."),
	AlgaeMat		UMETA(ToolTip = "Flat lobed mat floating on the sea with gas bladders (10 units thick)."),
	Sapling			UMETA(ToolTip = "Seedling: broadleaf sprout (Style Needles: a tiny pine)."),
	Kelp			UMETA(ToolTip = "Wavy kelp stalks with ribbon blades and bladders."),
	Coral			UMETA(ToolTip = "Coral taking the flower colour (Style Default staghorn, Brain, Wide table)."),
	Spray			UMETA(ToolTip = "Spray of a breaker: puffs fanning up from the water line (animated by M_Spray)."),
	MeadowPatch		UMETA(ToolTip = "Patch of meadow for mid altitude: clumps of broad blades over a disc (radius 100 units)."),
	FlowerPatch		UMETA(ToolTip = "Drift of flowers for mid altitude: open heads taking the flower colour (radius 90 units).")
};

/** Variation of a generator; each generator reads the styles that concern it (see the generator tooltips). */
UENUM()
enum class EEvoFloraStyle : uint8
{
	Default, Slender, Acacia, Double, Wide, Tall, Flowering, Saguaro, Barrel, PricklyPear, Daisy, Cup, Spike, Cluster, Stump, Slab, Spire,
	Berries, Pod, Plume, Panicle, Broad, Spiky, Needles, Brain
};

/** One variant of a species: the seed draws its proportions (tiers, lobes, lean, forks...). */
USTRUCT()
struct FEvoFloraVariant
{
	GENERATED_BODY()

	FEvoFloraVariant() = default;
	FEvoFloraVariant(int32 InSeed, EEvoFloraStyle InStyle = EEvoFloraStyle::Default) : Seed(InSeed), Style(InStyle) {}

	UPROPERTY(EditAnywhere, Category = "Variant")
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, Category = "Variant")
	EEvoFloraStyle Style = EEvoFloraStyle::Default;
};

/** A species of model: generated as /Game/Meshes/SM_<Name>, its other variants as SM_<Name>_1, SM_<Name>_2... */
USTRUCT()
struct FEvoFloraRecipe
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Recipe")
	FString Name;

	UPROPERTY(EditAnywhere, Category = "Recipe")
	EEvoFloraGenerator Generator = EEvoFloraGenerator::RoundTree;

	/** One mesh per entry. DA_Flora lists the variants of a flora type (the content builder fills it with every SM_<Name>_k it finds). */
	UPROPERTY(EditAnywhere, Category = "Recipe")
	TArray<FEvoFloraVariant> Variants;

	/** Uniform scale after generation (trees are normalised to about 100 units, small plants keep their natural size). */
	UPROPERTY(EditAnywhere, Category = "Recipe", meta = (ClampMin = "0.1", ClampMax = "4"))
	float Scale = 1.f;

	/** Triangle budget of leaf crowns, bushes and rocks relative to the generator's default. */
	UPROPERTY(EditAnywhere, Category = "Recipe", meta = (ClampMin = "0.25", ClampMax = "4"))
	float Detail = 1.f;

	/** Two reduced LODs for solid models (leave off for thin blades and fronds: reduction would make them vanish). */
	UPROPERTY(EditAnywhere, Category = "Recipe")
	bool bLODs = false;

	/** Solid folded leaves laid on the leafy parts, seen close to the camera only: farther away the bare volume shows, painted (0: no leaves). */
	UPROPERTY(EditAnywhere, Category = "Leaves", meta = (ClampMin = "0", ClampMax = "3000"))
	int32 Leaves = 0;

	/** Length of a leaf in units of the model (a tree is about 100 units high). */
	UPROPERTY(EditAnywhere, Category = "Leaves", meta = (ClampMin = "1", ClampMax = "30", EditCondition = "Leaves > 0"))
	float LeafSize = 7.5f;

	/** Width of a leaf relative to its length (sprays of needles: about 0.3). */
	UPROPERTY(EditAnywhere, Category = "Leaves", meta = (ClampMin = "0.1", ClampMax = "1.5", EditCondition = "Leaves > 0"))
	float LeafWidth = 0.74f;

	/** Two triangles a leaf instead of six: needles, or small leaves in great number. */
	UPROPERTY(EditAnywhere, Category = "Leaves", meta = (EditCondition = "Leaves > 0"))
	bool bSharpLeaves = false;

	UPROPERTY(EditAnywhere, Category = "Grass tuft", meta = (EditCondition = "Generator == EEvoFloraGenerator::GrassTuft", EditConditionHides, ClampMin = "1", ClampMax = "80"))
	int32 Blades = 20;

	UPROPERTY(EditAnywhere, Category = "Grass tuft", meta = (EditCondition = "Generator == EEvoFloraGenerator::GrassTuft", EditConditionHides))
	float TuftRadius = 16.f;

	UPROPERTY(EditAnywhere, Category = "Grass tuft", meta = (EditCondition = "Generator == EEvoFloraGenerator::GrassTuft", EditConditionHides))
	FVector2D BladeHeight = FVector2D(50.0, 100.0);

	UPROPERTY(EditAnywhere, Category = "Grass tuft", meta = (EditCondition = "Generator == EEvoFloraGenerator::GrassTuft", EditConditionHides))
	FVector2D BladeWidth = FVector2D(5.0, 8.0);

	/** Stalks topped with a pale seed head. */
	UPROPERTY(EditAnywhere, Category = "Grass tuft", meta = (EditCondition = "Generator == EEvoFloraGenerator::GrassTuft", EditConditionHides, ClampMin = "0", ClampMax = "12"))
	int32 SeedHeads = 0;
};

/** How the models made for M_Foliage change with distance: one mesh of each model and one flora set (DA_Flora<version>) per version, to compare them in the game. */
enum class EEvoFoliageVersion : uint8
{
	/** Leaves close up, then fewer and larger ones, then the bare volume under painted dabs, then that volume reduced. */
	Leafy,
	/** The painted volume at every distance. */
	Painted,
	/** Every leaf, thinned out by Nanite. */
	Nanite,
	Count
};

/**
 * The procedural flora models (DA_FloraRecipes, in /Game/Art, never deleted by the content builder): edit a recipe, add a
 * variant (a seed) or a species, then press Generate Meshes, or run .\Tools\BuildContent.ps1 "-Force -Only=Meshes".
 * Existing meshes are updated in place, so DA_Flora keeps its references; add new variants to DA_Flora (or rebuild it).
 * Every generated model is also written as an OBJ with vertex colours to Saved/FloraModels (Blender archive: flora.blend).
 * Editor only: nothing here is cooked into the game, which only reads the meshes through DA_Flora.
 * DA_FoliageRecipes is a second set, for the trees with leaves of the 3D overhaul (Docs/Art/UNIVERS.md): bPainted.
 */
UCLASS()
class UEvoFloraRecipes : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Flora", meta = (TitleProperty = "Name"))
	TArray<FEvoFloraRecipe> Recipes;

	/** Version of the project's default recipes this asset has received. The content builder adds the recipes of newer versions
	 *  whose name is missing (a recipe you deleted is not brought back unless a later version introduces it again). */
	UPROPERTY(VisibleAnywhere, Category = "Flora")
	int32 DefaultsVersion = 0;

	/** 1: trees, plants, rocks, ground cover, clouds. 2: food plants (fruit, browse, grain, tubers, algae, seedlings, kelp,
	 *  coral) and the spray of the shore. */
	static constexpr int32 CurrentDefaultsVersion = 2;

	/** Where the meshes are written. */
	UPROPERTY(EditAnywhere, Category = "Flora")
	FString Folder = TEXT("/Game/Meshes");

	/** Models made for M_Foliage (leaves close to the camera, painted volumes farther away), in every version of EEvoFoliageVersion. */
	UPROPERTY(EditAnywhere, Category = "Flora")
	bool bPainted = false;

	/** Painted models: size on screen (diameter of the model, share of the view) under which the leaves give way to fewer ones, then to the painted
	 *  volume, then to that volume reduced to PaintedReduction of its triangles. A tree of the game fills 0.17 at mid altitude, 0.045 from orbit. */
	UPROPERTY(EditAnywhere, Category = "Flora", meta = (EditCondition = "bPainted"))
	FVector LevelScreens = FVector(0.24, 0.095, 0.035);

	UPROPERTY(EditAnywhere, Category = "Flora", meta = (EditCondition = "bPainted", ClampMin = "0.05", ClampMax = "1"))
	float PaintedReduction = 0.5f;

	/** Regenerates every mesh of the recipes (updates the existing assets) and writes the OBJ archive. */
	UFUNCTION(CallInEditor, Category = "Flora")
	void GenerateMeshes();

	virtual bool IsEditorOnly() const override { return true; }

	/** The recipes shipped with the project introduced after SinceVersion (all of them when the asset is created). */
	static void FillDefaults(TArray<FEvoFloraRecipe>& Out, int32 SinceVersion = 0);

	/** The recipes of DA_FoliageRecipes: trees and bushes of DA_FloraRecipes with their leaves, patches of meadow and flowers for mid altitude. */
	static void FillFoliage(TArray<FEvoFloraRecipe>& Out);

	/** Adds the default recipes introduced since DefaultsVersion whose name is missing; true if the asset changed. */
	bool UpgradeDefaults();

	/** Builds the meshes of every recipe; bUpdateExisting rewrites meshes that already exist. Returns the number built. */
	int32 Generate(bool bUpdateExisting) const;

	FString MeshPath(const FEvoFloraRecipe& Recipe, int32 Variant, EEvoFoliageVersion Version = EEvoFoliageVersion::Leafy) const;

private:
	/** The versions of one painted model. */
	int32 GeneratePainted(const FEvoFloraRecipe& Recipe, int32 Variant, bool bUpdateExisting, const FString& ArchiveDir) const;
};
