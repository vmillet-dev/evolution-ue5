// Evolution — the planet painted flat.

#include "Planet/EvoGlobePainter.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "Engine/Texture2D.h"

void FEvoGlobePainter::Start(const AEvoPlanet& Planet, const FLinearColor& Woods)
{
	const double Begin = FPlatformTime::Seconds();
	FEvoGlobeSource Source;
	const UEvoSimulationSubsystem* Simulation = Planet.GetSimulation();
	if (!IsBusy() && Simulation && Planet.GetTerrain() && Planet.GetTerrain()->GetSurface().IsValid() && Read(*Simulation, Planet, Woods, Source)) { Paint(MoveTemp(Source), Planet, false, Begin); }
}

void FEvoGlobePainter::StartFrom(const UEvoSimulationSubsystem& World, const AEvoPlanet& Like, const FLinearColor& Woods)
{
	const double Begin = FPlatformTime::Seconds();
	FEvoGlobeSource Source;
	if (!IsBusy() && Read(World, Like, Woods, Source)) { Paint(MoveTemp(Source), Like, true, Begin); }
}

void FEvoGlobePainter::StartFrom(FEvoGlobeSource&& Source, const AEvoPlanet& Like)
{
	if (!IsBusy() && Source.IsSet() && Like.GetTerrain()) { Paint(MoveTemp(Source), Like, true, FPlatformTime::Seconds()); }
}

bool FEvoGlobePainter::Read(const UEvoSimulationSubsystem& World, const AEvoPlanet& Like, const FLinearColor& Woods, FEvoGlobeSource& Out)
{
	const UEvoPlanetTerrainComponent* Terrain = Like.GetTerrain();
	if (!World.HasWorld() || !Terrain) { return false; }
	Out.Grid = World.ShareGrid();
	Out.Altitudes = World.GetAltitudes();
	const int32 N = Out.Grid->Num();
	Out.Ground.SetNumUninitialized(N);
	const TArray<float>& Trees = World.GetTreeCover();
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		// Sea cells too, as beaches: a stretch of shore can stand in one of them.
		float Snow = 0.f;
		FLinearColor Colour = Out.Altitudes[Cell] < 0.f ? World.GetBiomeSet()->Get(EEvoBiome::Coast).BareColor : Terrain->GetNaturalGround(World, Cell, Snow);
		if (Out.Altitudes[Cell] >= 0.f && Trees.IsValidIndex(Cell)) { Colour = FMath::Lerp(Colour, Woods, 0.8f * FMath::Clamp(Trees[Cell], 0.f, 1.f)); }
		Out.Ground[Cell] = FMath::Lerp(Colour, FLinearColor(0.82f, 0.88f, 0.92f), Snow);
	}
	return true;
}

void FEvoGlobePainter::Paint(FEvoGlobeSource&& Source, const AEvoPlanet& Planet, bool bOwnRelief, double Begin)
{
	const UEvoPlanetTerrainComponent* Terrain = Planet.GetTerrain();
	const TSharedPtr<const FEvoHexGrid> Grid = Source.Grid;
	const TArray<float>& Altitudes = Source.Altitudes;
	const int32 N = Grid->Num();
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

	Work = Async(EAsyncExecution::ThreadPool, [Shared = Shared, Grid, Ground = MoveTemp(Source.Ground), Surface = bOwnRelief ? FEvoTerrainSurface() : Terrain->GetSurface(), Water = Planet.GetWaterRadius(), Radii = MoveTemp(Radii),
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

UTexture2D* FEvoGlobePainter::MakeMap(const TArray<FColor>& Pixels, int32 Width, int32 Height)
{
	if (Pixels.Num() != Width * Height) { return nullptr; }
	UTexture2D* Map = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
	if (!Map) { return nullptr; }
	Map->SRGB = true;
	Map->Filter = TF_Bilinear;
	Map->AddressX = TA_Wrap;
	Map->AddressY = TA_Clamp;
	Map->NeverStream = true;
	FMemory::Memcpy(Map->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	Map->GetPlatformData()->Mips[0].BulkData.Unlock();
	Map->UpdateResource();
	return Map;
}

bool FEvoGlobePainter::Collect(TArray<FColor>& Out)
{
	if (!Work.IsValid() || !Work.IsReady()) { return false; }
	Out = Work.Consume();
	return true;
}
