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

/** Instances one chunk of animals adds to one mesh. */
struct FEvoInstanceBuffer
{
	TArray<FInstancedStaticMeshInstanceData> Instances;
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

/** The chunks of a frame, written one after the other in the meshes. */
class FEvoDrawChunks
{
public:
	/** Room for that many; each one is reset by the thread that fills it. */
	void Begin(int32 Count);
	FEvoDrawChunk& operator[](int32 Index) { return Chunks[Index]; }
	TArrayView<FEvoDrawChunk> Get() { return MakeArrayView(Chunks.GetData(), Used); }
	/** Game thread: sends to the meshes of a look what every chunk has added for them. */
	void Write(const FEvoCreatureLook& Look);

private:
	void Write(UInstancedStaticMeshComponent* Mesh, int32 Buffer, int32 NumCustomFloats);

	/** Kept from one frame to the next for their memory. */
	TArray<FEvoDrawChunk> Chunks;
	int32 Used = 0;
};

namespace EvoAssembly
{
	/** Adds the instances of one body to a chunk (any thread). The same for an animal on the planet, one that dies and a portrait. */
	void Append(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, FEvoDrawChunk& Out);
}
