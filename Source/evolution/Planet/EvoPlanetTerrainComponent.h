// Evolution — faceted low poly terrain made of 20 chunks (one per icosahedron face).

#pragma once

#include "CoreMinimal.h"
#include "Planet/EvoGeneratedMeshComponent.h"
#include "Core/EvoTypes.h"
#include "EvoPlanetTerrainComponent.generated.h"

struct FEvoHexGrid;
class AEvoPlanet;
class UMaterialInstanceDynamic;

/** Colour ramp used by heatmaps. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoColorRamp
{
	GENERATED_BODY()

	/** Evenly spaced colour stops from Min to Max. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ramp")
	TArray<FLinearColor> Stops;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ramp")
	float Min = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ramp")
	float Max = 1.f;

	FLinearColor Evaluate(float Value) const;
};

/**
 * Each cell is a fan of flat-shaded triangles from its centre to its corners. Corner heights are
 * the average of the three surrounding cells, so the relief is continuous and soft. Only the
 * chunks whose relief changed are rebuilt; colours are refreshed a few times per second.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoPlanetTerrainComponent : public UEvoGeneratedMeshComponent
{
	GENERATED_BODY()

public:
	UEvoPlanetTerrainComponent(const FObjectInitializer& ObjectInitializer);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void SetHeatmapMode(EEvoHeatmapMode Mode);
	EEvoHeatmapMode GetHeatmapMode() const { return HeatmapMode; }

	/** Builds geometry and colours from raw data (editor preview). */
	void BuildPreview(const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes);

	/** Real seconds between colour refreshes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	float ColorRefreshInterval = 0.2f;

	/** Per-facet brightness variation (gem-like low poly look). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain", meta = (ClampMin = "0", ClampMax = "0.3"))
	float FacetJitter = 0.07f;

	/** Per-cell brightness and warmth variation (organic patchwork). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain", meta = (ClampMin = "0", ClampMax = "0.4"))
	float CellJitter = 0.12f;

	/** Cold cells are dusted with frost below this temperature (instant feedback when cooling). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	float FrostStartTemperature = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	float FrostFullTemperature = -12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	FLinearColor FrostColor = FLinearColor(0.82f, 0.9f, 0.97f);

	/** Material scalar set to 1 while a heatmap is displayed (emissive boost, cell outlines). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FName HeatmapParameterName = TEXT("HeatmapAmount");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp TemperatureRamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp HumidityRamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp FoodRamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp DensityRamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FLinearColor HeatmapWaterColor = FLinearColor(0.02f, 0.04f, 0.09f);

protected:
	virtual void OnRegister() override;

private:
	struct FChunkMesh
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		TArray<FLinearColor> Colors;
		TArray<int32> VertexCell;	// owning cell
		TArray<int32> VertexCorner;	// corner index, INDEX_NONE for the centre vertex
		TArray<float> FacetShade;	// per-vertex brightness factor (same for the 3 vertices of a facet)
		bool bCreated = false;
	};

	AEvoPlanet* GetPlanet() const;
	void BuildChunkGeometry(int32 Chunk, const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes);
	void ComputeCornerRadii(const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes);
	void ComputeCellColors();
	void ApplyColors(bool bAllChunks);
	void SubmitChunk(int32 Chunk);
	void EnsureMaterialInstance();

	TArray<FChunkMesh> Chunks;
	TArray<float> CornerRadius;
	TArray<FLinearColor> CellColors;

	EEvoHeatmapMode HeatmapMode = EEvoHeatmapMode::None;
	int32 BuiltWorldGeneration = INDEX_NONE;
	TArray<int32> BuiltChunkVersions;
	int64 LastColoredStep = -1;
	float ColorTimer = 0.f;
	bool bColorsDirty = true;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MaterialInstance;
};
