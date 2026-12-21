// Evolution — the body as a heritable graph: legacy conversion, sanitation and development.

#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Algo/StableSort.h"

bool EvoBodyTraits::HasBud(const FEvoGenome& Genome)
{
	const FEvoBodyGenome& Body = Genome.BodyGraph;
	for (int32 I = 0; I < Body.NumPairs; ++I)
	{
		const FEvoAppendageGene& P = Body.Pairs[I];
		const bool bNew = P.Origin == EEvoAppendageOrigin::Mutation || P.Origin == EEvoAppendageOrigin::Reexpressed;
		if (bNew && P.IsExpressed() && P.Growth < 1.f) { return true; }
	}
	return false;
}

int32 FEvoBodyGenome::FindSegment(uint8 Key) const
{
	for (int32 I = 0; I < NumSegments; ++I) { if (Segments[I].Key == Key) { return I; } }
	return INDEX_NONE;
}

int32 FEvoBodyGenome::FindPair(uint8 Key) const
{
	for (int32 I = 0; I < NumPairs; ++I) { if (Pairs[I].Key == Key) { return I; } }
	return INDEX_NONE;
}

uint8 FEvoBodyGenome::FreePairKey() const
{
	for (int32 Key = 1; Key < 256; ++Key)
	{
		if (FindPair(static_cast<uint8>(Key)) == INDEX_NONE) { return static_cast<uint8>(Key); }
	}
	return 0;
}

int32 FEvoBodyGenome::CountRegion(EEvoAxialRegion Region) const
{
	int32 Count = 0;
	for (int32 I = 0; I < NumSegments; ++I) { Count += Segments[I].Region == Region; }
	return Count;
}

bool FEvoBodyGenome::operator==(const FEvoBodyGenome& Other) const
{
	if (Version != Other.Version || NumSegments != Other.NumSegments || NumPairs != Other.NumPairs || NumSenses != Other.NumSenses) { return false; }
	for (int32 I = 0; I < NumSegments; ++I)
	{
		const FEvoBodySegmentGene& A = Segments[I], &B = Other.Segments[I];
		if (A.Key != B.Key || A.Region != B.Region || A.Weight != B.Weight) { return false; }
	}
	for (int32 I = 0; I < NumPairs; ++I)
	{
		const FEvoAppendageGene& A = Pairs[I], &B = Other.Pairs[I];
		if (A.Key != B.Key || A.Anchor != B.Anchor || A.Identity != B.Identity || A.Ancestral != B.Ancestral || A.Origin != B.Origin
			|| A.Position != B.Position || A.Growth != B.Growth || A.Robustness != B.Robustness || A.OriginCarrier != B.OriginCarrier
			|| A.Digits != B.Digits || A.Claw != B.Claw || A.Opposition != B.Opposition || A.Dexterity != B.Dexterity
			|| A.Vane != B.Vane || A.Webbing != B.Webbing) { return false; }
	}
	for (int32 I = 0; I < NumSenses; ++I)
	{
		const FEvoSenseSlotGene& A = Senses[I], &B = Other.Senses[I];
		if (A.Key != B.Key || A.Kind != B.Kind || A.bPaired != B.bPaired || A.Position != B.Position || A.Height != B.Height) { return false; }
	}
	return true;
}

float EvoBodyGraph::DigitYield(const FEvoBodyGraphTuning& Tuning, int32 Digits)
{
	// Saturating: the first separate digits help most; exactly PawYield without any and 1 at five.
	const float Scale = FMath::Max(0.1f, Tuning.DigitScale);
	const float Full = 1.f - FMath::Exp(-static_cast<float>(EvoCapDigits) / Scale);
	const float Rise = (1.f - FMath::Exp(-static_cast<float>(FMath::Clamp(Digits, 0, EvoCapDigits)) / Scale)) / Full;
	return FMath::Lerp(FMath::Clamp(Tuning.PawYield, 0.f, 1.f), 1.f, Rise);
}

float EvoBodyGraph::RobustnessFactor(const FEvoBodyGraphTuning& Tuning, float Robustness)
{
	// Exactly 1 at 0.5, whatever the tuning: a legacy pair keeps the legacy section.
	return FMath::Max(0.05f, 1.f + Tuning.RobustnessSection * (Robustness - 0.5f));
}

namespace EvoBodyGraphPrivate
{
	/** Trunk segments in axial order (front first) and their total weight. */
	struct FTrunk
	{
		int32 Index[EvoCapAxialSegments];
		int32 Count = 0;
		float Total = 0.f;
	};

	static FTrunk Trunk(const FEvoBodyGenome& Body)
	{
		FTrunk Out;
		for (int32 I = 0; I < Body.NumSegments; ++I)
		{
			if (Body.Segments[I].Region != EEvoAxialRegion::Trunk) { continue; }
			Out.Index[Out.Count++] = I;
			Out.Total += FMath::Max(0.01f, Body.Segments[I].Weight);
		}
		return Out;
	}

	static void AddSense(FEvoBodyGenome& Body, EEvoSenseSlotKind Kind, bool bPaired, float Position, float Height)
	{
		if (Body.NumSenses >= EvoCapSenseSlots) { return; }
		FEvoSenseSlotGene& Slot = Body.Senses[Body.NumSenses];
		Slot.Key = static_cast<uint8>(Body.NumSenses + 1);
		Slot.Kind = Kind;
		Slot.bPaired = bPaired;
		Slot.Position = Position;
		Slot.Height = Height;
		++Body.NumSenses;
	}
}

void EvoBodyGraph::PlaceOnTrunk(const FEvoBodyGenome& Body, FEvoAppendageGene& Pair, float FromMiddle)
{
	const EvoBodyGraphPrivate::FTrunk T = EvoBodyGraphPrivate::Trunk(Body);
	if (T.Count == 0) { return; }
	// From the rear end of the trunk, as a share of its length.
	const float FromRear = FMath::Clamp(FromMiddle + 0.5f, 0.f, 1.f) * T.Total;
	float Behind = 0.f;
	// The rearmost trunk segment is the last one listed.
	for (int32 J = T.Count - 1; J >= 0; --J)
	{
		const FEvoBodySegmentGene& S = Body.Segments[T.Index[J]];
		const float W = FMath::Max(0.01f, S.Weight);
		if (FromRear <= Behind + W || J == 0)
		{
			Pair.Anchor = S.Key;
			Pair.Position = FMath::Clamp((FromRear - Behind) / W, 0.f, 1.f);
			return;
		}
		Behind += W;
	}
}

float EvoBodyGraph::TrunkPosition(const FEvoBodyGenome& Body, const FEvoAppendageGene& Pair)
{
	const int32 Segment = Body.FindSegment(Pair.Anchor);
	if (Segment == INDEX_NONE) { return 0.f; }
	const EEvoAxialRegion Region = Body.Segments[Segment].Region;
	if (Region != EEvoAxialRegion::Trunk) { return Region == EEvoAxialRegion::Neck ? 0.5f : -0.5f; }
	const EvoBodyGraphPrivate::FTrunk T = EvoBodyGraphPrivate::Trunk(Body);
	float Behind = 0.f;
	for (int32 J = T.Count - 1; J >= 0; --J)
	{
		const FEvoBodySegmentGene& S = Body.Segments[T.Index[J]];
		if (T.Index[J] == Segment) { return (Behind + Pair.Position * FMath::Max(0.01f, S.Weight)) / FMath::Max(T.Total, 0.01f) - 0.5f; }
		Behind += FMath::Max(0.01f, S.Weight);
	}
	return 0.f;
}

int32 EvoBodyGraph::TrunkSegment(const FEvoBodyGenome& Body, int32 Nth)
{
	for (int32 I = 0, Seen = 0; I < Body.NumSegments; ++I)
	{
		if (Body.Segments[I].Region == EEvoAxialRegion::Trunk && Seen++ == Nth) { return I; }
	}
	return INDEX_NONE;
}

namespace EvoBodyGraphPrivate
{
	/** Where every pair stands along the trunk, to put them back after the trunk changed. */
	struct FPlaces
	{
		float FromMiddle[EvoCapAppendagePairs] = {};
		bool bOnTrunk[EvoCapAppendagePairs] = {};
	};

	static FPlaces Remember(const FEvoBodyGenome& Body)
	{
		FPlaces Out;
		for (int32 I = 0; I < Body.NumPairs; ++I)
		{
			const int32 Segment = Body.FindSegment(Body.Pairs[I].Anchor);
			Out.bOnTrunk[I] = Segment != INDEX_NONE && Body.Segments[Segment].Region == EEvoAxialRegion::Trunk;
			Out.FromMiddle[I] = EvoBodyGraph::TrunkPosition(Body, Body.Pairs[I]);
		}
		return Out;
	}

	static void PutBack(FEvoBodyGenome& Body, const FPlaces& Places)
	{
		for (int32 I = 0; I < Body.NumPairs; ++I)
		{
			if (Places.bOnTrunk[I]) { EvoBodyGraph::PlaceOnTrunk(Body, Body.Pairs[I], Places.FromMiddle[I]); }
		}
	}
}

bool EvoBodyGraph::SplitTrunkSegment(FEvoBodyGenome& Body, int32 Index)
{
	if (Body.NumSegments >= EvoCapAxialSegments || Index < 0 || Index >= Body.NumSegments || Body.Segments[Index].Region != EEvoAxialRegion::Trunk) { return false; }
	uint8 Key = 0;
	for (int32 Order = 0; Order < 32 && Key == 0; ++Order)
	{
		const uint8 Candidate = EvoBodyKeys::Segment(EEvoAxialRegion::Trunk, Order);
		if (Body.FindSegment(Candidate) == INDEX_NONE) { Key = Candidate; }
	}
	if (Key == 0) { return false; }
	const EvoBodyGraphPrivate::FPlaces Places = EvoBodyGraphPrivate::Remember(Body);
	for (int32 I = Body.NumSegments; I > Index + 1; --I) { Body.Segments[I] = Body.Segments[I - 1]; }
	Body.Segments[Index].Weight = FMath::Max(0.01f, 0.5f * Body.Segments[Index].Weight);
	Body.Segments[Index + 1] = Body.Segments[Index];
	Body.Segments[Index + 1].Key = Key;
	++Body.NumSegments;
	EvoBodyGraphPrivate::PutBack(Body, Places);
	return true;
}

bool EvoBodyGraph::MergeTrunkSegment(FEvoBodyGenome& Body, int32 Index)
{
	if (Index < 0 || Index >= Body.NumSegments || Body.Segments[Index].Region != EEvoAxialRegion::Trunk || Body.CountRegion(EEvoAxialRegion::Trunk) <= 1) { return false; }
	const int32 Neighbour = Index + 1 < Body.NumSegments && Body.Segments[Index + 1].Region == EEvoAxialRegion::Trunk ? Index + 1 : Index - 1;
	const EvoBodyGraphPrivate::FPlaces Places = EvoBodyGraphPrivate::Remember(Body);
	Body.Segments[Neighbour].Weight += Body.Segments[Index].Weight;
	for (int32 I = Index; I + 1 < Body.NumSegments; ++I) { Body.Segments[I] = Body.Segments[I + 1]; }
	--Body.NumSegments;
	Body.Segments[Body.NumSegments] = FEvoBodySegmentGene();
	EvoBodyGraphPrivate::PutBack(Body, Places);
	return true;
}

void EvoBodyGraph::StampCarrier(FEvoBodyGenome& Body, int32 CarrierId)
{
	for (int32 I = 0; I < Body.NumPairs; ++I)
	{
		if (Body.Pairs[I].OriginCarrier == EvoBodyThisBirth) { Body.Pairs[I].OriginCarrier = CarrierId; }
	}
}

FEvoBodyGenome EvoBodyGraph::MakeLegacy(const FEvoBodyGraphTuning& Tuning, int32 Pairs, bool bTail, bool bAntennae)
{
	FEvoBodyGenome Body;
	Body.Version = FEvoBodyGenome::CurrentVersion;
	auto AddSegment = [&Body](EEvoAxialRegion Region)
	{
		FEvoBodySegmentGene& S = Body.Segments[Body.NumSegments++];
		S.Key = EvoBodyKeys::Segment(Region, 0);
		S.Region = Region;
		S.Weight = 1.f;
	};
	AddSegment(EEvoAxialRegion::Neck);
	AddSegment(EEvoAxialRegion::Trunk);
	if (bTail) { AddSegment(EEvoAxialRegion::Tail); }

	const int32 Count = FMath::Clamp(Pairs, 0, EvoCapAppendagePairs);
	for (int32 K = 0; K < Count; ++K)
	{
		FEvoAppendageGene& P = Body.Pairs[Body.NumPairs++];
		P.Key = static_cast<uint8>(K + 1);
		P.Identity = P.Ancestral = EEvoAppendageIdentity::Leg;
		P.Origin = EEvoAppendageOrigin::Converted;
		P.Growth = 1.f;
		P.Robustness = 0.5f;
		const float Place = Count == 1 ? Tuning.PelvisPosition : FMath::Lerp(static_cast<float>(Tuning.PairSpan.X), static_cast<float>(Tuning.PairSpan.Y), static_cast<float>(K) / (Count - 1));
		PlaceOnTrunk(Body, P, Place);
	}

	// The head of every legacy body: eyes, ears and a snout (the visual sets draw them); antennae come with their module.
	EvoBodyGraphPrivate::AddSense(Body, EEvoSenseSlotKind::Eye, true, 0.62f, 0.75f);
	EvoBodyGraphPrivate::AddSense(Body, EEvoSenseSlotKind::Ear, true, 0.2f, 0.95f);
	EvoBodyGraphPrivate::AddSense(Body, EEvoSenseSlotKind::Snout, false, 0.95f, 0.35f);
	if (bAntennae) { EvoBodyGraphPrivate::AddSense(Body, EEvoSenseSlotKind::Antenna, true, 0.5f, 1.f); }
	return Body;
}

bool EvoBodyGraph::Sanitize(FEvoBodyGenome& Body, int32 MaxSegments, int32 MaxPairs, int32 MaxSenses)
{
	if (!Body.IsPresent()) { return false; }
	const FEvoBodyGenome Before = Body;
	Body.Version = FEvoBodyGenome::CurrentVersion;
	Body.NumSegments = static_cast<uint8>(FMath::Clamp<int32>(Body.NumSegments, 0, FMath::Clamp(MaxSegments, 1, EvoCapAxialSegments)));
	Body.NumPairs = static_cast<uint8>(FMath::Clamp<int32>(Body.NumPairs, 0, FMath::Clamp(MaxPairs, 0, EvoCapAppendagePairs)));
	Body.NumSenses = static_cast<uint8>(FMath::Clamp<int32>(Body.NumSenses, 0, FMath::Clamp(MaxSenses, 0, EvoCapSenseSlots)));

	// Segments: unique keys in their region, the region order neck - trunk - tail, at least one trunk segment.
	int32 Write = 0;
	for (int32 I = 0; I < Body.NumSegments; ++I)
	{
		FEvoBodySegmentGene S = Body.Segments[I];
		if (S.Key == 0 || EvoBodyKeys::RegionOf(S.Key) != S.Region) { S.Key = 0; }
		bool bDuplicate = S.Key == 0;
		for (int32 J = 0; J < Write && !bDuplicate; ++J) { bDuplicate = Body.Segments[J].Key == S.Key; }
		if (bDuplicate) { continue; }
		S.Weight = FMath::IsFinite(S.Weight) ? FMath::Clamp(S.Weight, 0.01f, 100.f) : 1.f;
		Body.Segments[Write++] = S;
	}
	Body.NumSegments = static_cast<uint8>(Write);
	Algo::StableSortBy(MakeArrayView(Body.Segments, Body.NumSegments), [](const FEvoBodySegmentGene& S) { return static_cast<int32>(S.Region); });
	if (Body.CountRegion(EEvoAxialRegion::Trunk) == 0 && Body.NumSegments < EvoCapAxialSegments)
	{
		// The last trunk segment can never be removed: a body without one gets its trunk back.
		int32 Insert = 0;
		while (Insert < Body.NumSegments && Body.Segments[Insert].Region == EEvoAxialRegion::Neck) { ++Insert; }
		for (int32 I = Body.NumSegments; I > Insert; --I) { Body.Segments[I] = Body.Segments[I - 1]; }
		Body.Segments[Insert] = FEvoBodySegmentGene();
		Body.Segments[Insert].Key = EvoBodyKeys::Segment(EEvoAxialRegion::Trunk, 0);
		++Body.NumSegments;
	}

	// Pairs: unique non-zero keys, an existing anchor (else the trunk), values in range.
	uint8 FirstTrunk = 0;
	for (int32 I = 0; I < Body.NumSegments && FirstTrunk == 0; ++I) { if (Body.Segments[I].Region == EEvoAxialRegion::Trunk) { FirstTrunk = Body.Segments[I].Key; } }
	Write = 0;
	for (int32 I = 0; I < Body.NumPairs; ++I)
	{
		FEvoAppendageGene P = Body.Pairs[I];
		bool bDuplicate = P.Key == 0;
		for (int32 J = 0; J < Write && !bDuplicate; ++J) { bDuplicate = Body.Pairs[J].Key == P.Key; }
		if (bDuplicate) { continue; }
		if (Body.FindSegment(P.Anchor) == INDEX_NONE) { P.Anchor = FirstTrunk; }
		auto Unit = [](float V, float Fallback) { return FMath::IsFinite(V) ? FMath::Clamp(V, 0.f, 1.f) : Fallback; };
		P.Position = Unit(P.Position, 0.5f);
		P.Growth = Unit(P.Growth, 0.f);
		P.Robustness = Unit(P.Robustness, 0.5f);
		P.Digits = static_cast<uint8>(FMath::Min<int32>(P.Digits, EvoCapDigits));
		P.Claw = Unit(P.Claw, 0.f);
		P.Opposition = Unit(P.Opposition, 0.f);
		P.Dexterity = Unit(P.Dexterity, 0.f);
		P.Vane = Unit(P.Vane, 0.f);
		P.Webbing = Unit(P.Webbing, 0.f);
		if (P.Identity != EEvoAppendageIdentity::None && P.Ancestral == EEvoAppendageIdentity::None) { P.Ancestral = P.Identity; }
		Body.Pairs[Write++] = P;
	}
	Body.NumPairs = static_cast<uint8>(Write);

	Write = 0;
	for (int32 I = 0; I < Body.NumSenses; ++I)
	{
		FEvoSenseSlotGene S = Body.Senses[I];
		bool bDuplicate = S.Key == 0 || S.Kind == EEvoSenseSlotKind::None;
		for (int32 J = 0; J < Write && !bDuplicate; ++J) { bDuplicate = Body.Senses[J].Key == S.Key; }
		if (bDuplicate) { continue; }
		S.Position = FMath::IsFinite(S.Position) ? FMath::Clamp(S.Position, 0.f, 1.f) : 0.5f;
		S.Height = FMath::IsFinite(S.Height) ? FMath::Clamp(S.Height, 0.f, 1.f) : 0.5f;
		Body.Senses[Write++] = S;
	}
	Body.NumSenses = static_cast<uint8>(Write);
	// Unused entries back to their defaults: two equal bodies compare and save equal.
	for (int32 I = Body.NumSegments; I < EvoCapAxialSegments; ++I) { Body.Segments[I] = FEvoBodySegmentGene(); }
	for (int32 I = Body.NumPairs; I < EvoCapAppendagePairs; ++I) { Body.Pairs[I] = FEvoAppendageGene(); }
	for (int32 I = Body.NumSenses; I < EvoCapSenseSlots; ++I) { Body.Senses[I] = FEvoSenseSlotGene(); }
	return !(Body == Before);
}

void EvoBodyGraph::Develop(const FEvoBodyGenome& Body, const FEvoBodyDevelopmentInput& In, const FEvoBodyPlanTuning& Plan, const FEvoBodyGraphTuning& Tuning, FEvoDevelopedBody& Out)
{
	const bool bConverted = Out.bConverted;
	Out = FEvoDevelopedBody();
	Out.bConverted = bConverted;

	// --- Axis: each region keeps the legacy length and volume, shared between its segments by weight ---
	const float RegionLength[3] = { In.NeckLength, In.TrunkLength, In.TailLength };
	const float RegionVolume[3] = { Plan.NeckVolume * In.NeckLength, Plan.TrunkVolume * FMath::Pow(In.TrunkLength, 1.f - Plan.ElongationThinning), Plan.TailVolume * In.TailLength };
	// Front end of each region along the axis (girths from the middle of the trunk, + towards the head).
	const float RegionFront[3] = { 0.5f * In.TrunkLength + In.NeckLength, 0.5f * In.TrunkLength, -0.5f * In.TrunkLength };
	float Weight[3] = {};
	int32 Count[3] = {};
	for (int32 I = 0; I < Body.NumSegments; ++I)
	{
		const int32 R = static_cast<int32>(Body.Segments[I].Region);
		Weight[R] += FMath::Max(0.01f, Body.Segments[I].Weight);
		++Count[R];
	}
	double MassMoment = 0.0;
	float Covered[3] = {};
	auto AddSegment = [&](uint8 Key, int32 R, float Share)
	{
		if (Out.NumSegments >= EvoCapAxialSegments) { return; }
		FEvoDevelopedSegment& S = Out.Segments[Out.NumSegments++];
		S.Key = Key;
		S.Region = static_cast<EEvoAxialRegion>(R);
		S.Length = RegionLength[R] * Share;
		S.Volume = RegionVolume[R] * Share;
		// Listed from the head: each segment starts where the previous one of its region ended.
		S.Start = RegionFront[R] - Covered[R] - S.Length;
		Covered[R] += S.Length;
		MassMoment += static_cast<double>(S.Volume) * (S.Start + 0.5f * S.Length);
		Out.Volume += S.Volume;
	};
	for (int32 I = 0; I < Body.NumSegments; ++I)
	{
		const FEvoBodySegmentGene& G = Body.Segments[I];
		const int32 R = static_cast<int32>(G.Region);
		AddSegment(G.Key, R, FMath::Max(0.01f, G.Weight) / Weight[R]);
	}
	// A region the graph does not subdivide (or a tail the Tail module grows) is one implicit segment.
	for (int32 R = 0; R < 3; ++R)
	{
		if (Count[R] == 0 && RegionLength[R] > 0.f) { AddSegment(0, R, 1.f); }
	}
	const float HeadVolume = Plan.HeadVolume * In.HeadLength;
	Out.Volume += HeadVolume;
	MassMoment += static_cast<double>(HeadVolume) * (RegionFront[0] + 0.5f * In.HeadLength);
	// Axis and head alone: the legacy biped of the same lengths adds one adult pair at the pelvis (balance, below).
	const double AxisMoment = MassMoment;
	const float AxisVolume = Out.Volume;

	// --- Appendages: geometry, contact, strength ---
	auto SegmentOf = [&Out](uint8 Key) -> const FEvoDevelopedSegment*
	{
		for (int32 I = 0; I < Out.NumSegments; ++I) { if (Out.Segments[I].Key == Key) { return &Out.Segments[I]; } }
		return nullptr;
	};
	const FEvoDevelopedSegment* TrunkFallback = nullptr;
	for (int32 I = 0; I < Out.NumSegments && !TrunkFallback; ++I) { if (Out.Segments[I].Region == EEvoAxialRegion::Trunk) { TrunkFallback = &Out.Segments[I]; } }
	const float Reach = FMath::Max(0.01f, Tuning.ContactReach * In.Girth);
	float Prebearing[EvoCapAppendagePairs] = {};
	// Uses of each limb (phase 7D): shares of running, grasping and digging, and what a free limb of that tip can hold.
	bool bPlainTip[EvoCapAppendagePairs] = {};
	float GraspShare[EvoCapAppendagePairs] = {};
	float DigShare[EvoCapAppendagePairs] = {};
	float FreeGrasp[EvoCapAppendagePairs] = {};
	float FreeDig[EvoCapAppendagePairs] = {};
	float RawLift = 0.f;
	float RawPaddle = 0.f;
	for (int32 I = 0; I < Body.NumPairs; ++I)
	{
		const FEvoAppendageGene& G = Body.Pairs[I];
		if (G.IsDormant()) { ++Out.DormantPairs; }
		if (!G.IsExpressed()) { continue; }
		FEvoDevelopedPair& P = Out.Pairs[Out.NumPairs++];
		const FEvoDevelopedSegment* Anchor = SegmentOf(G.Anchor);
		Anchor = Anchor ? Anchor : TrunkFallback;
		P.Key = G.Key;
		P.Identity = G.Identity;
		P.Growth = G.Growth;
		P.X = Anchor ? Anchor->Start + G.Position * Anchor->Length : 0.f;
		const float Robust = RobustnessFactor(Tuning, G.Robustness);
		P.Length = In.LegLength * G.Growth;
		P.Section = G.Growth * Robust;
		P.Volume = Plan.LegVolume * 2.f * P.Length * P.Section * P.Section;
		// Only walking limbs reach for the ground (arms, wings and fins get their uses in later phases).
		P.Contact = G.Identity == EEvoAppendageIdentity::Leg ? FMath::Clamp(P.Length / Reach, 0.f, 1.f) : 0.f;
		P.Strength = P.Section * P.Section * P.Contact;
		P.Upkeep = FMath::Pow(G.Growth, Tuning.GrowthCostExponent) * Robust * Robust;
		const int32 Slot = Out.NumPairs - 1;
		bPlainTip[Slot] = G.IsPlainLimb();
		P.Digits = G.Digits;
		P.Opposition = G.Opposition;
		P.Claw = G.Claw;
		P.Vane = G.Vane;
		P.Webbing = G.Webbing;
		if (!bPlainTip[Slot])
		{
			// The tip adds matter (digits, claw, thumb), so do the surfaces, and the dexterity a coordination to pay for.
			const float Matter = 1.f + Tuning.DigitMatter * G.Digits / static_cast<float>(EvoCapDigits) + Tuning.ClawMatter * G.Claw + Tuning.OppositionMatter * G.Opposition
				+ Tuning.VaneMatter * G.Vane + Tuning.WebbingMatter * G.Webbing;
			P.Volume *= Matter;
			P.Upkeep *= Matter;
			const float Neural = Tuning.NeuralUpkeep * G.Dexterity * G.Growth;
			P.Upkeep += Neural;
			Out.NeuralUpkeep += Neural;
			// One limb, several demands: each use gets demand / max(1, sum of demands) of its force.
			const float Run = G.Identity == EEvoAppendageIdentity::Leg ? 1.f : 0.f;
			const float Dig = Tuning.DigDemand * G.Claw;
			const float Fly = Tuning.FlyDemand * G.Vane;
			const float Swim = Tuning.SwimDemand * G.Webbing;
			const float Norm = FMath::Max(1.f, Run + G.Dexterity + Dig + Fly + Swim);
			P.StrideShare = Run / Norm;
			GraspShare[Slot] = G.Dexterity / Norm;
			DigShare[Slot] = Dig / Norm;
			P.FlyShare = Fly / Norm;
			P.SwimShare = Swim / Norm;
			// Force of the limb without the ground (an arm holds without touching anything), times its reach and its tip.
			const float Force = P.Section * P.Section;
			const float Hold = Tuning.BaseHold + Tuning.ClawHold * G.Claw + Tuning.OppositionHold * G.Opposition;
			FreeGrasp[Slot] = Force * GraspShare[Slot] * FMath::Min(Tuning.MaxReach, P.Length) * DigitYield(Tuning, G.Digits) * Hold;
			FreeDig[Slot] = Force * DigShare[Slot] * G.Claw;
			// Surfaces work while the limb bears nothing (in the air, in the water): no seated share.
			const float Span = FMath::Min(Tuning.MaxReach, P.Length);
			P.Lift = Force * P.FlyShare * Span * G.Vane;
			P.Paddle = Force * P.SwimShare * Span * G.Webbing;
			RawLift += P.Lift;
			RawPaddle += P.Paddle;
			P.Tip = G.Vane >= Tuning.WingFrom && G.Vane >= G.Webbing ? EEvoLimbTip::Wing
				: G.Webbing >= Tuning.FinFrom ? EEvoLimbTip::Fin
				: G.Digits >= Tuning.HandDigits && G.Opposition >= Tuning.HandOpposition ? EEvoLimbTip::Hand : G.Claw >= Tuning.ClawFrom ? EEvoLimbTip::Claw : EEvoLimbTip::Paw;
			Out.Hands += P.Tip == EEvoLimbTip::Hand;
			Out.Wings += P.Tip == EEvoLimbTip::Wing;
			Out.Fins += P.Tip == EEvoLimbTip::Fin;
		}
		Prebearing[Out.NumPairs - 1] = FMath::SmoothStep(Tuning.PrincipalFrom, 1.f, P.Strength);
		Out.LimbVolume += P.Volume;
		Out.UpkeepPairs += P.Upkeep;
		++Out.ExpressedPairs;
		Out.FreePairs += G.Identity != EEvoAppendageIdentity::Leg;
		MassMoment += static_cast<double>(P.Volume) * P.X;
	}
	Out.Volume += Out.LimbVolume;
	Out.CenterOfMass = Out.Volume > 0.f ? static_cast<float>(MassMoment / Out.Volume) : 0.f;

	// --- Force against load: limbs too weak together cannot lift the trunk, whatever their number ---
	const float Power = Tuning.PowerBase + Tuning.PowerPerLocomotion * In.Locomotion;
	const float RelativeMass = FMath::Clamp(Out.Volume / FMath::Max(In.ReferenceVolume, KINDA_SMALL_NUMBER), static_cast<float>(In.MassClamp.X), FMath::Max(static_cast<float>(In.MassClamp.X), static_cast<float>(In.MassClamp.Y)));
	Out.Load = RelativeMass * FMath::Max(0.1f, 1.f + Tuning.SizeLoad * In.SizeOffset);
	float Force = 0.f;
	for (int32 I = 0; I < Out.NumPairs; ++I) { Force += Power * Out.Pairs[I].Strength; }
	const float Needed = Out.Load * Tuning.MinSupport;
	Out.Support = Needed > 0.f ? Force / Needed : 0.f;
	// Wings and paddles carry and push the whole body: lighter bodies get more of them.
	Out.Lift = Tuning.LiftPerSurface * RawLift / FMath::Max(Out.Load, 0.1f);
	Out.Paddle = Tuning.PaddlePerSurface * RawPaddle / FMath::Max(Out.Load, 0.1f);
	const float Lift = FMath::SmoothStep(Tuning.SagFrom, 1.f, Out.Support);

	// --- Roles, traction, drag ---
	float BearingGrowth = 0.f;
	float StrideSpent = 0.f;
	float GraspGripExtra = 0.f;
	bool bLegacy = true;
	Out.Pelvis = 0.f;
	bool bAnyBearing = false;
	for (int32 I = 0; I < Out.NumPairs; ++I)
	{
		FEvoDevelopedPair& P = Out.Pairs[I];
		P.Bearing = P.Identity == EEvoAppendageIdentity::Leg ? Prebearing[I] * Lift : 0.f;
		P.Traction = P.Contact * (1.f - P.Bearing) * FMath::Pow(P.Growth, Tuning.TractionExponent);
		if (!bPlainTip[I])
		{
			// Support is served first: a bearing pair grasps only while the body stands still, and then only in part.
			P.Traction *= P.StrideShare + DigShare[I];
			const float Seated = 1.f - P.Bearing * (1.f - Tuning.SeatedGrasp);
			P.Grasp = FreeGrasp[I] * Seated;
			P.Dig = FreeDig[I] * Seated;
			Out.Grasp += P.Grasp;
			Out.Dig += P.Dig;
			// What can be held on the move (phase 7D-2): a limb that walks, even without bearing (it touches the ground), holds nothing.
			Out.CarryGrasp += FreeGrasp[I] * (1.f - FMath::Max(P.Bearing, P.Contact));
			Out.ClimbGrasp += FreeGrasp[I];
			StrideSpent += P.Bearing * (1.f - P.StrideShare);
			// Climbing: the hold of the tip, carried by the whole body, where it beats the push of the same limb.
			GraspGripExtra += FMath::Max(0.f, Tuning.GraspGrip * FreeGrasp[I] / FMath::Max(1.f, Out.Load) - Tuning.TractionGrip * P.Traction);
		}
		P.Role = P.Bearing >= 0.5f ? EEvoLimbRole::Principal : P.Traction >= Tuning.VestigialBelow ? EEvoLimbRole::Auxiliary : EEvoLimbRole::Vestigial;
		Out.BearingPairs += P.Bearing;
		BearingGrowth += P.Bearing * P.Growth;
		Out.Traction += P.Traction;
		Out.Drag += (1.f - P.Bearing) * P.Growth;
		bLegacy &= P.Identity == EEvoAppendageIdentity::Leg && P.Growth == 1.f && P.Section == 1.f && P.Bearing == 1.f && bPlainTip[I];
		if (P.Bearing > 0.f)
		{
			Out.Pelvis = bAnyBearing ? FMath::Min(Out.Pelvis, P.X) : P.X;
			bAnyBearing = true;
		}
	}
	Out.Traction = FMath::Min(Out.Traction, Tuning.MaxTraction);
	Out.StrideSpent = Out.BearingPairs > 0.f ? FMath::Clamp(StrideSpent / Out.BearingPairs, 0.f, 1.f) : 0.f;
	Out.GraspGrip = GraspGripExtra;
	// The legacy length of a leg times the share actually grown: exactly 1 for adult legs.
	Out.BearingGrowth = Out.BearingPairs > 0.f ? BearingGrowth / Out.BearingPairs : 1.f;
	Out.bCanonical = bLegacy;
	if (bAnyBearing)
	{
		// Rearing up on one pair needs it behind the centre of the body, at the pelvis.
		const float Shift = (Out.Pelvis - Tuning.PelvisPosition * In.TrunkLength) / FMath::Max(In.TrunkLength, 0.1f);
		// A pair that bears only in part lets the body rear only in part (no jump when it starts to bear).
		Out.Uprightness = (1.f - FMath::SmoothStep(static_cast<float>(Tuning.UprightShift.X), FMath::Max(static_cast<float>(Tuning.UprightShift.X) + 0.01f, static_cast<float>(Tuning.UprightShift.Y)), Shift)) * FMath::Min(1.f, Out.BearingPairs);
	}
	else
	{
		Out.Uprightness = 0.f;
	}
	// Balance over the rearmost bearing pair: how much further in front of it the centre of mass stands than in the legacy
	// biped of the same lengths (one adult pair at the pelvis), whose balance the legacy tail formula already gives. Arms
	// and heavy tips pull it forward; a pair moved under the centre of mass steadies it. Nothing for a converted body.
	if (bAnyBearing && !Out.bConverted)
	{
		const float LegacyPelvis = Tuning.PelvisPosition * In.TrunkLength;
		const float LegacyLegs = Plan.LegVolume * 2.f * In.LegLength;
		const float LegacyCenter = static_cast<float>((AxisMoment + static_cast<double>(LegacyLegs) * LegacyPelvis) / FMath::Max(AxisVolume + LegacyLegs, KINDA_SMALL_NUMBER));
		const float Lever = (Out.CenterOfMass - Out.Pelvis) - (LegacyCenter - LegacyPelvis);
		// Rounding of a pair placed exactly at the pelvis is not a lever.
		Out.BalanceLever = FMath::Abs(Lever) > 1e-4f ? Lever : 0.f;
	}

	// --- Head: places of the sense organs ---
	for (int32 I = 0; I < Body.NumSenses && Out.NumAnchors < EvoCapSenseSlots; ++I)
	{
		const FEvoSenseSlotGene& G = Body.Senses[I];
		FEvoHeadAnchor& A = Out.Anchors[Out.NumAnchors++];
		A.Key = G.Key;
		A.Kind = G.Kind;
		A.bPaired = G.bPaired;
		A.X = RegionFront[0] + G.Position * In.HeadLength;
		A.Z = (G.Height - 0.5f) * 0.8f * In.HeadLength;
	}
}
