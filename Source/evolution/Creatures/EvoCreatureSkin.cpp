// Evolution — the skin of a body at rest, and its bones along a posed spine.

#include "Creatures/EvoCreatureSkin.h"
#include "Creatures/EvoSkeletonLayers.h"

namespace EvoSkinPrivate
{
	/** Sides of the tube, rings between two bones, rings of a rounded end. */
	static constexpr int32 Sides = 20, RingsPerBone = 3, CapRings = 5;
	static constexpr int32 TailCap = EvoSkin::NumSpineBones, HeadCap = EvoSkin::NumSpineBones + 1;

	/** The end of the tail at rest (the skin is centred on the origin). */
	static float RestX(int32 Bone) { return (Bone - 0.5f * (EvoSkin::NumSpineBones - 1)) * EvoSkin::BoneSpacing; }

	/** One ring: its place, its radius (a tip: all its vertices exactly at the same point) and how much its normals lean along X. */
	static void AddRing(EvoSkin::FMesh& Out, float X, float RingRadius, float Lean, int32 First, int32 Second, float SecondWeight)
	{
		for (int32 I = 0; I <= Sides; ++I)
		{
			// The seam under the belly, both its edges on the same line.
			const float Angle = 2.f * PI * (I % Sides) / Sides - 0.5f * PI;
			const FVector3f Outward(0.f, FMath::Cos(Angle), FMath::Sin(Angle));
			EvoSkin::FVertex& V = Out.Vertices.AddDefaulted_GetRef();
			V.Position = RingRadius > 1e-3f ? FVector3f(X, 0.f, 0.f) + Outward * RingRadius : FVector3f(X, 0.f, 0.f);
			V.Normal = Outward * FMath::Sqrt(FMath::Max(0.f, 1.f - Lean * Lean)) + FVector3f(Lean, 0.f, 0.f);
			V.UV = FVector2f(X / (EvoSkin::BoneSpacing * EvoSkin::NumSpineBones) + 0.5f, static_cast<float>(I) / Sides);
			V.Bones[0] = First;
			V.Bones[1] = Second;
			V.SecondWeight = SecondWeight;
		}
	}
}

FTransform EvoSkin::GetBindPose(int32 Bone)
{
	const float X = Bone < NumSpineBones ? EvoSkinPrivate::RestX(Bone) : EvoSkinPrivate::RestX(Bone == EvoSkinPrivate::TailCap ? 0 : NumSpineBones - 1);
	return FTransform(FVector(X, 0.f, 0.f));
}

FName EvoSkin::GetBoneName(int32 Bone)
{
	return Bone == EvoSkinPrivate::TailCap ? FName(TEXT("tail_end")) : Bone == EvoSkinPrivate::HeadCap ? FName(TEXT("neck_end")) : FName(*FString::Printf(TEXT("spine_%02d"), Bone));
}

void EvoSkin::BuildMesh(FMesh& Out)
{
	using namespace EvoSkinPrivate;
	Out.Vertices.Reset();
	Out.Triangles.Reset();
	// From the tip of the tail to the head: a rounded end, the tube, a rounded end. The first ring of an end is a point.
	for (int32 Ring = 0; Ring < CapRings; ++Ring)
	{
		const float Angle = 0.5f * PI * Ring / CapRings;
		AddRing(Out, RestX(0) - Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle), -FMath::Cos(Angle), TailCap, TailCap, 0.f);
	}
	for (int32 Bone = 0; Bone < NumSpineBones - 1; ++Bone)
	{
		for (int32 Ring = 0; Ring < RingsPerBone; ++Ring)
		{
			const float Along = static_cast<float>(Ring) / RingsPerBone;
			AddRing(Out, RestX(Bone) + Along * BoneSpacing, Radius, 0.f, Bone, Bone + 1, Along);
		}
	}
	AddRing(Out, RestX(NumSpineBones - 1), Radius, 0.f, NumSpineBones - 1, NumSpineBones - 1, 0.f);
	for (int32 Ring = 1; Ring <= CapRings; ++Ring)
	{
		const float Angle = 0.5f * PI * Ring / CapRings;
		AddRing(Out, RestX(NumSpineBones - 1) + Radius * FMath::Sin(Angle), Radius * FMath::Cos(Angle), FMath::Sin(Angle), HeadCap, HeadCap, 0.f);
	}
	const int32 Row = Sides + 1, Rings = Out.Vertices.Num() / Row;
	for (int32 Ring = 0; Ring + 1 < Rings; ++Ring)
	{
		for (int32 I = 0; I < Sides; ++I)
		{
			const int32 A = Ring * Row + I, B = A + 1, C = A + Row, D = C + 1;
			// The two ends are points: one triangle there.
			if (Ring > 0) { Out.Triangles.Append({ A, C, B }); }
			if (Ring + 2 < Rings) { Out.Triangles.Append({ B, C, D }); }
		}
	}
}

bool EvoSkin::PoseBones(TConstArrayView<FEvoSpinePoint> Spine, TArrayView<FTransform> OutBones)
{
	using namespace EvoSkinPrivate;
	if (Spine.Num() < 2 || OutBones.Num() != NumBones) { return false; }
	// Where the tail enters the trunk the spine steps back a little: beads hide it, a skin would fold over it.
	TArray<FEvoSpinePoint, TInlineAllocator<48>> Line;
	for (const FEvoSpinePoint& Point : Spine)
	{
		if (Line.Num() > 1 && ((Point.Position - Line.Last().Position) | (Line.Last().Position - Line[Line.Num() - 2].Position)) <= 0.f) { continue; }
		Line.Add(Point);
	}
	EvoSkeletonLayers::FSpineCurve Curve(Line);
	const float Step = Curve.Length / (NumSpineBones - 1);
	for (int32 Bone = 0; Bone < NumSpineBones; ++Bone)
	{
		const float Along = Bone * Step;
		const EvoSkeletonLayers::FSpineCurve::FSample Here = Curve.At(Along);
		// Where the spine turns shorter than the body is thick (the base of a raised neck), sections square to it would cross on the inner side and fold
		// the skin: each looks along the spine as it goes over one thickness.
		const float Reach = FMath::Min3(Here.Radius * FMath::Max(1.f, Here.Depth), Along, Curve.Length - Along);
		const FVector Way = Reach > 0.f ? Curve.At(Along + Reach).Center - Curve.At(Along - Reach).Center : FVector::ZeroVector;
		const FQuat Rotation = EvoSkeletonLayers::AlongX(Way.IsNearlyZero() ? Here.Way : Way, FVector::UpVector);
		const float Swell = Here.Radius / Radius;
		OutBones[Bone] = FTransform(Rotation, Here.Center, FVector(Step / BoneSpacing, Swell, Swell * Here.Depth));
		if (Bone == 0 || Bone == NumSpineBones - 1) { OutBones[Bone == 0 ? TailCap : HeadCap] = FTransform(Rotation, Here.Center, FVector(Swell, Swell, Swell * Here.Depth)); }
	}
	return true;
}
