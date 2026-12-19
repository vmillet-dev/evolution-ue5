// Evolution — data-driven creature appearance: a list of mesh parts shaped by genes.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvoCreatureVisualSet.generated.h"

class UStaticMesh;
class UMaterialInterface;
class AEvoCreatureActor;

/** How many copies of a part are drawn and where. */
UENUM(BlueprintType)
enum class EEvoPartLayout : uint8
{
	/** One copy at Offset. */
	Single,
	/** Two copies mirrored left / right (eyes, ears, horns). */
	MirroredPair,
	/** One mirrored pair per pair of legs of the genome, spread along the parent's length. */
	LegPairs
};

/** Procedural animation applied to a part. */
UENUM(BlueprintType)
enum class EEvoPartAnimation : uint8
{
	None,
	/** Swings back and forth while walking (alternate gait). */
	LegSwing,
	/** Wags sideways, faster while walking. */
	TailWag,
	/** Closes now and then. */
	Blink,
	/** Breathes slowly (scale pulse, faster metabolism = faster breath). */
	Breathe,
	/** Dips down while eating. */
	Graze,
	/** Unfolds the flanks during a glide. */
	Spread
};

/** Colour sent to the material (per-instance custom data 0..2, fade in 3). */
UENUM(BlueprintType)
enum class EEvoPartColor : uint8
{
	/** Lineage colour of the creature times ColorMultiplier. */
	Body,
	/** FixedColor. */
	Fixed,
	/** No custom data: the material decides (eyes, pupils). */
	Material
};

/** A gene scaling a part: Scale *= lerp(ScaleAtZero, ScaleAtOne, gene). */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoGeneScaleDriver
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	FName Gene;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	FVector ScaleAtZero = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Driver")
	FVector ScaleAtOne = FVector::OneVector;
};

/**
 * One body part. Parts form a hierarchy: a child's Offset is expressed in its parent's half
 * extents (1 = surface of the parent along that axis), a root part's Offset in creature units
 * (body radius) above the hips. Swap Mesh / Material freely: MeshExtent tells how big the mesh is.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoCreaturePart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FName Name;

	/** Parent part (None = root, attached to the creature's hips). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FName Parent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	TObjectPtr<UStaticMesh> Mesh;

	/** Optional material override (the material should read per-instance custom data for colours). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	TObjectPtr<UMaterialInterface> Material;

	/** Half size of the mesh in its own units (a 100 uu sphere is 50, 50, 50; cones and legs: Z is their full length). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FVector MeshExtent = FVector(50.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	EEvoPartLayout Layout = EEvoPartLayout::Single;

	/** Position relative to the parent (see struct comment). For mirrored parts, Y is the right side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector Offset = FVector::ZeroVector;

	/** Where the mesh's Z axis points, in parent space (right side; mirrored on the left). Cones point their tip along it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	FVector Direction = FVector::UpVector;

	/** Half size in creature units, or in parent half extents if bSizeRelativeToParent. LegPairs: Z is replaced by the leg length. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FVector Size = FVector(0.5f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	bool bSizeRelativeToParent = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	TArray<FEvoGeneScaleDriver> GeneScale;

	/** Optional structural module. Hidden at level zero, Size at level one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FName Module;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FVector GrowthPerLevel = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FVector GlideScale = FVector::OneVector;

	/** The part only grows once this gene passes VisibilityThreshold (horns, hump...). None = always visible. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	FName VisibilityGene;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0", ClampMax = "1"))
	float VisibilityThreshold = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	EEvoPartAnimation Animation = EEvoPartAnimation::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	EEvoPartColor ColorMode = EEvoPartColor::Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	float ColorMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor FixedColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rendering")
	bool bCastShadow = true;
};

/**
 * Appearance of an archetype (herbivore, carnivore...). The placeholder look is built from
 * primitive meshes; replace meshes, materials and proportions here, or plug a Blueprint actor
 * (CloseUpActorClass) for close-up creatures with real skeletal meshes and animations.
 */
UCLASS(BlueprintType)
class EVOLUTION_API UEvoCreatureVisualSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Body radius of an average adult, relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	float BodyRadius = 0.068f;

	/** Gene scaling the whole creature. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	FName SizeGene = TEXT("Size");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	FVector2D SizeScaleRange = FVector2D(0.75f, 1.45f);

	/** Gene giving the leg length (relative to the body radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	FName LegLengthGene = TEXT("Speed");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	FVector2D LegLengthRange = FVector2D(0.55f, 1.35f);

	/** Newborns start at this fraction of their adult size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Proportions")
	float NewbornScale = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parts", meta = (TitleProperty = "Name"))
	TArray<FEvoCreaturePart> Parts;

	// --- Colours ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FName SaturationGene = TEXT("Metabolism");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FVector2D SaturationRange = FVector2D(0.42f, 0.72f);

	/** Brightness from the size gene (bigger = slightly darker). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FVector2D ValueRange = FVector2D(0.6f, 0.88f);

	/** Gene blending in FurColor (thick pale fur in the cold). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FName FurGene = TEXT("ColdTolerance");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	FLinearColor FurColor = FLinearColor(0.92f, 0.94f, 0.97f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Colors")
	float FurBlend = 0.6f;

	// --- Animation ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	float LegSwingDegrees = 32.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	float StridesPerCell = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	float GrazeDipDegrees = 28.f;

	// --- Close-up actors ---
	/**
	 * Optional Blueprint actor used instead of the instanced parts for creatures near the camera
	 * (skeletal mesh, animation Blueprint...). Receives genes and pose through AEvoCreatureActor events.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close-up")
	TSoftClassPtr<AEvoCreatureActor> CloseUpActorClass;

	/** Camera distance (world units) under which a creature uses the close-up actor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close-up")
	float CloseUpDistance = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close-up", meta = (ClampMin = "0", ClampMax = "200"))
	int32 MaxCloseUpActors = 24;

	int32 FindPart(FName PartName) const;
};
