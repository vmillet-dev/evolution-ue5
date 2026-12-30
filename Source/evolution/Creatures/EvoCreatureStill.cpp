// Evolution — one animal standing still in a space of its own, for the pictures of the interface.

#include "Creatures/EvoCreatureStill.h"
#include "Creatures/EvoCreatureAssembly.h"
#include "Creatures/EvoCreatureLook.h"
#include "Creatures/EvoCreaturePose.h"

namespace EvoCreatureStillPrivate
{
	/** The piece made in Blender: round ends, thick at the upper joint, six tenths of that at the other. */
	FEvoStillLimb MakeLimb(const FEvoSkeletonBead& Bead)
	{
		const FVector3f Centre(Bead.Center), Extent(Bead.Extent), Along = FQuat4f(Bead.Rotation).GetAxisX();
		FEvoStillLimb Out;
		Out.RadiusA = 0.97f * Extent.Z;
		Out.RadiusB = 0.6f * Extent.Z;
		Out.A = Centre - Along * FMath::Max(Extent.X - Out.RadiusA, 0.f);
		Out.B = Centre + Along * FMath::Max(Extent.X - Out.RadiusB, 0.f);
		Out.ShadeA = Out.ShadeB = Bead.Shade;
		return Out;
	}

	/** The collar at the top of a foot goes under the skin: the leg comes down into it, an ankle joins them. Not a palm, wider than long. */
	void AddAnkles(const FEvoSkeletonPose& Skeleton, float Lightest, TArray<FEvoStillLimb>& Limbs)
	{
		const int32 Bones = Limbs.Num();
		for (const FEvoSkeletonBead& Bead : Skeleton.Beads)
		{
			if (Bead.Piece != EEvoSkeletonPiece::Foot || Bead.Extent.X < Bead.Extent.Y)
			{
				continue;
			}
			FEvoStillLimb Ankle;
			Ankle.A = FVector3f(Bead.Center + Bead.Rotation.RotateVector(FVector(-0.36, 0., 0.6) * Bead.Extent));
			Ankle.B = FVector3f(Bead.Center + Bead.Rotation.RotateVector(FVector(-0.02, 0., -0.15) * Bead.Extent));
			Ankle.RadiusA = 0.72f * Bead.Extent.Y;
			Ankle.RadiusB = 0.58f * Bead.Extent.Y;
			Ankle.ShadeA = Ankle.ShadeB = Bead.Shade / Lightest;
			for (int32 Index = 0; Index < Bones; ++Index)
			{
				FEvoStillLimb& Shin = Limbs[Index];
				if (FVector3f::Dist(Shin.B, FVector3f(Bead.Center)) < 1.3f * Bead.Extent.X)
				{
					Shin.B = Ankle.A;
					Shin.RadiusB = 0.6f * Bead.Extent.Y;
				}
			}
			Limbs.Add(Ankle);
		}
	}

	/** Beads, haunches and limbs leave their pieces: they become the volumes of one skin. Membranes, hands, feet and head stay as they are. */
	void TakeSkin(const FEvoSkeletonPose& Skeleton, FEvoInstanceBuffer& Segments, FEvoInstanceBuffer& Limbs, FEvoCreatureStill& Out)
	{
		const int32 Floats = Segments.Data.Num() / FMath::Max(Segments.Instances.Num(), 1);
		float Lightest = UE_KINDA_SMALL_NUMBER;
		int32 Seen = 0;
		FEvoInstanceBuffer Kept;
		for (int32 Index = 0; Index < Skeleton.Beads.Num(); ++Index)
		{
			const FEvoSkeletonBead& Bead = Skeleton.Beads[Index];
			if (Bead.Piece == EEvoSkeletonPiece::Limb)
			{
				Out.Shape.Limbs.Add(MakeLimb(Bead));
			}
			if (Bead.Piece != EEvoSkeletonPiece::Segment)
			{
				continue;
			}
			const FVector3f Centre(Bead.Center), Extent(Bead.Extent);
			const FQuat4f Rotation(Bead.Rotation);
			const int32 Instance = Seen++;
			const float* Data = &Segments.Data[Instance * Floats];
			if (Index >= Skeleton.SpineFirst && Index < Skeleton.SpineFirst + Skeleton.SpineNum)
			{
				Out.Shape.Spine.Add({ Centre, Rotation.GetAxisY(), Rotation.GetAxisZ(), Extent.Y, Extent.Z, Bead.Shade });
				if (Bead.Shade > Lightest)
				{
					Lightest = Bead.Shade;
					Out.SkinColour = FLinearColor(Data[0], Data[1], Data[2]);
				}
			}
			else if (Bead.Tube > 0.f)
			{
				Out.Shape.Masses.Add({ Centre, Rotation, Extent, Bead.Shade });
			}
			else
			{
				Kept.Instances.Add(Segments.Instances[Instance]);
				Kept.Data.Append(Data, Floats);
			}
		}
		for (FEvoSpineRing& Ring : Out.Shape.Spine)
		{
			Ring.Shade /= Lightest;
		}
		for (FEvoStillMass& Mass : Out.Shape.Masses)
		{
			Mass.Shade /= Lightest;
		}
		for (int32 Index = 0; Index < Out.Shape.Limbs.Num(); ++Index)
		{
			FEvoStillLimb& Limb = Out.Shape.Limbs[Index];
			Limb.ShadeA /= Lightest;
			Limb.ShadeB /= Lightest;
			// The first bone of a limb leaves the flank with the shade of the body.
			const bool bNext = Index > 0 && FVector3f::Dist(Out.Shape.Limbs[Index - 1].B, Limb.A) < 2.f * Limb.RadiusA;
			if (!bNext)
			{
				Limb.ShadeA = 1.f;
			}
		}
		AddAnkles(Skeleton, Lightest, Out.Shape.Limbs);
		Segments = MoveTemp(Kept);
		Limbs = FEvoInstanceBuffer();
	}
}

bool FEvoCreatureStill::IsLive() const
{
	return !SkinLike.IsStale() && !Meshes.ContainsByPredicate([](const FMesh& One) { return !One.Like.IsValid(); });
}

bool FEvoCreatureStill::Read(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePlacement& Placement, float Regulation, float Step, bool bRegulation)
{
	Meshes.Reset();
	Shape.Reset();
	// Eyes open, breath at rest, head a little raised: an animal that looks up.
	FEvoCreaturePose Pose;
	Pose.Time = 1.f;
	Pose.AlertAmount = 0.35f;
	Pose.WalkAmount = Step;
	Pose.WalkPhase = 0.12f;
	Pose.bDetail = true;
	Pose.bThermal = bRegulation;
	Pose.Regulation = Regulation;
	FEvoDrawChunk Chunk;
	Chunk.Reset(Look.FirstBuffer + Look.CountBuffers());
	EvoAssembly::Append(Look, Genome, Body, Pose, Placement, Chunk);
	Head = Chunk.Skeleton.Head.Origin;
	HeadExtent = Chunk.Skeleton.Head.Extent;

	constexpr int32 Segment = static_cast<int32>(EEvoSkeletonPiece::Segment), Limb = static_cast<int32>(EEvoSkeletonPiece::Limb);
	if (Look.bSkeleton && Chunk.Skeleton.SpineNum > 2)
	{
		EvoCreatureStillPrivate::TakeSkin(Chunk.Skeleton, Chunk.Buffers[Look.GetPieceBuffer(Segment)], Chunk.Buffers[Look.GetPieceBuffer(Limb)], *this);
		SkinLike = Look.PieceMeshes[Segment];
	}

	auto Take = [this, &Chunk](int32 Buffer, UInstancedStaticMeshComponent* Like, bool bHead)
	{
		FEvoInstanceBuffer& From = Chunk.Buffers[Buffer];
		if (Like && !From.Instances.IsEmpty())
		{
			Meshes.Add({ Like, MoveTemp(From.Instances), MoveTemp(From.Data), bHead });
		}
	};
	for (int32 Piece = 0; Piece < FEvoCreatureLook::NumPieces; ++Piece)
	{
		Take(Look.GetPieceBuffer(Piece), Look.PieceMeshes[Piece].Get(), Piece == static_cast<int32>(EEvoSkeletonPiece::Head));
	}
	for (int32 Part = 0; Part < Look.Parts.Num(); ++Part)
	{
		// Up to the bone it hangs from.
		int32 Root = Part;
		while (Look.Parts[Root].Parent != INDEX_NONE)
		{
			Root = Look.Parts[Root].Parent;
		}
		Take(Look.GetPartBuffer(Part), Look.Parts[Part].Mesh.Get(), Look.Parts[Root].Bone == EEvoLookBone::Head);
	}
	return !Meshes.IsEmpty();
}
