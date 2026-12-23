// Evolution — the planet painted flat.

#include "Planet/EvoGlobePainter.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"

void FEvoGlobePainter::Start(const AEvoPlanet& Planet, const FLinearColor& Woods)
{
	if (const UEvoSimulationSubsystem* Simulation = Planet.GetSimulation()) { Paint(*Simulation, Planet, Woods, false); }
}

void FEvoGlobePainter::StartFrom(const UEvoSimulationSubsystem& World, const AEvoPlanet& Like, const FLinearColor& Woods) { Paint(World, Like, Woods, true); }

void FEvoGlobePainter::Paint(const UEvoSimulationSubsystem& World, const AEvoPlanet& Planet, const FLinearColor& Woods, bool bOwnRelief)
{
	const UEvoSimulationSubsystem* Simulation = &World;
	const UEvoPlanetTerrainComponent* Terrain = Planet.GetTerrain();
	if (IsBusy() || !Simulation->HasWorld() || !Terrain || (!bOwnRelief && !Terrain->GetSurface().IsValid())) { return; }
	const TSharedPtr<const FEvoHexGrid> Grid = Simulation->ShareGrid();
	const double Begin = FPlatformTime::Seconds();

	const int32 N = Grid->Num();
	TArray<FLinearColor> Ground;
	Ground.SetNumUninitialized(N);
	const TArray<float>& Altitudes = Simulation->GetAltitudes();
	const TArray<float>& Trees = Simulation->GetTreeCover();
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		// Sea cells too, as beaches: a stretch of shore can stand in one of them.
		float Snow = 0.f;
		FLinearColor Colour = Altitudes[Cell] < 0.f ? Simulation->GetBiomeSet()->Get(EEvoBiome::Coast).BareColor : Terrain->GetNaturalGround(*Simulation, Cell, Snow);
		if (Altitudes[Cell] >= 0.f && Trees.IsValidIndex(Cell)) { Colour = FMath::Lerp(Colour, Woods, 0.8f * FMath::Clamp(Trees[Cell], 0.f, 1.f)); }
		Ground[Cell] = FMath::Lerp(Colour, FLinearColor(0.82f, 0.88f, 0.92f), Snow);
	}
	if (PaintedGrid != Grid)
	{
		Shared->Cells.Reset();
		Shared->Relief = INDEX_NONE;
		PaintedGrid = Grid;
	}

	TArray<float> Radii;
	if (bOwnRelief)
	{
		Radii.SetNumUninitialized(N);
		for (int32 Cell = 0; Cell < N; ++Cell) { Radii[Cell] = Planet.AltitudeToRadius(Altitudes[Cell]); }
	}

	Work = Async(EAsyncExecution::ThreadPool, [Shared = Shared, Grid, Ground = MoveTemp(Ground), Surface = bOwnRelief ? FEvoTerrainSurface() : Terrain->GetSurface(), Water = Planet.GetWaterRadius(), Radii = MoveTemp(Radii),
		Settings = Terrain->GetSurfaceSettings(), Around = Planet.PlanetRadius, Shore = Planet.AltitudeToRadius(0.f), Relief = Planet.PlanetRadius * Planet.ReliefHeight, Width = Width, Height = Height]() mutable
	{
		const double Begin = FPlatformTime::Seconds();
		FShared& S = *Shared;
		const bool bOwn = !Radii.IsEmpty();
		if (bOwn) { Surface.Build(*Grid, Radii, Around, Shore, Relief, Water, Settings); }
		const bool bCells = S.Cells.IsEmpty(), bRelief = bOwn || S.Relief != Surface.GetVersion() || S.Heights.Num() != Width * Height;
		if (bCells) { S.Cells.SetNumUninitialized(Width * Height); S.Weights.SetNumUninitialized(Width * Height); }
		S.Heights.SetNumUninitialized(Width * Height);
		TArray<FColor> Out;
		Out.SetNumUninitialized(Width * Height);
		ParallelFor(Height, [&](int32 Y)
		{
			int32 Cell = 0;
			float SinLat, CosLat;
			FMath::SinCos(&SinLat, &CosLat, (Y + 0.5f) / Height * UE_PI);
			for (int32 X = 0; X < Width; ++X)
			{
				const int32 T = Y * Width + X;
				if (bCells || bRelief)
				{
					float SinLon, CosLon;
					FMath::SinCos(&SinLon, &CosLon, ((X + 0.5f) / Width - 0.5f) * UE_TWO_PI);
					const FVector3f Dir(CosLon * SinLat, SinLon * SinLat, CosLat);
					Cell = bCells ? Grid->FindNearestCell(Dir, Cell) : S.Cells[T].X;
					if (bCells) { Surface.TopWeights(Dir, Cell, S.Cells[T], S.Weights[T]); }
					// Steep around the water line, still telling the depths apart.
					const float Above = Surface.Evaluate(Dir, Cell) - Water;
					S.Heights[T] = uint8(FMath::Clamp(FMath::RoundToInt(127.5f + 127.5f * Above / (FMath::Abs(Above) + 60.f)), 0, 255));
				}
				const FIntVector& C = S.Cells[T];
				const FVector3f& W = S.Weights[T];
				FColor Texel = (Ground[C.X] * W.X + Ground[C.Y] * W.Y + Ground[C.Z] * W.Z).ToFColor(true);
				Texel.A = S.Heights[T];
				Out[T] = Texel;
			}
		}, Width < 1024 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);
		S.Relief = bOwn ? INDEX_NONE : Surface.GetVersion();
		S.PaintMs = float((FPlatformTime::Seconds() - Begin) * 1000.);
		return Out;
	});
	StartMs = float((FPlatformTime::Seconds() - Begin) * 1000.);
}

bool FEvoGlobePainter::Collect(TArray<FColor>& Out)
{
	if (!Work.IsValid() || !Work.IsReady()) { return false; }
	Out = Work.Consume();
	return true;
}
