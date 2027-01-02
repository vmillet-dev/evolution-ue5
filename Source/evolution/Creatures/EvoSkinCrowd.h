// Evolution — the animals drawn with a whole skin each, made of pieces that they share (Docs/Art/UNIVERS.md, section 4).

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimRuntimeTransformProviderData.h"
#include "Components/InstancedSkinnedMeshComponent.h"
#include "Creatures/EvoSkinPose.h"
#include "EvoSkinCrowd.generated.h"

class AEvoPlanet;
struct FEvoBodyExtent;
struct FEvoBodyPlan;
struct FEvoSkeletonPose;

/** One animal as its skin is drawn. */
struct FEvoSkinWearer
{
	/** One piece it wears: its model, and its row among those who wear it. */
	struct FWorn
	{
		int32 Piece = INDEX_NONE;
		int32 Row = INDEX_NONE;
	};

	FEvoSkinWearer(const FEvoBodyPlan& Body, const FLinearColor& InCoat = FLinearColor::Gray) : Plan(Body), Coat(InCoat) {}

	/** Any thread: only writes itself. BodyToPlanet: where the body stands. Girth: size of one girth, Extent: how far the body goes from there (world units). */
	void Pose(const FEvoSkeletonPose& Posed, const FEvoBodyPlan& Body, const FTransform& BodyToPlanet, float Girth, const FEvoBodyExtent& Extent, uint32 Frame);

	const FEvoSkinPlan Plan;
	const FLinearColor Coat;
	FEvoSkinPose Skin;
	TArray<FWorn, TInlineAllocator<24>> Worn;
	/** Where the engine has it, which decides what is seen and how finely: it follows the animal by leaps, and the bones do the rest of the way. */
	FTransform Stand = FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	bool bLeapt = false;
	/** Last frame it was posed in. */
	uint32 LastFrame = 0;
};

/** One model of the crowd, and all those who wear it. */
USTRUCT()
struct FEvoSkinPiece
{
	GENERATED_BODY()

	/** What the instances of a model need to follow a body. */
	struct FRow
	{
		FEvoSkinWearer* Wearer = nullptr;
		FPrimitiveInstanceId Id;
		int32 Track = INDEX_NONE;
		int32 Limb = INDEX_NONE;
		int32 Place = 0;
		/** Where it stands on the head, when it stands there. */
		TOptional<FMatrix3x4> Seat;
	};

	UPROPERTY(Transient)
	TObjectPtr<UInstancedSkinnedMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UAnimRuntimeTransformProviderData> Bones;

	TSharedPtr<const FEvoSkinBinding> Binding;
	TArray<FRow> Rows;
	/** Of each row, where its bones of this frame go. */
	TArray<FAnimRuntimeTrackTransformData*> Room;
};

/**
 * Draws a crowd of animals as one continuous skin each. A piece is a model shared by all those who wear it, drawn by one component of Unreal for instanced skeletal meshes;
 * the bones of every animal are worked out here (FEvoSkinPose) and given to it each frame. Nanite does the rest: what is seen, and how finely.
 */
USTRUCT()
struct FEvoSkinCrowd
{
	GENERATED_BODY()

	FEvoSkinCrowd() = default;
	FEvoSkinCrowd(const FEvoSkinCrowd&) = delete;
	FEvoSkinCrowd& operator=(const FEvoSkinCrowd&) = delete;

	/** Game thread. Makes the models ready the first time. False: there are none (.\Tools\Models.ps1 makes them). */
	bool Prepare(AEvoPlanet& Planet);
	bool IsReady() const { return Pieces.Num() > 0; }
	void Clear();

	/** Game thread. The animal of that number, dressed the first time it is asked for, and again if it is no more the same one. Lineage: animals of the same one look alike. */
	FEvoSkinWearer& Dress(int32 Id, int32 Lineage, const FEvoBodyPlan& Body, const FLinearColor& Coat);
	/** Game thread, once the animals of the frame are posed: gives their bones to the renderer, and undresses those that are gone. */
	void Write(uint32 Frame);

	const TArray<FEvoSkinPiece>& GetPieces() const { return Pieces; }

private:
	void PutOn(FEvoSkinWearer& Wearer, const FString& Model, int32 Limb = INDEX_NONE, int32 Place = 0, const TOptional<FMatrix3x4>& Seat = {});
	/** A pair of ears on a place of the head. */
	void PutEars(FEvoSkinWearer& Wearer, const FString& Head, const FString& Ear, int32 Place);
	USkeletalMesh* GetModel(const FString& Name) const;
	void TakeOff(FEvoSkinWearer& Wearer);

	UPROPERTY(Transient)
	TArray<FEvoSkinPiece> Pieces;

	/** Models by name, without "SK_". */
	TMap<FString, int32> Models;
	/** What an animal may wear, by family. */
	TArray<FString> Trunks, Tails, Heads, Limbs, Feet, Ears;
	TMap<int32, TUniquePtr<FEvoSkinWearer>> Wearers;
	/** Of the frame, kept from one to the next for its memory: a piece, and the first of a block of its rows. */
	TArray<FIntPoint> Blocks;
	bool bLooked = false;
};

/** Its animals are its own: a crowd is never copied. */
template <>
struct TStructOpsTypeTraits<FEvoSkinCrowd> : public TStructOpsTypeTraitsBase2<FEvoSkinCrowd>
{
	enum { WithCopy = false };
};
