// Evolution — recipes of the procedural flora models: which generator, which variants, how detailed. Editor only.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvoFloraRecipes.generated.h"

/** Shape families of the flora generator (EvoFloraGenerator.cpp). */
UENUM()
enum class EEvoFloraGenerator : uint8
{
	Bush			UMETA(ToolTip = "Leafy bush (Styles Wide, Tall, Flowering)."),
	Shrub			UMETA(ToolTip = "Dry scrub: twiggy branches with small leaf clusters."),
	Cactus			UMETA(ToolTip = "Styles Saguaro, Barrel, PricklyPear."),
	Flowers			UMETA(ToolTip = "Flowers whose petals take the slot's flower colour (Styles Daisy, Cup, Spike)."),
	Mushrooms		UMETA(ToolTip = "A big toadstool and a small one (Style Cluster: several small caps)."),
	Pebbles			UMETA(ToolTip = "Scatter of small flat stones."),
	Cloud			UMETA(ToolTip = "Soft cloud puff (100 units across)."),
	Fruit			UMETA(ToolTip = "Fruit hanging under a twig, taking the type colour (Style Default round fruits, Berries, Pod)."),
	Browse			UMETA(ToolTip = "Young leafy shoots arching from the ground (Style Tall: upright shoots)."),
	GrainEar		UMETA(ToolTip = "Ears of grain over a tuft of leaves (Style Default wheat with awns, Plume, Panicle)."),
	TuberPlant		UMETA(ToolTip = "Swollen root showing above the soil under leaves (Style Default rosette, Broad heart leaves, Spiky)."),
	AlgaeMat		UMETA(ToolTip = "Flat lobed mat floating on the sea with gas bladders (10 units thick)."),
	Kelp			UMETA(ToolTip = "Wavy kelp stalks with ribbon blades and bladders."),
	Coral			UMETA(ToolTip = "Coral taking the flower colour (Style Default staghorn, Brain, Wide table)."),
	Spray			UMETA(ToolTip = "Spray of a breaker: puffs fanning up from the water line (animated by M_Spray).")
};

/** Variation of a generator; each generator reads the styles that concern it (see the generator tooltips). */
UENUM()
enum class EEvoFloraStyle : uint8
{
	Default, Wide, Tall, Flowering, Saguaro, Barrel, PricklyPear, Daisy, Cup, Spike, Cluster,
	Berries, Pod, Plume, Panicle, Broad, Spiky, Brain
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
	EEvoFloraGenerator Generator = EEvoFloraGenerator::Bush;

	/** One mesh per entry. DA_Flora lists the variants of a flora type: a new one is added there. */
	UPROPERTY(EditAnywhere, Category = "Recipe")
	TArray<FEvoFloraVariant> Variants;

	/** Uniform scale after generation (plants keep their natural size beside a tree of 100 units). */
	UPROPERTY(EditAnywhere, Category = "Recipe", meta = (ClampMin = "0.1", ClampMax = "4"))
	float Scale = 1.f;

	/** Triangle budget of bushes relative to the generator's default. */
	UPROPERTY(EditAnywhere, Category = "Recipe", meta = (ClampMin = "0.25", ClampMax = "4"))
	float Detail = 1.f;

	/** Two reduced LODs for solid models (leave off for thin blades and fronds: reduction would make them vanish). */
	UPROPERTY(EditAnywhere, Category = "Recipe")
	bool bLODs = false;
};

/**
 * The procedural flora models (DA_FloraRecipes, in /Game/Art): edit a recipe, add a
 * variant (a seed) or a species, then press Generate Meshes.
 * Existing meshes are updated in place, so DA_Flora keeps its references; add new variants to DA_Flora. The assets changed are left to be saved.
 * Every generated model is also written as an OBJ with vertex colours to Saved/FloraModels (Blender archive: flora.blend).
 * Editor only: nothing here is cooked into the game, which only reads the meshes through DA_Flora.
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

	/** Regenerates every mesh of the recipes (updates the existing assets) and writes the OBJ archive. */
	UFUNCTION(CallInEditor, Category = "Flora")
	void GenerateMeshes();

	virtual bool IsEditorOnly() const override { return true; }

private:
	FString MeshPath(const FEvoFloraRecipe& Recipe, int32 Variant) const;
};
