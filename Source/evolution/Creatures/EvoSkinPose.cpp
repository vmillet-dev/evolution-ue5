// Evolution — a posed body as the bones of its skin. The reference is in Tools/Art/Blender/univers: `spine` and `bones` (evo_skin.py), `joints` (evo_look.py), `sit` (evo_pieces.py).

#include "Creatures/EvoSkinPose.h"
#include "Algo/AnyOf.h"
#include "Algo/IndexOf.h"
#include "Creatures/EvoCreatureSkeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Genetics/EvoGenome.h"

namespace EvoSkinPosePrivate
{
	using namespace EvoMannequin;

	// ---------------------------------------------------------------- The still body

	/** Bones of its spine, from the tip of the tail to the nose: where along X, how long, how thick (evo_skin.spine of evo_pieces.dummy, in centimetres). */
	constexpr float RestX[SpineBones] = { -300.f, -275.f, -250.f, -225.f, -200.f, -175.f, -150.f, -125.f, -100.f, -75.f, -50.f, -25.f,
		0.f, 57.6f, 115.2f, 172.8f, 230.4f, 288.f, 345.6f, 403.2f, 460.8f, 518.4f, 576.f, 633.6f, 691.2f, 748.8f, 806.4f, 864.f, 921.6f,
		941.6f, 961.6f, 981.6f, 1001.6f, 1021.6f, 1041.6f, 1090.2f };
	constexpr float RestStep[SpineBones] = { 25.f, 25.f, 25.f, 25.f, 25.f, 25.02f, 25.12f, 25.43f, 26.28f, 28.08f, 31.25f, 35.82f,
		41.3f, 46.78f, 51.35f, 54.52f, 56.32f, 57.17f, 57.48f, 57.58f, 57.59f, 57.57f, 57.46f, 57.1f, 56.13f, 54.04f, 50.4f, 45.15f, 38.9f,
		32.85f, 28.31f, 26.16f, 26.57f, 28.87f, 31.73f, 33.66f };
	constexpr float RestRadius[SpineBones] = { 7.f, 10.1f, 13.08f, 16.12f, 19.16f, 22.2f, 25.24f, 28.27f, 31.31f, 34.43f, 38.45f, 43.87f,
		48.47f, 49.62f, 50.f, 50.f, 50.f, 50.f, 50.f, 50.f, 50.f, 50.f, 50.f, 50.f, 50.f, 50.f, 50.f, 49.6f, 48.42f,
		44.59f, 40.14f, 36.65f, 34.56f, 33.47f, 32.46f, 30.01f };
	/** Height of its section over its width. */
	constexpr float RestDepth = 1.08f;

	/** Its limb, on the left of the first place: where its joints are, how long and how thick its bones. */
	const FVector3f RestJoints[5] = { { 57.6f, -30.f, -14.f }, { 57.6f, -90.f, -59.f }, { 57.6f, -114.82f, -108.08f }, { 57.6f, -137.38f, -152.7f }, { 60.6f, -137.38f, -162.6f } };
	constexpr float RestLength[3] = { 75.f, 55.f, 50.f }, RestThick[3] = { 26.f, 18.f, 11.5f };
	const FVector3f RestSkull(1103.7f, 0.f, 7.5f);

	// ---------------------------------------------------------------- Proportions

	/** The skin of a trunk and of a tail next to the bodies of beads: the locks add the rest (LOOKS in evo_look.py). */
	constexpr float TrunkShare = 0.64f, TailShare = 0.57f;
	/** Length of the neck that shows under which it fills up between the shoulders and the head, in radii of the body; and room the head takes at its end. */
	constexpr float ShortNeck = 0.9f, SkullLength = 1.35f, SkullWidth = 0.47f;

	float Ease(float From, float To, float X)
	{
		const float T = FMath::Clamp((X - From) / (To - From), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	struct FBoneFrame
	{
		FVector3f At = FVector3f::ZeroVector;
		FVector3f Axes[3] = { FVector3f::ForwardVector, FVector3f::RightVector, FVector3f::UpVector };

		FBoneFrame() = default;
		/** X along a direction, Z as near as can be to another. */
		FBoneFrame(const FVector3f& InAt, const FVector3f& Along, const FVector3f& Up) : At(InAt)
		{
			Axes[0] = Along.GetSafeNormal(UE_SMALL_NUMBER, FVector3f::ForwardVector);
			Axes[2] = (Up - Axes[0] * (Up | Axes[0])).GetSafeNormal(UE_SMALL_NUMBER, FVector3f::UpVector);
			Axes[1] = Axes[2] ^ Axes[0];
		}
		/** A bone of a limb: turned the shortest way from one that hangs. Taken from a fixed axis it would flip when an arm goes level. Side: 1 on the right. */
		static FBoneFrame OfLimb(const FVector3f& At, const FVector3f& Along, float Side, const FQuat4f& Body)
		{
			const FVector3f Hang = FVector3f(0.f, 0.3f * Side, -1.f).GetSafeNormal(), Out = FVector3f(0.f, Side, 0.3f).GetSafeNormal();
			const FVector3f Way = Body.UnrotateVector(Along).GetSafeNormal(UE_SMALL_NUMBER, Hang);
			const FQuat4f Turn = FQuat4f::FindBetweenNormals(Hang, Way);
			return FBoneFrame(At, Body.RotateVector(Way), Body.RotateVector(Turn.RotateVector(Out)));
		}
	};

	/** What carries the still body around a bone to where that bone is now. Ratio: how much longer, wider and higher the bone is. */
	void Carry(const FBoneFrame& Rest, const FBoneFrame& Now, const FVector3f& Ratio, FMatrix3x4& Out)
	{
		for (int32 Row = 0; Row < 3; ++Row)
		{
			for (int32 Column = 0; Column < 3; ++Column)
			{
				Out.M[Row][Column] = Rest.Axes[0][Column] * Ratio.X * Now.Axes[0][Row] + Rest.Axes[1][Column] * Ratio.Y * Now.Axes[1][Row] + Rest.Axes[2][Column] * Ratio.Z * Now.Axes[2][Row];
			}
			Out.M[Row][3] = Now.At[Row] - (Out.M[Row][0] * Rest.At.X + Out.M[Row][1] * Rest.At.Y + Out.M[Row][2] * Rest.At.Z);
		}
	}

	/** The still limb of each side. */
	struct FRestLimbs
	{
		FBoneFrame Bones[2][4];

		FRestLimbs()
		{
			for (int32 Left = 0; Left < 2; ++Left)
			{
				const FVector3f Mirror(1.f, Left ? 1.f : -1.f, 1.f);
				for (int32 Bone = 0; Bone < 3; ++Bone)
				{
					Bones[Left][Bone] = FBoneFrame::OfLimb(RestJoints[Bone] * Mirror, (RestJoints[Bone + 1] - RestJoints[Bone]) * Mirror, Left ? -1.f : 1.f, FQuat4f::Identity);
				}
				Bones[Left][3].At = RestJoints[4] * Mirror;
			}
		}
	};

	// ---------------------------------------------------------------- The spine of a body

	/** The curve of a posed spine, read at any length along it. */
	struct FCurve
	{
		TArray<FVector3f, TInlineAllocator<128>> Points;
		TArray<float, TInlineAllocator<128>> Radii, Depths, Lengths;
		/** Where its trunk begins and ends. */
		float Rump = 0.f, Chest = 0.f;

		FCurve(const FEvoSkeletonPose& Pose, const FTransform3f& ToInstance)
		{
			const float Scale = ToInstance.GetScale3D().X;
			const float First = Pose.TrunkFrom * (Pose.SpineNum - 1), Last = Pose.TrunkTo * (Pose.SpineNum - 1);
			for (int32 Index = 0; Index < Pose.SpineNum; ++Index)
			{
				const FEvoSkeletonBead& Bead = Pose.Beads[Pose.SpineFirst + Index];
				const FVector3f Point = ToInstance.TransformPosition(FVector3f(Bead.Center));
				const int32 Num = Points.Num();
				// It steps back a little at the root of the tail, which starts inside the body: what is behind, along the way of the body itself, is left out.
				// A neck, though, may turn sharply: grazing.
				const int32 Next = FMath::Max(FMath::Min(Index + 1, FMath::FloorToInt(Last)), 1);
				const FVector3f Way = ToInstance.TransformVector(FVector3f(Pose.Beads[Pose.SpineFirst + Next].Center - Pose.Beads[Pose.SpineFirst + Next - 1].Center));
				if (Num && Index <= Last && ((Point - Points[Num - 1]) | Way) <= 0.f)
				{
					continue;
				}
				Lengths.Add(Num ? Lengths.Last() + FVector3f::Dist(Point, Points.Last()) : 0.f);
				Points.Add(Point);
				Radii.Add(static_cast<float>(Bead.Extent.Y) * Scale * TrunkShare);
				Depths.Add(static_cast<float>(Bead.Extent.Z / FMath::Max(Bead.Extent.Y, UE_KINDA_SMALL_NUMBER)));
				if (Index <= First)
				{
					Rump = Lengths.Last();
				}
				if (Index <= Last)
				{
					Chest = Lengths.Last();
				}
			}
			// Without legs nor tail, a body stops short at its rump: the skin of its tail needs some length to close it there, in a round end.
			if (Rump <= 0.f && Points.Num() > 1)
			{
				const float Long = Radii[0];
				const FVector3f Back = (Points[0] - Points[1]).GetSafeNormal() * Long;
				for (float& Length : Lengths)
				{
					Length += Long;
				}
				Rump += Long;
				Chest += Long;
				Points.Insert({ Points[0] + Back, Points[0] + 0.5f * Back }, 0);
				Radii.Insert({ 0.1f * Long, 0.85f * Long }, 0);
				Depths.Insert({ Depths[0], Depths[0] }, 0);
				Lengths.Insert({ 0.f, 0.5f * Long }, 0);
			}
		}
		float Length() const { return Lengths.Last(); }

		template <typename T>
		T Read(TConstArrayView<T> Values, float At) const
		{
			// Its points are about as far from each other.
			int32 After = FMath::Clamp(FMath::CeilToInt(At / FMath::Max(Length(), UE_KINDA_SMALL_NUMBER) * (Lengths.Num() - 1)), 1, Lengths.Num() - 1);
			while (After > 1 && Lengths[After - 1] > At)
			{
				--After;
			}
			while (After < Lengths.Num() - 1 && Lengths[After] < At)
			{
				++After;
			}
			const float Span = FMath::Max(Lengths[After] - Lengths[After - 1], UE_KINDA_SMALL_NUMBER);
			return FMath::Lerp(Values[After - 1], Values[After], FMath::Clamp((At - Lengths[After - 1]) / Span, 0.f, 1.f));
		}
		FVector3f PlaceAt(float At) const { return Read<FVector3f>(Points, At); }
	};
}

void EvoMannequin::SetLimits(USkeletalMesh& Piece)
{
	Piece.SetPositiveBoundsExtension(FVector::ZeroVector);
	Piece.SetNegativeBoundsExtension(FVector::ZeroVector);
	// Those that somebody would give it are not listened to, only how far they go beyond those of its shape.
	const FBox Still = Piece.GetBounds().GetBox(), Whole = GetLimits();
	Piece.SetPositiveBoundsExtension(Whole.Max - Still.Max);
	Piece.SetNegativeBoundsExtension(Still.Min - Whole.Min);
}

// ------------------------------------------------------------------------------------------------ Where the limbs stand

FEvoSkinPlan::FMeasures FEvoSkinPlan::Measure(const FEvoBodyPlan& Body)
{
	using namespace EvoSkinPosePrivate;
	FMeasures Out = { FMath::Max(0.3f, Body.TrunkLength), Body.Girth };
	// As EvoSkeleton poses them: those that bear, from the front, then the others.
	const int32 Legs = FMath::Clamp(Body.bLegPlaces ? Body.NumLegs : Body.LegPairs, 0, NumPlaces);
	const bool bBiped = Legs == 1 && (!Body.bLegPlaces || Body.Uprightness >= 0.5f);
	for (int32 Leg = 0; Leg < Legs; ++Leg)
	{
		Out.Add(bBiped ? 0.35f : 0.5f + (Body.bLegPlaces ? Body.LegPlace[Leg] : FMath::Lerp(0.34f, -0.34f, Legs == 1 ? 0.5f : static_cast<float>(Leg) / (Legs - 1))));
	}
	for (int32 Stub = 0; Stub < FMath::Min(Body.NumStubs, FEvoBodyPlan::MaxStubs) && Legs + Stub < NumPlaces; ++Stub)
	{
		Out.Add(0.5f + Body.StubPlace[Stub]);
	}
	return Out;
}

FEvoSkinPlan::FEvoSkinPlan(const FEvoBodyPlan& Body) : Measures(Measure(Body))
{
	using namespace EvoSkinPosePrivate;
	struct FPair
	{
		float At = 0.f;
		int32 Pair = 0;
	};
	TArray<FPair, TInlineAllocator<NumPlaces>> Pairs;
	for (int32 Index = 2; Index < Measures.Num(); ++Index)
	{
		Pairs.Add({ Measures[Index], Index - 2 });
	}
	Pairs.StableSort([](const FPair& A, const FPair& B) { return A.At < B.At; });

	// Pairs that grow at the same spot stand side by side.
	const int32 Num = Pairs.Num();
	const float Long = Measures[0], Least = FMath::Min(0.24f / Long, 0.86f / FMath::Max(Num, 1));
	auto Bound = [&Pairs]()
	{
		for (FPair& One : Pairs)
		{
			One.At = FMath::Clamp(One.At, 0.06f, 0.94f);
		}
	};
	Bound();
	for (int32 Pass = 0; Pass < 60 && Num > 1; ++Pass)
	{
		for (int32 Index = 0; Index + 1 < Num; ++Index)
		{
			const float Lack = FMath::Max(0.f, Least - (Pairs[Index + 1].At - Pairs[Index].At)) / 2.f;
			Pairs[Index].At -= Lack;
			Pairs[Index + 1].At += Lack;
		}
		Bound();
	}

	// Of all the ways to give them places in the same order, the one nearest to where they are.
	auto CentreOf = [](int32 Place) { return static_cast<float>(BonesPerPlace * Place + 1) / (TrunkBones - 1); };
	uint32 Best = 0;
	float Fewest = MAX_flt;
	for (uint32 Taken = 0; Taken < (1u << NumPlaces); ++Taken)
	{
		if (FMath::CountBits(Taken) != Num)
		{
			continue;
		}
		float Miss = 0.f;
		for (int32 Place = 0, Index = 0; Place < NumPlaces; ++Place)
		{
			if (Taken & (1u << Place))
			{
				Miss += FMath::Square(Pairs[Index++].At - CentreOf(Place));
			}
		}
		if (Miss < Fewest)
		{
			Fewest = Miss;
			Best = Taken;
		}
	}
	Places.SetNum(Num);
	// The collar of a limb keeps its length: the bones on both its sides stand there, and those of the empty places share what is left.
	constexpr float HalfCollar = 50.f / Gap;
	TArray<FVector2f, TInlineAllocator<2 * NumPlaces + 2>> Ends = { FVector2f(0.f, 0.f) };
	for (int32 Place = 0, Index = 0; Place < NumPlaces; ++Place)
	{
		if (!(Best & (1u << Place)))
		{
			continue;
		}
		Places[Pairs[Index].Pair] = static_cast<int8>(Place);
		const float At = Pairs[Index].At, Before = Index ? (At - Pairs[Index - 1].At) * 0.5f : At, After = Index + 1 < Num ? (Pairs[Index + 1].At - At) * 0.5f : 1.f - At;
		const float Half = FMath::Min(0.5f / Long, 0.92f * FMath::Min(Before, After)), Bone = static_cast<float>(BonesPerPlace * Place + 1);
		Ends.Add({ Bone - HalfCollar, At - Half });
		Ends.Add({ Bone + HalfCollar, At + Half });
		++Index;
	}
	Ends.Add({ static_cast<float>(TrunkBones - 1), 1.f });
	for (int32 Bone = 0, After = 1; Bone < TrunkBones; ++Bone)
	{
		while (After < Ends.Num() - 1 && Ends[After].X < Bone)
		{
			++After;
		}
		Share[Bone] = FMath::Lerp(Ends[After - 1].Y, Ends[After].Y, (Bone - Ends[After - 1].X) / (Ends[After].X - Ends[After - 1].X));
	}
	Squeeze = Long * BodyRadius / ((TrunkBones - 1) * Gap * FMath::Max(0.5f * Measures[1] * TrunkShare, 0.05f));
}

// ------------------------------------------------------------------------------------------------ The bones of a frame

void FEvoSkinPose::Build(const FEvoSkeletonPose& Pose, const FEvoBodyPlan& Body, const FEvoSkinPlan& Plan, float Girth, const FTransform& ToInstance)
{
	using namespace EvoSkinPosePrivate;
	const FTransform3f To(ToInstance);
	const float Scale = To.GetScale3D().X, G = Girth * Scale;
	const FQuat4f Turn = To.GetRotation();
	const FVector3f Up = Turn.GetUpVector();
	const FCurve Curve(Pose, To);
	const float Thickness = static_cast<float>(Pose.Trunk.Extent.Y) * Scale * TrunkShare, Total = Curve.Length();
	// The head is of a size of its own: a share of that of the body, and less when it is thin.
	const float HeadSize = 0.3f * G + 0.36f * Thickness;

	// Bones of the tail, of the trunk (each where its limbs want it), and of what shows of the neck; the last one is at its tip, inside the head.
	const float Shown = FMath::Max(Total - Curve.Chest - 0.48f * SkullLength * HeadSize, 0.12f * Thickness);
	float At[SpineBones], Radii[SpineBones], Depths[SpineBones], Steps[SpineBones];
	for (int32 Bone = 0; Bone < TailBones; ++Bone)
	{
		At[Bone] = Curve.Rump * Bone / TailBones;
	}
	for (int32 Bone = 0; Bone < TrunkBones; ++Bone)
	{
		At[TailBones + Bone] = FMath::Lerp(Curve.Rump, Curve.Chest, Plan.Share[Bone]);
	}
	for (int32 Bone = 1; Bone < NeckBones; ++Bone)
	{
		At[TailBones + TrunkBones + Bone - 1] = Curve.Chest + Shown * Bone / (NeckBones - 1);
	}
	At[SpineBones - 1] = Total;
	for (int32 Bone = 0; Bone < SpineBones; ++Bone)
	{
		Radii[Bone] = Curve.Read<float>(Curve.Radii, At[Bone]);
		Depths[Bone] = Curve.Read<float>(Curve.Depths, At[Bone]);
		if (Bone < TailBones && Curve.Rump > 0.f)
		{
			Radii[Bone] *= FMath::Lerp(1.f, TailShare, Ease(0.f, 0.35f, 1.f - At[Bone] / Curve.Rump));
		}
		Steps[Bone] = (At[FMath::Min(Bone + 1, SpineBones - 1)] - At[FMath::Max(Bone - 1, 0)]) / (Bone == 0 || Bone == SpineBones - 1 ? 1.f : 2.f);
	}
	// When next to nothing shows of the neck it fills up between the shoulders and the head, or it would be a groove.
	const float Short = 1.f - Ease(0.1f, ShortNeck, Shown / FMath::Max(Thickness, UE_KINDA_SMALL_NUMBER));
	for (int32 Bone = 0; Bone < NeckBones && Short > 0.f; ++Bone)
	{
		float& Radius = Radii[TailBones + TrunkBones + Bone];
		const float Full = FMath::Lerp(Radii[TailBones + TrunkBones - 1], 0.9f * SkullWidth * HeadSize, static_cast<float>(Bone) / (NeckBones - 1));
		Radius += Short * FMath::Max(Full - Radius, 0.f);
	}
	// No sudden change of stretch.
	for (int32 Pass = 0; Pass < 10; ++Pass)
	{
		float Before = Steps[0];
		for (int32 Bone = 0; Bone < SpineBones; ++Bone)
		{
			const float Here = Steps[Bone], After = Steps[FMath::Min(Bone + 1, SpineBones - 1)];
			Steps[Bone] = 0.25f * Before + 0.5f * Here + 0.25f * After;
			Before = Here;
		}
	}
	const FBoneFrame Straight;
	for (int32 Bone = 0; Bone < SpineBones; ++Bone)
	{
		// A bone looks along the spine as it goes over one thickness: sections would cross at the base of a raised neck.
		const float Reach = FMath::Max(FMath::Min(Radii[Bone] * FMath::Max(1.f, Depths[Bone]), FMath::Min(At[Bone], Total - At[Bone])), 1e-3f * Total);
		FBoneFrame Rest = Straight;
		Rest.At.X = RestX[Bone];
		Carry(Rest, FBoneFrame(Curve.PlaceAt(At[Bone]), Curve.PlaceAt(At[Bone] + Reach) - Curve.PlaceAt(At[Bone] - Reach), Up),
			FVector3f(Steps[Bone] / RestStep[Bone], Radii[Bone] / RestRadius[Bone], Radii[Bone] * Depths[Bone] / (RestRadius[Bone] * RestDepth)), Spine[Bone]);
	}

	// The head, rigid at the tip of the neck.
	const FQuat4f Facing = Turn * FQuat4f(Pose.Head.Rotation);
	const FVector3f Ahead = Facing.GetForwardVector(), Above = Facing.GetUpVector();
	FBoneFrame Skull = Straight;
	Skull.At = RestSkull;
	Carry(Skull, FBoneFrame(Curve.PlaceAt(Total) + Ahead * (0.18f * HeadSize) + Above * (0.1f * HeadSize), Ahead, Above), FVector3f(HeadSize / HeadUnit), Head);

	// The limbs: a leg that bears gets a hock (a wrist in front) between the knee and the foot, a limb that is free stays straight.
	static const FRestLimbs Rest;
	Limbs.Reset();
	Limbs.SetNumZeroed(2 * Plan.Places.Num());
	for (int32 Index = 0; Index < FMath::Min(Limbs.Num(), Pose.Marks.Num()); ++Index)
	{
		const FEvoLimbMark& Mark = Pose.Marks[Index];
		const FVector3f Hip = To.TransformPosition(FVector3f(Mark.Root)), Tip = To.TransformPosition(FVector3f(Mark.Tip)), Joint = To.TransformPosition(FVector3f(Mark.Joint));
		const FQuat4f Foot = Turn * FQuat4f(Mark.Foot);
		FVector3f Path[4] = { Hip, Joint, 0.5f * (Joint + Tip), Tip };
		float Thick[3], Palm;
		if (Mark.bStub)
		{
			const float Section = FMath::Clamp(Body.StubSection[(Index - 2 * (Plan.Places.Num() - Body.NumStubs)) / 2], 0.3f, 1.f);
			Thick[0] = 0.158f * G * Section;
			Thick[1] = 0.1f * G * Section;
			Thick[2] = 0.076f * G * Section;
			Palm = 0.11f * G * Section;
		}
		else
		{
			const float Leg = static_cast<float>(Mark.Length) * Scale / 1.06f;
			const float Width = 0.118f * FMath::Max(Leg, 0.55f * G) * (0.75f + 0.25f * FMath::Min(1.6f, Thickness / (0.4f * G)));
			Palm = 1.55f * Width;
			Path[3] = Tip + Foot.GetUpVector() * (0.8f * Palm);
			// Seen from afar a leg has no knee of its own: the one it would have.
			const FVector3f Down = Path[3] - Hip, Forward = Turn.GetForwardVector();
			const float Distance = Down.Size(), Bone = 0.53f * Leg;
			const FVector3f Way = Down / FMath::Max(Distance, UE_KINDA_SMALL_NUMBER);
			FVector3f Bend = (Joint - Hip) - Way * ((Joint - Hip) | Way);
			const float Bent = Bend.Size();
			const bool bHind = Bent > 0.02f * Leg ? (Bend | Forward) > 0.f : !Mark.bFront;
			if (Bent <= 0.02f * Leg)
			{
				Bend = (bHind ? Forward : -Forward);
				Bend = (Bend - Way * (Bend | Way)).GetSafeNormal() * FMath::Sqrt(FMath::Max(FMath::Square(Bone) - FMath::Square(0.5f * Distance), 0.f));
			}
			// How much it folds fore and aft, and not outwards like those of a spider.
			const float Sagittal = FMath::Abs((Bend / FMath::Max(Bend.Size(), UE_KINDA_SMALL_NUMBER)) | Forward);
			Path[1] = Hip + Way * (bHind ? 0.43f : 0.41f) * Distance + Bend * (bHind ? 0.75f : 0.45f);
			Path[2] = FMath::Lerp(Path[1], Path[3], bHind ? 0.55f : 0.68f) - Bend.GetSafeNormal() * ((bHind ? 0.24f : 0.03f) * Leg * Sagittal);
			const float Radii3[2][3] = { { 1.9f, 1.15f, 0.7f }, { 2.3f, 1.35f, 0.68f } };
			for (int32 K = 0; K < 3; ++K)
			{
				Thick[K] = Radii3[bHind ? 1 : 0][K] * Width;
			}
		}
		const bool bLeft = Mark.Side < 0.f;
		for (int32 Bone = 0; Bone < 3; ++Bone)
		{
			const FVector3f Way = Path[Bone + 1] - Path[Bone];
			Carry(Rest.Bones[bLeft][Bone], FBoneFrame::OfLimb(Path[Bone], Way, Mark.Side, Turn), FVector3f(Way.Size() / RestLength[Bone], Thick[Bone] / RestThick[Bone], Thick[Bone] / RestThick[Bone]), Limbs[Index].Bones[Bone]);
		}
		const FBoneFrame Hand(Path[3] + Foot.GetUpVector() * (-0.33f * Palm) + Foot.GetForwardVector() * (0.1f * Palm), Foot.GetForwardVector(), Foot.GetUpVector());
		Carry(Rest.Bones[bLeft][3], Hand, FVector3f(Palm / PalmUnit), Limbs[Index].Bones[3]);
	}
}

// ------------------------------------------------------------------------------------------------ The bones of a piece

FEvoSkinBinding::FEvoSkinBinding(const USkeletalMesh& Piece)
{
	const FReferenceSkeleton& Skeleton = Piece.GetRefSkeleton();
	const bool bWebbed = Piece.GetName().Contains(TEXT("_Fin"));
	for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
	{
		const FString Name = Skeleton.GetBoneName(Index).ToString();
		FString Kind, Number;
		if (!Name.Split(TEXT("_"), &Kind, &Number))
		{
			Kind = Name;
		}
		FBone& Bone = Bones.AddDefaulted_GetRef();
		Bone.Root = FVector3f(Skeleton.GetRefBonePose()[Index].GetLocation());
		static const TCHAR* const Limb[] = { TEXT("thigh"), TEXT("shin"), TEXT("cannon"), TEXT("palm") };
		// None of them moves on its own yet: the jaw stays closed, the lids open.
		static const TCHAR* const Head[] = { TEXT("skull"), TEXT("muzzle"), TEXT("jaw"), TEXT("eye"), TEXT("lid"), TEXT("sense"), TEXT("organ") };
		if (Kind == TEXT("spine"))
		{
			Bone.Part = EPart::Spine;
			Bone.Index = static_cast<uint8>(FCString::Atoi(*Number));
		}
		else if (Algo::AnyOf(Head, [&Kind](const TCHAR* One) { return Kind == One; }))
		{
			Bone.Part = EPart::Head;
		}
		else if (Kind != TEXT("root"))
		{
			// Digits, claws, webs and hooves follow the palm.
			const int32 Joint = Algo::IndexOfByPredicate(Limb, [&Kind](const TCHAR* One) { return Kind == One; });
			Bone.Part = EPart::Limb;
			Bone.Index = static_cast<uint8>(Joint == INDEX_NONE ? 3 : Joint);
			Bone.Size = Kind == TEXT("claw") ? 0.45f : Kind == TEXT("web") && !bWebbed ? 0.f : 1.f;
		}
	}
}

bool FEvoSkinBinding::FindSeat(const USkeletalMesh& Head, const USkeletalMesh& Sense, int32 Place, bool bLeft, FMatrix3x4& Out)
{
	const USkeletalMeshSocket* There = Head.FindSocket(*FString::Printf(TEXT("sense_%d_%d"), bLeft ? 1 : -1, Place));
	// The one of the right is its mirror, and its bones keep their names.
	const int32 Here = Sense.GetRefSkeleton().FindBoneIndex(TEXT("sense_1_0"));
	if (!There || Here == INDEX_NONE)
	{
		return false;
	}
	const FMatrix44f Seat(FTransform3f(Sense.GetRefSkeleton().GetRefBonePose()[Here].Inverse() * There->GetSocketLocalTransform()).ToMatrixWithScale());
	for (int32 Row = 0; Row < 3; ++Row)
	{
		for (int32 Column = 0; Column < 4; ++Column)
		{
			Out.M[Row][Column] = Seat.M[Column][Row];
		}
	}
	return true;
}

void FEvoSkinBinding::Write(const FEvoSkinPose& Pose, int32 Limb, int32 Place, TArrayView<FMatrix3x4> Out, const FMatrix3x4* Seat) const
{
	using namespace EvoMannequin;
	const int32 Shift = Place > 0 ? BonesPerPlace * Place : 0;
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		const FBone& Bone = Bones[Index];
		FMatrix3x4& To = Out[Index];
		switch (Bone.Part)
		{
		case EPart::Spine:
			To = Pose.Spine[FMath::Min(Bone.Index + Shift, SpineBones - 1)];
			for (int32 Row = 0; Row < 3 && Shift; ++Row)
			{
				To.M[Row][3] += To.M[Row][0] * (Shift * Gap);
			}
			break;
		case EPart::Head:
			To = Pose.Head;
			for (int32 Row = 0; Row < 3 && Seat; ++Row)
			{
				const float* const H = Pose.Head.M[Row];
				for (int32 Column = 0; Column < 4; ++Column)
				{
					To.M[Row][Column] = H[0] * Seat->M[0][Column] + H[1] * Seat->M[1][Column] + H[2] * Seat->M[2][Column] + (Column == 3 ? H[3] : 0.f);
				}
			}
			break;
		case EPart::Limb:
			To = Pose.Limbs[Limb].Bones[Bone.Index];
			for (int32 Row = 0; Row < 3 && Bone.Size != 1.f; ++Row)
			{
				float* const M = To.M[Row];
				M[3] += (1.f - Bone.Size) * (M[0] * Bone.Root.X + M[1] * Bone.Root.Y + M[2] * Bone.Root.Z);
				M[0] *= Bone.Size;
				M[1] *= Bone.Size;
				M[2] *= Bone.Size;
			}
			break;
		default:
			To.SetIdentity();
			break;
		}
	}
}
