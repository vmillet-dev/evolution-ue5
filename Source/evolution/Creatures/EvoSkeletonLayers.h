// Evolution — the layers a body is posed in, one after the other: posture (trunk, tail, neck, head), steps (the legs that bear), gestures
// (the limbs that do not, and the curves of the visual set), then the pieces along the spine. One file per layer; each reads what the ones
// before it have placed. Shared by EvoSkeleton::Build and nobody else.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoCreatureSkeleton.h"

namespace EvoSkeletonLayers
{
	/** A point of the spine, from the tip of the tail to the head. */
	struct FSpinePoint
	{
		FVector Position;
		float Radius;
		/** Section height over width. */
		float Depth;
		float Shade;
	};

	/** Where a limb that does not bear grows from (buds, auxiliary and vestigial legs): root, towards the head, up, girth. */
	struct FStubRoot
	{
		FVector Root, Along, Up;
		float Radius;
	};

	/** What the curves of the visual set add to the posture this frame (FEvoGesture): radians, leg lengths for the lift. All zero without any. */
	struct FGestureOffsets
	{
		float NeckPitch = 0.f, NeckYaw = 0.f, HeadPitch = 0.f;
		float TrunkPitch = 0.f, TrunkRoll = 0.f, TrunkLift = 0.f;
		float TailPitch = 0.f, TailYaw = 0.f;
	};

	/** One body in one frame: its sizes, what it stands on, what it does, and what the layers have placed so far. Local space (X ahead, Y right, Z up). */
	struct FEvoPoseContext
	{
		FEvoPoseContext(const FEvoSkeletonLook& InLook, const FEvoSkeletonInput& InInput, FEvoSkeletonPose& InOut);

		const FEvoSkeletonLook& Look;
		const FEvoSkeletonInput& In;
		FEvoSkeletonPose& Out;
		const FEvoBodyPlan& B;

		// --- Sizes (world units) ---
		/** One girth. */
		float G = 1.f;
		float TrunkRadius = 0.f, Trunk = 0.f, Neck = 0.f, Tail = 0.f, Leg = 0.f;
		/** Section of the trunk: height over width. */
		float Depth = 1.f;
		FVector HeadHalf = FVector::OneVector;
		float LegRadius = 0.f, Ankle = 0.f;
		FVector FootHalf = FVector::ZeroVector;

		// --- How it stands ---
		/** Legs drawn: those of the graph where it puts them, or the legacy layout (up to 8 pairs either way). */
		int32 Pairs = 0;
		bool bLegless = false;
		/** One pair rears the body up only at the pelvis; forward of it the pair pulls a body whose rear drags on its belly. */
		bool bBiped = false, bDragged = false;
		/** Feet and spine on the relief. */
		bool bGround = false;

		// --- What it does ---
		float Move = 0.f, Cycle = 0.f;
		/** Floating blends the feet from the ground to paddling (0 and 1 keep the two poses exactly). */
		float SwimMix = 0.f;
		bool bSwim = false;
		FGestureOffsets Gesture;

		// --- Placed by the posture ---
		TArray<FSpinePoint, TInlineAllocator<48>> Spine;
		/** Points of the spine where the trunk begins and ends (between two of them on a body that crawls). */
		float TrunkFirst = 0.f, TrunkLast = 0.f;
		TArray<FStubRoot, TInlineAllocator<FEvoBodyPlan::MaxStubs>> Stubs;
		FVector Center = FVector::ZeroVector, Axis = FVector::ForwardVector, TrunkUp = FVector::UpVector, TrunkSide = FVector::RightVector;
		FVector Hips = FVector::ZeroVector;
		FVector NeckTip = FVector::ZeroVector, HeadDir = FVector::ForwardVector;
		/** Height of the middle of the trunk. */
		float CenterHeight = 0.f;

		/** Height of the ground under a local point (0 far from the camera). Wading into deeper water the body leaves the bottom as it floats. */
		float Ground(const FVector& P) const { return bGround ? (SwimMix > 0.f ? In.GroundHeight(P) * (1.f - SwimMix) : In.GroundHeight(P)) : 0.f; }
		/** The same without its edges, rounded along the body, for what rides over the ground or drags on it (trunk, tail, belly). The ground as it is without contacts kept between frames. */
		float Relief(const FVector& P) const;
		/** No time goes by and the animal takes no step: a paused game keeps the body as it is, where a probe that moves it by hand has it follow the ground at once. */
		bool IsPaused() const { return In.DeltaTime <= 0.f && In.Anchors && In.Anchors->bHasCycle && In.Cycle == In.Anchors->LastCycle; }
		/** Where a pair of legs leaves the trunk, along it. */
		float LegX(int32 Pair) const { return B.bLegPlaces ? B.LegPlace[Pair] * Trunk : Trunk * FMath::Lerp(0.34f, -0.34f, Pairs == 1 ? 0.5f : static_cast<float>(Pair) / (Pairs - 1)); }
		/** Lateral wave of the spine at a distance from the head: whole-body crawling without legs, a hint of it in long bodies on legs. */
		float Lateral(float FromHead) const { return Amplitude * FMath::Clamp(FromHead / (0.8f * G), 0.f, 1.f) * FMath::Sin(Wave * FromHead - 2.f * PI * Cycle); }
		float Wave = 0.f, Amplitude = 0.f;
	};

	// --- Posture (EvoSkeletonPosture.cpp) ---
	/** A body without legs: lying on its belly, the wave running down it, its front raised. */
	void PoseCrawling(FEvoPoseContext& C);
	/** A trunk on its legs, half upright on one pair, with its tail, its neck and its head. */
	void PoseStanding(FEvoPoseContext& C);

	// --- Steps (EvoSkeletonSteps.cpp) ---
	/** The legs that bear: gait, contacts with the ground, knees. */
	void StepLegs(FEvoPoseContext& C);

	// --- Gestures (EvoSkeletonGestures.cpp) ---
	/** What the curves of the visual set add to the posture this frame. */
	FGestureOffsets PlayGestures(const FEvoPoseContext& C);
	/** The limbs that do not bear: hanging, rowing, flying, climbing, taking, holding, eating. */
	void MoveFreeLimbs(FEvoPoseContext& C);

	// --- Pieces (EvoCreatureSkeleton.cpp) ---
	/** Rotation whose X axis follows Dir, Z as close as possible to UpHint. */
	FQuat AlongX(const FVector& Dir, const FVector& UpHint);
	/** A limb spanning A..B in one piece (far legs). */
	void AddBone(FEvoSkeletonPose& Out, const FVector& A, const FVector& B, float Radius, float Shade);
	/** A limb bone from joint A (radius Radius, the mesh tapering towards B), a little past both joints to cover them. */
	void AddLimb(FEvoSkeletonPose& Out, const FVector& A, const FVector& B, float Radius, float Shade, const FVector& Front);
	/** A surface stretched behind a limb: a wing membrane from the limb back to the flank, or webbing spread into a paddle at its end.
	 *  A flat piece, mirrored on both sides like the limb. */
	void AddSheet(FEvoSkeletonPose& Out, const FVector& A, const FVector& B, const FVector& Back, float Chord, float Thickness, float Shade);
	/** Two-bone limb from Hip towards Target, kept between MinReach and MaxReach of its length, the joint bending towards the pole. Returns the pole used. */
	FVector SolveTwoBone(const FVector& Hip, const FVector& Target, float Upper, float Lower, const FVector& PoleHint, float MinReach, float MaxReach, FVector& Joint, FVector& End);

	/** Fraction of a cycle. */
	inline float Frac(float X) { return X - FMath::FloorToFloat(X); }
	/** 0 to 1, easing in and out. */
	inline float Ease(float X) { return X * X * (3.f - 2.f * X); }
	/** A curve at X, or Default while it has no keys. */
	inline float Curve(const FRuntimeFloatCurve& Curve, float X, float Default)
	{
		const FRichCurve* Rich = Curve.GetRichCurveConst();
		return Rich && Rich->GetNumKeys() > 0 ? Rich->Eval(X) : Default;
	}
}
