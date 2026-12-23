// Evolution — the planet painted flat, for the small planet of the interface.

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"

class AEvoPlanet;
class UEvoSimulationSubsystem;
class UTexture2D;
struct FEvoHexGrid;

/** What a globe is painted from, copied: the world can change or go meanwhile, and it can come from the disk. */
struct FEvoGlobeSource
{
	TSharedPtr<const FEvoHexGrid> Grid;
	/** Each cell seen from afar, its woods and its snow included; how high it stands (0: the sea). */
	TArray<FLinearColor> Ground;
	TArray<float> Altitudes;
	bool IsSet() const { return Grid.IsValid() && Ground.Num() > 0 && Ground.Num() == Altitudes.Num(); }
};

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
	/** Texels across; half as many down. 512 for the small planet, more for a globe that fills the screen (its rows are then shared between threads). */
	explicit FEvoGlobePainter(int32 InWidth = 512) : Width(InWidth), Height(InWidth / 2) {}
	~FEvoGlobePainter() { Wait(); }
	int32 GetWidth() const { return Width; }
	int32 GetHeight() const { return Height; }

	bool IsBusy() const { return Work.IsValid(); }
	/** Copies what it reads and starts painting. Woods: colour of the trees, which hide the ground as they close up. */
	void Start(const AEvoPlanet& Planet, const FLinearColor& Woods);
	/** The same for a world that is not on the screen: with the sizes and the colours of a planet that is. Its relief is made on the worker thread. */
	void StartFrom(const UEvoSimulationSubsystem& World, const AEvoPlanet& Like, const FLinearColor& Woods);
	void StartFrom(FEvoGlobeSource&& Source, const AEvoPlanet& Like);
	/** Copies what a globe needs from a world. Like: a planet on the screen, for the colours of the grounds. False: there is no world. */
	static bool Read(const UEvoSimulationSubsystem& World, const AEvoPlanet& Like, const FLinearColor& Woods, FEvoGlobeSource& Out);
	/** The painting as a texture: longitude goes round. */
	static UTexture2D* MakeMap(const TArray<FColor>& Pixels, int32 Width, int32 Height);
	/** Colour of the trees seen from afar. */
	static FLinearColor GetWoods() { return FLinearColor(0.035f, 0.115f, 0.018f); }
	/** Hands over the painting once, when it is done. */
	bool Collect(TArray<FColor>& Out);
	/** Nothing paints any more after this (the grid of the simulation is about to go). */
	void Wait() { if (Work.IsValid()) { Work.Wait(); Work.Reset(); } }

	/** Milliseconds the last painting took on its thread, and those of the game thread to start it. */
	float GetPaintMs() const { return Shared->PaintMs; }
	float GetStartMs() const { return StartMs; }

private:
	void Paint(FEvoGlobeSource&& Source, const AEvoPlanet& Like, bool bOwnRelief, double Begin);

	int32 Width;
	int32 Height;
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
