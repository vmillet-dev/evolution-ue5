// Evolution — a visual set read for the genome of the game.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoCreatureVisualSet.h"

class AEvoPlanet;
class UEvoGenomeConfig;
class UEvoSimulation;
class UInstancedStaticMeshComponent;
struct FEvoBodyPlan;
struct FEvoCreature;
struct FEvoGenome;
struct FEvoSpecies;

/** Bones of the skeleton that parts can ride on. */
enum class EEvoLookBone : uint8
{
	None,
	Trunk,
	Head,
	Tail,
	Count
};

/** One part of the set: the genes it follows, and what draws it. */
struct FEvoPartLook
{
	TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
	int32 Parent = INDEX_NONE;
	int32 VisibilityGene = INDEX_NONE;
	int32 OffsetGene = INDEX_NONE;
	int32 Module = INDEX_NONE;
	TArray<int32, TInlineAllocator<4>> DriverGenes;
	EEvoLookBone Bone = EEvoLookBone::None;
	/** The skeleton draws it. */
	bool bReplaced = false;
	/** Without a mesh, a part only carries others. */
	bool bHasMesh = false;
	int32 NumCustomFloats = 4;
};

/** How large a body is drawn (world units), from the place where it stands. */
struct FEvoBodyExtent
{
	float HalfLength = 0.f;
	/** Height of the middle of its body. */
	float Middle = 0.f;
	/** Neck and tail stretched, head raised. */
	float Ahead = 0.f;
	float Behind = 0.f;
	float Top = 0.f;
	/** On either side, its longest limb stretched. */
	float Side = 0.f;
};

/**
 * A visual set read for the genome of the game: the genes and modules its pieces follow, the order they are placed in, and the instanced mesh that draws each of them.
 * What the planet, the portraits and the marks of the interface know of a body comes from here, so that they all speak of the same one.
 */
struct EVOLUTION_API FEvoCreatureLook
{
	static constexpr int32 NumPieces = static_cast<int32>(EEvoSkeletonPiece::Count);

	/** Everything but the meshes. */
	void Read(const UEvoCreatureVisualSet& InSet, const UEvoGenomeConfig& Config);
	/** Then what draws it on that planet; the caller keeps what is made. */
	void MakeMeshes(AEvoPlanet& Planet, bool bIndirectLighting, TArray<TObjectPtr<UInstancedStaticMeshComponent>>& OutMade);

	bool IsValid() const { return Set.IsValid(); }

	/** A dead body shrinks as it fades. */
	static float GetFadeScale(float Fade) { return 0.35f + 0.65f * Fade; }
	/** Size of the animal (world units). Growth: 1 an adult; Fade: 1 alive; Spacing: between two cells. */
	float GetScale(const FEvoGenome& Genome, float Growth, float Fade, float Spacing) const;
	/** From the size of a newborn to that of an adult. */
	float GetGrowth(float Age, float MaturityAge) const;
	/** Hue of the lineage, saturation, coat. */
	FLinearColor GetColour(const FEvoGenome& Genome) const;
	FEvoBodyExtent Measure(const FEvoBodyPlan& Body, float Scale) const;
	/** Length, height and front reach that its paths between two layers are drawn for. */
	FVector MeasureForMoves(const FEvoBodyPlan& Body, float Scale) const;
	/** What the genes make of the trunk and of the head of the skeleton. */
	FVector GetTrunkScale(const FEvoGenome& Genome) const;
	FVector GetHeadScale(const FEvoGenome& Genome) const;

	/** Genes that change what it looks like (size, colour, coat, parts). */
	void GetVisibleGenes(TArray<int32>& Out) const;
	/** The living adult closest to the average of its species, in what shows of its body: the one that stands for it (null: none lives). */
	const FEvoCreature* ChooseModel(const UEvoSimulation& Simulation, const FEvoSpecies& Species) const;

	/** Its instance buffers in each chunk: the pieces of the skeleton, then the parts. */
	int32 GetPieceBuffer(int32 Piece) const { return FirstBuffer + Piece; }
	int32 GetPartBuffer(int32 Part) const { return FirstBuffer + NumPieces + Part; }
	int32 CountBuffers() const { return NumPieces + Parts.Num(); }

	TWeakObjectPtr<const UEvoCreatureVisualSet> Set;
	TArray<FEvoPartLook> Parts;
	/** Parts sorted so that parents come first. */
	TArray<int32> Order;
	/** Body assembled from the body plan (FEvoSkeletonLook), one mesh per piece (segment, limb, head, foot). */
	bool bSkeleton = false;
	TWeakObjectPtr<UInstancedStaticMeshComponent> PieceMeshes[NumPieces];
	int32 FirstBuffer = 0;

	int32 SizeGene = INDEX_NONE;
	int32 LegGene = INDEX_NONE;
	int32 SaturationGene = INDEX_NONE;
	int32 BreathRateGene = INDEX_NONE;
	int32 BreathDepthGene = INDEX_NONE;
	int32 FurGene = INDEX_NONE;
	/** Module giving the number of leg pairs (LegPairs layout). */
	int32 LegsModule = INDEX_NONE;
	TArray<int32, TInlineAllocator<4>> TrunkDrivers;
	TArray<int32, TInlineAllocator<4>> HeadDrivers;
};
