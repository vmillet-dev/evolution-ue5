// Evolution — what the player has set for good, cell by cell: the wind, the weather, the ground.

#pragma once

#include "CoreMinimal.h"

struct FEvoModelLayer;
struct FEvoSubstrateKind;

/**
 * A lasting wind factor (1: as the belts blow), a tendency of the weather (-1 clear to 1 wet) and shares of painted ground. A layer nobody has touched does not exist,
 * and one brought back to its neutral value everywhere disappears: the planet then reads as untouched. Saved with the game and with the models of planets.
 */
class EVOLUTION_API FEvoCellLevers
{
public:
	float GetWind(int32 Cell) const { return Wind.IsValidIndex(Cell) ? Wind[Cell] : 1.f; }
	float GetWeather(int32 Cell) const { return Weather.IsValidIndex(Cell) ? Weather[Cell] : 0.f; }
	float GetGround(int32 Kind, int32 Cell) const { return Ground.IsValidIndex(Kind) && Ground[Kind].IsValidIndex(Cell) ? Ground[Kind][Cell] : 0.f; }

	/** Whole layers, for who reads every cell. Empty: untouched. */
	const TArray<float>& GetWindLayer() const { return Wind; }
	const TArray<float>& GetWeatherLayer() const { return Weather; }
	/** One per kind of ground (no layer at all, or empty ones, for those nobody has painted). */
	const TArray<TArray<float>>& GetGroundLayers() const { return Ground; }

	/** Moves the cells towards a target: Share of the gap per pass, times the weight of the cell (1 without weights). */
	void MoveWind(int32 NumCells, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share);
	void MoveWeather(int32 NumCells, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, float Target, float Share);
	/** The share of a kind moves towards Amount and the others give way; INDEX_NONE gives the ground back to nature. */
	void PaintGround(int32 NumCells, int32 NumKinds, TConstArrayView<int32> Cells, TConstArrayView<float> Weights, int32 Kind, float Amount, float Share);
	void Clear();

	/** By name ("Wind", "Weather", "Ground.<kind>"), only those touched. A kind the rules no longer have is forgotten when it is read back. */
	void Capture(TConstArrayView<FEvoSubstrateKind> Kinds, TArray<FEvoModelLayer>& Out) const;
	void Restore(TConstArrayView<FEvoSubstrateKind> Kinds, TConstArrayView<FEvoModelLayer> In, int32 NumCells);

private:
	TArray<float> Wind;
	TArray<float> Weather;
	TArray<TArray<float>> Ground;
};
