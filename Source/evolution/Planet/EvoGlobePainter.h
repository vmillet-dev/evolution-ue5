// Evolution — the planet painted flat, for the small planet of the interface.

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"

class AEvoPlanet;
struct FEvoHexGrid;

/**
 * Longitude across, latitude down: the colour of the ground (woods and snow included) and, in alpha, the height around the water line
 * (0.5: the shore), so that the material of the globe draws a sharp coast from few texels. The coast is the one of the rendered relief.
 *
 * Painted on a worker thread from copies, a few tens of milliseconds of one thread when the world has changed: no second view of the planet,
 * no frame that waits.
 */
class EVOLUTION_API FEvoGlobePainter
{
public:
	static constexpr int32 Width = 512;
	static constexpr int32 Height = 256;

	~FEvoGlobePainter() { Wait(); }

	bool IsBusy() const { return Work.IsValid(); }
	/** Copies what it reads and starts painting. Woods: colour of the trees, which hide the ground as they close up. */
	void Start(const AEvoPlanet& Planet, const FLinearColor& Woods);
	/** Hands over the painting once, when it is done. */
	bool Collect(TArray<FColor>& Out);
	/** Nothing paints any more after this (the grid of the simulation is about to go). */
	void Wait() { if (Work.IsValid()) { Work.Wait(); Work.Reset(); } }

	/** Milliseconds the last painting took on its thread, and those of the game thread to start it. */
	float GetPaintMs() const { return Shared->PaintMs; }
	float GetStartMs() const { return StartMs; }

private:
	/** Kept from one painting to the next: what only depends on the grid, and the heights of the relief last painted. */
	struct FShared
	{
		TArray<FIntVector> Cells;
		TArray<FVector3f> Weights;
		TArray<uint8> Heights;
		int32 Relief = INDEX_NONE;
		float PaintMs = 0.f;
	};
	TSharedRef<FShared, ESPMode::ThreadSafe> Shared = MakeShared<FShared, ESPMode::ThreadSafe>();
	TFuture<TArray<FColor>> Work;
	TSharedPtr<const FEvoHexGrid> PaintedGrid;
	float StartMs = 0.f;
};
