// Evolution — geodesic hexagonal grid.

#include "Planet/EvoHexGrid.h"
#include "Core/EvoTypes.h"

namespace EvoHexGridPrivate
{
	// Classic icosahedron (12 vertices, 20 faces).
	static const float Phi = (1.f + FMath::Sqrt(5.f)) * 0.5f;

	static const FVector3f IcoVertices[12] =
	{
		{-1.f,  Phi, 0.f}, { 1.f,  Phi, 0.f}, {-1.f, -Phi, 0.f}, { 1.f, -Phi, 0.f},
		{0.f, -1.f,  Phi}, {0.f,  1.f,  Phi}, {0.f, -1.f, -Phi}, {0.f,  1.f, -Phi},
		{ Phi, 0.f, -1.f}, { Phi, 0.f,  1.f}, {-Phi, 0.f, -1.f}, {-Phi, 0.f,  1.f}
	};

	static const int32 IcoFaces[20][3] =
	{
		{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11},
		{1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
		{3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9},
		{4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}
	};

	static void MakeTangentBasis(const FVector3f& N, FVector3f& OutT1, FVector3f& OutT2)
	{
		const FVector3f Up = FMath::Abs(N.Z) < 0.99f ? FVector3f(0.f, 0.f, 1.f) : FVector3f(1.f, 0.f, 0.f);
		OutT1 = FVector3f::CrossProduct(Up, N).GetSafeNormal();
		OutT2 = FVector3f::CrossProduct(N, OutT1);
	}
}

void FEvoHexGrid::Generate(int32 InSubdivisions)
{
	using namespace EvoHexGridPrivate;

	Subdivisions = FMath::Max(1, InSubdivisions);
	const int32 N = Subdivisions;

	CellCenters.Reset();
	CellChunks.Reset();

	// Shared vertices on icosahedron corners and edges are de-duplicated with a canonical key,
	// so floating point noise can never split a vertex.
	TMap<uint64, int32> SharedVertices;
	auto MakeKey = [](uint64 Kind, uint64 A, uint64 B, uint64 Step) { return (Kind << 60) | (A << 40) | (B << 20) | Step; };

	auto AddVertex = [this](const FVector3f& P, int32 Face) -> int32
	{
		const int32 Index = CellCenters.Add(P.GetSafeNormal());
		CellChunks.Add(static_cast<uint8>(Face));
		return Index;
	};

	TArray<FIntVector> Triangles;
	Triangles.Reserve(20 * N * N);

	TArray<int32> FaceGrid;
	FaceGrid.SetNumUninitialized((N + 1) * (N + 1));
	auto GridIndex = [N](int32 I, int32 J) { return I * (N + 1) + J; };

	for (int32 Face = 0; Face < 20; ++Face)
	{
		const int32 VA = IcoFaces[Face][0];
		const int32 VB = IcoFaces[Face][1];
		const int32 VC = IcoFaces[Face][2];
		const FVector3f& A = IcoVertices[VA];
		const FVector3f& B = IcoVertices[VB];
		const FVector3f& C = IcoVertices[VC];

		for (int32 I = 0; I <= N; ++I)
		{
			for (int32 J = 0; J <= N - I; ++J)
			{
				const FVector3f P = A + (B - A) * (float(I) / N) + (C - A) * (float(J) / N);

				// Identify the point on the icosahedron: corner, edge or interior.
				int32 CornerVertex = INDEX_NONE;
				int32 EdgeV0 = INDEX_NONE, EdgeV1 = INDEX_NONE, EdgeStep = 0;
				if (I == 0 && J == 0) { CornerVertex = VA; }
				else if (I == N) { CornerVertex = VB; }
				else if (J == N) { CornerVertex = VC; }
				else if (J == 0) { EdgeV0 = VA; EdgeV1 = VB; EdgeStep = I; }
				else if (I == 0) { EdgeV0 = VA; EdgeV1 = VC; EdgeStep = J; }
				else if (I + J == N) { EdgeV0 = VB; EdgeV1 = VC; EdgeStep = J; }

				int32 VertexIndex;
				if (CornerVertex != INDEX_NONE)
				{
					const uint64 Key = MakeKey(1, CornerVertex, 0, 0);
					if (const int32* Existing = SharedVertices.Find(Key)) { VertexIndex = *Existing; }
					else { VertexIndex = AddVertex(P, Face); SharedVertices.Add(Key, VertexIndex); }
				}
				else if (EdgeV0 != INDEX_NONE)
				{
					// Canonical orientation: step counted from the lowest vertex index.
					const int32 Lo = FMath::Min(EdgeV0, EdgeV1);
					const int32 Hi = FMath::Max(EdgeV0, EdgeV1);
					const int32 Step = (Lo == EdgeV0) ? EdgeStep : N - EdgeStep;
					const uint64 Key = MakeKey(2, Lo, Hi, Step);
					if (const int32* Existing = SharedVertices.Find(Key)) { VertexIndex = *Existing; }
					else { VertexIndex = AddVertex(P, Face); SharedVertices.Add(Key, VertexIndex); }
				}
				else
				{
					VertexIndex = AddVertex(P, Face);
				}
				FaceGrid[GridIndex(I, J)] = VertexIndex;
			}
		}

		for (int32 I = 0; I < N; ++I)
		{
			for (int32 J = 0; J < N - I; ++J)
			{
				Triangles.Add(FIntVector(FaceGrid[GridIndex(I, J)], FaceGrid[GridIndex(I + 1, J)], FaceGrid[GridIndex(I, J + 1)]));
				if (I + J < N - 1)
				{
					Triangles.Add(FIntVector(FaceGrid[GridIndex(I + 1, J)], FaceGrid[GridIndex(I + 1, J + 1)], FaceGrid[GridIndex(I, J + 1)]));
				}
			}
		}
	}

	const int32 NumCells = CellCenters.Num();
	ensureMsgf(NumCells == ExpectedCellCount(N), TEXT("Hex grid: expected %d cells, got %d"), ExpectedCellCount(N), NumCells);

	// Corners = normalised triangle centroids.
	Corners.SetNumUninitialized(Triangles.Num());
	CornerCells = Triangles;
	TArray<TArray<int32>> CellTriangles;
	CellTriangles.SetNum(NumCells);
	for (int32 TriIndex = 0; TriIndex < Triangles.Num(); ++TriIndex)
	{
		const FIntVector& Tri = Triangles[TriIndex];
		Corners[TriIndex] = (CellCenters[Tri.X] + CellCenters[Tri.Y] + CellCenters[Tri.Z]).GetSafeNormal();
		CellTriangles[Tri.X].Add(TriIndex);
		CellTriangles[Tri.Y].Add(TriIndex);
		CellTriangles[Tri.Z].Add(TriIndex);
	}

	// Order each cell's triangles by angle, then derive neighbours between consecutive corners.
	Offsets.SetNumUninitialized(NumCells + 1);
	Neighbors.Reset();
	CellCorners.Reset();
	Neighbors.Reserve(NumCells * 6);
	CellCorners.Reserve(NumCells * 6);
	Latitudes.SetNumUninitialized(NumCells);

	double AngleSum = 0.0;
	int32 AngleCount = 0;

	for (int32 Cell = 0; Cell < NumCells; ++Cell)
	{
		const FVector3f& P = CellCenters[Cell];
		FVector3f T1, T2;
		MakeTangentBasis(P, T1, T2);

		TArray<int32>& Tris = CellTriangles[Cell];
		Tris.Sort([&](int32 L, int32 R)
		{
			const FVector3f DL = Corners[L] - P;
			const FVector3f DR = Corners[R] - P;
			return FMath::Atan2(DL | T2, DL | T1) < FMath::Atan2(DR | T2, DR | T1);
		});

		Offsets[Cell] = Neighbors.Num();
		const int32 Count = Tris.Num();
		for (int32 K = 0; K < Count; ++K)
		{
			const FIntVector& TriA = Triangles[Tris[K]];
			const FIntVector& TriB = Triangles[Tris[(K + 1) % Count]];

			int32 Shared = INDEX_NONE;
			for (int32 VA : {TriA.X, TriA.Y, TriA.Z})
			{
				if (VA != Cell && (VA == TriB.X || VA == TriB.Y || VA == TriB.Z)) { Shared = VA; break; }
			}
			check(Shared != INDEX_NONE);
			CellCorners.Add(Tris[K]);
			Neighbors.Add(Shared);

			AngleSum += FMath::Acos(FMath::Clamp(double(P | CellCenters[Shared]), -1.0, 1.0));
			++AngleCount;
		}

		Latitudes[Cell] = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(P.Z, -1.f, 1.f)));
	}
	Offsets[NumCells] = Neighbors.Num();
	MeanCellAngle = AngleCount > 0 ? float(AngleSum / AngleCount) : 0.1f;

	ChunkCells.SetNum(NumChunks);
	for (TArray<int32>& List : ChunkCells) { List.Reset(); }
	for (int32 Cell = 0; Cell < NumCells; ++Cell)
	{
		ChunkCells[CellChunks[Cell]].Add(Cell);
	}

	VisitStamp.Init(0, NumCells);
	CurrentStamp = 0;

	UE_LOG(LogEvolution, Log, TEXT("Hex grid generated: N=%d, %d cells, %d corners, mean cell angle %.4f rad"), N, NumCells, Corners.Num(), MeanCellAngle);
}

uint32 FEvoHexGrid::NextStamp() const
{
	if (++CurrentStamp == 0)
	{
		for (uint32& Stamp : VisitStamp) { Stamp = 0; }
		CurrentStamp = 1;
	}
	return CurrentStamp;
}

int32 FEvoHexGrid::FindNearestCell(const FVector3f& Direction, int32 Hint) const
{
	if (Num() == 0)
	{
		return INDEX_NONE;
	}

	const FVector3f Dir = Direction.GetSafeNormal();
	if (!IsValidCell(Hint))
	{
		// Coarse start: best of a sparse sample, then greedy walk.
		Hint = 0;
		float Best = -2.f;
		for (int32 Cell = 0; Cell < Num(); Cell += 7)
		{
			const float D = CellCenters[Cell] | Dir;
			if (D > Best) { Best = D; Hint = Cell; }
		}
	}

	int32 Current = Hint;
	float CurrentDot = CellCenters[Current] | Dir;
	for (int32 Guard = 0; Guard < 4096; ++Guard)
	{
		int32 BestNeighbor = INDEX_NONE;
		for (const int32 Neighbor : GetNeighbors(Current))
		{
			const float D = CellCenters[Neighbor] | Dir;
			if (D > CurrentDot) { CurrentDot = D; BestNeighbor = Neighbor; }
		}
		if (BestNeighbor == INDEX_NONE)
		{
			break;
		}
		Current = BestNeighbor;
	}
	return Current;
}

void FEvoHexGrid::GatherRings(int32 CenterCell, int32 MaxRings, TArray<int32>& OutCells, TArray<int32>& OutRing, TArray<int32>& OutFirstStep) const
{
	OutCells.Reset();
	OutRing.Reset();
	OutFirstStep.Reset();
	if (!IsValidCell(CenterCell))
	{
		return;
	}

	const uint32 Stamp = NextStamp();
	VisitStamp[CenterCell] = Stamp;
	OutCells.Add(CenterCell);
	OutRing.Add(0);
	OutFirstStep.Add(CenterCell);

	int32 Head = 0;
	while (Head < OutCells.Num())
	{
		const int32 Cell = OutCells[Head];
		const int32 Ring = OutRing[Head];
		const int32 FirstStep = OutFirstStep[Head];
		++Head;
		if (Ring >= MaxRings)
		{
			continue;
		}
		for (const int32 Neighbor : GetNeighbors(Cell))
		{
			if (VisitStamp[Neighbor] == Stamp)
			{
				continue;
			}
			VisitStamp[Neighbor] = Stamp;
			OutCells.Add(Neighbor);
			OutRing.Add(Ring + 1);
			OutFirstStep.Add(Ring == 0 ? Neighbor : FirstStep);
		}
	}
}

TConstArrayView<FEvoHexGrid::FSeenCell> FEvoHexGrid::GetRings(int32 CenterCell, int32 MaxRings) const
{
	if (!IsValidCell(CenterCell) || MaxRings < 0) { return {}; }
	if (RingCaches.Num() != Num()) { RingCaches.Reset(); RingCaches.SetNum(Num()); }
	FRingCache& Cache = RingCaches[CenterCell];
	if (Cache.Ends.Num() <= MaxRings)
	{
		TArray<int32> Cells, Rings, FirstSteps;
		GatherRings(CenterCell, MaxRings, Cells, Rings, FirstSteps);
		Cache.Cells.Reset(Cells.Num());
		Cache.Ends.Init(0, MaxRings + 1);
		for (int32 K = 0; K < Cells.Num(); ++K)
		{
			Cache.Cells.Add({ Cells[K], Rings[K], FirstSteps[K] });
			Cache.Ends[Rings[K]] = K + 1;
		}
		// Rings beyond the last cell of a tiny grid hold everything.
		for (int32 Ring = 1; Ring <= MaxRings; ++Ring) { Cache.Ends[Ring] = FMath::Max(Cache.Ends[Ring], Cache.Ends[Ring - 1]); }
	}
	return MakeArrayView(Cache.Cells.GetData(), Cache.Ends[MaxRings]);
}

void FEvoHexGrid::GatherCellsInRadius(int32 CenterCell, float RadiusInCells, TArray<int32>& OutCells, TArray<float>& OutWeights, float Softness) const
{
	OutCells.Reset();
	OutWeights.Reset();
	if (!IsValidCell(CenterCell))
	{
		return;
	}

	if (RadiusInCells < 0.5f)
	{
		OutCells.Add(CenterCell);
		OutWeights.Add(1.f);
		return;
	}

	TArray<int32> Cells, Rings, FirstSteps;
	GatherRings(CenterCell, FMath::CeilToInt(RadiusInCells) + 1, Cells, Rings, FirstSteps);

	const FVector3f& Center = CellCenters[CenterCell];
	const float MaxAngle = RadiusInCells * MeanCellAngle;
	const float Fade = FMath::Clamp(Softness, 0.f, 1.f);
	const float Core = 1.f - Fade;
	for (const int32 Cell : Cells)
	{
		const float Angle = FMath::Acos(FMath::Clamp(Center | CellCenters[Cell], -1.f, 1.f));
		if (Angle > MaxAngle + 0.3f * MeanCellAngle)
		{
			continue;
		}
		// Full strength in the core, cosine falloff to the edge.
		const float T = FMath::Clamp(Angle / FMath::Max(MaxAngle, KINDA_SMALL_NUMBER), 0.f, 1.f);
		const float Weight = T <= Core ? 1.f : 0.5f * (1.f + FMath::Cos(PI * (T - Core) / Fade));
		OutCells.Add(Cell);
		OutWeights.Add(FMath::Max(Weight, 0.15f));
	}
}
