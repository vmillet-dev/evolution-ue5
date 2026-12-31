// Evolution — recipes of the procedural flora models: which generator, which variants, how detailed. Editor only.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvoFloraRecipes.generated.h"

class UMaterialInterface;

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
	MeadowPatch		UMETA(ToolTip = "Patch of meadow: clumps of fine blades over a disc (radius 100 units)."),
	FlowerPatch		UMETA(ToolTip = "Drift of flowers taking the flower colour, radius 100 units (Style Default open heads, Spike).")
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

/** A species of model: generated as SM_<Name> in the folder of its recipes, its other variants as SM_<Name>_1, SM_<Name>_2... */
USTRUCT()
struct FEvoFloraRecipe
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Recipe")
	FString Name;

	UPROPERTY(EditAnywhere, Category = "Recipe")
	EEvoFloraGenerator Generator = EEvoFloraGenerator::RoundTree;

	/** One mesh per entry. DA_Flora lists the variants of a flora type: a new one is added there. */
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

/**
 * The procedural flora models (DA_FloraRecipes, in /Game/Art): edit a recipe, add a
 * variant (a seed) or a species, then press Generate Meshes.
 * Existing meshes are updated in place, so DA_Flora keeps its references; add new variants to DA_Flora. The assets changed are left to be saved.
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

	/** Where the meshes are written. */
	UPROPERTY(EditAnywhere, Category = "Flora")
	FString Folder = TEXT("/Game/Meshes");

	/** Models made for M_Foliage. Those with leaves are made twice, to compare them in the game: SM_<Name> with our own levels of detail (fewer and larger leaves,
	 *  then a painted volume), and SM_<Name>_Nanite with every leaf, thinned out by Nanite. */
	UPROPERTY(EditAnywhere, Category = "Flora")
	bool bPainted = false;

	/** What the painted models wear: close up, where the wind moves them (first two levels), then farther away, where it is not seen (the others). */
	UPROPERTY(EditAnywhere, Category = "Flora", meta = (EditCondition = "bPainted"))
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, Category = "Flora", meta = (EditCondition = "bPainted"))
	TObjectPtr<UMaterialInterface> StillMaterial;

	/** Painted models: size on screen under which the leaves give way to fewer ones, then to fewer still, then to the painted volume, reduced to PaintedReduction
	 *  of its triangles. Unreal reads the diagonal of the box of the model, not its height: a tree of the game (2.4 m high, 3.5 m across the corners) fills 0.33 at
	 *  20 m, 0.13 at 50 m, 0.07 at 95 m. */
	UPROPERTY(EditAnywhere, Category = "Flora", meta = (EditCondition = "bPainted"))
	FVector LevelScreens = FVector(0.33, 0.13, 0.07);

	UPROPERTY(EditAnywhere, Category = "Flora", meta = (EditCondition = "bPainted", ClampMin = "0.05", ClampMax = "1"))
	float PaintedReduction = 0.5f;

	/** Regenerates every mesh of the recipes (updates the existing assets) and writes the OBJ archive. */
	UFUNCTION(CallInEditor, Category = "Flora")
	void GenerateMeshes();

	virtual bool IsEditorOnly() const override { return true; }

private:
	FString MeshPath(const FEvoFloraRecipe& Recipe, int32 Variant) const;
	/** One painted model, with our levels and with Nanite. */
	void GeneratePainted(const FEvoFloraRecipe& Recipe, int32 Variant, const FString& ArchiveDir) const;
};
