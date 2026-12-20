// Evolution — shaping the planet during a game (phase 6B): brush, sculpting, stakes shown before a gesture, undo.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "EvoWorldEditTypes.generated.h"

/** What a sculpting brush does to the relief. */
UENUM(BlueprintType)
enum class EEvoSculptMode : uint8
{
	/** Adds (or removes, negative amount) height. */
	Offset		UMETA(DisplayName = "Raise or dig"),
	/** Brings the cells towards a reference altitude (plateaus, isthmuses, sea floors). */
	Flatten		UMETA(DisplayName = "Flatten"),
	/** Brings each cell towards the mean of its neighbours. */
	Smooth		UMETA(DisplayName = "Smooth")
};

/** The one brush shared by every editing tool. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoBrush
{
	GENERATED_BODY()

	/** In cells: 0 = a single cell, 12 = a region. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brush", meta = (ClampMin = "0", ClampMax = "12"))
	float Radius = 2.f;

	/** Multiplies what one pass changes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brush", meta = (ClampMin = "0.1", ClampMax = "3"))
	float Strength = 1.f;

	/** Share of the radius where the effect fades towards the edge (0 = hard edge). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brush", meta = (ClampMin = "0", ClampMax = "1"))
	float Softness = 0.5f;

	bool operator==(const FEvoBrush& Other) const { return Radius == Other.Radius && Strength == Other.Strength && Softness == Other.Softness; }
};

/** Cover (0..1 per cell) of one planted food or land feature. Allocated at the first planting. */
struct FEvoPlanting
{
	FName Id;
	/** Index in the food resources or in the land features of the simulation config (the other one is INDEX_NONE). */
	int32 Food = INDEX_NONE;
	int32 Feature = INDEX_NONE;
	TArray<float> Cover;
};

/** What a cell owes to the lasting settings of the world and to effects that will end (readout of a cell). */
struct FEvoCellSettings
{
	/** Lasting, set by the player. */
	float Temperature = 0.f;
	float Humidity = 0.f;
	/** Fading by themselves: rain or drought (half-life), heat of a fire or an eruption (half-life), richer or poorer soil. */
	float Rain = 0.f;
	float Heat = 0.f;
	float Soil = 0.f;
	float Mutation = 0.f;
};

/** One complete gesture on the relief (a held stroke, or a change of sea level): undone and redone as a whole. Saved. */
USTRUCT()
struct EVOLUTION_API FEvoTerrainStroke
{
	GENERATED_BODY()

	UPROPERTY() FText Label;
	UPROPERTY() TArray<int32> Cells;
	UPROPERTY() TArray<float> Before;
	UPROPERTY() TArray<float> After;
	UPROPERTY() float SeaBefore = 0.f;
	UPROPERTY() float SeaAfter = 0.f;
	/** Divine energy to give back (levels where editing costs energy). */
	UPROPERTY() float Cost = 0.f;

	/** Real time of the last pass (old undo window of the levels without free editing), and index of the cells. */
	double Time = 0.0;
	TMap<int32, int32> Index;
	bool IsSeaLevel() const { return SeaBefore != SeaAfter; }
};

/**
 * What a gesture is about to touch (phase 6B): the real footprint, the altitudes before and after one pass, the cells
 * that change medium, who lives there and which resources are concerned. Facts of the moment, never a forecast.
 */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoStakes
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Stakes") TArray<int32> Cells;
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") TArray<float> Weights;

	/** Cells the next pass drowns or brings out of the sea, and those crossing the impassable ridge altitude. */
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") TArray<int32> Submerged;
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") TArray<int32> Emerged;
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") TArray<int32> Closed;
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") TArray<int32> Opened;

	/** Relief of the centre cell and extremes of the footprint (normalised altitudes). */
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") bool bRelief = false;
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") float CentreBefore = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") float CentreAfter = 0.f;

	/** Connected lands of the planet before and after (cutting or joining them opens or closes passages). */
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") int32 LandsBefore = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") int32 LandsAfter = 0;

	/** Living animals of the footprint, in all and per species (largest first); those standing on cells about to drown. */
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") int32 Animals = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") int32 Exposed = 0;
	TArray<TPair<int32, int32>> Populations;

	/** Extra facts written by the actions of the tool (temperature now and target, density, duration...). */
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") TArray<FText> Facts;

	/** Consequences that may follow, worded as possibilities. */
	UPROPERTY(BlueprintReadWrite, Category = "Stakes") TArray<FText> Possible;

	bool ChangesMedium() const { return Submerged.Num() + Emerged.Num() + Closed.Num() + Opened.Num() > 0; }
};
