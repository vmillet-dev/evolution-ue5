// Evolution — a posed body as the instances of the meshes that draw it.

#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Creatures/EvoCreatureSkeleton.h"

struct FEvoBodyPlan;
struct FEvoCreatureLook;
struct FEvoCreaturePlacement;
struct FEvoCreaturePose;
struct FEvoGenome;
struct FEvoPieceTrace;

/** Instances one chunk of animals adds to one mesh. */
struct FEvoInstanceBuffer
{
	TArray<FInstancedStaticMeshInstanceData> Instances;
	/** Where each of them was in the frame before (evo.PieceMotion). */
	TArray<FMatrix> Previous;
	TArray<float> Data;
};

/** Frame of a placed part: its children attach to it. Extent: half of its size (world units). */
struct FEvoPartFrame
{
	FVector Origin = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	FVector Extent = FVector::OneVector;
	float Side = 1.f;
};

/** What one worker thread builds: instances per mesh (FEvoCreatureLook::GetPieceBuffer), memory kept from one animal to the next, and counters. */
struct FEvoDrawChunk
{
	TArray<FEvoInstanceBuffer> Buffers;
	/** Its place among the chunks of the frame. */
	int32 Index = 0;
	/** Per animal drawn: for each mesh of its look, its first instance here, then for each mesh how many; and where the animal stood. */
	TArray<int32> Ranges;
	TArray<FMatrix> Stands;
	/** Frames of the parts placed so far (a part has one instance per instance of its parent). */
	TArray<TArray<FEvoPartFrame, TInlineAllocator<6>>> Frames;
	FEvoSkeletonPose Skeleton;
	int32 Drawn = 0;
	int32 Detailed = 0;
	int32 Beads = 0;
	uint64 BuildCycles = 0;
	/** Where the last animal added holds something with a hand (in the space of the planet), if it does. */
	FVector LastHeld = FVector::ZeroVector;
	bool bLastHeld = false;

	void Reset(int32 NumBuffers);
};

/**
 * The chunks of a frame, written one after the other in the meshes. Those of the frame before are kept: every piece says where it was, which the temporal
 * anti-aliasing needs of anything that moves.
 */
class FEvoDrawChunks
{
public:
	/** Room for that many; each one is reset by the thread that fills it. Frame: its number. bInMotion: the pieces say where they were (evo.PieceMotion). */
	void Begin(int32 Count, uint32 InFrame, bool bInMotion);
	/** The meshes have changed: the frame before says nothing of the pieces to come. */
	void Forget() { Before.Reset(); }
	FEvoDrawChunk& operator[](int32 Index) { return Chunks[Index]; }
	TArrayView<FEvoDrawChunk> Get() { return MakeArrayView(Chunks.GetData(), Used); }
	/** Adds the instances of one animal to a chunk of this frame, and where each of them was in the one before (any thread). Trace: of that animal, updated. */
	void Append(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, FEvoPieceTrace& Trace, FEvoDrawChunk& Out) const;
	/** Game thread: sends to the meshes of a look what every chunk has added for them. */
	void Write(const FEvoCreatureLook& Look);

private:
	void Write(UInstancedStaticMeshComponent* Mesh, int32 Buffer, int32 NumCustomFloats);

	/** Of this frame and of the one before, exchanged every frame. */
	TArray<FEvoDrawChunk> Chunks;
	TArray<FEvoDrawChunk> Before;
	int32 Used = 0;
	uint32 Frame = 0;
	bool bMotion = true;
};

namespace EvoAssembly
{
	/** Poses the skeleton of one body in a chunk and draws nothing (any thread): for those that have a whole skin. OutGirth: size of one girth (world units). */
	void Pose(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, FEvoDrawChunk& Out, FTransform& OutBodyToPlanet, float& OutGirth);

	/** Adds the instances of one body to a chunk (any thread). The same for an animal on the planet, one that dies and a portrait. */
	void Append(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, FEvoDrawChunk& Out);
}
