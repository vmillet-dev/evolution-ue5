// Evolution — a posed body as the instances of the meshes that draw it.

#include "Creatures/EvoCreatureAssembly.h"
#include "Creatures/EvoCreatureLook.h"
#include "Creatures/EvoCreaturePlacement.h"
#include "Creatures/EvoCreaturePose.h"
#include "Genetics/EvoGenome.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"

namespace EvoAssemblyPrivate
{
	using FBoneFrames = FEvoPartFrame[static_cast<int32>(EEvoLookBone::Count)];

	/** Rhythm of its own, so that a herd does not breathe together. */
	float HashId(int32 Id)
	{
		uint32 X = uint32(Id) * 9781u + 3u;
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return float(X & 0xFFFFFF) / float(0xFFFFFF);
	}

	/** Local rotation pointing the mesh's Z axis along Direction (parent space). */
	FQuat DirectionToQuat(const FVector& Direction)
	{
		const FVector Dir = Direction.GetSafeNormal();
		if (Dir.IsNearlyZero() || Dir.Equals(FVector::UpVector, 1e-3))
		{
			return FQuat::Identity;
		}
		if (FMath::Abs(Dir.X) > 0.95f)
		{
			return FRotationMatrix::MakeFromZY(Dir, FVector::RightVector).ToQuat();
		}
		return FRotationMatrix::MakeFromZX(Dir, FVector::ForwardVector).ToQuat();
	}

	/** Size and movements shared by all the pieces of a body. */
	struct FMotion
	{
		float IdHash = 0.f;
		float Scale = 1.f;
		/** The legs the body plan bears (the graph's, not the Legs module read again), for visual sets drawn by parts. None: the body lies on the ground. */
		int32 LegPairs = 0;
		float LegLength = 0.f;
		float Bob = 0.f;
		float Sink = 0.f;
		float EatDip = 0.f;
		float Breath = 1.f;
		float Blink = 1.f;
		float Wag = 0.f;

		FMotion(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, float Spacing)
		{
			const UEvoCreatureVisualSet& Set = *Look.Set;
			IdHash = HashId(Pose.Id);
			Scale = Look.GetScale(Genome, Pose.Growth, Pose.Fade, Spacing);
			LegPairs = Look.bSkeleton || Look.LegsModule != INDEX_NONE ? FMath::Clamp(Body.bLegPlaces ? Body.NumLegs : Body.LegPairs, 0, 8) : 2;
			LegLength = LegPairs == 0 ? Scale * Set.CrawlHeight : Scale * FMath::Lerp(Set.LegLengthRange.X, Set.LegLengthRange.Y, Genome.Get(Look.LegGene));
			Bob = Pose.WalkAmount * FMath::Abs(FMath::Sin(Pose.WalkPhase)) * 0.09f * Scale;
			Sink = (1.f - Pose.Fade) * (LegLength + Scale) * 0.9f + Pose.SwimAmount * Set.SwimSink * (LegLength + Scale);
			EatDip = Pose.EatAmount * (0.55f + 0.45f * FMath::Sin(Pose.Time * 6.5f + IdHash * 20.f)) - 0.75f * Pose.AlertAmount;
			Breath = 1.f + (0.025f + 0.03f * Genome.Get(Look.BreathDepthGene)) * FMath::Sin(Pose.Time * (1.6f + Genome.Get(Look.BreathRateGene) * 2.f) + IdHash * 10.f);
			Blink = FMath::Frac(Pose.Time * 0.23f + IdHash) > 0.965f ? 0.12f : 1.f;
			Wag = FMath::Sin(Pose.Time * 9.f + IdHash * 6.f) * (0.15f + 0.35f * Pose.WalkAmount);
		}
	};

	/** Signature of the regulation of heat: coat or bare skin, raised in the cold, extremities flushed in the heat. */
	struct FCoat
	{
		FLinearColor Body;
		FLinearColor Extremities;
		float Girth = 1.f;

		FCoat(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoCreaturePose& Pose)
		{
			Body = Extremities = Look.GetColour(Genome);
			if (Pose.bThermal)
			{
				const FLinearColor Lineage = Body;
				Look.Set->Regulation.Apply(Lineage, Pose.Regulation, Pose.Cold, Pose.Heat, Body, Extremities, Girth);
			}
		}
	};

	// ------------------------------------------------------------------------------------------------ Skeleton

	FEvoSkeletonInput MakeInput(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, const FMotion& Motion, float Girth)
	{
		FEvoSkeletonInput In;
		In.Body = Body;
		In.Scale = Motion.Scale;
		In.Cycle = Pose.WalkPhase;
		In.WalkAmount = Pose.WalkAmount;
		In.EatAmount = Pose.EatAmount;
		In.AlertAmount = Pose.AlertAmount;
		In.SwimAmount = Pose.SwimAmount;
		In.GlideAmount = Pose.GlideAmount;
		In.FlyAmount = Pose.FlyAmount;
		In.LeapAmount = Pose.LeapAmount;
		In.Grip = Pose.Grip;
		In.ClimbAmount = Pose.ClimbAmount;
		In.ReachAmount = Pose.ReachAmount;
		In.ReachHigh = Pose.ReachHigh;
		In.GraspClose = Pose.GraspClose;
		In.HoldAmount = Pose.HoldAmount;
		In.HeldSize = Pose.HeldSize;
		In.WrestleAmount = Pose.WrestleAmount;
		In.Fade = Pose.Fade;
		In.Time = Pose.Time;
		In.IdHash = Motion.IdHash;
		In.Breath = Motion.Breath;
		In.SwimSink = Look.Set->SwimSink;
		In.bDetail = Pose.bDetail;
		In.HeadScale = Look.GetHeadScale(Genome);
		// Insulation of the coat, raised in the cold: the girth of the trunk, never its length.
		In.TrunkScale = Look.GetTrunkScale(Genome) * FVector(1.f, Girth, Girth);
		In.Sway = Pose.Sway;
		return In;
	}

	/** Near the camera, its feet and its spine follow what it stands on. */
	void SetOnGround(FEvoSkeletonInput& In, const FEvoCreaturePose& Pose, const FTransform& BodyToPlanet, float Ceiling, const AEvoPlanet& Planet)
	{
		if (Pose.Support.IsSet())
		{
			// At the foot of a tree and on its bark: the ground and the trunk under a local point, along the body's down.
			In.GroundHeight = [Support = Pose.Support, BodyToPlanet, Ceiling](const FVector& Local) { return Support.HeightAt(BodyToPlanet, Local, Ceiling, 0.f); };
			In.PushOut = [Support = Pose.Support, BodyToPlanet](const FVector& Local, float Radius) { return BodyToPlanet.InverseTransformPosition(Support.PushOut(BodyToPlanet.TransformPosition(Local), Radius)); };
		}
		else
		{
			// Height of the rendered relief under a local point (never below the sea for animals on dry land).
			const FVector Origin = BodyToPlanet.GetLocation();
			const FQuat Rotation = BodyToPlanet.GetRotation();
			const bool bAboveSea = !Pose.bUnderWater && Origin.Size() >= Planet.GetWaterRadius() - 1.f;
			In.GroundHeight = [&Planet, Rotation, Origin, bAboveSea, Cell = Pose.Cell](const FVector& Local)
			{
				const FVector Dir = (Origin + Rotation.RotateVector(FVector(Local.X, Local.Y, 0.f))).GetSafeNormal();
				const float Radius = bAboveSea ? Planet.GetGroundOrWaterRadius(Dir, Cell) : Planet.GetSurfaceRadius(Dir, Cell);
				return Rotation.UnrotateVector(Dir * Radius - Origin).Z;
			};
		}
	}

	/** Poses the body plan. SpineStep: see FEvoSkeletonInput. */
	void PoseSkeleton(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, const FMotion& Motion, float Girth,
		const FTransform& BodyToPlanet, float SpineStep, FEvoDrawChunk& Out)
	{
		FEvoSkeletonInput In = MakeInput(Look, Genome, Body, Pose, Motion, Girth);
		In.SpineStep = SpineStep;
		const AEvoPlanet* Planet = Placement.Planet;
		if (Pose.bDetail && (Pose.bOnGround || Pose.Support.IsSet()) && Planet && Planet->GetGrid()->IsValidCell(Pose.Cell))
		{
			++Out.Detailed;
			SetOnGround(In, Pose, BodyToPlanet, Motion.LegLength + Motion.Scale, *Planet);
		}
		if (Pose.bDetail)
		{
			// Feet planted where they touched the relief, in the frame of the planet; trunk and tail riding over it.
			In.Anchors = Pose.Anchors;
			In.BodyToWorld = BodyToPlanet;
			In.TurnPerCycle = Pose.TurnPerCycle;
			In.DeltaTime = Pose.DeltaTime;
		}
		// Its lists keep their memory from one animal to the next; the rest starts afresh.
		FEvoSkeletonPose& Skeleton = Out.Skeleton;
		Skeleton.Trunk = Skeleton.Head = Skeleton.Tail = FEvoSkeletonFrame();
		Skeleton.bHeld = Skeleton.bReach = false;
		const uint64 BuildStart = FPlatformTime::Cycles64();
		EvoSkeleton::Build(Look.Set->Skeleton, In, Skeleton);
		Out.BuildCycles += FPlatformTime::Cycles64() - BuildStart;
		if (Skeleton.bHeld)
		{
			Out.bLastHeld = true;
			Out.LastHeld = BodyToPlanet.TransformPosition(Skeleton.HeldPoint);
		}
	}

	/** The posed body plan assembled; its trunk, head and tail are the frames parts ride on. */
	void AppendSkeleton(const FEvoCreatureLook& Look, const FEvoCreaturePose& Pose, const FCoat& Coat, const FTransform& BodyToPlanet, FEvoDrawChunk& Out, FBoneFrames& OutBones)
	{
		const FQuat Rotation = BodyToPlanet.GetRotation();
		const FVector Origin = BodyToPlanet.GetLocation();
		const FEvoSkeletonPose& Skeleton = Out.Skeleton;
		const float InvExtent = 1.f / FMath::Max(Look.Set->Skeleton.MeshExtent, KINDA_SMALL_NUMBER);
		for (const FEvoSkeletonBead& Bead : Skeleton.Beads)
		{
			FEvoInstanceBuffer& Buffer = Out.Buffers[Look.GetPieceBuffer(static_cast<int32>(Bead.Piece))];
			Buffer.Instances.Emplace(FTransform(Rotation * Bead.Rotation, Origin + Rotation.RotateVector(Bead.Center), Bead.Extent * InvExtent).ToMatrixWithScale());
			// Limbs, feet and head are the zones that shed heat: they flush when a regulating body is too hot.
			const bool bExtremity = Bead.Piece == EEvoSkeletonPiece::Limb || Bead.Piece == EEvoSkeletonPiece::Foot || Bead.Piece == EEvoSkeletonPiece::Head;
			const FLinearColor Color = (bExtremity ? Coat.Extremities : Coat.Body) * Bead.Shade;
			Buffer.Data.Append({ Color.R, Color.G, Color.B, Pose.Fade, Bead.Tube, Bead.Slope });
		}
		Out.Beads += Skeleton.Beads.Num();
		auto SetBone = [&](EEvoLookBone Bone, const FEvoSkeletonFrame& From)
		{
			FEvoPartFrame& To = OutBones[static_cast<int32>(Bone)];
			To.Origin = Origin + Rotation.RotateVector(From.Origin);
			To.Rotation = Rotation * From.Rotation;
			To.Extent = From.Extent;
		};
		SetBone(EEvoLookBone::Trunk, Skeleton.Trunk);
		SetBone(EEvoLookBone::Head, Skeleton.Head);
		SetBone(EEvoLookBone::Tail, Skeleton.Tail);
	}

	// ------------------------------------------------------------------------------------------------ Parts

	/** One instance of a part under one instance of its parent: its offset (in half extents of the parent), its side, its place in the step cycle. */
	struct FSpot
	{
		FVector Offset;
		float Side;
		float Phase;
	};

	void FindSpots(const FEvoCreaturePart& Part, const FVector& Offset, float ParentSide, int32 LegPairs, TArray<FSpot, TInlineAllocator<8>>& Out)
	{
		switch (Part.Layout)
		{
		case EEvoPartLayout::Single:
			Out.Add({ Offset * FVector(1.f, ParentSide, 1.f), ParentSide, 0.f });
			break;
		case EEvoPartLayout::MirroredPair:
			Out.Add({ FVector(Offset.X, FMath::Abs(Offset.Y), Offset.Z), 1.f, 0.f });
			Out.Add({ FVector(Offset.X, -FMath::Abs(Offset.Y), Offset.Z), -1.f, PI });
			break;
		case EEvoPartLayout::LegPairs:
			// Up to four pairs, spread along the trunk.
			for (int32 Pair = 0; Pair < LegPairs; ++Pair)
			{
				const float X = LegPairs == 1 ? 0.f : FMath::Lerp(0.6f, -0.6f, float(Pair) / (LegPairs - 1));
				for (const float Side : { 1.f, -1.f })
				{
					Out.Add({ FVector(X, Side * FMath::Abs(Part.Offset.Y), Part.Offset.Z), Side, PI * (Pair % 2) + (Side > 0.f ? PI : 0.f) });
				}
			}
			break;
		}
	}

	/** Size of a part from its genes and its module, relative to its drawing. False: this body has none. */
	bool FindGeneScale(const FEvoCreaturePart& Part, const FEvoPartLook& Runtime, const FEvoGenome& Genome, FVector& OutScale, float& OutVisibility)
	{
		// The part grows in once its gene passes the threshold.
		OutVisibility = 1.f;
		if (Runtime.VisibilityGene != INDEX_NONE)
		{
			OutVisibility = FMath::Clamp((Genome.Get(Runtime.VisibilityGene) - Part.VisibilityThreshold) / FMath::Max(1.f - Part.VisibilityThreshold, 0.05f), 0.f, 1.f);
			if (OutVisibility <= 0.01f)
			{
				return false;
			}
		}
		OutScale = FVector::OneVector;
		if (!Part.Module.IsNone())
		{
			const int32 Level = Genome.GetModule(Runtime.Module);
			if (Level == 0)
			{
				return false;
			}
			OutScale += Part.GrowthPerLevel * (Level - 1);
		}
		for (int32 Index = 0; Index < Part.GeneScale.Num(); ++Index)
		{
			OutScale *= FMath::Lerp(Part.GeneScale[Index].ScaleAtZero, Part.GeneScale[Index].ScaleAtOne, Genome.Get(Runtime.DriverGenes[Index]));
		}
		return true;
	}

	/** What the pose does to one part. ParentExtent: vertical half extent of its parent. */
	void Animate(const FEvoCreaturePart& Part, const UEvoCreatureVisualSet& Set, const FEvoCreaturePose& Pose, const FMotion& Motion, const FSpot& Spot, const FQuat& ParentRotation, double ParentExtent,
		FQuat& Local, FVector& Extent, FVector& Origin)
	{
		switch (Part.Animation)
		{
		case EEvoPartAnimation::LegSwing:
			Local = FQuat(FVector::RightVector, FMath::DegreesToRadians(Set.LegSwingDegrees) * Pose.WalkAmount * FMath::Sin(Pose.WalkPhase + Spot.Phase)) * Local;
			Local = FQuat(FVector::ForwardVector, Spot.Side * Pose.GlideAmount * 1.35f) * Local;
			break;
		case EEvoPartAnimation::Spread:
			Extent *= FMath::Lerp(FVector::OneVector, Part.GlideScale, Pose.GlideAmount);
			break;
		case EEvoPartAnimation::TailWag:
			Local = FQuat(FVector::UpVector, Motion.Wag * 0.9f) * Local;
			break;
		case EEvoPartAnimation::Blink:
			Extent.Z *= Motion.Blink;
			break;
		case EEvoPartAnimation::Breathe:
			Extent.Z *= Motion.Breath;
			break;
		case EEvoPartAnimation::Graze:
			Local = FQuat(FVector::RightVector, FMath::DegreesToRadians(Set.GrazeDipDegrees * Motion.EatDip)) * Local;
			Origin -= ParentRotation.GetUpVector() * (Motion.EatDip * ParentExtent * 0.85f);
			break;
		default:
			break;
		}
	}

	/** The parts of the visual set, each under every instance of its parent. */
	void AppendParts(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoCreaturePose& Pose, const FMotion& Motion, const FCoat& Coat, const FEvoPartFrame& Root, const FBoneFrames& Bones, FEvoDrawChunk& Out)
	{
		const UEvoCreatureVisualSet& Set = *Look.Set;
		const FVector Body(Motion.Scale);
		if (Out.Frames.Num() < Set.Parts.Num())
		{
			Out.Frames.SetNum(Set.Parts.Num());
		}
		for (TArray<FEvoPartFrame, TInlineAllocator<6>>& Placed : Out.Frames)
		{
			Placed.Reset();
		}

		for (const int32 PartIndex : Look.Order)
		{
			const FEvoCreaturePart& Part = Set.Parts[PartIndex];
			const FEvoPartLook& Runtime = Look.Parts[PartIndex];
			FVector GeneScale;
			float Visibility = 1.f;
			if (Runtime.bReplaced || !FindGeneScale(Part, Runtime, Genome, GeneScale, Visibility))
			{
				continue;
			}
			FEvoInstanceBuffer& Buffer = Out.Buffers[Look.GetPartBuffer(PartIndex)];
			const FVector Offset = Runtime.OffsetGene != INDEX_NONE ? FMath::Lerp(Part.Offset, Part.OffsetAtOne, Genome.Get(Runtime.OffsetGene)) : Part.Offset;
			// A part on a bone of the skeleton is placed like a child of that bone (offsets in its half extents).
			const bool bOnBone = Look.bSkeleton && Runtime.Parent == INDEX_NONE && Runtime.Bone != EEvoLookBone::None;
			const bool bOnRoot = Runtime.Parent == INDEX_NONE && !bOnBone;
			const int32 NumParents = Runtime.Parent == INDEX_NONE ? 1 : Out.Frames[Runtime.Parent].Num();
			for (int32 ParentInstance = 0; ParentInstance < NumParents; ++ParentInstance)
			{
				const FEvoPartFrame& Parent = bOnBone ? Bones[static_cast<int32>(Runtime.Bone)] : bOnRoot ? Root : Out.Frames[Runtime.Parent][ParentInstance];
				const FVector Along = bOnRoot ? Body : Parent.Extent;
				TArray<FSpot, TInlineAllocator<8>> Spots;
				FindSpots(Part, Offset, Parent.Side, Motion.LegPairs, Spots);
				for (const FSpot& Spot : Spots)
				{
					FVector Extent = Part.Size * (Part.bSizeRelativeToParent ? Parent.Extent : Body) * GeneScale * Visibility;
					FVector Origin;
					FQuat ParentRotation = Parent.Rotation;
					if (Part.Layout == EEvoPartLayout::LegPairs)
					{
						// Legs are spread along the parent, but hung from the hips.
						Extent.Z = Motion.LegLength;
						Origin = Root.Origin + Root.Rotation.RotateVector(FVector(Spot.Offset.X * Along.X, Spot.Offset.Y * Along.Y, Spot.Offset.Z * Motion.Scale) - FVector(0.f, 0.f, Motion.Bob * 0.5f));
						ParentRotation = Root.Rotation;
					}
					else
					{
						Origin = Parent.Origin + Parent.Rotation.RotateVector(Spot.Offset * Along);
					}
					FVector Direction = Part.Direction;
					Direction.Y *= Spot.Side;
					FQuat Local = DirectionToQuat(Direction);
					Animate(Part, Set, Pose, Motion, Spot, ParentRotation, bOnRoot ? Motion.Scale : Parent.Extent.Z, Local, Extent, Origin);

					FEvoPartFrame Placed;
					Placed.Side = Spot.Side;
					Placed.Rotation = ParentRotation * Local;
					Placed.Origin = Origin;
					Placed.Extent = Extent;
					Out.Frames[PartIndex].Add(Placed);
					if (!Runtime.bHasMesh)
					{
						continue;
					}
					const FVector MeshExtent = Part.MeshExtent.ComponentMax(FVector(KINDA_SMALL_NUMBER));
					Buffer.Instances.Emplace(FTransform(Placed.Rotation, Placed.Origin, Extent / MeshExtent).ToMatrixWithScale());
					if (Runtime.NumCustomFloats == 4)
					{
						const FLinearColor Color = Part.ColorMode == EEvoPartColor::Fixed ? Part.FixedColor : Coat.Body * Part.ColorMultiplier;
						Buffer.Data.Append({ Color.R, Color.G, Color.B, Pose.Fade });
					}
				}
			}
		}
	}
}

void EvoAssembly::Pose(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, FEvoDrawChunk& Out,
	FTransform& OutBodyToPlanet, float& OutGirth)
{
	using namespace EvoAssemblyPrivate;
	const FMotion Motion(Look, Genome, Body, Pose, Placement.Spacing);
	++Out.Drawn;
	Out.bLastHeld = false;
	OutBodyToPlanet = FTransform(FRotationMatrix::MakeFromXZ(Pose.Forward, Pose.Up).ToQuat(), Pose.Ground);
	OutGirth = Look.Set->Skeleton.GirthScale * Motion.Scale;
	// Near or far, the curve of its spine is the same one: it does not change shape as the camera comes closer.
	PoseSkeleton(Look, Genome, Body, Pose, Placement, Motion, FCoat(Look, Genome, Pose).Girth, OutBodyToPlanet, 0.15f, Out);
}

void EvoAssembly::Append(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, FEvoDrawChunk& Out)
{
	using namespace EvoAssemblyPrivate;
	const FMotion Motion(Look, Genome, Body, Pose, Placement.Spacing);
	const FCoat Coat(Look, Genome, Pose);
	++Out.Drawn;
	Out.bLastHeld = false;

	// On the hips (ground + leg length), facing forward. Between layers the pose already faces along the path (up a trunk: belly against the bark).
	FEvoPartFrame Root;
	Root.Rotation = FRotationMatrix::MakeFromXZ(Pose.Forward, Pose.Up).ToQuat();
	Root.Origin = Pose.Ground - Pose.Up * Motion.Sink + Pose.Up * (Motion.LegLength + Motion.Bob);
	Root.Extent = FVector(Motion.Scale);

	FBoneFrames Bones;
	if (Look.bSkeleton)
	{
		const FTransform BodyToPlanet(Root.Rotation, Pose.Ground);
		PoseSkeleton(Look, Genome, Body, Pose, Placement, Motion, Coat.Girth, BodyToPlanet, 0.f, Out);
		AppendSkeleton(Look, Pose, Coat, BodyToPlanet, Out, Bones);
	}
	AppendParts(Look, Genome, Pose, Motion, Coat, Root, Bones, Out);
}

// ------------------------------------------------------------------------------------------------ Chunks

void FEvoDrawChunk::Reset(int32 NumBuffers)
{
	Buffers.SetNum(NumBuffers, EAllowShrinking::No);
	for (FEvoInstanceBuffer& Buffer : Buffers)
	{
		Buffer.Instances.Reset();
		Buffer.Previous.Reset();
		Buffer.Data.Reset();
	}
	Ranges.Reset();
	Stands.Reset();
	Drawn = Detailed = Beads = 0;
	BuildCycles = 0;
	bLastHeld = false;
}

void FEvoDrawChunks::Begin(int32 Count, uint32 InFrame, bool bInMotion)
{
	Swap(Chunks, Before);
	Used = Count;
	Frame = InFrame;
	bMotion = bInMotion;
	if (Chunks.Num() < Used)
	{
		Chunks.SetNum(Used);
	}
	for (int32 Index = 0; Index < Used; ++Index)
	{
		Chunks[Index].Index = Index;
	}
}

void FEvoDrawChunks::Append(const FEvoCreatureLook& Look, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, FEvoPieceTrace& Trace, FEvoDrawChunk& Out) const
{
	if (!bMotion)
	{
		EvoAssembly::Append(Look, Genome, Body, Pose, Placement, Out);
		return;
	}
	const int32 NumMeshes = Look.CountBuffers(), First = Out.Ranges.Num();
	for (int32 Mesh = 0; Mesh < NumMeshes; ++Mesh)
	{
		Out.Ranges.Add(Out.Buffers[Look.FirstBuffer + Mesh].Instances.Num());
	}
	EvoAssembly::Append(Look, Genome, Body, Pose, Placement, Out);

	const FMatrix Stand = FTransform(FRotationMatrix::MakeFromXZ(Pose.Forward, Pose.Up).ToQuat(), Pose.Ground).ToMatrixWithScale();
	// Drawn last frame, and not on the other side of the planet since.
	const FEvoDrawChunk* Last = Trace.Frame + 1 == Frame && Before.IsValidIndex(Trace.Chunk) ? &Before[Trace.Chunk] : nullptr;
	if (Last && FVector::DistSquared(Last->Stands[Trace.Stand].GetOrigin(), Pose.Ground) > FMath::Square(2.f * Placement.Spacing))
	{
		Last = nullptr;
	}
	const FMatrix Carried = Last ? Stand.Inverse() * Last->Stands[Trace.Stand] : FMatrix::Identity;
	for (int32 Mesh = 0; Mesh < NumMeshes; ++Mesh)
	{
		FEvoInstanceBuffer& Buffer = Out.Buffers[Look.FirstBuffer + Mesh];
		const int32 Start = Out.Ranges[First + Mesh], Count = Buffer.Instances.Num() - Start;
		Out.Ranges.Add(Count);
		// The same pieces in the same order: each one where it was.
		const bool bSame = Last && Last->Ranges[Trace.FirstRange + NumMeshes + Mesh] == Count;
		const int32 From = bSame ? Last->Ranges[Trace.FirstRange + Mesh] : 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			// One more bead along the spine, a hand that has just taken something: carried by the body. An animal just met has not moved.
			const FMatrix& Now = Buffer.Instances[Start + Index].Transform;
			Buffer.Previous.Add(bSame ? Last->Buffers[Look.FirstBuffer + Mesh].Instances[From + Index].Transform : Last ? Now * Carried : Now);
		}
	}
	Trace.Chunk = Out.Index;
	Trace.FirstRange = First;
	Trace.Stand = Out.Stands.Add(Stand);
	Trace.Frame = Frame;
}

void FEvoDrawChunks::Write(const FEvoCreatureLook& Look)
{
	for (int32 Piece = 0; Piece < FEvoCreatureLook::NumPieces; ++Piece)
	{
		Write(Look.PieceMeshes[Piece].Get(), Look.GetPieceBuffer(Piece), 6);
	}
	for (int32 Part = 0; Part < Look.Parts.Num(); ++Part)
	{
		Write(Look.Parts[Part].Mesh.Get(), Look.GetPartBuffer(Part), Look.Parts[Part].NumCustomFloats);
	}
}

void FEvoDrawChunks::Write(UInstancedStaticMeshComponent* Mesh, int32 Buffer, int32 NumCustomFloats)
{
	UEvoInstancedMeshComponent* To = Cast<UEvoInstancedMeshComponent>(Mesh);
	if (!To)
	{
		return;
	}
	int32 Count = 0;
	for (const FEvoDrawChunk& Chunk : Get())
	{
		Count += Chunk.Buffers[Buffer].Instances.Num();
	}
	To->BeginWrite(Count, NumCustomFloats, bMotion);
	for (FEvoDrawChunk& Chunk : Get())
	{
		To->Write(Chunk.Buffers[Buffer].Instances, Chunk.Buffers[Buffer].Data, Chunk.Buffers[Buffer].Previous);
	}
	To->EndWrite();
}
