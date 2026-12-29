// Evolution — body of an animal joined into one skin.

#include "Creatures/EvoStillBody.h"
#include "Async/ParallelFor.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"

namespace EvoStillPrivate
{
	/** Signed distance to a volume (roughly, away from its surface), the way out, and the shade of the skin. */
	struct FSample
	{
		float Distance = UE_BIG_NUMBER;
		FVector3f Out = FVector3f::UpVector;
		float Shade = 1.f;
	};

	static FSample ToEllipsoid(const FVector3f& Local, const FVector3f& Radius)
	{
		const FVector3f Q = Local / Radius, Slope = Q / Radius;
		const float K0 = Q.Size(), K1 = Slope.Size();
		FSample Out;
		Out.Distance = K1 > 1e-6f ? K0 * (K0 - 1.f) / K1 : -Radius.GetMin();
		Out.Out = K1 > 1e-6f ? Slope / K1 : FVector3f::UpVector;
		return Out;
	}

	/** A section of the spine, as an ellipsoid as long as it is thick. */
	struct FSection
	{
		FEvoSpineRing Ring;
		FVector3f Axis = FVector3f::ForwardVector;
		float Thick = 1.f;
		/** Length of spine it stands for, in thicknesses. */
		float Share = 1.f;
	};

	static FSample ToSection(const FSection& S, const FVector3f& P)
	{
		const FVector3f Off = P - S.Ring.Centre;
		FSample Out = ToEllipsoid(FVector3f(Off | S.Axis, Off | S.Ring.Side, Off | S.Ring.Up), FVector3f(S.Thick, S.Ring.RadiusSide, S.Ring.RadiusUp));
		Out.Out = S.Axis * Out.Out.X + S.Ring.Side * Out.Out.Y + S.Ring.Up * Out.Out.Z;
		Out.Shade = S.Ring.Shade;
		return Out;
	}

	static FSample ToMass(const FEvoStillMass& M, const FVector3f& P)
	{
		FSample Out = ToEllipsoid(M.Rotation.UnrotateVector(P - M.Centre), M.Radius);
		Out.Out = M.Rotation.RotateVector(Out.Out);
		Out.Shade = M.Shade;
		return Out;
	}

	static FSample ToLimb(const FEvoStillLimb& L, const FVector3f& P)
	{
		const FVector3f Along = L.B - L.A;
		const float T = FMath::Clamp(((P - L.A) | Along) / FMath::Max(Along.SizeSquared(), 1e-6f), 0.f, 1.f);
		const FVector3f Off = P - FMath::Lerp(L.A, L.B, T);
		const float Size = Off.Size();
		FSample Out;
		// The flesh of a bone sits near its upper joint.
		const float Swell = 1.f + 0.06f * FMath::Sin(UE_PI * FMath::Min(1.f, 1.7f * T));
		Out.Distance = Size - FMath::Lerp(L.RadiusA, L.RadiusB, FMath::SmoothStep(0.f, 1.f, T)) * Swell;
		Out.Out = Size > 1e-6f ? Off / Size : FVector3f::UpVector;
		Out.Shade = FMath::Lerp(L.ShadeA, L.ShadeB, FMath::SmoothStep(0.f, 1.f, T));
		return Out;
	}

	/** Union of two volumes; Melt: how far the hollow between them is filled. Same way out, or opposite ones: they do not melt. */
	static void Join(FSample& Whole, const FSample& Part, float Melt)
	{
		const float Same = Whole.Out | Part.Out;
		const float Reach = Melt * FMath::Sqrt(FMath::Max(0.f, 1.f - Same * Same));
		if (Reach <= 1e-4f || FMath::Abs(Whole.Distance - Part.Distance) >= Reach)
		{
			if (Part.Distance < Whole.Distance) { Whole = Part; }
			return;
		}
		const float H = 0.5f + 0.5f * (Whole.Distance - Part.Distance) / Reach;
		Whole.Distance = FMath::Lerp(Whole.Distance, Part.Distance, H) - Reach * H * (1.f - H);
		Whole.Out = FMath::Lerp(Whole.Out, Part.Out, H).GetSafeNormal();
		Whole.Shade = FMath::Lerp(Whole.Shade, Part.Shade, H);
	}

	struct FBody
	{
		TArray<FSection> Spine;
		TArray<FEvoStillMass> Masses;
		TArray<FEvoStillLimb> Limbs;
		/** Softness of the spine, in thicknesses: what is rounded off where it bends (withers, throat, root of the tail). */
		static constexpr float Soft = 0.15f;

		int32 Num() const { return Spine.Num() + Masses.Num() + Limbs.Num(); }
		FSample Read(int32 Index, const FVector3f& P) const
		{
			if (Index < Spine.Num()) { return ToSection(Spine[Index], P); }
			Index -= Spine.Num();
			return Index < Masses.Num() ? ToMass(Masses[Index], P) : ToLimb(Limbs[Index - Masses.Num()], P);
		}
		float GetMelt(int32 Index) const
		{
			if (Index < Spine.Num()) { return Spine[Index].Thick; }
			Index -= Spine.Num();
			return Index < Masses.Num() ? 0.8f * Masses[Index].Radius.GetMax() : 0.9f * Limbs[Index - Masses.Num()].RadiusA;
		}

		/**
		 * The spine as a whole: every section weighs by its distance (a soft minimum along the spine), measured against a straight one, where the
		 * surface stays exactly at the radius of the sections. No joint anywhere, so nothing to see between two sections.
		 */
		FSample SampleSpine(TConstArrayView<int32> Parts, const FVector3f& P) const
		{
			TArray<FSample, TInlineAllocator<96>> Read;
			int32 Closest = 0;
			for (const int32 Part : Parts)
			{
				Read.Add(ToSection(Spine[Part], P));
				if (Read.Last().Distance < Read[Closest].Distance) { Closest = Read.Num() - 1; }
			}
			const float Least = Read[Closest].Distance;
			// Thickness of the spine here, itself without a step where another section becomes the closest.
			float Thick = Spine[Parts[Closest]].Thick, Across = Thick;
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				float Sum = 0.f, SumThick = 0.f, SumAcross = 0.f;
				for (int32 I = 0; I < Read.Num(); ++I)
				{
					const float Above = (Read[I].Distance - Least) / (0.4f * Thick);
					if (Above > 9.f) { continue; }
					const FSection& S = Spine[Parts[I]];
					const float Weight = S.Share * FMath::Exp(-Above), Y = Read[I].Out | S.Ring.Side, Z = Read[I].Out | S.Ring.Up;
					Sum += Weight;
					SumThick += Weight * S.Thick;
					// Radius of the section on the side of the point.
					SumAcross += Weight * FMath::Sqrt((FMath::Square(Y * S.Ring.RadiusSide) + FMath::Square(Z * S.Ring.RadiusUp) + 1e-4f * S.Thick * S.Thick) / (Y * Y + Z * Z + 1e-4f));
				}
				Thick = SumThick / Sum;
				Across = SumAcross / Sum;
			}
			const float Width = Soft * Thick;
			float Sum = 0.f, Shade = 0.f;
			FVector3f Way = FVector3f::ZeroVector;
			for (int32 I = 0; I < Read.Num(); ++I)
			{
				const float Above = (Read[I].Distance - Least) / Width;
				if (Above > 12.f) { continue; }
				const float Weight = Spine[Parts[I]].Share * FMath::Exp(-Above);
				Sum += Weight;
				Shade += Weight * Read[I].Shade;
				Way += Read[I].Out * Weight;
			}
			// What a straight spine as thick as this one adds up to at its own radius: the bell of its sections, as wide as Soft allows.
			FSample Out = Read[Closest];
			Out.Distance = Least - Width * FMath::Loge(Sum / FMath::Sqrt(UE_TWO_PI * Soft * Thick / FMath::Max(Across, 0.2f * Thick)));
			Out.Out = Way.GetSafeNormal();
			Out.Shade = Shade / Sum;
			return Out;
		}

		/** Parts: indices in rising order. */
		FSample Sample(TConstArrayView<int32> Parts, const FVector3f& P) const
		{
			int32 First = 0;
			while (First < Parts.Num() && Parts[First] < Spine.Num()) { ++First; }
			FSample Whole;
			if (First > 0) { Whole = SampleSpine(Parts.Left(First), P); }
			for (int32 I = First; I < Parts.Num(); ++I)
			{
				if (I == 0) { Whole = Read(Parts[I], P); } else { Join(Whole, Read(Parts[I], P), GetMelt(Parts[I])); }
			}
			return Whole;
		}
	};
}

bool EvoStillBody::BuildSkin(const FEvoStillShape& Shape, int32 Detail, FEvoStillSkin& Out)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_BuildSkin);
	using namespace EvoStillPrivate;
	Out = FEvoStillSkin();
	if (Shape.IsEmpty()) { return false; }

	// Sections closer to one another than the skin needs only cost time.
	FBody Body;
	Body.Masses = Shape.Masses;
	Body.Limbs = Shape.Limbs;
	TArray<FEvoSpineRing> Rings;
	for (const FEvoSpineRing& Ring : Shape.Spine)
	{
		const bool bLast = &Ring == &Shape.Spine.Last();
		if (!Rings.IsEmpty() && !bLast && FVector3f::Dist(Ring.Centre, Rings.Last().Centre) < 0.36f * FMath::Min(Ring.RadiusSide, Ring.RadiusUp)) { continue; }
		Rings.Add(Ring);
	}
	if (Rings.Num() < 3) { return false; }
	for (int32 I = 0; I < Rings.Num(); ++I)
	{
		FSection& Section = Body.Spine.AddDefaulted_GetRef();
		Section.Ring = Rings[I];
		Section.Axis = (Rings[I].Side ^ Rings[I].Up).GetSafeNormal();
		Section.Thick = FMath::Min(Rings[I].RadiusSide, Rings[I].RadiusUp);
		const float Before = I > 0 ? FVector3f::Dist(Rings[I].Centre, Rings[I - 1].Centre) : 0.f, After = I + 1 < Rings.Num() ? FVector3f::Dist(Rings[I].Centre, Rings[I + 1].Centre) : 0.f;
		Section.Share = 0.5f * (Before + After) / FMath::Max(Section.Thick, 1e-3f);
		// Both ends also stand for the half of the bell that lies beyond them: the skin keeps their radius, then closes round.
		if (I == 0 || I + 1 == Rings.Num()) { Section.Share += 0.5f * FMath::Sqrt(UE_TWO_PI * FBody::Soft); }
	}

	FBox3f Box(ForceInit);
	for (const FEvoSpineRing& R : Rings) { Box += FBox3f(R.Centre - FVector3f(FMath::Max(R.RadiusSide, R.RadiusUp)), R.Centre + FVector3f(FMath::Max(R.RadiusSide, R.RadiusUp))); }
	for (const FEvoStillMass& M : Body.Masses) { Box += FBox3f(M.Centre - FVector3f(M.Radius.GetMax()), M.Centre + FVector3f(M.Radius.GetMax())); }
	for (const FEvoStillLimb& L : Body.Limbs) { Box += FBox3f(L.A - FVector3f(L.RadiusA), L.A + FVector3f(L.RadiusA)); Box += FBox3f(L.B - FVector3f(L.RadiusB), L.B + FVector3f(L.RadiusB)); }
	const float Step = FMath::Max(Box.GetSize().GetMax() / FMath::Clamp(Detail, 32, 400), 1e-3f);
	const FVector3f Origin = Box.Min - FVector3f(3.f * Step);
	constexpr int32 Block = 8;
	const FIntVector Blocks(FMath::CeilToInt((Box.GetSize().X / Step + 6.f) / Block), FMath::CeilToInt((Box.GetSize().Y / Step + 6.f) / Block), FMath::CeilToInt((Box.GetSize().Z / Step + 6.f) / Block));
	const FIntVector Size = Blocks * Block;
	const int32 NumBlocks = Blocks.X * Blocks.Y * Blocks.Z;
	if (int64(Size.X) * Size.Y * Size.Z > 24 * 1024 * 1024) { return false; }
	TArray<float> Field;
	Field.SetNumUninitialized(Size.X * Size.Y * Size.Z);
	auto At = [Size](int32 X, int32 Y, int32 Z) { return X + Size.X * (Y + Size.Y * Z); };
	auto Point = [Origin, Step](float X, float Y, float Z) { return Origin + FVector3f(X, Y, Z) * Step; };
	const int32 NumParts = Body.Num();
	// The body at a point, and the parts that can matter within Reach of it.
	auto Near = [&Body, NumParts](const FVector3f& P, float Reach, TArray<int32, TInlineAllocator<64>>& Parts)
	{
		TArray<FSample, TInlineAllocator<128>> Read;
		int32 Closest = 0;
		for (int32 I = 0; I < NumParts; ++I) { Read.Add(Body.Read(I, P)); if (Read[I].Distance < Read[Closest].Distance) { Closest = I; } }
		Parts.Reset();
		for (int32 I = 0; I < NumParts; ++I) { if (Read[I].Distance < Read[Closest].Distance + Reach + Body.GetMelt(I)) { Parts.Add(I); } }
		return Read[Closest];
	};
	TArray<TArray<int32, TInlineAllocator<32>>> Lists;
	Lists.SetNum(NumBlocks);
	ParallelFor(TEXT("EvoStillBody"), NumBlocks, 8, [&](int32 Index)
	{
		const FIntVector B(Index % Blocks.X, (Index / Blocks.X) % Blocks.Y, Index / (Blocks.X * Blocks.Y));
		TArray<int32, TInlineAllocator<64>> Parts;
		const FVector3f Middle = Point((B.X + 0.5f) * Block - 0.5f, (B.Y + 0.5f) * Block - 0.5f, (B.Z + 0.5f) * Block - 0.5f);
		const float Reach = 0.5f * Block * Step * UE_SQRT_3;
		const FSample There = Near(Middle, 2.f * Reach, Parts);
		// Well outside, or well inside: no surface here, the distance is only read by the shade of the hollows.
		auto Fill = [&](const FIntVector& From, int32 Side, const FVector3f& Centre, const FSample& Known, bool bFar)
		{
			for (int32 Z = From.Z; Z < From.Z + Side; ++Z)
			{
				for (int32 Y = From.Y; Y < From.Y + Side; ++Y)
				{
					for (int32 X = From.X; X < From.X + Side; ++X)
					{
						const FVector3f P = Point(X, Y, Z);
						Field[At(X, Y, Z)] = bFar ? Known.Distance + (Known.Out | (P - Centre)) : Body.Sample(Parts, P).Distance;
					}
				}
			}
		};
		if (FMath::Abs(There.Distance) > 2.f * Reach) { Fill(B * Block, Block, Middle, There, true); return; }
		Lists[Index].Append(Parts);
		constexpr int32 Half = Block / 2;
		for (int32 Corner = 0; Corner < 8; ++Corner)
		{
			const FIntVector From = B * Block + FIntVector(Corner & 1, (Corner >> 1) & 1, Corner >> 2) * Half;
			const FVector3f Centre = Point(From.X + 0.5f * Half - 0.5f, From.Y + 0.5f * Half - 0.5f, From.Z + 0.5f * Half - 0.5f);
			const FSample Here = Body.Sample(Parts, Centre);
			Fill(From, Half, Centre, Here, FMath::Abs(Here.Distance) > 0.75f * Reach);
		}
	}, EParallelForFlags::Unbalanced | EParallelForFlags::BackgroundPriority);

	// Surface nets: one point per cell the surface crosses, in the middle of its crossings; one face per edge it crosses.
	TArray<int32> Points;
	Points.Init(INDEX_NONE, Field.Num());
	TArray<FVector3f> Cells;
	// Only the blocks a surface can cross.
	auto ForEachCell = [&](int32 From, auto&& Do)
	{
		for (int32 Index = 0; Index < NumBlocks; ++Index)
		{
			if (Lists[Index].IsEmpty()) { continue; }
			const FIntVector B(Index % Blocks.X, (Index / Blocks.X) % Blocks.Y, Index / (Blocks.X * Blocks.Y));
			for (int32 Z = FMath::Max(B.Z * Block, From); Z < FMath::Min((B.Z + 1) * Block, Size.Z - 1); ++Z)
			{
				for (int32 Y = FMath::Max(B.Y * Block, From); Y < FMath::Min((B.Y + 1) * Block, Size.Y - 1); ++Y)
				{
					for (int32 X = FMath::Max(B.X * Block, From); X < FMath::Min((B.X + 1) * Block, Size.X - 1); ++X) { Do(X, Y, Z); }
				}
			}
		}
	};
	ForEachCell(0, [&](int32 X, int32 Y, int32 Z)
	{
		float V[8];
		int32 Inside = 0;
		for (int32 C = 0; C < 8; ++C) { V[C] = Field[At(X + (C & 1), Y + ((C >> 1) & 1), Z + (C >> 2))]; Inside += V[C] < 0.f; }
		if (Inside == 0 || Inside == 8) { return; }
		FVector3f Sum = FVector3f::ZeroVector;
		int32 Crossings = 0;
		for (int32 C = 0; C < 8; ++C)
		{
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				const int32 D = C | (1 << Axis);
				if (D == C || (V[C] < 0.f) == (V[D] < 0.f)) { continue; }
				FVector3f Cross(float(C & 1), float((C >> 1) & 1), float(C >> 2));
				Cross[Axis] = V[C] / (V[C] - V[D]);
				Sum += Cross;
				++Crossings;
			}
		}
		Points[At(X, Y, Z)] = Cells.Add(FVector3f(X, Y, Z) + Sum / Crossings);
	});
	const int32 Num = Cells.Num();
	if (Num < 8) { return false; }

	auto Value = [&](const FVector3f& G)
	{
		const int32 X = FMath::Clamp(FMath::FloorToInt(G.X), 0, Size.X - 2), Y = FMath::Clamp(FMath::FloorToInt(G.Y), 0, Size.Y - 2), Z = FMath::Clamp(FMath::FloorToInt(G.Z), 0, Size.Z - 2);
		const float U = FMath::Clamp(G.X - X, 0.f, 1.f), V = FMath::Clamp(G.Y - Y, 0.f, 1.f), W = FMath::Clamp(G.Z - Z, 0.f, 1.f);
		auto Row = [&](int32 Dy, int32 Dz) { return FMath::Lerp(Field[At(X, Y + Dy, Z + Dz)], Field[At(X + 1, Y + Dy, Z + Dz)], U); };
		return FMath::Lerp(FMath::Lerp(Row(0, 0), Row(1, 0), V), FMath::Lerp(Row(0, 1), Row(1, 1), V), W);
	};
	const float Girth = [&Body]() { float Most = 0.f; for (const FSection& S : Body.Spine) { Most = FMath::Max(Most, S.Thick); } return Most; }();
	Out.Positions.SetNumUninitialized(Num);
	Out.Normals.SetNumUninitialized(Num);
	Out.Colours.SetNumUninitialized(Num);
	ParallelFor(TEXT("EvoStillSkin"), Num, 512, [&](int32 I)
	{
		FVector3f G = Cells[I];
		auto Slope = [&](const FVector3f& P)
		{
			return FVector3f(Value(P + FVector3f(1, 0, 0)) - Value(P - FVector3f(1, 0, 0)), Value(P + FVector3f(0, 1, 0)) - Value(P - FVector3f(0, 1, 0)), Value(P + FVector3f(0, 0, 1)) - Value(P - FVector3f(0, 0, 1)));
		};
		// Onto the surface itself, along the slope.
		FVector3f Rise = Slope(G);
		G -= Rise * (FMath::Clamp(Value(G) / FMath::Max(Rise.SizeSquared() * 0.5f, 1e-6f), -1.f, 1.f));
		Rise = Slope(G);
		const FVector3f Normal = Rise.GetSafeNormal();
		const FVector3f P = Point(G.X, G.Y, G.Z);
		// Hollows receive less light: what the body leaves free above the skin, near then further.
		float Hidden = 0.f, Weight = 0.5f;
		for (const float Share : { 0.12f, 0.3f, 0.6f })
		{
			const float Up = Share * Girth;
			Hidden += Weight * FMath::Clamp(1.f - Value(G + Normal * (Up / Step)) / Up, 0.f, 1.f);
			Weight *= 0.7f;
		}
		const FIntVector B(FMath::FloorToInt(Cells[I].X) / Block, FMath::FloorToInt(Cells[I].Y) / Block, FMath::FloorToInt(Cells[I].Z) / Block);
		const TArray<int32, TInlineAllocator<32>>& Parts = Lists[B.X + Blocks.X * (B.Y + Blocks.Y * B.Z)];
		const float Shade = (Parts.IsEmpty() ? 1.f : Body.Sample(Parts, P).Shade) * (1.f - 0.55f * FMath::Min(1.f, Hidden));
		Out.Positions[I] = P;
		Out.Normals[I] = Normal;
		// The material darkens by 85 % of what the green lacks.
		Out.Colours[I] = FColor(255, uint8(FMath::RoundToInt(255.f * FMath::Clamp(1.f - (1.f - Shade) / 0.85f, 0.f, 1.f))), 0, 255);
	}, EParallelForFlags::Unbalanced | EParallelForFlags::BackgroundPriority);

	Out.Indices.Reserve(Num * 6);
	auto Face = [&](int32 A, int32 B, int32 C, int32 D)
	{
		if (A == INDEX_NONE || B == INDEX_NONE || C == INDEX_NONE || D == INDEX_NONE) { return; }
		for (const FIntVector& T : { FIntVector(A, B, C), FIntVector(A, C, D) })
		{
			const FVector3f Cross = (Out.Positions[T.Y] - Out.Positions[T.X]) ^ (Out.Positions[T.Z] - Out.Positions[T.X]);
			// Front faces of the engine: the cross product looks away from the viewer.
			const bool bTurn = (Cross | (Out.Normals[T.X] + Out.Normals[T.Y] + Out.Normals[T.Z])) > 0.f;
			Out.Indices.Append({ uint32(T.X), uint32(bTurn ? T.Z : T.Y), uint32(bTurn ? T.Y : T.Z) });
		}
	};
	ForEachCell(1, [&](int32 X, int32 Y, int32 Z)
	{
		const bool bIn = Field[At(X, Y, Z)] < 0.f;
		if (bIn != (Field[At(X + 1, Y, Z)] < 0.f)) { Face(Points[At(X, Y - 1, Z - 1)], Points[At(X, Y, Z - 1)], Points[At(X, Y, Z)], Points[At(X, Y - 1, Z)]); }
		if (bIn != (Field[At(X, Y + 1, Z)] < 0.f)) { Face(Points[At(X - 1, Y, Z - 1)], Points[At(X, Y, Z - 1)], Points[At(X, Y, Z)], Points[At(X - 1, Y, Z)]); }
		if (bIn != (Field[At(X, Y, Z + 1)] < 0.f)) { Face(Points[At(X - 1, Y - 1, Z)], Points[At(X, Y - 1, Z)], Points[At(X, Y, Z)], Points[At(X - 1, Y, Z)]); }
	});
	Out.Bounds = FBox3f(Out.Positions);
	return !Out.Indices.IsEmpty();
}

UStaticMesh* EvoStillBody::MakeMesh(const FEvoStillSkin& Skin, UMaterialInterface* Material, UObject* Outer)
{
	const int32 Num = Skin.Positions.Num();
	if (Num == 0 || Skin.Indices.IsEmpty()) { return nullptr; }
	// Straight into the buffers of the card: for 25 000 vertices, 0.6 ms of the game thread against 6 ms with BuildFromMeshDescriptions, after 40 ms to
	// describe the mesh (Unreal 5.9). To measure again at each version of the engine (Docs/PERFORMANCES.md).
	UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer, NAME_None, RF_Transient);
	Mesh->NeverStream = true;
	Mesh->bSupportRayTracing = false;
	FStaticMaterial& Look = Mesh->GetStaticMaterials().Add_GetRef(FStaticMaterial(Material, TEXT("Default")));
	// No texture to stream. The editor works this out by itself, a delivered game expects it.
	Look.UVChannelData = FMeshUVChannelInfo(1.f);
	TUniquePtr<FStaticMeshRenderData> Data = MakeUnique<FStaticMeshRenderData>();
	Data->AllocateLODResources(1);
	FStaticMeshLODResources& Lod = Data->LODResources[0];
	Lod.VertexBuffers.PositionVertexBuffer.Init(Skin.Positions);
	Lod.VertexBuffers.StaticMeshVertexBuffer.Init(Num, 1);
	for (int32 I = 0; I < Num; ++I)
	{
		FVector3f Tangent, Other;
		Skin.Normals[I].FindBestAxisVectors(Tangent, Other);
		Lod.VertexBuffers.StaticMeshVertexBuffer.SetVertexTangents(I, Tangent, Skin.Normals[I] ^ Tangent, Skin.Normals[I]);
		Lod.VertexBuffers.StaticMeshVertexBuffer.SetVertexUV(I, 0, FVector2f::ZeroVector);
	}
	Lod.VertexBuffers.ColorVertexBuffer.InitFromColorArray(Skin.Colours);
	Lod.bHasColorVertexData = true;
	Lod.IndexBuffer.SetIndices(Skin.Indices, EIndexBufferStride::Force32Bit);
	FStaticMeshSection& Section = Lod.Sections.AddDefaulted_GetRef();
	Section.FirstIndex = 0;
	Section.NumTriangles = Skin.Indices.Num() / 3;
	Section.MinVertexIndex = 0;
	Section.MaxVertexIndex = Num - 1;
	Section.MaterialIndex = 0;
	Section.bEnableCollision = false;
	Section.bCastShadow = true;
	Data->Bounds = FBoxSphereBounds(FBox(Skin.Bounds));
	Data->ScreenSize[0].Default = 1.f;
	Mesh->SetRenderData(MoveTemp(Data));
	Mesh->InitResources();
	Mesh->CalculateExtendedBounds();
	return Mesh;
}
