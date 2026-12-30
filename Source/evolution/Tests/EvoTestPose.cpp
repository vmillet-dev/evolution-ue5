// Evolution — looks at a body without drawing it.

#include "Tests/EvoTestPose.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Creatures/EvoCreatureVisualSet.h"
#include "Genetics/EvoGenomeConfig.h"

const TCHAR* EvoProbe::GetActionName(EAction Action)
{
	static const TCHAR* Names[] = { TEXT("au repos"), TEXT("en marche"), TEXT("en mangeant"), TEXT("aux aguets"), TEXT("à la nage"), TEXT("en vol plané"), TEXT("en pente") };
	return Names[FMath::Min(static_cast<int32>(Action), static_cast<int32>(UE_ARRAY_COUNT(Names)) - 1)];
}

FEvoSkeletonInput EvoProbe::MakeInput(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype, EAction Action, float Cycle, bool bDetail)
{
	FEvoSkeletonInput In;
	In.Body = Phenotype.Body;
	In.Cycle = Cycle;
	In.bDetail = bDetail;
	In.SwimSink = Set.SwimSink;
	In.WalkAmount = Action == EAction::Walk || Action == EAction::Slope || Action == EAction::Swim ? 1.f : 0.f;
	In.EatAmount = Action == EAction::Eat ? 1.f : 0.f;
	In.AlertAmount = Action == EAction::Alert ? 1.f : 0.f;
	In.SwimAmount = Action == EAction::Swim ? 1.f : 0.f;
	In.GlideAmount = Action == EAction::Glide ? 1.f : 0.f;
	for (const FEvoGeneScaleDriver& Driver : Set.Skeleton.TrunkScale) { In.TrunkScale *= FMath::Lerp(Driver.ScaleAtZero, Driver.ScaleAtOne, Genome.Get(Config.FindGene(Driver.Gene))); }
	for (const FEvoGeneScaleDriver& Driver : Set.Skeleton.HeadScale) { In.HeadScale *= FMath::Lerp(Driver.ScaleAtZero, Driver.ScaleAtOne, Genome.Get(Config.FindGene(Driver.Gene))); }
	// Uneven ground under the feet: gentle waves, a tenth of the leg high at most.
	if (Action == EAction::Slope)
	{
		const float Leg = FMath::Max(0.3f, Phenotype.Body.LegLength) * Set.Skeleton.GirthScale;
		In.GroundHeight = [Leg](const FVector& P) { return 0.1f * Leg * static_cast<float>(FMath::Sin(P.X * 0.9) + 0.5 * FMath::Cos(P.Y * 1.3)); };
	}
	else if (bDetail) { In.GroundHeight = [](const FVector&) { return 0.f; }; }
	return In;
}

void EvoProbe::CheckPose(const FEvoSkeletonLook& Look, const FEvoSkeletonInput& In, const FEvoSkeletonPose& Pose, EAction Action, int32 MaxBeads, FPoseReport& Report)
{
	auto Fail = [&](const FString& What)
	{
		if (Report.Errors.Num() < 8) { Report.Errors.AddUnique(FString::Printf(TEXT("%s (%s, %s, cycle %.2f)"), *What, GetActionName(Action), In.bDetail ? TEXT("de près") : TEXT("de loin"), In.Cycle)); }
	};
	Report.Beads = FMath::Max(Report.Beads, Pose.Beads.Num());
	if (Pose.Beads.IsEmpty()) { Fail(TEXT("aucune pièce")); return; }
	if (Pose.Beads.Num() > MaxBeads) { Fail(FString::Printf(TEXT("%d pièces pour %d permises"), Pose.Beads.Num(), MaxBeads)); }

	const float Girth = Look.GirthScale * In.Scale;
	const float Size = FMath::Max(1.f, In.Body.TotalLength + In.Body.HeadHeight + 2.f) * Girth * 2.f;
	int32 Limbs = 0, Feet = 0, Heads = 0;
	for (const FEvoSkeletonBead& Bead : Pose.Beads)
	{
		if (Bead.Center.ContainsNaN() || Bead.Extent.ContainsNaN() || Bead.Rotation.ContainsNaN() || !FMath::IsFinite(Bead.Shade) || !FMath::IsFinite(Bead.Slope)) { Fail(TEXT("nombre non fini")); return; }
		if (!Bead.Rotation.IsNormalized()) { Fail(TEXT("rotation non normée")); }
		if (Bead.Extent.GetMin() <= 0.0 || Bead.Extent.GetMax() > Size) { Fail(TEXT("taille de pièce hors bornes")); }
		if (Bead.Center.GetAbsMax() > Size) { Fail(TEXT("pièce loin du corps")); }
		Limbs += Bead.Piece == EEvoSkeletonPiece::Limb;
		Feet += Bead.Piece == EEvoSkeletonPiece::Foot;
		Heads += Bead.Piece == EEvoSkeletonPiece::Head;
	}
	// One slot per pair, both sides drawn: two bones and a foot near the camera, one bone far away. Pairs that do not bear
	// (buds, auxiliary limbs) come after the legs, same bones, no foot.
	const int32 Sides = 2 * (In.Body.bLegPlaces ? In.Body.NumLegs : In.Body.LegPairs);
	const int32 StubSides = 2 * FMath::Clamp(In.Body.NumStubs, 0, FEvoBodyPlan::MaxStubs);
	const int32 LegBones = (In.bDetail ? 2 : 1) * Sides;
	// Near the camera, a limb that does not bear ends in its digits and a palm, or in a single claw.
	auto CountDigits = [&In](int32 Stub) { return !In.bDetail ? 0 : In.Body.StubDigits[Stub] > 0 ? int32(In.Body.StubDigits[Stub]) : In.Body.StubClaw[Stub] > 0.f ? 1 : 0; };
	int32 Digits = 0, Palms = 0;
	for (int32 Stub = 0; Stub < StubSides / 2; ++Stub)
	{
		Digits += 2 * CountDigits(Stub);
		Palms += In.bDetail && In.Body.StubDigits[Stub] > 0 ? 2 : 0;
	}
	if (Limbs != LegBones + (In.bDetail ? 2 : 1) * StubSides + Digits || Feet != (In.bDetail ? Sides : 0) + Palms) { Fail(FString::Printf(TEXT("%d os et %d pieds pour %d pattes et %d moignons"), Limbs, Feet, Sides, StubSides)); }
	if (Heads != 1) { Fail(TEXT("pas exactement une tête")); }

	for (const FEvoSkeletonFrame* Frame : { &Pose.Trunk, &Pose.Head, &Pose.Tail })
	{
		if (Frame->Origin.ContainsNaN() || Frame->Extent.ContainsNaN() || !Frame->Rotation.IsNormalized()) { Fail(TEXT("repère d'os invalide")); }
	}

	// Anchors: the first bone of a limb starts on the trunk, the second where the first ends; the head touches the spine.
	const float TrunkRadius = Pose.Trunk.Extent.Y;
	auto ToTrunk = [&](const FVector& P)
	{
		const FVector Local = Pose.Trunk.Rotation.UnrotateVector(P - Pose.Trunk.Origin);
		const FVector Outside = (Local.GetAbs() - Pose.Trunk.Extent).ComponentMax(FVector::ZeroVector);
		return Outside.Size();
	};
	const FEvoSkeletonBead* Thigh = nullptr;
	float NearestToHead = UE_BIG_NUMBER;
	// Digits come right after the two bones of their limb, and are not bones to follow.
	int32 Bone = 0, StubSide = 0, ToSkip = 0;
	// Stubs grow from a spine that may curve (crawling bodies): their root must touch a bead of the spine.
	auto ToSpine = [&Pose](const FVector& P)
	{
		float Nearest = UE_BIG_NUMBER;
		for (const FEvoSkeletonBead& Bead : Pose.Beads)
		{
			if (Bead.Piece == EEvoSkeletonPiece::Segment) { Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist(P, Bead.Center) - FMath::Max(Bead.Extent.X, Bead.Extent.Y))); }
		}
		return Nearest;
	};
	for (const FEvoSkeletonBead& Bead : Pose.Beads)
	{
		const FVector Along = Bead.Rotation.GetAxisX() * Bead.Extent.X;
		if (Bead.Piece == EEvoSkeletonPiece::Segment)
		{
			NearestToHead = FMath::Min(NearestToHead, static_cast<float>(FVector::Dist(Bead.Center, Pose.Head.Origin) - Bead.Extent.X));
		}
		if (Bead.Piece != EEvoSkeletonPiece::Limb || ToSkip-- > 0) { continue; }
		ToSkip = 0;
		const bool bStub = Bone++ >= LegBones;
		if (!In.bDetail || !Thigh)
		{
			if (bStub ? ToSpine(Bead.Center - Along) > TrunkRadius + 2.0 * Bead.Extent.Y : ToTrunk(Bead.Center - Along) > TrunkRadius + 2.0 * Bead.Extent.Y) { Fail(TEXT("patte détachée du tronc")); }
			Thigh = In.bDetail ? &Bead : nullptr;
		}
		else
		{
			const FVector Knee = Thigh->Center + Thigh->Rotation.GetAxisX() * Thigh->Extent.X;
			if (FVector::Dist(Knee, Bead.Center - Along) > 2.5 * Thigh->Extent.Y) { Fail(TEXT("genou cassé")); }
			Thigh = nullptr;
			if (bStub) { ToSkip = CountDigits(StubSide++ / 2); }
		}
	}
	if (NearestToHead > Pose.Head.Extent.X * 1.2f) { Fail(TEXT("tête détachée du cou")); }

	// Left and right alike at rest (the neck looks straight ahead in a probe).
	if (Action == EAction::Rest)
	{
		const float Tolerance = 0.02f * Girth;
		// Legs and feet only: the stubs of a crawling body follow its wave, which is never straight.
		int32 LimbIndex = 0, FootIndex = 0;
		for (const FEvoSkeletonBead& Bead : Pose.Beads)
		{
			if (Bead.Piece != EEvoSkeletonPiece::Limb && Bead.Piece != EEvoSkeletonPiece::Foot) { continue; }
			if (Bead.Piece == EEvoSkeletonPiece::Limb ? LimbIndex++ >= LegBones : FootIndex++ >= Sides) { continue; }
			const FVector Mirror(Bead.Center.X, -Bead.Center.Y, Bead.Center.Z);
			if (!Pose.Beads.ContainsByPredicate([&](const FEvoSkeletonBead& Other) { return Other.Piece == Bead.Piece && Other.Center.Equals(Mirror, Tolerance) && Other.Extent.Equals(Bead.Extent, Tolerance); }))
			{
				Fail(TEXT("gauche et droite différentes"));
				break;
			}
		}
	}

	// Feet meant to be planted: what separates the sole from the ground. Measured here, limited by the podium of phase 7C.
	if (In.bDetail && In.Body.LegPairs > 0 && (Action == EAction::Rest || Action == EAction::Walk || Action == EAction::Slope))
	{
		const float Leg = FMath::Max(0.05f, In.Body.LegLength) * Girth * Look.LegScale;
		int32 FootIndex = 0;
		for (const FEvoSkeletonBead& Bead : Pose.Beads)
		{
			if (Bead.Piece != EEvoSkeletonPiece::Foot || FootIndex++ >= Sides) { continue; }
			const FVector Sole = Bead.Center - Bead.Rotation.GetAxisZ() * Bead.Extent.Z;
			const float Height = static_cast<float>(Sole.Z) - (In.GroundHeight ? In.GroundHeight(Bead.Center) : 0.f);
			Report.FootDepth = FMath::Max(Report.FootDepth, -Height / Leg);
			if (Action == EAction::Rest) { Report.FootGap = FMath::Max(Report.FootGap, Height / Leg); }
		}
	}
}

EvoProbe::FPoseReport EvoProbe::CheckBody(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype)
{
	FPoseReport Report;
	FEvoSkeletonPose Pose;
	for (const bool bDetail : { true, false })
	{
		for (int32 A = 0; A < static_cast<int32>(EAction::Count); ++A)
		{
			const EAction Action = static_cast<EAction>(A);
			for (const float Cycle : { 0.f, 0.17f, 0.35f, 0.5f, 0.68f, 0.85f })
			{
				const FEvoSkeletonInput In = MakeInput(Set, Config, Genome, Phenotype, Action, Cycle, bDetail);
				EvoSkeleton::Build(Set.Skeleton, In, Pose);
				CheckPose(Set.Skeleton, In, Pose, Action, bDetail ? Config.Complexity.MaxBeadsNear : Config.Complexity.MaxBeadsFar, Report);
				if (Action == EAction::Rest) { break; }
			}
		}
	}
	return Report;
}

#endif
