// Evolution — smooth terrain surface.

#include "Planet/EvoTerrainSurface.h"
#include "Simulation/EvoHexGrid.h"

namespace EvoSurfacePrivate
{
	static float Hash3(int32 X, int32 Y, int32 Z)
	{
		uint32 H = uint32(X) * 0x8da6b343u ^ uint32(Y) * 0xd8163841u ^ uint32(Z) * 0xcb1ab31fu;
		H ^= H >> 13; H *= 0x5bd1e995u; H ^= H >> 15;
		return float(H & 0xFFFFFF) / float(0xFFFFFF);
	}

	/** Trilinear value noise in 0..1. */
	static float ValueNoise(const FVector3f& P)
	{
		const int32 X = FMath::FloorToInt(P.X), Y = FMath::FloorToInt(P.Y), Z = FMath::FloorToInt(P.Z);
		float FX = P.X - X, FY = P.Y - Y, FZ = P.Z - Z;
		FX = FX * FX * (3.f - 2.f * FX); FY = FY * FY * (3.f - 2.f * FY); FZ = FZ * FZ * (3.f - 2.f * FZ);
		const float A = FMath::Lerp(Hash3(X, Y, Z), Hash3(X + 1, Y, Z), FX);
		const float B = FMath::Lerp(Hash3(X, Y + 1, Z), Hash3(X + 1, Y + 1, Z), FX);
		const float C = FMath::Lerp(Hash3(X, Y, Z + 1), Hash3(X + 1, Y, Z + 1), FX);
		const float D = FMath::Lerp(Hash3(X, Y + 1, Z + 1), Hash3(X + 1, Y + 1, Z + 1), FX);
		return FMath::Lerp(FMath::Lerp(A, B, FY), FMath::Lerp(C, D, FY), FZ);
	}

	/** Fractal noise, roughly in -1..1. */
	static float Fbm(FVector3f P, int32 Octaves)
	{
		float Sum = 0.f, Amp = 1.f, Norm = 0.f;
		for (int32 O = 0; O < Octaves; ++O)
		{
			Sum += (ValueNoise(P) * 2.f - 1.f) * Amp;
			Norm += Amp;
			Amp *= 0.5f;
			P = P * 2.07f + FVector3f(13.1f, 7.7f, 3.3f);
		}
		return Sum / Norm * 1.6f;
	}

	static void TangentBasis(const FVector3f& Up, FVector3f& OutT1, FVector3f& OutT2)
	{
		const FVector3f Ref = FMath::Abs(Up.Z) < 0.9f ? FVector3f(0.f, 0.f, 1.f) : FVector3f(1.f, 0.f, 0.f);
		OutT1 = FVector3f::CrossProduct(Ref, Up).GetSafeNormal();
		OutT2 = FVector3f::CrossProduct(Up, OutT1);
	}
}

void FEvoTerrainSurface::Build(const FEvoHexGrid& InGrid, TConstArrayView<float> CellRadius, float InPlanetRadius, float InLandRadius, float InReliefWorld,
	float InWaterRadius, const FEvoTerrainSurfaceSettings& Settings)
{
	const int32 N = InGrid.Num();
	if (N == 0 || CellRadius.Num() != N)
	{
		Controls.Reset();
		return;
	}
	Params = Settings;
	PlanetRadius = InPlanetRadius;
	LandRadius = InLandRadius;
	ReliefWorld = FMath::Max(InReliefWorld, 1.f);
	WaterRadius = InWaterRadius;
	KernelRadius = FMath::Max(0.5f, Settings.SmoothRadius) * InGrid.GetMeanCellAngle();
	InvKernelRadius = 1.f / KernelRadius;

	// Support of each cell: its two rings of neighbours (enough for any point of the cell with a kernel under ~1.9 spacings).
	if (Grid != &InGrid || GridCells != N || SupportOffsets.Num() != N + 1)
	{
		Grid = &InGrid;
		GridCells = N;
		SupportOffsets.SetNumUninitialized(N + 1);
		SupportCells.Reset();
		Centers.SetNumUninitialized(N);
		TArray<int32> Cells, Rings, FirstSteps;
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			Centers[Cell] = InGrid.GetCellCenter(Cell);
			SupportOffsets[Cell] = SupportCells.Num();
			InGrid.GatherRings(Cell, 2, Cells, Rings, FirstSteps);
			SupportCells.Append(Cells);
		}
		SupportOffsets[N] = SupportCells.Num();
	}

	// Controls solved so that the blend passes through each cell's radius at its centre (Jacobi, the own weight dominates).
	Controls = TArray<float>(CellRadius.GetData(), N);
	TArray<float> Blend;
	Blend.SetNumUninitialized(N);
	for (int32 Iteration = 0; Iteration < 10; ++Iteration)
	{
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			Blend[Cell] = EvaluateSmooth(Centers[Cell], Cell);
		}
		float MaxError = 0.f;
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			const float Error = CellRadius[Cell] - Blend[Cell];
			Controls[Cell] += Error;
			MaxError = FMath::Max(MaxError, FMath::Abs(Error));
		}
		if (MaxError < 0.01f)
		{
			break;
		}
	}
	++Version;
}

float FEvoTerrainSurface::Kernel(float ChordDistance) const
{
	const float T = ChordDistance * InvKernelRadius;
	if (T >= 1.f)
	{
		return 0.f;
	}
	const float OneMinus = 1.f - T;
	const float Sq = OneMinus * OneMinus;
	return Sq * Sq * (4.f * T + 1.f);
}

float FEvoTerrainSurface::EvaluateSmooth(const FVector3f& Dir, int32 Cell) const
{
	if (!Controls.IsValidIndex(Cell))
	{
		return PlanetRadius;
	}
	const float RadiusSq = KernelRadius * KernelRadius;
	float Sum = 0.f, WeightSum = 0.f;
	for (const int32 Other : GetSupport(Cell))
	{
		const float DistSq = FMath::Max(0.f, 2.f - 2.f * FVector3f::DotProduct(Centers[Other], Dir));
		if (DistSq < RadiusSq)
		{
			const float W = Kernel(FMath::Sqrt(DistSq));
			Sum += W * Controls[Other];
			WeightSum += W;
		}
	}
	return WeightSum > KINDA_SMALL_NUMBER ? Sum / WeightSum : Controls[Cell];
}

float FEvoTerrainSurface::Detail(const FVector3f& Dir, float Smooth) const
{
	using namespace EvoSurfacePrivate;
	if (Smooth <= WaterRadius || (Params.DetailAmplitude <= 0.f && Params.MountainDetail <= 0.f))
	{
		return 0.f;
	}
	// No detail at the shore (coastlines stay where the cells put them), full detail inland.
	const float ShoreT = FMath::Clamp((Smooth - WaterRadius - 0.02f * ReliefWorld) / (LandRadius - WaterRadius + 0.14f * ReliefWorld), 0.f, 1.f);
	const float Shore = ShoreT * ShoreT * (3.f - 2.f * ShoreT);
	if (Shore <= 0.f)
	{
		return 0.f;
	}
	const float High = FMath::Clamp((Smooth - LandRadius) / ReliefWorld, 0.f, 1.f);
	const FVector3f P = Dir * Params.DetailFrequency;
	const float Hills = Fbm(P, 3);
	float Value = Params.DetailAmplitude * Hills;
	if (Params.MountainDetail > 0.f && High > 0.3f)
	{
		const float MountainT = FMath::Clamp((High - 0.3f) / 0.45f, 0.f, 1.f);
		float Ridge = 1.f - FMath::Abs(Fbm(P * 2.3f + FVector3f(5.2f, 1.3f, 9.1f), 3) * 0.7f);
		Ridge = Ridge * Ridge;
		Value += Params.MountainDetail * MountainT * MountainT * (3.f - 2.f * MountainT) * (Ridge - 0.45f) * 1.6f;
	}
	// Never below the water line: land cells stay land.
	return FMath::Max(Value * Shore * ReliefWorld, -(Smooth - WaterRadius) * 0.7f);
}

float FEvoTerrainSurface::Evaluate(const FVector3f& Dir, int32 Cell) const
{
	const float Smooth = EvaluateSmooth(Dir, Cell);
	return Smooth + Detail(Dir, Smooth);
}

FVector3f FEvoTerrainSurface::EvaluateNormal(const FVector3f& Dir, int32 Cell, float Radius, float Step) const
{
	FVector3f T1, T2;
	EvoSurfacePrivate::TangentBasis(Dir, T1, T2);
	const FVector3f D1 = (Dir + T1 * Step).GetSafeNormal();
	const FVector3f D2 = (Dir + T2 * Step).GetSafeNormal();
	const FVector3f D3 = (Dir - T1 * Step).GetSafeNormal();
	const FVector3f D4 = (Dir - T2 * Step).GetSafeNormal();
	const FVector3f P1 = D1 * Evaluate(D1, Cell), P2 = D2 * Evaluate(D2, Cell);
	const FVector3f P3 = D3 * Evaluate(D3, Cell), P4 = D4 * Evaluate(D4, Cell);
	FVector3f Normal = FVector3f::CrossProduct(P1 - P3, P2 - P4).GetSafeNormal();
	if (FVector3f::DotProduct(Normal, Dir) < 0.f)
	{
		Normal = -Normal;
	}
	return Normal.IsNearlyZero() ? Dir : Normal;
}

void FEvoTerrainSurface::TopWeights(const FVector3f& Dir, int32 Cell, FIntVector& OutCells, FVector3f& OutWeights) const
{
	OutCells = FIntVector(Cell, Cell, Cell);
	OutWeights = FVector3f(1.f, 0.f, 0.f);
	if (!Controls.IsValidIndex(Cell))
	{
		return;
	}
	const float RadiusSq = KernelRadius * KernelRadius;
	float Best[3] = { 0.f, 0.f, 0.f };
	int32 BestCell[3] = { Cell, Cell, Cell };
	for (const int32 Other : GetSupport(Cell))
	{
		const float DistSq = FMath::Max(0.f, 2.f - 2.f * FVector3f::DotProduct(Centers[Other], Dir));
		if (DistSq >= RadiusSq)
		{
			continue;
		}
		const float W = Kernel(FMath::Sqrt(DistSq));
		if (W > Best[2])
		{
			int32 Slot = 2;
			while (Slot > 0 && W > Best[Slot - 1])
			{
				Best[Slot] = Best[Slot - 1];
				BestCell[Slot] = BestCell[Slot - 1];
				--Slot;
			}
			Best[Slot] = W;
			BestCell[Slot] = Other;
		}
	}
	const float Sum = Best[0] + Best[1] + Best[2];
	if (Sum > KINDA_SMALL_NUMBER)
	{
		OutCells = FIntVector(BestCell[0], BestCell[1], BestCell[2]);
		OutWeights = FVector3f(Best[0], Best[1], Best[2]) / Sum;
	}
}
