// Evolution — procedural flora models (see EvoFloraGenerator.h).

#include "EvoFloraGenerator.h"
#include "EvoFloraRecipes.h"
#include "Generators/MarchingCubes.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAABBTree3.h"
#include "MeshSimplification.h"
#include "Algo/BinarySearch.h"
#include "Algo/Count.h"
#include "Algo/MinElement.h"
#include "Math/RandomStream.h"
#include "Async/ParallelFor.h"
#include "Misc/FileHelper.h"

using namespace UE::Geometry;

namespace EvoFloraPrivate
{
	using FV = FVector3f;
	static constexpr float Tau = 2.f * PI;

	/** Triangle budget of blobs and rocks relative to their default (the recipe's Detail, set by Build). */
	static float DetailScale = 1.f;
	static int32 Budget(int32 Triangles) { return FMath::Max(24, FMath::RoundToInt(Triangles * DetailScale)); }

	/** How the leafy parts of the model being built are dressed (set by Build and BuildLevels). By default: not at all, the bare volume. */
	struct FDress
	{
		/** Solid folded leaves laid on the crown, and the share of them kept (the first ones, spread evenly). */
		int32 Leaves = 0;
		float Kept = 1.f;
		/** Length of a leaf, in units of the model (a tree is about 100 high), and width relative to it. */
		float LeafSize = 7.f;
		float LeafWidth = 0.74f;
		/** Seven points a leaf (close up), or a kite of four. */
		bool bRounded = true;
		/** Triangles of the volume that closes the crown under its leaves (0: the crown as it is built), and how far under them it lies, so that its edges do not show. */
		int32 Volume = 0;
		float Sink = 0.f;
		/** Share of the triangles kept, wood included: the model from far away. */
		float Share = 1.f;
		/** Texture coordinates for the painted dabs and the bark (M_Foliage). */
		bool bPaint = false;
		/** Patches of mid altitude: 0 seen close, 1 from high above. */
		int32 Level = 0;
	};
	static FDress Dress;

	/** Parts of a model: they decide the vertex colour (see EvoFloraGenerator.h). */
	enum EPart : uint8 { Leaf, Bark, Pale, Stem, Mark, Dead };
	static const float PartR[] = { 1.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	static const float PartB[] = { 0.f, 0.f, 0.5f, 1.f, 0.3f, 0.42f };

	/** A model under construction: vertices with a part and a wind weight, triangles whose cross product faces out. */
	struct FPlant
	{
		TArray<FV> P;
		TArray<uint8> Part;
		TArray<float> Wind;
		TArray<FIntVector> Tris;

		int32 Begin() const { return P.Num(); }
		int32 Add(const FV& X) { return P.Add(X); }

		/** Adds a triangle turned so that its front faces Out (the outside of the shape). */
		void Tri(int32 A, int32 B, int32 C, const FV& Out)
		{
			const FV N = FV::CrossProduct(P[B] - P[A], P[C] - P[A]);
			Tris.Add((N | Out) >= 0.f ? FIntVector(A, B, C) : FIntVector(A, C, B));
		}
		void Quad(int32 A, int32 B, int32 C, int32 D, const FV& Out) { Tri(A, B, C, Out); Tri(A, C, D, Out); }

		/** Gives the vertices added since Start their part and wind weight. */
		template <typename FWind>
		void End(int32 Start, uint8 InPart, FWind WindOf)
		{
			Part.SetNumZeroed(P.Num());
			Wind.SetNumZeroed(P.Num());
			for (int32 I = Start; I < P.Num(); ++I)
			{
				Part[I] = InPart;
				Wind[I] = FMath::Clamp(static_cast<float>(WindOf(P[I])), 0.f, 1.f);
			}
		}
		void End(int32 Start, uint8 InPart, float W = 0.f) { End(Start, InPart, [W](const FV&) { return W; }); }

		void SetPart(int32 Vertex, uint8 InPart) { Part.SetNumZeroed(P.Num()); Part[Vertex] = InPart; }
	};

	static FV Up = FV(0.f, 0.f, 1.f);
	static FV Flat(const FV& V) { return FV(V.X, V.Y, 0.f); }
	static FV Dir2(float A) { return FV(FMath::Cos(A), FMath::Sin(A), 0.f); }

	/** Area-weighted vertex normals and unit face normals of the triangles so far. */
	static void ComputeNormals(const FPlant& M, TArray<FV>& OutVertex, TArray<FV>* OutFace = nullptr)
	{
		OutVertex.Init(FV::ZeroVector, M.P.Num());
		if (OutFace) { OutFace->SetNum(M.Tris.Num()); }
		for (int32 T = 0; T < M.Tris.Num(); ++T)
		{
			const FIntVector& Tri = M.Tris[T];
			const FV N = FV::CrossProduct(M.P[Tri.Y] - M.P[Tri.X], M.P[Tri.Z] - M.P[Tri.X]);
			OutVertex[Tri.X] += N; OutVertex[Tri.Y] += N; OutVertex[Tri.Z] += N;
			if (OutFace) { (*OutFace)[T] = N.GetSafeNormal(); }
		}
		for (FV& N : OutVertex) { N = N.GetSafeNormal(); }
	}

	// ------------------------------------------------------------------------------------------- primitives

	static void UnitIcosphere(int32 Subdivisions, TArray<FV>& OutVertices, TArray<FIntVector>& OutTriangles)
	{
		const float Phi = (1.f + FMath::Sqrt(5.f)) * 0.5f;
		OutVertices = { {-1, Phi, 0}, {1, Phi, 0}, {-1, -Phi, 0}, {1, -Phi, 0}, {0, -1, Phi}, {0, 1, Phi},
			{0, -1, -Phi}, {0, 1, -Phi}, {Phi, 0, -1}, {Phi, 0, 1}, {-Phi, 0, -1}, {-Phi, 0, 1} };
		for (FV& V : OutVertices) { V.Normalize(); }
		OutTriangles = { {0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
			{3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1} };
		for (int32 Level = 0; Level < Subdivisions; ++Level)
		{
			TMap<uint64, int32> Midpoints;
			auto Midpoint = [&](int32 A, int32 B)
			{
				const uint64 Key = (uint64(FMath::Min(A, B)) << 32) | uint64(FMath::Max(A, B));
				if (const int32* Found = Midpoints.Find(Key)) { return *Found; }
				const int32 Index = OutVertices.Add(((OutVertices[A] + OutVertices[B]) * 0.5f).GetSafeNormal());
				Midpoints.Add(Key, Index);
				return Index;
			};
			TArray<FIntVector> Next;
			for (const FIntVector& T : OutTriangles)
			{
				const int32 AB = Midpoint(T.X, T.Y), BC = Midpoint(T.Y, T.Z), CA = Midpoint(T.Z, T.X);
				Next.Append({ FIntVector(T.X, AB, CA), FIntVector(T.Y, BC, AB), FIntVector(T.Z, CA, BC), FIntVector(AB, BC, CA) });
			}
			OutTriangles = MoveTemp(Next);
		}
	}

	/** An ellipsoid (coconuts, petals of spikes, cactus pads, berries). */
	static void Sphere(FPlant& M, const FV& Center, const FV& Radii, int32 Subdivisions, const FQuat4f& Rotation = FQuat4f::Identity)
	{
		TArray<FV> U;
		TArray<FIntVector> T;
		UnitIcosphere(Subdivisions, U, T);
		const int32 First = M.P.Num();
		for (const FV& V : U) { M.Add(Center + Rotation.RotateVector(V * Radii)); }
		for (const FIntVector& Tri : T)
		{
			const FV C = (M.P[First + Tri.X] + M.P[First + Tri.Y] + M.P[First + Tri.Z]) / 3.f;
			M.Tri(First + Tri.X, First + Tri.Y, First + Tri.Z, C - Center);
		}
	}

	/** A tube along a polyline (trunks, branches, stems, cactus columns); rings follow parallel-transported frames so bent
	 *  branches never twist. RibDepth > 0 grooves every other vertex of the rings (cactus ribs). Returns each ring's first vertex. */
	static TArray<int32> Tube(FPlant& M, const TArray<FV>& Points, const TArray<float>& Radii, int32 Sides, bool bCapBottom = true, bool bCapTop = true, float RibDepth = 0.f)
	{
		const int32 N = Points.Num();
		TArray<FV> Dirs;
		Dirs.SetNum(N);
		for (int32 K = 0; K < N; ++K)
		{
			const FV D = Points[FMath::Min(K + 1, N - 1)] - Points[FMath::Max(K - 1, 0)];
			Dirs[K] = D.SizeSquared() > 1e-8f ? D.GetSafeNormal() : Up;
		}
		TArray<int32> Rings;
		FQuat4f Q = FQuat4f::FindBetweenNormals(Up, Dirs[0]);
		for (int32 K = 0; K < N; ++K)
		{
			if (K > 0)
			{
				Q = FQuat4f::FindBetweenNormals(Dirs[K - 1], Dirs[K]) * Q;
			}
			Rings.Add(M.P.Num());
			for (int32 I = 0; I < Sides; ++I)
			{
				const float A = Tau * I / Sides;
				const float R = Radii[K] * ((RibDepth > 0.f && (I % 2)) ? 1.f - RibDepth : 1.f);
				M.Add(Points[K] + Q.RotateVector(FV(R * FMath::Cos(A), R * FMath::Sin(A), 0.f)));
			}
		}
		for (int32 K = 0; K + 1 < N; ++K)
		{
			const FV Axis = (Points[K] + Points[K + 1]) * 0.5f;
			for (int32 I = 0; I < Sides; ++I)
			{
				const int32 J = (I + 1) % Sides;
				const int32 A = Rings[K] + I, B = Rings[K] + J, C = Rings[K + 1] + J, D = Rings[K + 1] + I;
				M.Quad(A, B, C, D, (M.P[A] + M.P[B] + M.P[C] + M.P[D]) * 0.25f - Axis);
			}
		}
		if (bCapBottom)
		{
			for (int32 I = 1; I + 1 < Sides; ++I) { M.Tri(Rings[0], Rings[0] + I, Rings[0] + I + 1, -Dirs[0]); }
		}
		if (bCapTop)
		{
			for (int32 I = 1; I + 1 < Sides; ++I) { M.Tri(Rings[N - 1], Rings[N - 1] + I, Rings[N - 1] + I + 1, Dirs[N - 1]); }
		}
		return Rings;
	}

	/** Closes a ring of Sides vertices with a fan to an apex (rounded cactus tops, ends of logs). */
	static void Dome(FPlant& M, int32 Ring, int32 Sides, const FV& Apex)
	{
		FV Center = FV::ZeroVector;
		for (int32 I = 0; I < Sides; ++I) { Center += M.P[Ring + I]; }
		Center /= float(Sides);
		const int32 Tip = M.Add(Apex);
		for (int32 I = 0; I < Sides; ++I)
		{
			const int32 A = Ring + I, B = Ring + (I + 1) % Sides;
			M.Tri(A, B, Tip, (M.P[A] + M.P[B] + Apex) / 3.f - Center);
		}
	}

	/** A tapering branch curving upwards; returns its tip. */
	static FV Branch(FPlant& M, const FV& Start, FV Direction, float Length, float R0, float Bend = 0.25f, int32 Sides = 5)
	{
		Direction = Direction.GetSafeNormal();
		const FV P1 = Start + Direction * (Length * 0.5f) + FV(0.f, 0.f, Length * Bend * 0.3f);
		const FV P2 = Start + Direction * Length + FV(0.f, 0.f, Length * Bend);
		Tube(M, { Start, P1, P2 }, { R0, R0 * 0.7f, R0 * 0.4f }, Sides, false, true);
		return P2;
	}

	/** A tapering grass blade arching outwards along Yaw (single sided: the grass material is two sided). */
	static void Blade(FPlant& M, const FV& Base, float Yaw, float Height, float Width, float Bend, int32 Segs = 3, float Droop = 0.35f)
	{
		const FV D = Dir2(Yaw);
		const FV Side(-D.Y, D.X, 0.f);
		int32 PrevA = INDEX_NONE, PrevB = INDEX_NONE;
		for (int32 K = 0; K <= Segs; ++K)
		{
			const float T = float(K) / Segs;
			const FV P = Base + D * (Bend * Height * T * T) + FV(0.f, 0.f, Height * (T - Droop * Bend * T * T));
			if (K == Segs)
			{
				M.Tri(PrevA, PrevB, M.Add(P), Up);
			}
			else
			{
				const float W = Width * 0.5f * (1.f - 0.85f * T);
				const int32 A = M.Add(P - Side * W), B = M.Add(P + Side * W);
				if (PrevA != INDEX_NONE) { M.Quad(PrevA, PrevB, B, A, Up); }
				PrevA = A; PrevB = B;
			}
		}
	}

	/** A flat leaf: an ellipse fan in the plane (U, V); Curl lifts its sides. */
	static void Disc(FPlant& M, const FV& Center, const FV& U, const FV& V, float RU, float RV, int32 Segs = 8, float Curl = 0.f)
	{
		const FV N = FV::CrossProduct(U, V).GetSafeNormal();
		const int32 C = M.Add(Center);
		const int32 First = M.P.Num();
		for (int32 I = 0; I < Segs; ++I)
		{
			const float A = Tau * I / Segs;
			M.Add(Center + U * (FMath::Cos(A) * RU) + V * (FMath::Sin(A) * RV) + N * (Curl * FMath::Abs(FMath::Sin(A)) * RV));
		}
		for (int32 I = 0; I < Segs; ++I) { M.Tri(C, First + I, First + (I + 1) % Segs, N); }
	}

	/** A flower head: petals around a centre, flat (Cup = 0) or rising into a cup. */
	static void Petals(FPlant& M, const FV& Center, float Radius, int32 Count, float Width, float Cup = 0.f, float Twist = 0.f)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			const FV D = Dir2(Twist + Tau * I / Count);
			const FV Side(-D.Y, D.X, 0.f);
			const FV Lift(0.f, 0.f, Cup * Radius);
			const int32 V0 = M.Add(Center + D * (Radius * 0.08f));
			const int32 V1 = M.Add(Center + D * (Radius * 0.5f) - Side * (Width * 0.5f) + Lift * 0.4f);
			const int32 V2 = M.Add(Center + D * Radius + Lift);
			const int32 V3 = M.Add(Center + D * (Radius * 0.5f) + Side * (Width * 0.5f) + Lift * 0.4f);
			M.Quad(V0, V1, V2, V3, Up);
		}
	}

	/** An elongated diamond (grains of an ear). */
	static void Grain(FPlant& M, const FV& Center, const FV& Radii, const FQuat4f& Rotation)
	{
		static const FV Axes[6] = { FV(1, 0, 0), FV(-1, 0, 0), FV(0, 1, 0), FV(0, -1, 0), FV(0, 0, 1), FV(0, 0, -1) };
		static const int32 Faces[8][3] = { {0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4}, {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5} };
		const int32 First = M.P.Num();
		for (const FV& A : Axes) { M.Add(Center + Rotation.RotateVector(A * Radii)); }
		for (const auto& T : Faces)
		{
			const FV C = (M.P[First + T[0]] + M.P[First + T[1]] + M.P[First + T[2]]) / 3.f;
			M.Tri(First + T[0], First + T[1], First + T[2], C - Center);
		}
	}

	/** A thin straight bristle (awns of grain): one triangle, single sided. */
	static void Bristle(FPlant& M, const FV& Base, const FV& Tip, float Width)
	{
		const FV D = (Tip - Base).GetSafeNormal();
		FV Side = FV::CrossProduct(D, Up);
		Side = (Side.IsNearlyZero() ? FV(1.f, 0.f, 0.f) : Side.GetSafeNormal()) * (Width * 0.5f);
		const int32 A = M.Add(Base - Side), B = M.Add(Base + Side), C = M.Add(Tip);
		M.Tri(A, B, C, FV::CrossProduct(Side, D));
	}

	/** A broad leaf along a curved midrib (single sided, for the two sided grass material): it rises with Lift, droops towards
	 *  the tip, Fold raises its edges into a shallow V, Ruffle waves them, Heart widens the base into two lobes. */
	static void BroadLeaf(FPlant& M, const FV& Base, const FV& Dir, float Length, float Width, float Lift, float Droop, float Fold = 0.25f,
		float Ruffle = 0.f, float Heart = 0.f, int32 Segs = 6)
	{
		const FV Flat2 = Flat(Dir);
		const FV D = Flat2.IsNearlyZero() ? FV(1.f, 0.f, 0.f) : Flat2.GetSafeNormal();
		const FV Side(-D.Y, D.X, 0.f);
		int32 PrevL = INDEX_NONE, PrevC = INDEX_NONE, PrevR = INDEX_NONE;
		for (int32 K = 0; K <= Segs; ++K)
		{
			const float T = float(K) / Segs;
			const FV C = Base + D * (Length * T) + FV(0.f, 0.f, Length * (Lift * T - Droop * T * T));
			const float W = Width * 0.5f * (FMath::Sin(PI * FMath::Pow(T, 0.75f)) + Heart * (1.f - T) * (1.f - T));
			const float Wave = Ruffle * FMath::Sin(T * 13.f) * W;
			const FV Edge(0.f, 0.f, Fold * W);
			const int32 Lv = M.Add(C - Side * W + Edge + FV(0.f, 0.f, Wave));
			const int32 Cv = M.Add(C);
			const int32 Rv = M.Add(C + Side * W + Edge - FV(0.f, 0.f, Wave));
			if (PrevC != INDEX_NONE)
			{
				M.Quad(PrevL, PrevC, Cv, Lv, Up);
				M.Quad(PrevC, PrevR, Rv, Cv, Up);
			}
			PrevL = Lv; PrevC = Cv; PrevR = Rv;
		}
	}

	/** The point at T (0..1, by segment count) along a polyline. */
	static FV AlongPolyline(const TArray<FV>& Points, float T)
	{
		const float X = FMath::Clamp(T, 0.f, 1.f) * (Points.Num() - 1);
		const int32 I = FMath::Min(FMath::FloorToInt(X), Points.Num() - 2);
		return FMath::Lerp(Points[I], Points[I + 1], X - I);
	}

	/** One tier of a conifer: branch tips hang out of a soft cone, notches between them, hollow underneath. */
	static void ConiferTier(FPlant& M, float Z, float Radius, float Height, int32 Points, float Droop, float Twist, FRandomStream& R)
	{
		const int32 N = Points * 2;
		TArray<int32> Rim, Mid, Inner;
		for (int32 I = 0; I < N; ++I)
		{
			const float A = Twist + PI * I / Points + R.FRandRange(-0.07f, 0.07f);
			float Rad, Dz, Rm;
			if (I % 2 == 0) { Rad = Radius * R.FRandRange(0.9f, 1.1f); Dz = -Droop * R.FRandRange(0.75f, 1.3f); Rm = Radius * 0.5f; }
			else { Rad = Radius * R.FRandRange(0.62f, 0.72f); Dz = Droop * 0.25f; Rm = Radius * 0.4f; }
			const FV D = Dir2(A);
			Rim.Add(M.Add(D * Rad + FV(0.f, 0.f, Z + Dz)));
			Mid.Add(M.Add(D * Rm + FV(0.f, 0.f, Z + Height * 0.38f)));
			Inner.Add(M.Add(D * (Radius * 0.3f) + FV(0.f, 0.f, Z + Height * 0.06f)));
		}
		const int32 Top = M.Add(FV(0.f, 0.f, Z + Height));
		const int32 Under = M.Add(FV(0.f, 0.f, Z + Height * 0.16f));
		for (int32 I = 0; I < N; ++I)
		{
			const int32 J = (I + 1) % N;
			const FV Out = Flat(M.P[Rim[I]] + M.P[Rim[J]]).GetSafeNormal();
			M.Quad(Rim[I], Rim[J], Mid[J], Mid[I], Out + FV(0.f, 0.f, 0.6f));
			M.Tri(Mid[I], Mid[J], Top, Out + FV(0.f, 0.f, 0.6f));
			M.Quad(Rim[J], Rim[I], Inner[I], Inner[J], Out * 0.3f - Up);
			M.Tri(Inner[J], Inner[I], Under, Out * 0.3f - Up);
		}
	}

	// ------------------------------------------------------------------------------------------- soft blobs

	struct FBlob
	{
		FBlob() = default;
		FBlob(const FV& InC, double InR, double InSz = 1.0) : C(InC), R(float(InR)), Sz(float(InSz)) {}

		FV C = FV::ZeroVector;
		float R = 1.f;
		float Sz = 1.f;	// vertical scale (flattened clumps below 1)
	};

	/** Smooth union of spheres turned into a mesh (marching cubes), simplified to about TargetTris: leaf crowns, bushes, clouds. */
	static void AddBlob(FPlant& M, const TArray<FBlob>& Spheres, float Voxel, int32 TargetTris, float Blend = 3.f)
	{
		auto Field = [&Spheres, Blend](const FVector3d& X) -> double
		{
			double D = 1e9;
			for (const FBlob& S : Spheres)
			{
				const FVector3d Q(X.X - S.C.X, X.Y - S.C.Y, (X.Z - S.C.Z) / S.Sz);
				const double Di = Q.Length() - S.R;
				const double H = FMath::Max(Blend - FMath::Abs(D - Di), 0.0) / Blend;
				D = FMath::Min(D, Di) - H * H * Blend * 0.25;
			}
			return D;
		};
		FAxisAlignedBox3d Bounds = FAxisAlignedBox3d::Empty();
		for (const FBlob& S : Spheres)
		{
			const FVector3d Extent(S.R, S.R, S.R * S.Sz);
			Bounds.Contain(FVector3d(S.C) - Extent);
			Bounds.Contain(FVector3d(S.C) + Extent);
		}
		Bounds.Expand(Voxel * 2.0);

		FMarchingCubes Cubes;
		Cubes.Implicit = Field;
		Cubes.Bounds = Bounds;
		Cubes.CubeSize = Voxel;
		Cubes.IsoValue = 0.0;
		Cubes.bParallelCompute = false;	// same mesh on every run
		Cubes.Generate();
		FDynamicMesh3 Mesh(&Cubes);
		FQEMSimplification Simplifier(&Mesh);
		Simplifier.SimplifyToTriangleCount(Budget(TargetTris));
		Mesh.CompactInPlace();

		const int32 First = M.P.Num();
		for (int32 V = 0; V < Mesh.VertexCount(); ++V) { M.Add(FV(Mesh.GetVertex(V))); }
		for (int32 T = 0; T < Mesh.TriangleCount(); ++T)
		{
			const FIndex3i Tri = Mesh.GetTriangle(T);
			const FV C = (M.P[First + Tri.A] + M.P[First + Tri.B] + M.P[First + Tri.C]) / 3.f;
			// The field grows outwards: its gradient tells the outside.
			const double E = 0.5;
			const FV Gradient(float(Field(FVector3d(C) + FVector3d(E, 0, 0)) - Field(FVector3d(C) - FVector3d(E, 0, 0))),
				float(Field(FVector3d(C) + FVector3d(0, E, 0)) - Field(FVector3d(C) - FVector3d(0, E, 0))),
				float(Field(FVector3d(C) + FVector3d(0, 0, E)) - Field(FVector3d(C) - FVector3d(0, 0, E))));
			M.Tri(First + Tri.A, First + Tri.B, First + Tri.C, Gradient);
		}
	}

	/** Spheres around a crown core: the cauliflower look of a broadleaf crown. */
	static void Lumps(FRandomStream& R, TArray<FBlob>& Out, const FV& C, float Radius, int32 Count, float Ez = 1.f, float SizeMin = 0.38f, float SizeMax = 0.6f, float Spread = 0.9f)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			const float A = I * 2.39996f + R.FRandRange(-0.3f, 0.3f);
			const float H = R.FRandRange(-0.55f, 0.9f);
			const float Q = FMath::Sqrt(FMath::Max(0.f, 1.f - H * H));
			Out.Add({ C + FV(FMath::Cos(A) * Q * Radius * Spread, FMath::Sin(A) * Q * Radius * Spread, H * Radius * 0.8f * Ez),
				R.FRandRange(SizeMin, SizeMax) * Radius, R.FRandRange(0.9f, 1.15f) });
		}
	}

	// ------------------------------------------------------------------------------------------- rocks

	/** A lumpy boulder with flat fractures (vertices beyond a cut plane are pressed onto it), simplified so the facets read. */
	static void AddBoulder(FPlant& M, const FV& Center, const FV& Radii, int32 Cuts, int32 Seed, int32 TargetTris)
	{
		FRandomStream R(Seed);
		TArray<FV> U;
		TArray<FIntVector> T;
		UnitIcosphere(3, U, T);
		TArray<FV> V;
		for (const FV& N : U)
		{
			const float Lump = 1.f + 0.12f * FMath::Sin(N.X * 4.3f + N.Y * 2.1f + Seed) * FMath::Cos(N.Z * 3.7f - N.X * 1.3f) + R.FRandRange(-0.03f, 0.03f);
			V.Add(Center + N * Radii * Lump);
		}
		for (int32 C = 0; C < Cuts; ++C)
		{
			const FV N = FV(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f), R.FRandRange(-0.2f, 1.f)).GetSafeNormal();
			const FV Co = Center + N * Radii * R.FRandRange(0.72f, 0.86f);
			for (FV& X : V)
			{
				const float D = (X - Co) | N;
				if (D > 0.f) { X -= N * D; }
			}
		}
		for (FV& X : V) { X.Z = FMath::Max(X.Z, 0.f); }	// flat bottom

		FDynamicMesh3 Mesh;
		for (const FV& X : V) { Mesh.AppendVertex(FVector3d(X)); }
		for (const FIntVector& Tri : T) { Mesh.AppendTriangle(Tri.X, Tri.Y, Tri.Z); }
		FQEMSimplification Simplifier(&Mesh);
		Simplifier.SimplifyToTriangleCount(Budget(TargetTris));
		Mesh.CompactInPlace();
		const int32 First = M.P.Num();
		for (int32 I = 0; I < Mesh.VertexCount(); ++I) { M.Add(FV(Mesh.GetVertex(I))); }
		for (int32 I = 0; I < Mesh.TriangleCount(); ++I)
		{
			const FIndex3i Tri = Mesh.GetTriangle(I);
			M.Tri(First + Tri.A, First + Tri.B, First + Tri.C, (M.P[First + Tri.A] + M.P[First + Tri.B] + M.P[First + Tri.C]) / 3.f - Center);
		}
	}

	// ------------------------------------------------------------------------------------------- finishing

	struct FFinish
	{
		/** Normalises the model to this height (0 keeps its size). */
		float Height = 0.f;
		/** Corners whose face turns more than this from the smooth normal keep the face normal (crisp edges). */
		float SharpAngle = 60.f;
		float AoDistance = 50.f;
		float AoStrength = 1.f;
		float AoFloor = 0.25f;
		/** Extra light on faces turned upwards. */
		float TopLight = 0.18f;
		/** Occlusion from the position instead of ray casting (blades: dark root, light tip). */
		TFunction<float(const FV&)> Ao;
	};

	/** Rough ambient occlusion per vertex by ray casting against the model itself and a ground plane at z = 0. */
	static TArray<float> BakeOcclusion(const FPlant& M, const TArray<FV>& Normals, const FFinish& S)
	{
		FDynamicMesh3 Soup;
		for (const FIntVector& T : M.Tris)
		{
			const int32 A = Soup.AppendVertex(FVector3d(M.P[T.X]));
			const int32 B = Soup.AppendVertex(FVector3d(M.P[T.Y]));
			const int32 C = Soup.AppendVertex(FVector3d(M.P[T.Z]));
			Soup.AppendTriangle(A, B, C);
		}
		FDynamicMeshAABBTree3 Tree(&Soup);
		constexpr int32 Rays = 24;
		FRandomStream Rng(7);
		TArray<FV> Dirs;
		for (int32 I = 0; I < Rays; ++I)
		{
			// Cosine-weighted hemisphere around +Z, turned towards each vertex normal.
			const float U = (I + 0.5f) / Rays, Phi = Tau * Rng.FRand(), R = FMath::Sqrt(U);
			Dirs.Add(FV(R * FMath::Cos(Phi), R * FMath::Sin(Phi), FMath::Sqrt(FMath::Max(0.f, 1.f - U))));
		}
		TArray<float> Ao;
		Ao.SetNumZeroed(M.P.Num());
		ParallelFor(M.P.Num(), [&](int32 V)
		{
			const FV N = Normals[V].IsNearlyZero() ? Up : Normals[V];
			const FQuat4f Rot = FQuat4f::FindBetweenNormals(Up, N);
			const FV Origin = M.P[V] + N * 0.6f;
			IMeshSpatial::FQueryOptions Options;
			Options.MaxDistance = S.AoDistance;
			int32 Hits = 0;
			for (const FV& D : Dirs)
			{
				const FV W = Rot.RotateVector(D);
				double HitT = 0.0;
				int32 Tid = INDEX_NONE;
				if (Tree.FindNearestHitTriangle(FRay3d(FVector3d(Origin), FVector3d(W)), HitT, Tid, Options) || (W.Z < 0.f && Origin.Z + W.Z * S.AoDistance < 0.f))
				{
					++Hits;
				}
			}
			Ao[V] = FMath::Max(S.AoFloor, 1.f - S.AoStrength * Hits / Rays);
		});
		return Ao;
	}

	/** Units of the model covered once by the painted texture. */
	static constexpr float PaintTile = 40.f;

	/** Place on the painted texture: seen along the main axis of the face, so that dabs keep their size and the grain of the bark stands upright. */
	static FVector2f PaintUV(const FV& X, const FV& Face)
	{
		const FV A(FMath::Abs(Face.X), FMath::Abs(Face.Y), FMath::Abs(Face.Z));
		if (A.Z > FMath::Max(A.X, A.Y)) { return FVector2f(X.X, X.Y) / PaintTile; }
		return FVector2f(A.X > A.Y ? X.Y : X.X, -X.Z) / PaintTile;
	}

	/** One corner of a finished triangle. */
	struct FCorner
	{
		FV P = FV::ZeroVector;
		FV N = FV::ZeroVector;
		FLinearColor Color = FLinearColor::White;
		FVector2f UV = FVector2f::ZeroVector;
	};

	static void AddCorners(FEvoMeshData& Out, const FCorner& A, const FCorner& B, const FCorner& C, const FV& Outward)
	{
		// Unreal front faces: the cross product points away from the viewer (see FEvoMeshData::AddTriangle).
		const bool bSwap = (FV::CrossProduct(B.P - A.P, C.P - A.P) | Outward) > 0.f;
		for (const FCorner* Corner : { &A, bSwap ? &C : &B, bSwap ? &B : &C })
		{
			Out.Positions.Add(Corner->P);
			Out.Normals.Add(Corner->N);
			Out.UVs.Add(Corner->UV);
			Out.Colors.Add(Corner->Color);
		}
	}

	/**
	 * Solid folded leaves over the leafy triangles of a finished crown, shingled outwards and down: no transparency, one piece of geometry each. They
	 * are laid from sparse to dense, always at the same places for a given model, so a level with fewer leaves keeps the first ones.
	 * Vertex colour as elsewhere, but B (unused where R is 1) holds the tone of the leaf; texture coordinates: across and along the leaf.
	 */
	static void AddLeaves(const FPlant& M, const TArray<FV>& Normals, const TArray<float>& Ao, TFunctionRef<float(float)> Rise, FEvoMeshData& Out)
	{
		TArray<int32> Tris;
		TArray<float> Sum;
		float Area = 0.f;
		FV Middle = FV::ZeroVector;
		for (int32 T = 0; T < M.Tris.Num(); ++T)
		{
			const FIntVector& Tri = M.Tris[T];
			if (M.Part[Tri.X] != Leaf || M.Part[Tri.Y] != Leaf || M.Part[Tri.Z] != Leaf) { continue; }
			const float A = FV::CrossProduct(M.P[Tri.Y] - M.P[Tri.X], M.P[Tri.Z] - M.P[Tri.X]).Size() * 0.5f;
			Area += A;
			Middle += (M.P[Tri.X] + M.P[Tri.Y] + M.P[Tri.Z]) * (A / 3.f);
			Tris.Add(T);
			Sum.Add(Area);
		}
		if (Tris.IsEmpty() || Area <= 0.f) { return; }
		Middle /= Area;

		struct FSpot { FV P, N; float Ao, Wind; };
		FRandomStream R(977);
		auto Draw = [&](FSpot& Spot)
		{
			const float Target = R.FRand() * Area;
			const FIntVector& Tri = M.Tris[Tris[FMath::Min(Algo::LowerBound(Sum, Target), Tris.Num() - 1)]];
			float U = R.FRand(), V = R.FRand();
			if (U + V > 1.f) { U = 1.f - U; V = 1.f - V; }
			const float W = 1.f - U - V;
			Spot.P = M.P[Tri.X] * W + M.P[Tri.Y] * U + M.P[Tri.Z] * V;
			Spot.N = (Normals[Tri.X] * W + Normals[Tri.Y] * U + Normals[Tri.Z] * V).GetSafeNormal();
			Spot.Ao = Ao[Tri.X] * W + Ao[Tri.Y] * U + Ao[Tri.Z] * V;
			Spot.Wind = M.Wind[Tri.X] * W + M.Wind[Tri.Y] * U + M.Wind[Tri.Z] * V;
			// Nothing on the underside of the crown, nor deep between two clumps: no one sees them.
			return Spot.N.Z > -0.88f && Spot.Ao > 0.24f;
		};
		// The first leaves far apart, then between them, then between those.
		TArray<FSpot> Spots;
		const float Even = FMath::Sqrt(Area / Dress.Leaves);
		for (float Gap = Even * 2.2f; Spots.Num() < Dress.Leaves && Gap > Even * 0.2f; Gap *= 0.82f)
		{
			for (int32 Try = 0; Try < Dress.Leaves * 2 && Spots.Num() < Dress.Leaves; ++Try)
			{
				FSpot Spot;
				if (!Draw(Spot)) { continue; }
				const bool bFree = !Spots.ContainsByPredicate([&](const FSpot& Other) { return FV::DistSquared(Other.P, Spot.P) < Gap * Gap; });
				if (bFree) { Spots.Add(Spot); }
			}
		}

		Spots.SetNum(FMath::CeilToInt(Spots.Num() * Dress.Kept));
		for (int32 Index = 0; Index < Spots.Num(); ++Index)
		{
			const FSpot& Spot = Spots[Index];
			// Its own draws, whatever the number of leaves kept.
			FRandomStream L(Index * 7919 + 13);
			auto Jitter = [&L](float Amount) { return FV(L.FRandRange(-1.f, 1.f), L.FRandRange(-1.f, 1.f), L.FRandRange(-1.f, 1.f)) * Amount; };
			const float Size = Dress.LeafSize * L.FRandRange(0.75f, 1.25f), Width = Size * Dress.LeafWidth, Tone = L.FRandRange(0.02f, 1.f);
			const FV Axis = (Spot.N * 0.44f - Up * 0.42f + Jitter(0.42f)).GetSafeNormal();
			FV Face = Spot.N + Jitter(0.28f);
			Face = (Face - Axis * (Face | Axis)).GetSafeNormal();
			const FV Side = FV::CrossProduct(Axis, Face);
			const FV Base = Spot.P - Axis * (Size * 0.35f) + Spot.N * (Size * 0.06f);
			const FV Lift = Face * (0.2f * Width);
			// Most of the light comes from the shape of the crown, a little from the leaf itself.
			const FV Round = (Spot.N * 0.7f + (Spot.P - Middle).GetSafeNormal() * 0.45f).GetSafeNormal();
			auto Corner = [&](float Along, float Across, float Raise, float Drop)
			{
				FCorner C;
				C.P = Base + Axis * (Size * Along) + Side * (Width * Across) + Lift * Raise - Face * (Size * 0.18f * Drop);
				C.N = ((Face + Side * FMath::Sign(Across) * 0.45f).GetSafeNormal() * 0.35f + Round * 0.65f).GetSafeNormal();
				C.Color = FLinearColor(1.f, FMath::Min(1.f, Spot.Ao * Rise(C.P.Z) * (0.7f + 0.3f * Along)), Tone, FMath::Clamp(Spot.Wind, 0.f, 1.f));
				C.UV = FVector2f(0.5f + Across, Along);
				return C;
			};
			const FCorner Foot = Corner(0.f, 0.f, 0.f, 0.f), Tip = Corner(1.f, 0.f, 0.f, 1.f), Rib = Corner(0.58f, 0.f, 0.f, 0.12f);
			if (Dress.bRounded)
			{
				const FCorner Low1 = Corner(0.28f, 0.4f, 0.8f, 0.f), Low2 = Corner(0.28f, -0.4f, 0.8f, 0.f);
				const FCorner High1 = Corner(0.72f, 0.46f, 1.f, 0.35f), High2 = Corner(0.72f, -0.46f, 1.f, 0.35f);
				AddCorners(Out, Foot, Low1, Rib, Face);
				AddCorners(Out, Foot, Rib, Low2, Face);
				AddCorners(Out, Low1, High1, Rib, Face);
				AddCorners(Out, Rib, High2, Low2, Face);
				AddCorners(Out, High1, Tip, Rib, Face);
				AddCorners(Out, Rib, Tip, High2, Face);
			}
			else
			{
				const FCorner Wing1 = Corner(0.5f, 0.5f, 1.f, 0.1f), Wing2 = Corner(0.5f, -0.5f, 1.f, 0.1f);
				AddCorners(Out, Foot, Wing1, Tip, Face);
				AddCorners(Out, Foot, Tip, Wing2, Face);
			}
		}
	}

	/** Adds the leafy triangles of a plant to a lighter one, or all the others, simplified to that many and sunk. Each vertex takes the part, the wind and the light of the nearest one it comes from. */
	static void Lighten(const FPlant& M, const TArray<float>& Ao, bool bLeafy, int32 Triangles, float Sink, FPlant& Out, TArray<float>& OutAo)
	{
		FDynamicMesh3 Mesh;
		TMap<int32, int32> Taken;
		TArray<int32> From;
		auto Take = [&](int32 V)
		{
			if (const int32* Known = Taken.Find(V)) { return *Known; }
			From.Add(V);
			return Taken.Add(V, Mesh.AppendVertex(FVector3d(M.P[V])));
		};
		for (const FIntVector& Tri : M.Tris)
		{
			if ((M.Part[Tri.X] == Leaf) == bLeafy) { Mesh.AppendTriangle(Take(Tri.X), Take(Tri.Y), Take(Tri.Z)); }
		}
		if (Mesh.TriangleCount() > Triangles)
		{
			FQEMSimplification Simplifier(&Mesh);
			Simplifier.SimplifyToTriangleCount(Triangles);
		}
		Mesh.CompactInPlace();
		FPlant Light;
		for (int32 V = 0; V < Mesh.VertexCount(); ++V) { Light.P.Add(FV(Mesh.GetVertex(V))); }
		for (int32 T = 0; T < Mesh.TriangleCount(); ++T) { Light.Tris.Add(FIntVector(Mesh.GetTriangle(T).A, Mesh.GetTriangle(T).B, Mesh.GetTriangle(T).C)); }
		TArray<FV> Normals;
		ComputeNormals(Light, Normals);
		const int32 First = Out.P.Num();
		for (int32 V = 0; V < Light.P.Num(); ++V)
		{
			const FV& X = Light.P[V];
			const int32 Near = *Algo::MinElementBy(From, [&](int32 Old) { return FV::DistSquared(M.P[Old], X); });
			Out.P.Add(X - Normals[V] * Sink);
			Out.Part.Add(M.Part[Near]);
			Out.Wind.Add(M.Wind[Near]);
			OutAo.Add(Ao[Near]);
		}
		for (const FIntVector& Tri : Light.Tris) { Out.Tris.Add(FIntVector(First + Tri.X, First + Tri.Y, First + Tri.Z)); }
	}

	static FEvoMeshData Finish(FPlant& M, const FFinish& S)
	{
		M.Part.SetNumZeroed(M.P.Num());
		M.Wind.SetNumZeroed(M.P.Num());
		if (S.Height > 0.f)
		{
			float Top = 1e-3f;
			for (const FV& X : M.P) { Top = FMath::Max(Top, X.Z); }
			for (FV& X : M.P) { X *= S.Height / Top; }
		}
		TArray<FV> VertexNormals, FaceNormals;
		ComputeNormals(M, VertexNormals, &FaceNormals);
		TArray<float> Ao;
		if (S.Ao)
		{
			for (const FV& X : M.P) { Ao.Add(S.Ao(X)); }
		}
		else
		{
			Ao = BakeOcclusion(M, VertexNormals, S);
		}
		// The leaves are laid on the crown as it is built. What shows under them, or from far away, is lighter.
		const FPlant Built = M;
		const TArray<FV> BuiltNormals = VertexNormals;
		const TArray<float> BuiltAo = Ao;
		if (Dress.Volume > 0 || Dress.Share < 1.f)
		{
			const int32 Leafy = Algo::CountIf(M.Tris, [&M](const FIntVector& Tri) { return M.Part[Tri.X] == Leaf; }), Woody = M.Tris.Num() - Leafy;
			FPlant Light;
			TArray<float> LightAo;
			Lighten(Built, BuiltAo, true, Dress.Volume > 0 ? Dress.Volume : FMath::CeilToInt(Dress.Share * Leafy), Dress.Sink, Light, LightAo);
			Lighten(Built, BuiltAo, false, FMath::CeilToInt(Dress.Share * Woody), 0.f, Light, LightAo);
			M = MoveTemp(Light);
			Ao = MoveTemp(LightAo);
			ComputeNormals(M, VertexNormals, &FaceNormals);
		}
		const float SharpCos = FMath::Cos(FMath::DegreesToRadians(S.SharpAngle));
		auto CornerColor = [&](int32 V)
		{
			const uint8 P = FMath::Min<uint8>(M.Part[V], 5);
			const float G = Ao[V] * ((1.f - S.TopLight) + S.TopLight * FMath::Max(0.f, VertexNormals[V].Z));
			return FLinearColor(PartR[P], FMath::Min(1.f, G), PartB[P], M.Wind[V]);
		};
		// From the foot of the crown to its top (painted models only).
		float Low = 1e9f, High = -1e9f;
		for (int32 V = 0; Dress.bPaint && V < M.P.Num(); ++V)
		{
			if (M.Part[V] == Leaf) { Low = FMath::Min(Low, M.P[V].Z); High = FMath::Max(High, M.P[V].Z); }
		}
		auto Rise = [Low, High](float Z) { return 0.62f + 0.38f * FMath::Clamp((Z - Low) / FMath::Max(High - Low, 1.f), 0.f, 1.f); };
		FEvoMeshData Out;
		for (int32 T = 0; T < M.Tris.Num(); ++T)
		{
			const FIntVector& Tri = M.Tris[T];
			const FV& F = FaceNormals[T];
			if (F.IsNearlyZero())
			{
				continue;
			}
			auto CornerNormal = [&](int32 V) { return (VertexNormals[V] | F) < SharpCos ? F : VertexNormals[V]; };
			const int32 First = Out.Positions.Num();
			Out.AddTriangle(M.P[Tri.X], M.P[Tri.Y], M.P[Tri.Z], F, CornerColor(Tri.X), true, CornerNormal(Tri.X), CornerNormal(Tri.Y), CornerNormal(Tri.Z));
			// AddTriangle may swap the last two corners for the Unreal winding: colours follow their corner.
			const bool bSwapped = Out.Positions[First + 1] != M.P[Tri.Y];
			Out.Colors[First + 1] = CornerColor(bSwapped ? Tri.Z : Tri.Y);
			Out.Colors[First + 2] = CornerColor(bSwapped ? Tri.Y : Tri.Z);
			for (int32 K = First; Dress.bPaint && K < First + 3; ++K)
			{
				Out.UVs[K] = PaintUV(Out.Positions[K], F);
				if (Out.Colors[K].R < 0.5f) { continue; }
				// The top of a crown is open to the sky; under its leaves the crown lies in their shade, so that the gaps look deep.
				Out.Colors[K].G *= Rise(Out.Positions[K].Z) * (Dress.Leaves > 0 ? 0.55f : 1.f);
			}
		}
		if (Dress.Leaves > 0) { AddLeaves(Built, BuiltNormals, BuiltAo, Rise, Out); }
		return Out;
	}

	static auto CrownWind(float Top) { return [Top](const FV& X) { return 0.55f + 0.45f * FMath::Clamp(X.Z / Top, 0.f, 1.f); }; }
	static auto HeightWind(float H) { return [H](const FV& X) { return FMath::Pow(FMath::Max(0.f, X.Z) / H, 1.3f); }; }
	static auto HeightAo(float Low, float H) { return [Low, H](const FV& X) { return Low + (1.f - Low) * FMath::Clamp(X.Z / H, 0.f, 1.f); }; }

	// ------------------------------------------------------------------------------------------- trees
	//
	// Style: simple shapes that read from orbit (a cone stack, a ball of leaves), detailed enough up close: hanging branch
	// tips, lumps, forked trunks, bark marks. Trees stay under ~900 triangles; their LODs are added with the asset (FEvoMeshData::WriteAsset).

	/** Spruce (wide, 5-7 tiers) or fir (slender, 8-10 tiers) with hanging branch tips; the seed changes tiers, width, lean. */
	static FEvoMeshData Conifer(int32 Seed, bool bSlender)
	{
		FRandomStream R(Seed);
		FPlant M;
		const float Top = 100.f;
		const int32 N = bSlender ? R.RandRange(8, 10) : R.RandRange(5, 7);
		const float BaseR = bSlender ? R.FRandRange(20.f, 25.f) : R.FRandRange(28.f, 37.f);
		const float TrunkTop = bSlender ? R.FRandRange(14.f, 22.f) : R.FRandRange(13.f, 24.f);
		const int32 Points = bSlender ? 7 : 8;
		const float Droop = bSlender ? 3.5f : 4.6f;
		const float TrunkR = BaseR * 0.14f;
		int32 S = M.Begin();
		Tube(M, { FV(0, 0, -6), FV(0, 0, TrunkTop * 0.5f), FV(0.4f, 0.3f, TrunkTop) }, { TrunkR * 1.3f, TrunkR, TrunkR * 0.7f }, 7);
		M.End(S, Bark);
		const float Z0 = TrunkTop * 0.55f;
		const float Dz = (Top - Z0) / (N + 1.2f);
		const FV Lean = FV(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * R.FRandRange(0.f, 5.f);
		const float Shape = R.FRandRange(0.85f, 1.15f);
		float Twist = R.FRandRange(0.f, Tau);
		for (int32 K = 0; K < N; ++K)
		{
			const float T = float(K) / FMath::Max(1, N - 1);
			const float Z = Z0 + Dz * K;
			const float Rad = BaseR * FMath::Pow(1.f - 0.8f * T, Shape) * R.FRandRange(0.93f, 1.07f);
			const float H = K < N - 1 ? Dz * R.FRandRange(2.f, 2.35f) : Top - Z;
			S = M.Begin();
			ConiferTier(M, Z, Rad, H, K < N - 2 ? Points : FMath::Max(5, Points - 2), Droop * FMath::Sqrt(Rad / BaseR), Twist, R);
			for (int32 I = S; I < M.P.Num(); ++I) { M.P[I] += Lean * FMath::Pow(FMath::Max(0.f, M.P[I].Z) / Top, 1.5f); }
			M.End(S, Leaf, CrownWind(Top));
			Twist += 0.9f + R.FRandRange(-0.2f, 0.2f);
		}
		FFinish F;
		F.Height = R.FRandRange(94.f, 100.f);
		F.SharpAngle = 55.f;
		F.AoDistance = 45.f;
		F.AoStrength = 1.15f;
		return Finish(M, F);
	}

	/** Round broadleaf: one or two leafy lobes with lumps all around, on a forked trunk. */
	static FEvoMeshData RoundTree(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		const float Cz = R.FRandRange(58.f, 66.f), Rr = R.FRandRange(21.f, 27.f), Ez = R.FRandRange(0.85f, 1.25f);
		TArray<TPair<FV, float>> Centers;
		if (R.FRand() < 0.45f)
		{
			Centers.Add({ FV(-Rr * 0.42f, R.FRandRange(-3.f, 3.f), Cz - 4.f), Rr * 0.8f });
			Centers.Add({ FV(Rr * 0.45f, R.FRandRange(-3.f, 3.f), Cz + 3.f), Rr * 0.82f });
		}
		else
		{
			Centers.Add({ FV(0.f, 0.f, Cz), Rr });
		}
		TArray<FBlob> Spheres;
		for (const TPair<FV, float>& C : Centers)
		{
			Spheres.Add({ C.Key, C.Value, Ez });
			Lumps(R, Spheres, C.Key, C.Value, R.RandRange(9, 14), Ez);
		}
		int32 S = M.Begin();
		AddBlob(M, Spheres, 2.3f, R.RandRange(240, 300));
		M.End(S, Leaf, CrownWind(100.f));
		S = M.Begin();
		const FV Lean(R.FRandRange(-3.f, 3.f), R.FRandRange(-3.f, 3.f), 0.f);
		const FV Fork(Lean.X, Lean.Y, Cz - Rr * Ez * 0.6f);
		Tube(M, { FV(0, 0, -6), FV(Lean.X * 0.3f, Lean.Y * 0.3f, Fork.Z * 0.45f), Fork }, { 6.8f, 5.f, 4.f }, 7);
		for (const TPair<FV, float>& C : Centers)
		{
			const FV Target(C.Key.X * 0.8f, C.Key.Y * 0.8f, C.Key.Z - C.Value * 0.25f);
			Tube(M, { Fork, FMath::Lerp(Fork, Target, 0.5f) + FV(0, 0, 2), Target }, { 3.8f, 2.9f, 2.f }, 6, false);
		}
		const int32 Branches = R.RandRange(2, 3);
		for (int32 K = 0; K < Branches; ++K)
		{
			const float A = R.FRandRange(0.f, Tau);
			const float Z = Fork.Z * R.FRandRange(0.7f, 0.95f);
			Branch(M, FV(Lean.X * Z / Fork.Z, Lean.Y * Z / Fork.Z, Z), FV(FMath::Cos(A), FMath::Sin(A), 0.35f), Rr * R.FRandRange(0.6f, 0.85f), 2.4f);
		}
		M.End(S, Bark);
		FFinish F;
		F.Height = R.FRandRange(92.f, 100.f);
		F.AoDistance = 55.f;
		return Finish(M, F);
	}

	/** Wide crowned trees: oak (clumps on spreading limbs) or acacia (flat umbrella on a forked bare trunk). */
	static FEvoMeshData BroadTree(int32 Seed, bool bAcacia)
	{
		FRandomStream R(Seed);
		FPlant M;
		TArray<FBlob> Spheres;
		int32 S = M.Begin();
		if (bAcacia)
		{
			const FV Fork(R.FRandRange(-2.f, 2.f), R.FRandRange(-2.f, 2.f), R.FRandRange(28.f, 38.f));
			Tube(M, { FV(0, 0, -6), FV(Fork.X * 0.4f, Fork.Y * 0.4f, Fork.Z * 0.5f), Fork }, { 6.f, 4.6f, 3.8f }, 7);
			const int32 Limbs = R.RandRange(3, 4);
			const float CrownZ = R.FRandRange(60.f, 66.f);
			for (int32 K = 0; K < Limbs; ++K)
			{
				const float A = Tau * K / Limbs + R.FRandRange(-0.3f, 0.3f);
				const FV End = Dir2(A) * R.FRandRange(18.f, 28.f) + FV(0.f, 0.f, CrownZ - R.FRandRange(2.f, 6.f));
				Tube(M, { Fork, FMath::Lerp(Fork, End, 0.55f) + FV(0, 0, -3), End }, { 3.2f, 2.3f, 1.5f }, 6, false);
			}
			const int32 Clumps = R.RandRange(7, 9);
			for (int32 K = 0; K < Clumps; ++K)
			{
				const float A = R.FRandRange(0.f, Tau), D = R.FRandRange(0.f, 26.f);
				Spheres.Add({ Dir2(A) * D + FV(0.f, 0.f, CrownZ + R.FRandRange(-1.f, 3.f)), R.FRandRange(13.f, 18.f), 0.42f });
			}
		}
		else
		{
			Tube(M, { FV(0, 0, -6), FV(0, 0, 16), FV(1, 0, 34), FV(1, 0.5f, 46) }, { 7.f, 5.2f, 4.2f, 3.2f }, 7);
			Spheres.Add({ FV(0, 0, 66), R.FRandRange(17.f, 21.f) });
			const int32 Clumps = R.RandRange(4, 6);
			for (int32 K = 0; K < Clumps; ++K)
			{
				const float A = Tau * K / Clumps + R.FRandRange(-0.3f, 0.3f);
				const FV C = Dir2(A) * R.FRandRange(17.f, 25.f) + FV(0.f, 0.f, R.FRandRange(56.f, 64.f));
				const float Rad = R.FRandRange(13.f, 18.f);
				Spheres.Add({ C, Rad });
				Lumps(R, Spheres, C, Rad, 3, 1.f, 0.45f, 0.62f, 0.75f);
				Tube(M, { FV(1.f, 0.f, 30.f + K * 3.f), FV(C.X * 0.55f, C.Y * 0.55f, C.Z - 12.f), FV(C.X * 0.8f, C.Y * 0.8f, C.Z - 4.f) }, { 3.f, 2.2f, 1.5f }, 6, false);
			}
		}
		M.End(S, Bark);
		S = M.Begin();
		AddBlob(M, Spheres, 2.4f, R.RandRange(250, 300));
		M.End(S, Leaf, CrownWind(100.f));
		FFinish F;
		F.Height = R.FRandRange(88.f, 96.f);
		F.AoDistance = 55.f;
		return Finish(M, F);
	}

	/** Birch: one to three slender pale trunks with dark marks, small airy leaf clumps up high. */
	static FEvoMeshData Birch(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		const int32 Stems = R.RandRange(1, 3);
		TArray<FBlob> Spheres;
		for (int32 K = 0; K < Stems; ++K)
		{
			const float A = Tau * K / Stems + R.FRandRange(-0.4f, 0.4f);
			const float Tilt = Stems == 1 ? 0.f : R.FRandRange(0.08f, 0.2f);
			const float H = R.FRandRange(78.f, 92.f) * (K == 0 ? 1.f : R.FRandRange(0.8f, 0.95f));
			const FV D = FV(FMath::Cos(A) * Tilt, FMath::Sin(A) * Tilt, 1.f).GetSafeNormal();
			const FV Base = Stems > 1 ? Dir2(A) * 2.5f + FV(0, 0, -6) : FV(0, 0, -6);
			TArray<FV> Points;
			for (const float T : { 0.f, 0.2f, 0.4f, 0.6f, 0.8f, 1.f })
			{
				Points.Add(Base + D * (H * T) + (T > 0.f ? FV(R.FRandRange(-1.2f, 1.2f), R.FRandRange(-1.2f, 1.2f), 0.f) : FV::ZeroVector));
			}
			const int32 S = M.Begin();
			const TArray<int32> Rings = Tube(M, Points, { 3.6f, 3.1f, 2.6f, 2.1f, 1.6f, 1.f }, 6);
			M.End(S, Pale);
			// Dark bands: some rings take the bark colour (gradients between rings).
			for (int32 Ring = 1; Ring + 1 < Rings.Num(); ++Ring)
			{
				if (R.FRand() < 0.55f)
				{
					for (int32 I = 0; I < 6; ++I) { M.SetPart(Rings[Ring] + I, Mark); }
				}
			}
			const int32 Clumps = R.RandRange(4, 6);
			for (int32 J = 0; J < Clumps; ++J)
			{
				const FV C = Base + D * (H * R.FRandRange(0.5f, 1.f));
				const FV Side = FV(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * R.FRandRange(3.f, 9.f);
				Spheres.Add({ C + Side, R.FRandRange(8.f, 12.5f), R.FRandRange(1.15f, 1.5f) });
			}
			Spheres.Add({ Points.Last() + FV(0, 0, 3), R.FRandRange(7.f, 10.f), 1.4f });
		}
		const int32 S = M.Begin();
		AddBlob(M, Spheres, 2.f, R.RandRange(230, 290));
		M.End(S, Leaf, CrownWind(100.f));
		FFinish F;
		F.Height = R.FRandRange(94.f, 100.f);
		F.AoDistance = 40.f;
		F.AoStrength = 0.9f;
		return Finish(M, F);
	}

	/** Coconut palm: a bent ringed trunk (or two), arching fronds with serrated leaflets, coconuts. */
	static FEvoMeshData Palm(int32 Seed, bool bDouble)
	{
		FRandomStream R(Seed);
		FPlant M;
		const int32 Trunks = bDouble ? 2 : 1;
		float Yaw = R.FRandRange(0.f, Tau);
		for (int32 Tk = 0; Tk < Trunks; ++Tk)
		{
			const float Height = R.FRandRange(74.f, 88.f) * (Tk == 0 ? 1.f : 0.78f);
			const float Bend = R.FRandRange(12.f, 28.f) * (Tk == 0 ? 1.f : 0.8f);
			if (Tk > 0) { Yaw += PI * 0.9f; }
			const FV Dir = Dir2(Yaw);
			constexpr int32 Rings = 9;
			TArray<FV> Path;
			TArray<float> Radii;
			for (int32 K = 0; K <= Rings; ++K)
			{
				const float T = float(K) / Rings;
				Path.Add(Dir * (Bend * T * T) + FV(0.f, 0.f, -4.f + Height * T));
				Radii.Add(5.f * (1.f - 0.35f * T) * (Tk == 0 ? 1.f : 0.85f));
			}
			int32 S = M.Begin();
			for (int32 K = 0; K < Rings; ++K)
			{
				// Stacked rings: each segment flares at its base.
				Tube(M, { Path[K], FMath::Lerp(Path[K], Path[K + 1], 0.25f), Path[K + 1] }, { Radii[K] * 1.12f, Radii[K], Radii[K + 1] * 0.98f }, 7, K == 0, false);
			}
			const FV Crown = Path.Last();
			for (int32 K = 0; K < (Tk == 0 ? 4 : 3); ++K)
			{
				Sphere(M, Crown + Dir2(K * Tau / 4.f + 0.4f) * 4.f - FV(0, 0, 3), FV(3.3f), 1);
			}
			M.End(S, Bark);
			S = M.Begin();
			const int32 FirstTri = M.Tris.Num();
			const int32 Count = R.RandRange(7, 10);
			for (int32 Fr = 0; Fr < Count; ++Fr)
			{
				const FV D = Dir2(Fr * Tau / Count + R.FRandRange(-0.15f, 0.15f));
				const FV Side(-D.Y, D.X, 0.f);
				const float Length = R.FRandRange(38.f, 50.f), Lift = R.FRandRange(0.2f, 0.55f);
				constexpr int32 Segs = 7;
				int32 L[Segs + 1], Mi[Segs + 1], Ri[Segs + 1];
				for (int32 K = 0; K <= Segs; ++K)
				{
					const float T = float(K) / Segs;
					const FV Pos = Crown + D * (Length * T) + FV(0.f, 0.f, Length * (Lift * T - (Lift + 0.55f) * T * T));
					const float W = 9.f * FMath::Sin(PI * FMath::Min(1.f, T * 1.15f)) * ((K % 2) ? 1.15f : 0.8f) + 0.6f;
					Mi[K] = M.Add(Pos + FV(0.f, 0.f, 1.6f * (1.f - T)));
					L[K] = M.Add(Pos + Side * W - FV(0.f, 0.f, W * 0.35f));
					Ri[K] = M.Add(Pos - Side * W - FV(0.f, 0.f, W * 0.35f));
				}
				for (int32 K = 0; K < Segs; ++K)
				{
					M.Quad(L[K], L[K + 1], Mi[K + 1], Mi[K], Up);
					M.Quad(Mi[K], Mi[K + 1], Ri[K + 1], Ri[K], Up);
				}
			}
			// Fronds are thin: a back side on copies of their vertices (the vegetation material is one sided).
			const int32 FrontEnd = M.P.Num(), LastTri = M.Tris.Num(), Offset = FrontEnd - S;
			M.P.Reserve(FrontEnd + Offset);
			for (int32 I = S; I < FrontEnd; ++I) { const FV Copy = M.P[I]; M.Add(Copy); }
			for (int32 T = FirstTri; T < LastTri; ++T)
			{
				const FIntVector Tri = M.Tris[T];
				M.Tris.Add(FIntVector(Tri.X + Offset, Tri.Z + Offset, Tri.Y + Offset));
			}
			M.End(S, Leaf, [Crown](const FV& X) { return (X - Crown).Size() / 40.f; });
		}
		FFinish F;
		F.Height = R.FRandRange(92.f, 100.f);
		F.AoDistance = 40.f;
		F.AoStrength = 0.8f;
		F.AoFloor = 0.35f;
		F.TopLight = 0.1f;
		return Finish(M, F);
	}

	/** A dead snag: grey trunk and bare forking limbs (tundra, mountains, deserts). */
	static FEvoMeshData DeadTree(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		const FV Lean(R.FRandRange(-6.f, 6.f), R.FRandRange(-6.f, 6.f), 0.f);
		const float H = R.FRandRange(70.f, 85.f);
		const FV T0(0, 0, -6), T1 = Lean * 0.3f + FV(0, 0, H * 0.45f), T2 = Lean + FV(0, 0, H);
		const int32 S = M.Begin();
		Tube(M, { T0, T1, T2 }, { 5.8f, 4.2f, 1.6f }, 7);
		const int32 Limbs = R.RandRange(4, 6);
		for (int32 K = 0; K < Limbs; ++K)
		{
			const float T = R.FRandRange(0.35f, 0.9f);
			const FV Start = T < 0.5f ? FMath::Lerp(T0, T1, FMath::Min(1.f, T * 2.f)) : FMath::Lerp(T1, T2, (T - 0.5f) * 2.f);
			const float A = R.FRandRange(0.f, Tau);
			const FV Tip = Branch(M, Start, FV(FMath::Cos(A), FMath::Sin(A), R.FRandRange(0.5f, 1.3f)), R.FRandRange(20.f, 36.f) * (1.2f - T * 0.5f), 3.2f * (1.1f - T * 0.5f), 0.15f);
			// A twig off the limb.
			const float B = A + (R.FRand() < 0.5f ? -1.f : 1.f) * R.FRandRange(0.5f, 1.1f);
			Branch(M, FMath::Lerp(Start, Tip, 0.6f), FV(FMath::Cos(B), FMath::Sin(B), R.FRandRange(0.6f, 1.4f)), R.FRandRange(10.f, 18.f), 1.6f, 0.1f, 4);
		}
		M.End(S, Dead);
		FFinish F;
		F.Height = R.FRandRange(88.f, 98.f);
		F.SharpAngle = 50.f;
		F.AoDistance = 40.f;
		F.AoStrength = 0.8f;
		F.AoFloor = 0.4f;
		return Finish(M, F);
	}

	// ------------------------------------------------------------------------------------------- understory

	enum class EBush : uint8 { Round, Wide, Tall, Flowering };

	/** Bushes: round, wide and low, tall, or flowering (pale blossoms on the leaves). */
	static FEvoMeshData Bush(int32 Seed, EBush Kind)
	{
		FRandomStream R(Seed);
		FPlant M;
		TArray<FBlob> Spheres;
		if (Kind == EBush::Wide)
		{
			const int32 Count = R.RandRange(9, 12);
			for (int32 I = 0; I < Count; ++I)
			{
				Spheres.Add({ Dir2(R.FRandRange(0.f, Tau)) * R.FRandRange(0.f, 30.f) + FV(0.f, 0.f, R.FRandRange(8.f, 16.f)), R.FRandRange(10.f, 15.f), 0.75f });
			}
		}
		else if (Kind == EBush::Tall)
		{
			Spheres.Add({ FV(0, 0, 34), 18.f, 1.5f });
			for (int32 I = 0; I < 8; ++I) { Spheres.Add({ Dir2(I * 2.39996f) * 13.f + FV(0.f, 0.f, R.FRandRange(14.f, 52.f)), R.FRandRange(9.f, 13.f) }); }
		}
		else
		{
			Spheres.Add({ FV(0, 0, 20), 20.f });
			const int32 Count = R.RandRange(8, 11);
			for (int32 I = 0; I < Count; ++I) { Spheres.Add({ Dir2(I * 2.39996f + R.FRandRange(-0.2f, 0.2f)) * 18.f + FV(0.f, 0.f, R.FRandRange(10.f, 26.f)), R.FRandRange(9.f, 14.f) }); }
		}
		int32 S = M.Begin();
		AddBlob(M, Spheres, 2.3f, R.RandRange(150, 190));
		for (int32 I = S; I < M.P.Num(); ++I) { if (M.P[I].Z < 0.f) { M.P[I].Z *= 0.3f; } }
		M.End(S, Leaf, CrownWind(60.f));
		const int32 LeafEnd = M.P.Num();
		S = M.Begin();
		const int32 Stems = R.RandRange(2, 4);
		for (int32 K = 0; K < Stems; ++K)
		{
			const float A = R.FRandRange(0.f, Tau);
			Branch(M, FV(0, 0, -4), FV(FMath::Cos(A) * 0.6f, FMath::Sin(A) * 0.6f, 1.f), R.FRandRange(12.f, 20.f), 1.8f, 0.25f, 4);
		}
		M.End(S, Bark);
		if (Kind == EBush::Flowering)
		{
			TArray<FV> Normals;
			ComputeNormals(M, Normals);
			TArray<FV> Candidates;
			for (int32 I = 0; I < LeafEnd; ++I)
			{
				if (Normals[I].Z > 0.2f && M.P[I].Z > 10.f) { Candidates.Add(M.P[I] + Normals[I] * (Dress.bPaint ? 3.f : 0.8f)); }
			}
			// Among leaves: larger flowers, above them, and simpler.
			const float Size = Dress.bPaint ? 1.7f : 1.f;
			S = M.Begin();
			for (int32 K = 0; K < 18 && Candidates.Num() > 0; ++K)
			{
				const int32 Pick = R.RandRange(0, Candidates.Num() - 1);
				Sphere(M, Candidates[Pick], FV(R.FRandRange(1.2f, 1.8f) * Size), Dress.bPaint ? 0 : 1);
				Candidates.RemoveAtSwap(Pick);
			}
			M.End(S, Pale, 0.7f);
		}
		FFinish F;
		F.SharpAngle = 70.f;
		F.AoDistance = 40.f;
		F.AoStrength = 1.1f;
		return Finish(M, F);
	}

	/** Fern: arching fronds of paired leaflets from a crown (two sided grass material). */
	static FEvoMeshData Fern(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		const int32 Count = R.RandRange(6, 9);
		for (int32 Fr = 0; Fr < Count; ++Fr)
		{
			const FV D = Dir2(Fr * Tau / Count + R.FRandRange(-0.2f, 0.2f));
			const FV Side(-D.Y, D.X, 0.f);
			const float Length = R.FRandRange(70.f, 95.f), Lift = R.FRandRange(0.9f, 1.4f), Width = R.FRandRange(13.f, 18.f);
			constexpr int32 Segs = 9;
			TArray<FV> Points;
			for (int32 K = 0; K <= Segs; ++K)
			{
				const float T = float(K) / Segs;
				Points.Add(D * (Length * 0.75f * T) + FV(0.f, 0.f, Length * (Lift * T - 1.05f * Lift * T * T) * 0.8f));
			}
			const int32 S = M.Begin();
			for (int32 K = 0; K < Segs; ++K)
			{
				const FV P0 = Points[K], P1 = Points[K + 1];
				const float T = (K + 0.5f) / Segs;
				const float W = Width * FMath::Sin(PI * FMath::Min(1.f, 0.12f + T * 0.95f)) * (1.f - 0.25f * T);
				const FV Fwd = (P1 - P0).GetSafeNormal();
				for (const float Sign : { -1.f, 1.f })
				{
					const FV TipP = FMath::Lerp(P0, P1, 0.8f) + Side * (Sign * W) + Fwd * (W * 0.35f) - FV(0.f, 0.f, W * 0.25f);
					const int32 V0 = M.Add(P0), V1 = M.Add(P1), Vt = M.Add(TipP), Vb = M.Add(FMath::Lerp(P0, TipP, 0.5f) - Fwd * (W * 0.12f));
					M.Quad(V0, Vb, Vt, V1, Up);
				}
			}
			M.End(S, Leaf, [Length](const FV& X) { return FV(X.X, X.Y, 0.f).Size() / (Length * 0.75f); });
		}
		FFinish F;
		F.SharpAngle = 80.f;
		F.TopLight = 0.f;
		F.Ao = [](const FV& X) { return 0.35f + 0.65f * FMath::Min(1.f, X.Z / 45.f + 0.2f); };
		return Finish(M, F);
	}

	/** Dry scrub: twiggy bare branches with small leaf clusters (plains, deserts, tundra). */
	static FEvoMeshData Shrub(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		TArray<FBlob> Spheres;
		int32 S = M.Begin();
		const int32 Count = R.RandRange(6, 9);
		for (int32 K = 0; K < Count; ++K)
		{
			const float A = R.FRandRange(0.f, Tau);
			const FV Start(R.FRandRange(-2.f, 2.f), R.FRandRange(-2.f, 2.f), -4.f);
			const FV Tip = Branch(M, Start, FV(FMath::Cos(A) * R.FRandRange(0.5f, 1.1f), FMath::Sin(A) * R.FRandRange(0.5f, 1.1f), 1.f), R.FRandRange(40.f, 70.f), 1.9f, 0.1f, 4);
			Spheres.Add({ Tip, R.FRandRange(5.5f, 8.5f), 0.8f });
			if (R.FRand() < 0.7f)
			{
				Spheres.Add({ FMath::Lerp(Start, Tip, 0.6f) + FV(R.FRandRange(-6.f, 6.f), R.FRandRange(-6.f, 6.f), 2.f), R.FRandRange(4.f, 6.5f), 0.8f });
			}
		}
		M.End(S, Bark);
		S = M.Begin();
		AddBlob(M, Spheres, 1.6f, R.RandRange(160, 200), 2.f);
		M.End(S, Leaf, CrownWind(70.f));
		FFinish F;
		F.SharpAngle = 65.f;
		F.AoDistance = 30.f;
		F.AoStrength = 0.8f;
		F.AoFloor = 0.4f;
		return Finish(M, F);
	}

	enum class ECactus : uint8 { Saguaro, Barrel, Pear };

	/** Cacti: saguaro (ribbed column with arms), barrel (squat ribbed ball crowned with flowers), prickly pear (paddles). */
	static FEvoMeshData Cactus(int32 Seed, ECactus Kind)
	{
		FRandomStream R(Seed);
		FPlant M;
		if (Kind == ECactus::Saguaro)
		{
			const int32 S = M.Begin();
			const float H = R.FRandRange(88.f, 100.f), Rad = R.FRandRange(10.f, 12.5f);
			const TArray<int32> Rings = Tube(M, { FV(0, 0, -6), FV(0, 0, H * 0.3f), FV(0, 0, H * 0.6f), FV(0, 0, H * 0.88f) }, { Rad * 1.05f, Rad, Rad * 0.97f, Rad * 0.9f }, 20, true, false, 0.14f);
			Dome(M, Rings.Last(), 20, FV(0, 0, H));
			const int32 Arms = R.RandRange(1, 3);
			for (int32 K = 0; K < Arms; ++K)
			{
				const FV D = Dir2(R.FRandRange(0.f, Tau));
				const float Z0 = R.FRandRange(H * 0.3f, H * 0.55f), Out = R.FRandRange(16.f, 22.f), Rise = R.FRandRange(18.f, 30.f), Ra = Rad * R.FRandRange(0.55f, 0.7f);
				const TArray<int32> Arm = Tube(M, { D * (Rad * 0.5f) + FV(0, 0, Z0), D * (Out * 0.75f) + FV(0, 0, Z0 + 2.f), D * Out + FV(0, 0, Z0 + 9.f), D * Out + FV(0, 0, Z0 + Rise) },
					{ Ra, Ra, Ra * 0.97f, Ra * 0.92f }, 16, false, false, 0.14f);
				Dome(M, Arm.Last(), 16, D * Out + FV(0.f, 0.f, Z0 + Rise + Ra * 0.7f));
			}
			M.End(S, Leaf);
		}
		else if (Kind == ECactus::Barrel)
		{
			int32 S = M.Begin();
			const float Rad = R.FRandRange(26.f, 32.f), H = R.FRandRange(40.f, 52.f);
			TArray<FV> Points;
			TArray<float> Radii;
			for (int32 K = 0; K < 7; ++K)
			{
				const float T = K / 6.f;
				Points.Add(FV(0.f, 0.f, -4.f + H * T));
				Radii.Add(Rad * (0.72f + 0.32f * FMath::Sin(PI * FMath::Min(1.f, 0.25f + T * 0.8f))));
			}
			const TArray<int32> Rings = Tube(M, Points, Radii, 28, true, false, 0.12f);
			Dome(M, Rings.Last(), 28, FV(0, 0, H + 2.f));
			M.End(S, Leaf);
			S = M.Begin();
			const int32 Flowers = R.RandRange(4, 6);
			for (int32 K = 0; K < Flowers; ++K)
			{
				Petals(M, Dir2(Tau * K / 5.f + R.FRandRange(-0.2f, 0.2f)) * (Radii.Last() * 0.45f) + FV(0.f, 0.f, H - 1.f), 4.5f, 6, 3.5f, 0.7f, R.FRand());
			}
			M.End(S, Pale);
		}
		else
		{
			int32 S = M.Begin();
			auto Pad = [&M](const FV& C, float A, float Tilt, float Size)
			{
				const FQuat4f Rot = FQuat4f(Up, A) * FQuat4f(FV(1, 0, 0), Tilt);
				Sphere(M, C, FV(Size, Size * 0.3f, Size * 1.25f), 2, Rot);
				return C + Rot.RotateVector(FV(0.f, 0.f, Size * 1.1f));
			};
			TArray<FV> Tops = { Pad(FV(0, 0, 14), R.FRandRange(0.f, Tau), 0.f, 15.f) };
			for (int32 Gen = 0; Gen < 2; ++Gen)
			{
				TArray<FV> Next;
				for (const FV& T : Tops)
				{
					const int32 Children = R.RandRange(1, 2);
					for (int32 K = 0; K < Children; ++K)
					{
						const float A = R.FRandRange(0.f, Tau), Tilt = R.FRandRange(-0.6f, 0.6f), Size = R.FRandRange(10.f, 13.f) * (1.f - 0.15f * Gen);
						const FQuat4f Rot = FQuat4f(Up, A) * FQuat4f(FV(1, 0, 0), Tilt);
						Next.Add(Pad(T + Rot.RotateVector(FV(0.f, 0.f, Size * 0.9f)), A, Tilt, Size));
					}
				}
				Tops = MoveTemp(Next);
			}
			M.End(S, Leaf);
			S = M.Begin();
			for (int32 K = 0; K < FMath::Min(5, Tops.Num()); ++K) { Sphere(M, Tops[K], FV(2.6f), 1); }
			M.End(S, Mark);
		}
		FFinish F;
		F.SharpAngle = 40.f;
		F.AoDistance = 35.f;
		F.AoFloor = 0.35f;
		F.TopLight = 0.15f;
		return Finish(M, F);
	}

	// ------------------------------------------------------------------------------------------- ground plants

	/** A tuft of arching blades: mid-distance grass of the cells and dense ground cover near the camera. */
	static FEvoMeshData GrassTuft(int32 Seed, int32 Blades, float Radius, FVector2f Heights, FVector2f Widths, int32 Heads = 0)
	{
		FRandomStream R(Seed);
		FPlant M;
		int32 S = M.Begin();
		for (int32 I = 0; I < Blades; ++I)
		{
			const float A = R.FRandRange(0.f, Tau);
			const FV Base = Dir2(A) * (FMath::Pow(R.FRand(), 0.6f) * Radius) + FV(0, 0, -3);
			Blade(M, Base, A + R.FRandRange(-0.7f, 0.7f), R.FRandRange(Heights.X, Heights.Y), R.FRandRange(Widths.X, Widths.Y), R.FRandRange(0.15f, 0.6f));
		}
		M.End(S, Leaf, HeightWind(Heights.Y));
		if (Heads > 0)
		{
			S = M.Begin();
			for (int32 I = 0; I < Heads; ++I)
			{
				const float A = R.FRandRange(0.f, Tau);
				const FV Base = Dir2(A) * (Radius * 0.3f) + FV(0, 0, -3);
				const float H = Heights.Y * R.FRandRange(1.05f, 1.2f);
				Blade(M, Base, A, H, 2.f, 0.1f, 2);
				Sphere(M, Base + Dir2(A) * (H * 0.1f) + FV(0, 0, H * 0.94f), FV(2.6f, 2.6f, 9.f), 1);
			}
			M.End(S, Pale, HeightWind(Heights.Y));
		}
		FFinish F;
		F.SharpAngle = 89.f;
		F.TopLight = 0.f;
		F.Ao = HeightAo(0.3f, Heights.Y * 0.8f);
		return Finish(M, F);
	}

	enum class EFlower : uint8 { Daisy, Cup, Spike };

	/** Flowers (petals take the flower colour of the slot): daisies, cups, spikes, with green stems and leaves. */
	static FEvoMeshData Flowers(int32 Seed, EFlower Kind)
	{
		FRandomStream R(Seed);
		FPlant M;
		int32 S = M.Begin();
		const int32 Leaves = R.RandRange(4, 6);
		for (int32 I = 0; I < Leaves; ++I)
		{
			const float A = R.FRandRange(0.f, Tau);
			Blade(M, Dir2(A) * 3.f + FV(0, 0, -2), A, R.FRandRange(25.f, 45.f), R.FRandRange(6.f, 9.f), R.FRandRange(0.4f, 0.8f));
		}
		M.End(S, Stem, HeightWind(60.f));
		TArray<FV> Heads;
		S = M.Begin();
		const int32 Count = Kind == EFlower::Spike ? R.RandRange(2, 4) : R.RandRange(3, 5);
		for (int32 I = 0; I < Count; ++I)
		{
			const float A = R.FRandRange(0.f, Tau), Rad = R.FRandRange(2.f, 12.f), H = R.FRandRange(60.f, 100.f);
			const FV Top = Dir2(A) * (Rad * 1.6f) + FV(0, 0, H);
			Tube(M, { Dir2(A) * (Rad * 0.3f) + FV(0, 0, -3), Dir2(A) * Rad + FV(0, 0, H * 0.55f), Top }, { 1.5f, 1.3f, 1.f }, 4, false);
			Heads.Add(Top);
		}
		M.End(S, Stem, HeightWind(100.f));
		S = M.Begin();
		for (const FV& Top : Heads)
		{
			if (Kind == EFlower::Daisy) { Petals(M, Top, R.FRandRange(8.f, 11.f), R.RandRange(8, 11), 4.2f, 0.15f, R.FRand()); }
			else if (Kind == EFlower::Cup) { Petals(M, Top - FV(0, 0, 2), R.FRandRange(7.f, 9.f), 6, 7.5f, 1.1f, R.FRand()); }
			else
			{
				for (int32 K = 0; K < 7; ++K) { Sphere(M, Top + FV(0.f, 0.f, 14.f - K * 4.2f), FV(3.6f - K * 0.25f), 1); }
			}
		}
		M.End(S, Leaf, HeightWind(100.f));
		if (Kind == EFlower::Daisy)
		{
			S = M.Begin();
			for (const FV& Top : Heads) { Sphere(M, Top + FV(0, 0, 1.2f), FV(2.6f, 2.6f, 1.6f), 1); }
			M.End(S, Bark, HeightWind(100.f));
		}
		FFinish F;
		F.SharpAngle = 80.f;
		F.TopLight = 0.f;
		F.Ao = HeightAo(0.4f, 70.f);
		return Finish(M, F);
	}

	/** Mushrooms: a cluster of small caps, or a big toadstool with a small one (caps take the type colour). */
	static FEvoMeshData Mushrooms(int32 Seed, bool bCluster)
	{
		FRandomStream R(Seed);
		FPlant M;
		TArray<FVector4f> Shrooms;	// x, y, height, cap radius
		if (bCluster)
		{
			const int32 Count = R.RandRange(3, 5);
			for (int32 I = 0; I < Count; ++I) { Shrooms.Add(FVector4f(R.FRandRange(-14.f, 14.f), R.FRandRange(-14.f, 14.f), R.FRandRange(28.f, 60.f), R.FRandRange(11.f, 18.f))); }
		}
		else
		{
			Shrooms.Add(FVector4f(0.f, 0.f, R.FRandRange(62.f, 72.f), R.FRandRange(30.f, 36.f)));
			Shrooms.Add(FVector4f(R.FRandRange(28.f, 36.f), R.FRandRange(8.f, 16.f), R.FRandRange(30.f, 38.f), R.FRandRange(16.f, 20.f)));
		}
		TArray<TPair<FV, float>> Caps;
		int32 S = M.Begin();
		for (const FVector4f& Sh : Shrooms)
		{
			const FV Lean(R.FRandRange(-4.f, 4.f), R.FRandRange(-4.f, 4.f), 0.f);
			const FV Top = FV(Sh.X, Sh.Y, Sh.Z) + Lean;
			Tube(M, { FV(Sh.X, Sh.Y, -4.f), FV(Sh.X, Sh.Y, Sh.Z * 0.5f) + Lean * 0.4f, Top }, { Sh.W * 0.32f, Sh.W * 0.26f, Sh.W * 0.22f }, 7, true, false);
			Caps.Add({ Top, Sh.W });
		}
		M.End(S, Pale);
		S = M.Begin();
		for (const TPair<FV, float>& Cap : Caps)
		{
			const int32 First = M.P.Num();
			const FV C = Cap.Key + FV(0.f, 0.f, Cap.Value * 0.12f);
			Sphere(M, C, FV(Cap.Value, Cap.Value, Cap.Value * 0.55f), 2);
			// A flatter underside.
			for (int32 I = First; I < M.P.Num(); ++I)
			{
				if (M.P[I].Z < Cap.Key.Z) { M.P[I].Z = Cap.Key.Z - (Cap.Key.Z - M.P[I].Z) * 0.25f; }
			}
		}
		M.End(S, Leaf);
		FFinish F;
		F.SharpAngle = 50.f;
		F.AoDistance = 30.f;
		F.AoStrength = 0.9f;
		F.AoFloor = 0.35f;
		return Finish(M, F);
	}

	/** Reeds of the shores: tall blades and stalks topped with brown cattails. */
	static FEvoMeshData Reeds(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		int32 S = M.Begin();
		for (int32 I = 0; I < 14; ++I)
		{
			const float A = R.FRandRange(0.f, Tau);
			Blade(M, Dir2(A) * R.FRandRange(0.f, 12.f) + FV(0, 0, -3), A + R.FRandRange(-0.5f, 0.5f), R.FRandRange(55.f, 95.f), R.FRandRange(4.f, 6.f), R.FRandRange(0.1f, 0.35f));
		}
		M.End(S, Leaf, HeightWind(95.f));
		TArray<FV> Tops;
		S = M.Begin();
		for (int32 I = 0; I < 3; ++I)
		{
			const float A = R.FRandRange(0.f, Tau);
			const FV Base = Dir2(A) * 5.f + FV(0, 0, -3);
			const FV Top = Base + Dir2(A) * 3.f + FV(0.f, 0.f, R.FRandRange(88.f, 104.f));
			Tube(M, { Base, FMath::Lerp(Base, Top, 0.5f), Top }, { 1.3f, 1.1f, 0.8f }, 4, false);
			Tops.Add(Top);
		}
		M.End(S, Stem, HeightWind(100.f));
		S = M.Begin();
		for (const FV& Top : Tops) { Tube(M, { Top - FV(0, 0, 22), Top - FV(0, 0, 11), Top - FV(0, 0, 4) }, { 3.6f, 4.f, 3.4f }, 6); }
		M.End(S, Bark, 0.9f);
		FFinish F;
		F.SharpAngle = 80.f;
		F.TopLight = 0.f;
		F.Ao = HeightAo(0.4f, 80.f);
		return Finish(M, F);
	}

	/** Forest floor wood: a fallen log with moss on top, or a stump with roots (moss takes the leaf colour). */
	static FEvoMeshData Deadwood(int32 Seed, bool bStump)
	{
		FRandomStream R(Seed);
		FPlant M;
		const int32 S = M.Begin();
		float CutZ = -1.f;
		if (!bStump)
		{
			const float Rad = R.FRandRange(10.f, 13.f), Length = R.FRandRange(95.f, 120.f);
			TArray<FV> Points;
			for (const float T : { 0.f, 0.33f, 0.66f, 1.f })
			{
				Points.Add(FV(-Length * 0.5f + Length * T, (T > 0.f && T < 1.f) ? R.FRandRange(-2.f, 2.f) : 0.f, Rad * 0.85f));
			}
			const TArray<int32> Rings = Tube(M, Points, { Rad * 1.05f, Rad, Rad * 0.95f, Rad * 0.9f }, 9, false, false);
			Dome(M, Rings[0], 9, Points[0] - FV(R.FRandRange(2.f, 6.f), 0.f, 0.f));
			Dome(M, Rings.Last(), 9, Points.Last() + FV(R.FRandRange(2.f, 6.f), 0.f, 0.f));
			Branch(M, Points[1] + FV(0.f, 0.f, Rad * 0.6f), FV(R.FRandRange(-0.4f, 0.4f), R.FRand() < 0.5f ? -1.f : 1.f, 0.6f), R.FRandRange(14.f, 22.f), 2.6f, 0.1f);
		}
		else
		{
			const float Rad = R.FRandRange(13.f, 16.f), H = R.FRandRange(26.f, 36.f);
			const TArray<int32> Rings = Tube(M, { FV(0, 0, -4), FV(0, 0, H * 0.5f), FV(0, 0, H) }, { Rad * 1.25f, Rad, Rad * 0.95f }, 10, true, false);
			CutZ = H - 1.5f;
			Dome(M, Rings.Last(), 10, FV(0, 0, CutZ));
			for (int32 K = 0; K < 5; ++K)
			{
				const FV D = Dir2(Tau * K / 5.f + R.FRandRange(-0.3f, 0.3f));
				Tube(M, { D * (Rad * 0.6f) + FV(0, 0, 8), D * (Rad * 1.3f) + FV(0, 0, 1), D * (Rad * 2.f) + FV(0, 0, -3) }, { 4.f, 2.8f, 1.4f }, 5, false);
			}
		}
		M.End(S, Bark);
		// Moss on the upward faces, the pale cut wood of the stump.
		TArray<FV> Normals;
		ComputeNormals(M, Normals);
		for (int32 I = S; I < M.P.Num(); ++I)
		{
			if (bStump && FMath::IsNearlyEqual(M.P[I].Z, CutZ, 0.01f)) { M.SetPart(I, Pale); }
			else if (Normals[I].Z > 0.55f && R.FRand() < 0.85f) { M.SetPart(I, Leaf); }
		}
		FFinish F;
		F.SharpAngle = 55.f;
		F.AoDistance = 30.f;
		F.AoStrength = 0.9f;
		F.AoFloor = 0.35f;
		return Finish(M, F);
	}

	// ------------------------------------------------------------------------------------------- minerals

	enum class ERock : uint8 { Boulder, Slab, Cluster, Spire };

	/** Rocks with flat fractures: boulder, slab, cluster of stones, spire (the instance colour comes from the biome ground). */
	static FEvoMeshData Rock(int32 Seed, ERock Kind)
	{
		FPlant M;
		switch (Kind)
		{
		case ERock::Boulder:
			AddBoulder(M, FV(0, 0, 26), FV(58, 46, 40), 7, Seed, 280);
			AddBoulder(M, FV(50, 26, 8), FV(22, 17, 13), 3, Seed + 10, 60);
			break;
		case ERock::Slab:
			AddBoulder(M, FV(0, 0, 8), FV(64, 50, 22), 6, Seed, 260);
			break;
		case ERock::Cluster:
			AddBoulder(M, FV(0, 0, 18), FV(36, 30, 30), 5, Seed, 170);
			AddBoulder(M, FV(40, -12, 12), FV(24, 20, 20), 4, Seed + 1, 110);
			AddBoulder(M, FV(-30, 26, 8), FV(15, 13, 12), 4, Seed + 2, 70);
			break;
		default:
			AddBoulder(M, FV(0, 0, 40), FV(26, 22, 62), 8, Seed, 300);
			break;
		}
		M.End(0, Leaf);
		FFinish F;
		F.SharpAngle = 32.f;
		F.AoDistance = 40.f;
		F.AoStrength = 0.8f;
		F.AoFloor = 0.4f;
		F.TopLight = 0.15f;
		return Finish(M, F);
	}

	/** A scatter of small flat stones (ground tint). */
	static FEvoMeshData Pebbles(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		const int32 Count = R.RandRange(5, 8);
		for (int32 K = 0; K < Count; ++K)
		{
			const float Size = R.FRandRange(6.f, 13.f);
			const int32 First = M.P.Num();
			Sphere(M, Dir2(R.FRandRange(0.f, Tau)) * R.FRandRange(0.f, 34.f) + FV(0.f, 0.f, Size * 0.15f), FV(Size, Size * R.FRandRange(0.6f, 0.9f), Size * R.FRandRange(0.4f, 0.6f)), 1, FQuat4f(Up, R.FRandRange(0.f, Tau)));
			for (int32 I = First; I < M.P.Num(); ++I) { M.P[I] += FV(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f), R.FRandRange(-0.5f, 0.5f)) * (Size * 0.12f); }
		}
		M.End(0, Leaf);
		FFinish F;
		F.SharpAngle = 35.f;
		F.AoDistance = 20.f;
		F.AoStrength = 0.7f;
		F.AoFloor = 0.45f;
		F.TopLight = 0.15f;
		return Finish(M, F);
	}

	// ------------------------------------------------------------------------------------------- ground cover (near the camera)

	/** Clover: trefoil leaves on short stems, flat over the ground. */
	static FEvoMeshData Clover(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		TArray<FV> Leaves;
		int32 S = M.Begin();
		const int32 Count = R.RandRange(7, 10);
		for (int32 K = 0; K < Count; ++K)
		{
			const FV D = Dir2(R.FRandRange(0.f, Tau));
			const float Rad = R.FRandRange(0.f, 30.f);
			const FV Top = D * Rad + FV(0.f, 0.f, R.FRandRange(8.f, 22.f));
			Tube(M, { D * (Rad * 0.6f) + FV(0, 0, -2), Top }, { 0.9f, 0.7f }, 3, false, false);
			Leaves.Add(Top);
		}
		M.End(S, Stem, HeightWind(25.f));
		S = M.Begin();
		for (const FV& Top : Leaves)
		{
			const float Base = R.FRandRange(0.f, Tau);
			for (int32 J = 0; J < 3; ++J)
			{
				const FV D = FV(FMath::Cos(Base + Tau * J / 3.f), FMath::Sin(Base + Tau * J / 3.f), 0.12f).GetSafeNormal();
				Disc(M, Top + D * 5.5f, D, FV(-D.Y, D.X, 0.f).GetSafeNormal(), 5.8f, 4.8f, 7, 0.25f);
			}
		}
		M.End(S, Leaf, HeightWind(25.f));
		FFinish F;
		F.SharpAngle = 89.f;
		F.TopLight = 0.f;
		F.Ao = HeightAo(0.45f, 20.f);
		return Finish(M, F);
	}

	/** Small wild flowers among the grass (petals take the flower colour). */
	static FEvoMeshData TinyFlowers(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		int32 S = M.Begin();
		for (int32 K = 0; K < 5; ++K)
		{
			const float A = R.FRandRange(0.f, Tau);
			Blade(M, Dir2(A) * 4.f + FV(0, 0, -2), A, R.FRandRange(18.f, 32.f), R.FRandRange(4.f, 6.f), R.FRandRange(0.4f, 0.8f));
		}
		TArray<FV> Heads;
		const int32 Count = R.RandRange(3, 4);
		for (int32 K = 0; K < Count; ++K)
		{
			const FV D = Dir2(R.FRandRange(0.f, Tau));
			const float Rad = R.FRandRange(3.f, 18.f);
			const FV Top = D * Rad + FV(0.f, 0.f, R.FRandRange(35.f, 60.f));
			Tube(M, { D * (Rad * 0.3f) + FV(0, 0, -2), Top }, { 0.9f, 0.7f }, 3, false, false);
			Heads.Add(Top);
		}
		M.End(S, Stem, HeightWind(60.f));
		S = M.Begin();
		for (const FV& Top : Heads) { Petals(M, Top, R.FRandRange(5.5f, 7.f), R.RandRange(5, 7), 3.6f, 0.25f, R.FRand()); }
		M.End(S, Leaf, HeightWind(60.f));
		FFinish F;
		F.SharpAngle = 89.f;
		F.TopLight = 0.f;
		F.Ao = HeightAo(0.4f, 45.f);
		return Finish(M, F);
	}

	/** Fallen leaves and a twig on the forest floor (fixed autumn colour). */
	static FEvoMeshData Litter(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		int32 S = M.Begin();
		const int32 Count = R.RandRange(6, 9);
		for (int32 K = 0; K < Count; ++K)
		{
			const FV C = Dir2(R.FRandRange(0.f, Tau)) * R.FRandRange(0.f, 32.f) + FV(0.f, 0.f, 1.5f + K * 0.3f);
			const float Yaw = R.FRandRange(0.f, Tau);
			const FV U = FV(FMath::Cos(Yaw), FMath::Sin(Yaw), R.FRandRange(-0.15f, 0.15f)).GetSafeNormal();
			const FV V = FV(-FMath::Sin(Yaw), FMath::Cos(Yaw), R.FRandRange(-0.15f, 0.15f)).GetSafeNormal();
			Disc(M, C, U, V, R.FRandRange(7.f, 10.f), R.FRandRange(3.5f, 5.f), 8, 0.4f);
		}
		M.End(S, Leaf, 0.15f);
		S = M.Begin();
		const FV D = Dir2(R.FRandRange(0.f, Tau));
		Tube(M, { D * -26.f + FV(0, 0, 2), D * 2.f + FV(0, 0, 3), D * 28.f + FV(0, 4, 2) }, { 1.4f, 1.2f, 0.8f }, 4);
		M.End(S, Bark);
		FFinish F;
		F.SharpAngle = 89.f;
		F.TopLight = 0.2f;
		F.Ao = [](const FV&) { return 0.7f; };
		return Finish(M, F);
	}

	// ------------------------------------------------------------------------------------------- food plants
	//
	// They show a food stock of the simulation: the part that is eaten takes the type colour (R = 1: ripe colour, faded and
	// shrunk as the stock runs out), the rest keeps its own colour. Many instances: each stays under ~700 triangles.

	enum class EFruit : uint8 { Round, Berries, Pod };

	/** Fruit hanging in the crowns: round fruits on short stalks, a bunch of berries, or long pods, under a twig with two leaves. */
	static FEvoMeshData Fruit(int32 Seed, EFruit Kind)
	{
		FRandomStream R(Seed);
		FPlant M;
		const FV Top(0.f, 0.f, 100.f), Knot(R.FRandRange(-4.f, 4.f), R.FRandRange(-4.f, 4.f), 74.f);
		int32 S = M.Begin();
		Tube(M, { Top, FMath::Lerp(Top, Knot, 0.5f) + FV(2.f, 0.f, 0.f), Knot }, { 3.2f, 2.8f, 2.4f }, 5);
		TArray<TPair<FV, FV>> Hangs;	// attachment, end of the stalk
		if (Kind != EFruit::Berries)
		{
			const int32 Count = Kind == EFruit::Pod ? R.RandRange(3, 5) : R.RandRange(3, 4);
			for (int32 I = 0; I < Count; ++I)
			{
				const float A = I * Tau / Count + R.FRandRange(-0.3f, 0.3f);
				const FV Attach = Knot + Dir2(A) * R.FRandRange(1.f, 3.f) - FV(0.f, 0.f, R.FRandRange(0.f, 5.f));
				const FV End = Attach + Dir2(A) * R.FRandRange(7.f, 13.f) - FV(0.f, 0.f, R.FRandRange(10.f, 22.f));
				Tube(M, { Attach, FMath::Lerp(Attach, End, 0.5f) + FV(0.f, 0.f, 2.f), End }, { 1.3f, 1.1f, 1.f }, 4, false, false);
				Hangs.Add({ Attach, End });
			}
		}
		else
		{
			Tube(M, { Knot, Knot - FV(0.f, 0.f, 30.f) }, { 1.6f, 1.1f }, 4, false, false);
		}
		M.End(S, Bark);
		S = M.Begin();
		for (int32 L = 0; L < 2; ++L)
		{
			const float A = R.FRandRange(0.f, Tau);
			const FV D = Dir2(A);
			const FQuat4f Q = FQuat4f(FV(-D.Y, D.X, 0.f), -R.FRandRange(0.2f, 0.6f)) * FQuat4f(Up, A);
			Sphere(M, Knot + FV(0.f, 0.f, 10.f) + D * 15.f, FV(15.f, 6.5f, 1.2f), 1, Q);
		}
		M.End(S, Stem, 0.6f);
		S = M.Begin();
		if (Kind == EFruit::Berries)
		{
			// A bunch narrowing into a cone, berries still readable as bumps.
			TArray<FBlob> Berries;
			const int32 Count = R.RandRange(16, 22);
			for (int32 I = 0; I < Count; ++I)
			{
				const float T = float(I) / Count;
				const float Rad = FMath::Lerp(17.f, 3.f, T) * FMath::Sqrt(R.FRand());
				Berries.Add({ Knot + Dir2(I * 2.39996f) * Rad - FV(0.f, 0.f, FMath::Lerp(12.f, 58.f, T)), R.FRandRange(6.5f, 8.5f) });
			}
			AddBlob(M, Berries, 1.3f, 320, 1.2f);
		}
		else
		{
			for (const TPair<FV, FV>& Hang : Hangs)
			{
				const FV D = Flat(Hang.Value - Hang.Key).GetSafeNormal();
				if (Kind == EFruit::Pod)
				{
					// A long pod hanging from its stalk, curving out at the tip.
					const float Len = R.FRandRange(26.f, 38.f), Rad = R.FRandRange(5.f, 7.f);
					const FV P0 = Hang.Value;
					TArray<FV> Points = { P0, P0 + D * 2.f - FV(0.f, 0.f, Len * 0.3f), P0 + D * 4.f - FV(0.f, 0.f, Len * 0.65f), P0 + D * 8.f - FV(0.f, 0.f, Len * 0.95f) };
					const TArray<int32> Rings = Tube(M, Points, { Rad * 0.4f, Rad, Rad * 0.9f, Rad * 0.45f }, 6, true, false);
					Dome(M, Rings.Last(), 6, Points.Last() + (Points.Last() - Points[2]).GetSafeNormal() * Rad * 0.6f);
				}
				else
				{
					const float Rad = R.FRandRange(12.f, 16.f);
					const int32 First = M.P.Num();
					const FV C = Hang.Value - FV(0.f, 0.f, Rad * 0.85f);
					Sphere(M, C, FV(Rad, Rad, Rad * 0.92f), 1);
					// A small hollow where the stalk enters.
					for (int32 I = First; I < M.P.Num(); ++I)
					{
						const FV L = M.P[I] - C;
						if (L.Z > Rad * 0.75f && Flat(L).Size() < Rad * 0.45f) { M.P[I].Z -= Rad * 0.18f; }
					}
				}
			}
		}
		M.End(S, Leaf, 0.5f);
		FFinish F;
		F.SharpAngle = 70.f;
		F.AoDistance = 25.f;
		F.AoStrength = 0.8f;
		F.AoFloor = 0.45f;
		return Finish(M, F);
	}

	/** Browse: young shoots arching from the ground with layered pads of leaves along them (stripped to bare twigs when eaten). */
	static FEvoMeshData Browse(int32 Seed, bool bTall)
	{
		FRandomStream R(Seed);
		FPlant M;
		TArray<FBlob> Pads;
		int32 S = M.Begin();
		const int32 Shoots = R.RandRange(4, 6);
		for (int32 K = 0; K < Shoots; ++K)
		{
			const float A = K * Tau / Shoots + R.FRandRange(-0.35f, 0.35f);
			const FV D = Dir2(A);
			const FV Side(-D.Y, D.X, 0.f);
			const float Height = bTall ? R.FRandRange(82.f, 100.f) : R.FRandRange(52.f, 78.f);
			const float Reach = (bTall ? 0.28f : 0.6f) * Height * R.FRandRange(0.7f, 1.2f);
			TArray<FV> Points;
			TArray<float> Radii;
			for (int32 I = 0; I <= 5; ++I)
			{
				const float T = I / 5.f;
				Points.Add(D * (Reach * T * T) + FV(0.f, 0.f, Height * (T - 0.18f * T * T) - 4.f));
				Radii.Add(FMath::Lerp(2.6f, 0.9f, T));
			}
			Tube(M, Points, Radii, 4, false, true);
			for (int32 Tier = 0; Tier < 3; ++Tier)
			{
				const FV C = AlongPolyline(Points, 0.55f + Tier * 0.2f);
				const float Size = FMath::Lerp(bTall ? 12.f : 15.f, 8.5f, Tier / 2.f) * R.FRandRange(0.85f, 1.15f);
				Pads.Add({ C + D * (Size * 0.3f), Size, 0.45f });
				if (R.FRand() < 0.6f)
				{
					Pads.Add({ C + Side * (Size * (R.FRand() < 0.5f ? -0.75f : 0.75f)), Size * 0.7f, 0.45f });
				}
			}
		}
		M.End(S, Bark);
		S = M.Begin();
		AddBlob(M, Pads, 2.f, 300, 2.f);
		M.End(S, Leaf, CrownWind(100.f));
		FFinish F;
		F.SharpAngle = 70.f;
		F.AoDistance = 35.f;
		F.AoStrength = 0.9f;
		F.AoFloor = 0.35f;
		return Finish(M, F);
	}

	enum class EGrain : uint8 { Wheat, Plume, Panicle };

	/** Ears of grain over a tuft of leaves: wheat ears of four rows of grains with awns, nodding plumes, or hanging spikelets
	 *  (the heads take the type colour: golden when ripe, straw once eaten). */
	static FEvoMeshData GrainEar(int32 Seed, EGrain Kind)
	{
		FRandomStream R(Seed);
		FPlant M;
		int32 S = M.Begin();
		const int32 Leaves = R.RandRange(5, 7);
		for (int32 I = 0; I < Leaves; ++I)
		{
			const float A = R.FRandRange(0.f, Tau);
			Blade(M, Dir2(A) * 3.f + FV(0.f, 0.f, -3.f), A, R.FRandRange(30.f, 55.f), R.FRandRange(4.f, 6.f), R.FRandRange(0.4f, 0.8f));
		}
		M.End(S, Stem, HeightWind(100.f));
		S = M.Begin();
		const int32 Stalks = Kind == EGrain::Wheat ? R.RandRange(3, 5) : Kind == EGrain::Plume ? R.RandRange(3, 4) : R.RandRange(2, 3);
		TArray<TPair<FV, FV>> Heads;	// top of the stalk, its direction
		for (int32 I = 0; I < Stalks; ++I)
		{
			const float A = R.FRandRange(0.f, Tau);
			const float H = Kind == EGrain::Wheat ? R.FRandRange(66.f, 80.f) : R.FRandRange(74.f, 90.f);
			const FV Lean = Dir2(A) * R.FRandRange(4.f, 12.f);
			const FV B = Dir2(A) * R.FRandRange(0.f, 4.f) + FV(0.f, 0.f, -3.f);
			const FV Mid = B + Lean * 0.35f + FV(0.f, 0.f, H * 0.5f);
			const FV Top = B + Lean + FV(0.f, 0.f, H);
			Tube(M, { B, Mid, Top }, { 1.4f, 1.2f, 0.9f }, 4, false, false);
			Heads.Add({ Top, (Top - Mid).GetSafeNormal() });
		}
		M.End(S, Leaf, HeightWind(100.f));
		S = M.Begin();
		for (const TPair<FV, FV>& Head : Heads)
		{
			const FV Top = Head.Key, D = Head.Value;
			const FQuat4f Align = FQuat4f::FindBetweenNormals(Up, D);
			if (Kind == EGrain::Wheat)
			{
				const int32 Levels = R.RandRange(7, 8);
				const float Yaw = R.FRandRange(0.f, Tau);
				for (int32 L = 0; L < Levels; ++L)
				{
					const float T = float(L) / (Levels - 1);
					const float Scale = 1.f - 0.35f * T * T;
					for (int32 Row = 0; Row < 2; ++Row)
					{
						// Alternate rows a quarter turn apart: a four sided ear.
						const FV Out = Dir2(Yaw + Row * PI + (L % 2) * (PI * 0.5f));
						const FQuat4f Q = Align * FQuat4f(FV(-Out.Y, Out.X, 0.f), -0.35f);
						const FV C = Top + Align.RotateVector(Out * 2.4f + FV(0.f, 0.f, L * 3.8f + 1.5f));
						Grain(M, C, FV(2.5f, 2.1f, 3.9f) * Scale, Q);
						if (L >= Levels - 4)
						{
							const FV Base = C + Align.RotateVector(FV(0.f, 0.f, 3.f * Scale));
							Bristle(M, Base, Base + Align.RotateVector((Out * 0.3f + Up).GetSafeNormal()) * R.FRandRange(12.f, 17.f), 0.7f);
						}
					}
				}
			}
			else if (Kind == EGrain::Plume)
			{
				// A fuzzy spike bending over.
				const FV Bend = Flat(D).IsNearlyZero() ? FV(1.f, 0.f, 0.f) : Flat(D).GetSafeNormal();
				TArray<FV> Points;
				TArray<float> Radii;
				for (int32 K = 0; K <= 6; ++K)
				{
					const float T = K / 6.f;
					Points.Add(Top + Up * (20.f * FMath::Sin(T * 1.5f) - 8.f * T * T * T) + Bend * (14.f * T * T));
					Radii.Add(FMath::Lerp(1.6f, 0.9f, T) + 4.6f * FMath::Sin(PI * FMath::Min(1.f, 0.15f + T)));
				}
				const TArray<int32> Rings = Tube(M, Points, Radii, 6, true, false, 0.22f);
				Dome(M, Rings.Last(), 6, Points.Last() + (Points.Last() - Points[5]).GetSafeNormal() * 2.5f);
			}
			else
			{
				// Spikelets hanging from thin branches around the top of the stalk.
				const int32 Count = R.RandRange(7, 9);
				for (int32 K = 0; K < Count; ++K)
				{
					const float T = float(K) / Count;
					const FV Out = Dir2(K * 2.39996f + R.FRandRange(-0.3f, 0.3f));
					const FV Start = Top + D * (18.f * (1.f - T));
					const FV Tip = Start + Out * R.FRandRange(7.f, 12.f) - Up * R.FRandRange(3.f, 8.f);
					Bristle(M, Start, Tip, 1.1f);
					const FQuat4f Q = FQuat4f::FindBetweenNormals(Up, (Out * 0.3f - Up).GetSafeNormal());
					Sphere(M, Tip + (Out * 0.3f - Up).GetSafeNormal() * 3.5f, FV(1.8f, 1.8f, 4.2f), 0, Q);
				}
				Sphere(M, Top + D * 21.f, FV(1.6f, 1.6f, 4.f), 0, Align);
			}
		}
		M.End(S, Leaf, HeightWind(100.f));
		FFinish F;
		F.SharpAngle = 80.f;
		F.TopLight = 0.f;
		F.Ao = HeightAo(0.35f, 80.f);
		return Finish(M, F);
	}

	enum class ETuber : uint8 { Rosette, Broad, Spiky };

	/** Tuber plants: the swollen root shows above the soil under a rosette of ruffled leaves, large heart leaves on long stalks,
	 *  or stiff spiky leaves (the leaves take the type colour, faded when diggers have taken the tubers). */
	static FEvoMeshData TuberPlant(int32 Seed, ETuber Kind)
	{
		FRandomStream R(Seed);
		FPlant M;
		int32 S = M.Begin();
		Sphere(M, FV(0.f, 0.f, 2.f), FV(17.f, 17.f, 15.f) * R.FRandRange(0.85f, 1.1f), 1);
		const int32 Extra = R.RandRange(0, 2);
		for (int32 I = 0; I < Extra; ++I)
		{
			Sphere(M, Dir2(R.FRandRange(0.f, Tau)) * R.FRandRange(18.f, 24.f) + FV(0.f, 0.f, -2.f), FV(R.FRandRange(7.f, 10.f)), 1);
		}
		M.End(S, Mark);
		if (Kind == ETuber::Spiky)
		{
			S = M.Begin();
			const int32 Count = R.RandRange(11, 14);
			for (int32 I = 0; I < Count; ++I)
			{
				const float A = I * 2.39996f;
				Blade(M, Dir2(A) * 5.f + FV(0.f, 0.f, 8.f), A, R.FRandRange(55.f, 90.f), R.FRandRange(9.f, 13.f), R.FRandRange(0.15f, 0.45f), 3, 0.2f);
			}
			M.End(S, Leaf, HeightWind(90.f));
		}
		else
		{
			const bool bBroad = Kind == ETuber::Broad;
			struct FLeafSpec { FV Base; FV Dir; float Length, Width, Lift, Droop, Heart; };
			TArray<FLeafSpec> Specs;
			S = M.Begin();
			const int32 Count = bBroad ? R.RandRange(3, 5) : R.RandRange(7, 9);
			for (int32 I = 0; I < Count; ++I)
			{
				const float A = I * Tau / Count + R.FRandRange(-0.25f, 0.25f);
				const FV D = Dir2(A);
				if (bBroad)
				{
					// Long stalks lifting the heart leaves, which hang their tips outwards.
					const FV Top = D * R.FRandRange(12.f, 22.f) + FV(0.f, 0.f, R.FRandRange(52.f, 80.f));
					const FV Root = D * 4.f + FV(0.f, 0.f, 8.f);
					Tube(M, { Root, FMath::Lerp(Root, Top, 0.5f) - D * 3.f, Top }, { 2.4f, 2.f, 1.5f }, 4, false, true);
					const float Length = R.FRandRange(38.f, 48.f);
					Specs.Add({ Top - D * (Length * 0.15f), D, Length, Length * float(R.FRandRange(0.8f, 0.95f)), -0.15f, 0.35f, 0.6f });
				}
				else
				{
					const FV Base = D * 6.f + FV(0.f, 0.f, 12.f);
					Tube(M, { FV(0.f, 0.f, 8.f), Base }, { 2.2f, 1.8f }, 4, false, false);
					Specs.Add({ Base, D, float(R.FRandRange(42.f, 58.f)), float(R.FRandRange(18.f, 24.f)), float(R.FRandRange(0.55f, 0.8f)), float(R.FRandRange(0.7f, 0.9f)), 0.f });
				}
			}
			M.End(S, Stem, HeightWind(90.f));
			S = M.Begin();
			for (const FLeafSpec& L : Specs)
			{
				BroadLeaf(M, L.Base, L.Dir, L.Length, L.Width, L.Lift, L.Droop, bBroad ? 0.15f : 0.25f, bBroad ? 0.05f : 0.14f, L.Heart, 6);
			}
			if (!bBroad)
			{
				// Young leaves standing in the centre.
				for (int32 I = 0; I < 2; ++I)
				{
					BroadLeaf(M, FV(0.f, 0.f, 14.f), Dir2(R.FRandRange(0.f, Tau)), R.FRandRange(22.f, 28.f), 11.f, 1.6f, 0.9f, 0.3f, 0.1f, 0.f, 4);
				}
			}
			M.End(S, Leaf, HeightWind(90.f));
		}
		FFinish F;
		F.SharpAngle = 80.f;
		F.TopLight = 0.1f;
		F.AoDistance = 30.f;
		F.AoStrength = 0.7f;
		F.AoFloor = 0.4f;
		return Finish(M, F);
	}

	/** Algae mat: flat lobed patches floating on the sea with small gas bladders (10 units thick, about 100 wide). */
	static FEvoMeshData AlgaeMat(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		TArray<FBlob> Lobes;
		const int32 Count = R.RandRange(9, 13);
		for (int32 I = 0; I < Count; ++I)
		{
			const FV C = Dir2(I * 2.39996f + R.FRandRange(-0.3f, 0.3f)) * (FMath::Sqrt(float(I) / Count) * R.FRandRange(30.f, 44.f)) + FV(0.f, 0.f, 3.f);
			Lobes.Add({ C, R.FRandRange(10.f, 16.f), 0.18f });
		}
		int32 S = M.Begin();
		AddBlob(M, Lobes, 1.5f, 240, 3.f);
		for (int32 I = S; I < M.P.Num(); ++I)
		{
			if (M.P[I].Z < 1.f) { M.P[I].Z = 1.f - (1.f - M.P[I].Z) * 0.3f; }
		}
		M.End(S, Leaf, 0.3f);
		TArray<FV> Normals;
		ComputeNormals(M, Normals);
		TArray<FV> Candidates;
		for (int32 I = 0; I < M.P.Num(); ++I)
		{
			if (Normals[I].Z > 0.8f) { Candidates.Add(M.P[I]); }
		}
		S = M.Begin();
		for (int32 K = 0; K < 12 && Candidates.Num() > 0; ++K)
		{
			const int32 Pick = R.RandRange(0, Candidates.Num() - 1);
			Sphere(M, Candidates[Pick] + FV(0.f, 0.f, 0.8f), FV(R.FRandRange(2.4f, 3.6f)), 0);
			Candidates.RemoveAtSwap(Pick);
		}
		M.End(S, Bark, 0.3f);
		FFinish F;
		F.SharpAngle = 70.f;
		F.AoDistance = 12.f;
		F.AoStrength = 0.6f;
		F.AoFloor = 0.5f;
		F.TopLight = 0.1f;
		return Finish(M, F);
	}

	/** Seedling where animals carried seeds: a broadleaf sprout (seed leaves, then alternate leaves) or a tiny pine. */
	static FEvoMeshData Sapling(int32 Seed, bool bNeedles)
	{
		FRandomStream R(Seed);
		FPlant M;
		const float H = R.FRandRange(70.f, 95.f);
		const FV Lean(R.FRandRange(-5.f, 5.f), R.FRandRange(-5.f, 5.f), 0.f);
		const TArray<FV> Axis = { FV(0.f, 0.f, -4.f), Lean * 0.3f + FV(0.f, 0.f, H * 0.5f), Lean + FV(0.f, 0.f, H) };
		int32 S = M.Begin();
		Tube(M, Axis, { 2.6f, 2.f, 1.2f }, 5, false, true);
		M.End(S, bNeedles ? Bark : Stem, HeightWind(H));
		S = M.Begin();
		if (bNeedles)
		{
			for (int32 W = 0; W < 5; ++W)
			{
				const FV C = AlongPolyline(Axis, 0.25f + W * 0.17f);
				const float Len = FMath::Lerp(46.f, 16.f, W / 4.f);
				constexpr int32 Needles = 11;
				for (int32 K = 0; K < Needles; ++K)
				{
					Blade(M, C, K * Tau / Needles + W * 0.4f, Len * 0.55f, 3.2f, 1.1f, 2, 0.45f);
				}
			}
			Sphere(M, Axis.Last() + FV(0.f, 0.f, 3.f), FV(2.2f, 2.2f, 4.5f), 0);
		}
		else
		{
			// Two seed leaves low on the stem.
			const float Yaw = R.FRandRange(0.f, Tau);
			const FV Low = AlongPolyline(Axis, 0.28f);
			for (const float Sign : { -1.f, 1.f })
			{
				const FV U = (Dir2(Yaw) * Sign + FV(0.f, 0.f, 0.35f)).GetSafeNormal();
				const FV V = FV::CrossProduct(Up, U).GetSafeNormal();
				Disc(M, Low + U * 9.f, U, V, 9.f, 5.f, 8, 0.25f);
			}
			// Alternate true leaves, the youngest at the top.
			const int32 Count = R.RandRange(4, 5);
			for (int32 I = 0; I < Count; ++I)
			{
				const float T = 0.45f + 0.5f * I / (Count - 1);
				const FV C = AlongPolyline(Axis, T);
				const float Size = FMath::Lerp(19.f, 12.f, float(I) / (Count - 1)) * R.FRandRange(0.9f, 1.1f);
				const FV U = (Dir2(Yaw + PI * 0.5f + I * 2.4f) + FV(0.f, 0.f, 0.3f + 0.25f * I / Count)).GetSafeNormal();
				const FV V = FV::CrossProduct(Up, U).GetSafeNormal();
				Disc(M, C + U * Size, U, V, Size, Size * 0.5f, 8, 0.3f);
			}
			Sphere(M, Axis.Last() + FV(0.f, 0.f, 2.5f), FV(2.4f, 2.4f, 4.f), 0);
		}
		M.End(S, Leaf, HeightWind(H));
		FFinish F;
		F.SharpAngle = 80.f;
		F.TopLight = 0.f;
		F.Ao = HeightAo(0.4f, H);
		return Finish(M, F);
	}

	/** Kelp: wavy stalks rising from a holdfast, ribbon blades along them, each with a gas bladder at its base. */
	static FEvoMeshData Kelp(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		int32 S = M.Begin();
		Sphere(M, FV::ZeroVector, FV(9.f, 9.f, 5.f), 1);
		M.End(S, Bark);
		struct FFrond { FV Base; FV Dir; float Length; };
		TArray<FFrond> Fronds;
		S = M.Begin();
		const int32 Stipes = R.RandRange(2, 3);
		for (int32 K = 0; K < Stipes; ++K)
		{
			const float A = R.FRandRange(0.f, Tau);
			const float H = R.FRandRange(72.f, 100.f);
			const float Phase = R.FRandRange(0.f, Tau);
			TArray<FV> Points;
			TArray<float> Radii;
			for (int32 I = 0; I <= 8; ++I)
			{
				const float T = I / 8.f;
				Points.Add(Dir2(A) * (6.f * T + 5.f * FMath::Sin(T * 5.f + Phase)) + FV(0.f, 0.f, H * T + 2.f));
				Radii.Add(FMath::Lerp(1.6f, 0.8f, T));
			}
			Tube(M, Points, Radii, 4, false, true);
			for (int32 I = 2; I <= 8; I += 2)
			{
				const float T = I / 8.f;
				Fronds.Add({ Points[I], Dir2(A + ((I / 2) % 2 ? 1.3f : -1.3f) + float(R.FRandRange(-0.3f, 0.3f))), float(R.FRandRange(24.f, 36.f)) * (1.f - 0.3f * T) });
			}
		}
		M.End(S, Stem, HeightWind(100.f));
		S = M.Begin();
		for (const FFrond& Fr : Fronds) { BroadLeaf(M, Fr.Base, Fr.Dir, Fr.Length, Fr.Length * 0.32f, 0.9f, 0.5f, 0.05f, 0.35f, 0.f, 5); }
		M.End(S, Leaf, HeightWind(100.f));
		S = M.Begin();
		for (const FFrond& Fr : Fronds) { Sphere(M, Fr.Base + Fr.Dir * 2.f + FV(0.f, 0.f, 1.5f), FV(2.4f), 0); }
		M.End(S, Bark, HeightWind(100.f));
		FFinish F;
		F.SharpAngle = 80.f;
		F.TopLight = 0.f;
		F.Ao = HeightAo(0.4f, 60.f);
		return Finish(M, F);
	}

	enum class ECoral : uint8 { Branching, Brain, Table };

	/** Corals (they take the flower colour of the slot): forking staghorn branches, a grooved brain dome, or a table on a stalk. */
	static FEvoMeshData Coral(int32 Seed, ECoral Kind)
	{
		FRandomStream R(Seed);
		FPlant M;
		const int32 S = M.Begin();
		if (Kind == ECoral::Brain)
		{
			const float Rad = R.FRandRange(30.f, 36.f);
			const int32 First = M.P.Num();
			Sphere(M, FV::ZeroVector, FV(Rad, Rad, Rad * 0.78f), 2);
			const float Ph = R.FRandRange(0.f, Tau);
			for (int32 I = First; I < M.P.Num(); ++I)
			{
				FV& X = M.P[I];
				// Meandering grooves, the base pressed into the sea floor.
				const float Groove = FMath::Sin(X.X * 0.3f + 2.2f * FMath::Sin(X.Y * 0.22f + Ph)) * FMath::Cos(X.Y * 0.27f + 2.f * FMath::Sin(X.X * 0.18f));
				X += X.GetSafeNormal() * (3.2f * Groove);
				if (X.Z < 0.f) { X.Z *= 0.2f; }
			}
		}
		else if (Kind == ECoral::Table)
		{
			Tube(M, { FV(0.f, 0.f, -4.f), FV(1.f, 0.f, 12.f), FV(0.f, 1.f, 24.f) }, { 7.f, 5.f, 4.5f }, 6, false, false);
			TArray<FBlob> Plate;
			const int32 Count = R.RandRange(9, 12);
			for (int32 I = 0; I < Count; ++I)
			{
				const float D = FMath::Sqrt(float(I) / Count) * R.FRandRange(32.f, 42.f);
				Plate.Add({ Dir2(I * 2.39996f) * D + FV(0.f, 0.f, 26.f + D * 0.12f), R.FRandRange(12.f, 16.f), 0.22f });
			}
			AddBlob(M, Plate, 1.8f, 280, 3.f);
		}
		else
		{
			// Staghorn: branches forking twice, each ending in a rounded tip.
			TFunction<void(const FV&, const FV&, float, float, int32)> Grow = [&](const FV& Start, const FV& Dir, float Len, float Rad, int32 Depth)
			{
				const FV End = Start + Dir * Len;
				const FV Mid = (Start + End) * 0.5f + FV(R.FRandRange(-2.f, 2.f), R.FRandRange(-2.f, 2.f), 0.f);
				Tube(M, { Start, Mid, End }, { Rad, Rad * 0.9f, Rad * 0.8f }, 5, false, false);
				if (Depth == 0)
				{
					Sphere(M, End, FV(Rad * 0.85f), 0);
					return;
				}
				const int32 Kids = R.RandRange(2, 3);
				for (int32 K = 0; K < Kids; ++K)
				{
					const FV Next = (Dir + Dir2(R.FRandRange(0.f, Tau)) * R.FRandRange(0.45f, 0.8f)).GetSafeNormal();
					Grow(End - Dir * (Rad * 0.3f), Next, Len * R.FRandRange(0.65f, 0.85f), Rad * 0.75f, Depth - 1);
				}
			};
			const int32 Trunks = R.RandRange(3, 4);
			for (int32 T = 0; T < Trunks; ++T)
			{
				Grow(FV(R.FRandRange(-6.f, 6.f), R.FRandRange(-6.f, 6.f), -4.f), (Up + Dir2(R.FRandRange(0.f, Tau)) * 0.4f).GetSafeNormal(), R.FRandRange(26.f, 34.f), 6.f, 2);
			}
		}
		M.End(S, Leaf);
		FFinish F;
		F.SharpAngle = 60.f;
		F.AoDistance = 30.f;
		F.AoStrength = 1.f;
		F.AoFloor = 0.3f;
		return Finish(M, F);
	}

	// ------------------------------------------------------------------------------------------- shore

	/** Spray of a breaker: soft puffs fanning up from the water line (100 units tall, animated by M_Spray). */
	static FEvoMeshData Spray(int32 Seed)
	{
		FRandomStream R(Seed);
		FPlant M;
		TArray<FBlob> Puffs;
		const int32 Count = R.RandRange(6, 9);
		const float Yaw = R.FRandRange(0.f, Tau);
		for (int32 I = 0; I < Count; ++I)
		{
			const float T = float(I) / (Count - 1);
			const float Rise = FMath::Lerp(14.f, 72.f, T) + R.FRandRange(-6.f, 6.f);
			const FV Out = Dir2(Yaw + R.FRandRange(-1.4f, 1.4f)) * (Rise * R.FRandRange(0.35f, 0.75f));
			Puffs.Add({ Out + FV(0.f, 0.f, Rise), FMath::Lerp(16.f, 8.f, T) * R.FRandRange(0.85f, 1.15f) });
		}
		AddBlob(M, Puffs, 2.5f, 200, 3.f);
		M.End(0, Leaf, 0.f);
		FFinish F;
		F.Height = 100.f;
		F.SharpAngle = 89.f;
		F.TopLight = 0.f;
		F.Ao = [](const FV&) { return 1.f; };
		return Finish(M, F);
	}

	// ------------------------------------------------------------------------------------------- mid altitude
	//
	// Wide and light: seen from above, a few of them turn a cell into a meadow where single tufts read as specks. Level 0 is seen
	// close, level 1 from high above (fewer, larger pieces). Worn with the material of the grass (M_Grass): lit like the ground they cover.

	/** One blade of a patch: a strip that tapers and bends, dark at its foot. */
	static void PatchBlade(FEvoMeshData& Out, const FV& Base, float Yaw, float Height, float Width, float Bend, float Tone, bool bStrip)
	{
		const FV Lean = Dir2(Yaw), Side(-Lean.Y, Lean.X, 0.f);
		auto Corner = [&](float T, float Across)
		{
			FCorner C;
			C.P = Base + Lean * (Bend * Height * T * T) + FV(0.f, 0.f, Height * (T - 0.35f * Bend * T * T)) + Side * (Across * Width);
			C.N = (Up * 0.9f + Lean * 0.25f + Side * (Across * 0.4f)).GetSafeNormal();
			C.Color = FLinearColor(1.f, (0.15f + 0.85f * T) * (0.7f + 0.3f * Tone), 0.f, FMath::Pow(T, 1.3f));
			C.UV = FVector2f(0.5f + Across, T);
			return C;
		};
		const FCorner A = Corner(0.f, -0.5f), B = Corner(0.f, 0.5f), Tip = Corner(1.f, 0.f);
		if (!bStrip)
		{
			AddCorners(Out, A, B, Tip, Up);
			return;
		}
		const FCorner C = Corner(0.55f, 0.36f), D = Corner(0.55f, -0.36f);
		AddCorners(Out, A, B, C, Up);
		AddCorners(Out, A, C, D, Up);
		AddCorners(Out, D, C, Tip, Up);
	}

	/** A patch of meadow over a disc of radius 100: clumps of fine blades, close together in the middle, loose and low at the edge. */
	static FEvoMeshData MeadowPatch(int32 Seed, int32 Level)
	{
		FRandomStream R(Seed);
		FEvoMeshData Out;
		const int32 Clumps = Level == 0 ? 52 : 40, Blades = Level == 0 ? 8 : 6;
		for (int32 I = 0; I < Clumps; ++I)
		{
			const float Share = (I + 0.5f) / Clumps, Rad = 100.f * FMath::Pow(Share, 0.62f);
			const FV Base = Dir2(I * 2.39996f + R.FRandRange(-0.4f, 0.4f)) * Rad + FV(0.f, 0.f, -3.f);
			const float Height = R.FRandRange(19.f, 31.f) * (1.f - 0.3f * Share), Turn = R.FRandRange(0.f, Tau), Tone = R.FRandRange(0.f, 1.f);
			for (int32 K = 0; K < Blades; ++K)
			{
				// Each blade a little beside the others, all of them arching their own way: a mat, not a star.
				const FV Foot = Base + Dir2(R.FRandRange(0.f, Tau)) * R.FRandRange(0.f, 7.f);
				const float Wide = R.FRandRange(2.2f, 3.2f) * (Level == 0 ? 1.f : 1.7f);
				PatchBlade(Out, Foot, Turn + Tau * K / Blades + R.FRandRange(-0.9f, 0.9f), Height * R.FRandRange(0.65f, 1.15f), Wide, R.FRandRange(0.25f, 0.8f), Tone, Level == 0);
			}
		}
		return Out;
	}

	/** A drift of flowers of one kind over a disc of radius 100, all of the flower colour of the slot, with a few leaves: open heads, or spikes (bSpikes). */
	static FEvoMeshData FlowerPatch(int32 Seed, int32 Level, bool bSpikes)
	{
		FRandomStream R(Seed);
		FEvoMeshData Out;
		// From high above, fewer and larger heads, and a spike is a head.
		const int32 Count = Level == 0 ? 60 : 44, NumPetals = Level == 0 && !bSpikes ? 5 : 3, Rings = Level == 0 && bSpikes ? 5 : 1;
		for (int32 I = 0; I < Count; ++I)
		{
			const float Share = (I + 0.5f) / Count, Turn = R.FRandRange(0.f, Tau), Height = R.FRandRange(27.f, 40.f) * (bSpikes ? 1.25f : 1.f) * (1.f - 0.3f * Share);
			const FV Base = Dir2(I * 2.39996f + R.FRandRange(-0.6f, 0.6f)) * (95.f * FMath::Pow(Share, 0.6f)) + FV(0.f, 0.f, -3.f);
			const float Tone = R.FRandRange(0.f, 1.f), Size = R.FRandRange(3.6f, 5.4f) * (Level > 0 ? 1.45f : bSpikes ? 0.75f : 1.f);
			const FV Tilt = (Up + Dir2(R.FRandRange(0.f, Tau)) * 0.3f).GetSafeNormal();
			const FV U = FV::CrossProduct(Tilt, Dir2(Turn)).GetSafeNormal(), V = FV::CrossProduct(Tilt, U);
			if (Level == 0)
			{
				// Green leaves at its foot: vertex colours of a stem.
				for (int32 K = 0; K < 2; ++K)
				{
					const int32 First = Out.Colors.Num();
					PatchBlade(Out, Base, Turn + K * 2.4f, Height * (K == 0 ? 0.95f : 0.6f), K == 0 ? 3.f : 7.f, K == 0 ? 0.05f : 0.6f, 0.5f, false);
					for (int32 C = First; C < Out.Colors.Num(); ++C) { Out.Colors[C].R = 0.f; Out.Colors[C].B = 1.f; }
				}
			}
			for (int32 K = 0; K < NumPetals * Rings; ++K)
			{
				// Petals: kites around the heart, a little raised; around the stem of a spike, smaller towards its tip.
				const float Up01 = float(K / NumPetals) / FMath::Max(Rings, 1);
				const FV Heart = Base + FV(0.f, 0.f, Height * (Rings > 1 ? 0.45f + 0.6f * Up01 : 1.f));
				auto Corner = [&](float Around, float Out01, float Shade)
				{
					const FV D = U * FMath::Cos(Around) + V * FMath::Sin(Around);
					FCorner C;
					C.P = Heart + (D + Tilt * (Rings > 1 ? 1.1f : 0.25f)) * (Size * Out01 * (1.f - 0.45f * Up01));
					C.N = (Tilt * 0.9f + D * 0.3f).GetSafeNormal();
					C.Color = FLinearColor(1.f, Shade * (0.8f + 0.2f * Tone), 0.f, 1.f);
					C.UV = FVector2f(0.f, Out01);
					return C;
				};
				const float At = Tau * K / NumPetals + 0.7f * (K / NumPetals), Half = 0.42f * Tau / NumPetals;
				const FCorner Middle = Corner(At, 0.f, 0.45f), Left = Corner(At - Half, 0.72f, 0.95f), Right = Corner(At + Half, 0.72f, 0.95f), Tip = Corner(At, 1.f, 1.f);
				AddCorners(Out, Middle, Left, Tip, Tilt);
				AddCorners(Out, Middle, Tip, Right, Tilt);
			}
		}
		return Out;
	}

	// ------------------------------------------------------------------------------------------- sky

	static FEvoMeshData Cloud()
	{
		FPlant M;
		AddBlob(M, { { FV(0, 0, 0), 40.f }, { FV(30, 6, -6), 28.f }, { FV(-30, -4, -8), 27.f }, { FV(8, -16, 12), 26.f }, { FV(-10, 14, 10), 24.f } }, 3.f, 420, 8.f);
		// Centred in a 100 unit sphere, the bottom a little flatter.
		FV Center = FV::ZeroVector;
		for (const FV& X : M.P) { Center += X; }
		Center /= float(FMath::Max(1, M.P.Num()));
		float Extent = 1.f;
		for (FV& X : M.P) { X -= Center; Extent = FMath::Max(Extent, X.Size()); }
		for (FV& X : M.P)
		{
			X *= 50.f / Extent;
			if (X.Z < -12.f) { X.Z = -12.f + (X.Z + 12.f) * 0.5f; }
		}
		M.End(0, Leaf, 1.f);
		FFinish F;
		F.SharpAngle = 89.f;
		F.TopLight = 0.f;
		F.Ao = [](const FV&) { return 1.f; };
		return Finish(M, F);
	}
}

FEvoMeshData EvoFloraGenerator::Build(const FEvoFloraRecipe& Recipe, const FEvoFloraVariant& Variant)
{
	using namespace EvoFloraPrivate;
	using S = EEvoFloraStyle;
	DetailScale = FMath::Clamp(Recipe.Detail, 0.25f, 4.f);
	const int32 Seed = Variant.Seed;
	FEvoMeshData Mesh;
	switch (Recipe.Generator)
	{
	case EEvoFloraGenerator::Conifer:		Mesh = Conifer(Seed, Variant.Style == S::Slender); break;
	case EEvoFloraGenerator::RoundTree:		Mesh = RoundTree(Seed); break;
	case EEvoFloraGenerator::BroadTree:		Mesh = BroadTree(Seed, Variant.Style == S::Acacia); break;
	case EEvoFloraGenerator::Birch:			Mesh = Birch(Seed); break;
	case EEvoFloraGenerator::Palm:			Mesh = Palm(Seed, Variant.Style == S::Double); break;
	case EEvoFloraGenerator::DeadTree:		Mesh = DeadTree(Seed); break;
	case EEvoFloraGenerator::Bush:
		Mesh = Bush(Seed, Variant.Style == S::Wide ? EBush::Wide : Variant.Style == S::Tall ? EBush::Tall : Variant.Style == S::Flowering ? EBush::Flowering : EBush::Round);
		break;
	case EEvoFloraGenerator::Fern:			Mesh = Fern(Seed); break;
	case EEvoFloraGenerator::Shrub:			Mesh = Shrub(Seed); break;
	case EEvoFloraGenerator::Cactus:
		Mesh = Cactus(Seed, Variant.Style == S::Barrel ? ECactus::Barrel : Variant.Style == S::PricklyPear ? ECactus::Pear : ECactus::Saguaro);
		break;
	case EEvoFloraGenerator::GrassTuft:
		Mesh = GrassTuft(Seed, Recipe.Blades, Recipe.TuftRadius, FVector2f(Recipe.BladeHeight), FVector2f(Recipe.BladeWidth), Recipe.SeedHeads);
		break;
	case EEvoFloraGenerator::Flowers:
		Mesh = Flowers(Seed, Variant.Style == S::Cup ? EFlower::Cup : Variant.Style == S::Spike ? EFlower::Spike : EFlower::Daisy);
		break;
	case EEvoFloraGenerator::Mushrooms:		Mesh = Mushrooms(Seed, Variant.Style == S::Cluster); break;
	case EEvoFloraGenerator::Reeds:			Mesh = Reeds(Seed); break;
	case EEvoFloraGenerator::Deadwood:		Mesh = Deadwood(Seed, Variant.Style == S::Stump); break;
	case EEvoFloraGenerator::Rock:
		Mesh = Rock(Seed, Variant.Style == S::Slab ? ERock::Slab : Variant.Style == S::Cluster ? ERock::Cluster : Variant.Style == S::Spire ? ERock::Spire : ERock::Boulder);
		break;
	case EEvoFloraGenerator::Pebbles:		Mesh = Pebbles(Seed); break;
	case EEvoFloraGenerator::Clover:		Mesh = Clover(Seed); break;
	case EEvoFloraGenerator::TinyFlowers:	Mesh = TinyFlowers(Seed); break;
	case EEvoFloraGenerator::Litter:		Mesh = Litter(Seed); break;
	case EEvoFloraGenerator::Fruit:
		Mesh = Fruit(Seed, Variant.Style == S::Berries ? EFruit::Berries : Variant.Style == S::Pod ? EFruit::Pod : EFruit::Round);
		break;
	case EEvoFloraGenerator::Browse:		Mesh = Browse(Seed, Variant.Style == S::Tall); break;
	case EEvoFloraGenerator::GrainEar:
		Mesh = GrainEar(Seed, Variant.Style == S::Plume ? EGrain::Plume : Variant.Style == S::Panicle ? EGrain::Panicle : EGrain::Wheat);
		break;
	case EEvoFloraGenerator::TuberPlant:
		Mesh = TuberPlant(Seed, Variant.Style == S::Broad ? ETuber::Broad : Variant.Style == S::Spiky ? ETuber::Spiky : ETuber::Rosette);
		break;
	case EEvoFloraGenerator::AlgaeMat:		Mesh = AlgaeMat(Seed); break;
	case EEvoFloraGenerator::Sapling:		Mesh = Sapling(Seed, Variant.Style == S::Needles); break;
	case EEvoFloraGenerator::Kelp:			Mesh = Kelp(Seed); break;
	case EEvoFloraGenerator::Coral:
		Mesh = Coral(Seed, Variant.Style == S::Brain ? ECoral::Brain : Variant.Style == S::Wide ? ECoral::Table : ECoral::Branching);
		break;
	case EEvoFloraGenerator::Spray:			Mesh = Spray(Seed); break;
	case EEvoFloraGenerator::MeadowPatch:	Mesh = MeadowPatch(Seed, Dress.Level); break;
	case EEvoFloraGenerator::FlowerPatch:	Mesh = FlowerPatch(Seed, Dress.Level, Variant.Style == S::Spike); break;
	case EEvoFloraGenerator::Cloud:
	default:								Mesh = Cloud(); break;
	}
	DetailScale = 1.f;
	if (!FMath::IsNearlyEqual(Recipe.Scale, 1.f))
	{
		for (FVector3f& P : Mesh.Positions) { P *= Recipe.Scale; }
	}
	return Mesh;
}

TArray<FEvoMeshData> EvoFloraGenerator::BuildLevels(const FEvoFloraRecipe& Recipe, const FEvoFloraVariant& Variant, float PaintedShare)
{
	using namespace EvoFloraPrivate;
	TArray<FEvoMeshData> Levels;
	Dress = FDress();
	Dress.bPaint = true;
	if (Recipe.Generator == EEvoFloraGenerator::MeadowPatch || Recipe.Generator == EEvoFloraGenerator::FlowerPatch)
	{
		Levels.Add(Build(Recipe, Variant));
		Dress.Level = 1;
	}
	else if (Recipe.Leaves > 0)
	{
		Dress.Leaves = Recipe.Leaves;
		Dress.LeafSize = Recipe.LeafSize;
		Dress.LeafWidth = Recipe.LeafWidth;
		Dress.bRounded = !Recipe.bSharpLeaves;
		Dress.Volume = 130;
		Dress.Sink = 2.5f;
		Levels.Add(Build(Recipe, Variant));
		// Fewer and fewer of the same leaves, larger and simpler: the crown keeps its outline.
		Dress.bRounded = false;
		for (const FVector2f& Fewer : { FVector2f(0.42f, 1.45f), FVector2f(0.17f, 2.25f) })
		{
			Dress.Kept = Fewer.X;
			Dress.LeafSize = Recipe.LeafSize * Fewer.Y;
			Levels.Add(Build(Recipe, Variant));
		}
		Dress.Leaves = Dress.Volume = 0;
		Dress.Sink = 0.f;
		Dress.Share = PaintedShare;
	}
	Levels.Add(Build(Recipe, Variant));
	Dress = FDress();
	return Levels;
}

void EvoFloraGenerator::PaintTexture(int32 Size, TArray<FColor>& OutPixels)
{
	using namespace EvoFloraPrivate;
	// Dabs in the shape of leaves hanging down, laid like shingles: each one covers the foot of those below.
	constexpr int32 Columns = 9, Rows = 10;
	struct FDab { FVector2f At, Along; float Length, Width, Tone, Order; };
	FRandomStream R(31);
	TArray<FDab> Dabs;
	for (int32 I = 0; I < Columns * Rows; ++I)
	{
		const float X = R.FRandRange(-0.3f, 0.3f), Y = R.FRandRange(-0.3f, 0.3f), Turn = R.FRandRange(-0.75f, 0.75f);
		FDab Dab;
		Dab.At = FVector2f(X, Y);
		Dab.Along = FVector2f(FMath::Sin(Turn), FMath::Cos(Turn));
		Dab.Length = R.FRandRange(1.9f, 2.5f);
		Dab.Width = R.FRandRange(0.62f, 0.85f);
		Dab.Tone = R.FRand();
		Dab.Order = R.FRandRange(0.f, 0.9f);
		Dabs.Add(Dab);
	}
	TArray<float> Lattice;
	for (int32 I = 0; I < 4096; ++I) { Lattice.Add(R.FRand()); }
	// Value noise of Nx by Ny cells over the texture, the last cell joining the first.
	auto Noise = [&Lattice](float U, float V, int32 Nx, int32 Ny, int32 Salt)
	{
		const float X = U * Nx, Y = V * Ny;
		const int32 Ix = FMath::FloorToInt(X), Iy = FMath::FloorToInt(Y);
		const float Fx = FMath::SmoothStep(0.f, 1.f, X - Ix), Fy = FMath::SmoothStep(0.f, 1.f, Y - Iy);
		auto At = [&](int32 A, int32 B) { return Lattice[(((A % Nx) + Nx) % Nx * 61 + ((B % Ny) + Ny) % Ny * 577 + Salt * 1013) % 4096]; };
		return FMath::Lerp(FMath::Lerp(At(Ix, Iy), At(Ix + 1, Iy), Fx), FMath::Lerp(At(Ix, Iy + 1), At(Ix + 1, Iy + 1), Fx), Fy);
	};
	auto Byte = [](float X) { return static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(X, 0.f, 1.f) * 255.f)); };
	OutPixels.Reset();
	OutPixels.Reserve(Size * Size);
	for (int32 Py = 0; Py < Size; ++Py)
	{
		for (int32 Px = 0; Px < Size; ++Px)
		{
			const float U = (Px + 0.5f) / Size, V = (Py + 0.5f) / Size;
			// Outlines drawn by hand: never straight.
			const float X = (U + (Noise(U, V, 18, 18, 1) - 0.5f) * 0.03f) * Columns, Y = (V + (Noise(U, V, 18, 18, 2) - 0.5f) * 0.03f) * Rows;
			const int32 Cx = FMath::FloorToInt(X), Cy = FMath::FloorToInt(Y);
			float Top = -1e9f, Tone = 0.25f, Light = 0.f;
			for (int32 Iy = Cy - 3; Iy <= Cy + 1; ++Iy)
			{
				for (int32 Ix = Cx - 2; Ix <= Cx + 2; ++Ix)
				{
					const FDab& Dab = Dabs[((Iy % Rows) + Rows) % Rows * Columns + ((Ix % Columns) + Columns) % Columns];
					// Rows above cover those below.
					const float Order = Dab.Order - Iy;
					const float Dx = X - (Ix + 0.5f + Dab.At.X), Dy = Y - (Iy + 0.5f + Dab.At.Y);
					const float Along = (Dx * Dab.Along.X + Dy * Dab.Along.Y) / Dab.Length, Across = Dx * Dab.Along.Y - Dy * Dab.Along.X;
					if (Order <= Top || Along <= 0.f || Along >= 1.f) { continue; }
					const float Half = Dab.Width * FMath::Sin(PI * FMath::Pow(Along, 0.72f));
					const float Edge = 1.f - FMath::Abs(Across) / FMath::Max(Half, 0.001f);
					if (Edge <= 0.f) { continue; }
					Top = Order;
					Tone = Dab.Tone;
					// In the shade of the leaf above at its foot, bright towards its tip, a thin dark outline, a light rib.
					Light = (0.45f + 0.55f * FMath::SmoothStep(0.1f, 0.75f, Along)) * (0.55f + 0.45f * FMath::SmoothStep(0.f, 0.3f, Edge))
						+ 0.12f * (1.f - FMath::SmoothStep(0.03f, 0.1f, FMath::Abs(Across)));
				}
			}
			const float Fibres = 0.6f * Noise(U, V, 26, 3, 3) + 0.4f * Noise(U, V, 58, 7, 4);
			const float Strokes = 0.6f * Noise(U, V, 40, 10, 5) + 0.4f * Noise(U, V, 63, 40, 6);
			OutPixels.Add(FColor(Byte(Tone), Byte(Light), Byte(Fibres), Byte(Strokes)));
		}
	}
}

bool EvoFloraGenerator::WriteObj(const FEvoMeshData& Mesh, const FString& Name, const FString& FilePath)
{
	// Unreal is left handed (Z up): Y is mirrored and the corners reversed so the model opens the right way in Blender
	// (import with Z up, forward Y). Vertex colours follow the positions on each "v" line (R mask, G occlusion, B part, A wind
	// is dropped by most readers: it is kept in a comment line per vertex).
	TStringBuilder<1 << 20> Out;
	Out.Appendf(TEXT("# Evolution flora model %s (generated by EvoFloraGenerator: edit DA_FloraRecipes, not this file)\no %s\n"), *Name, *Name);
	for (int32 I = 0; I < Mesh.Positions.Num(); ++I)
	{
		const FVector3f& P = Mesh.Positions[I];
		const FLinearColor C = Mesh.Colors.IsValidIndex(I) ? Mesh.Colors[I] : FLinearColor::White;
		Out.Appendf(TEXT("v %.3f %.3f %.3f %.3f %.3f %.3f\n"), P.X, -P.Y, P.Z, C.R, C.G, C.B);
	}
	for (int32 I = 0; I < Mesh.Normals.Num(); ++I)
	{
		const FVector3f& N = Mesh.Normals[I];
		Out.Appendf(TEXT("vn %.4f %.4f %.4f\n"), N.X, -N.Y, N.Z);
	}
	for (int32 I = 0; I + 2 < Mesh.Positions.Num(); I += 3)
	{
		Out.Appendf(TEXT("f %d//%d %d//%d %d//%d\n"), I + 1, I + 1, I + 3, I + 3, I + 2, I + 2);
	}
	return FFileHelper::SaveStringToFile(FStringView(Out.ToString(), Out.Len()), *FilePath);
}
