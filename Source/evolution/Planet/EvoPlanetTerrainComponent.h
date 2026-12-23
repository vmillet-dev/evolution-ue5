// Evolution — smooth planet terrain made of 20 chunks (one per icosahedron face).

#pragma once

#include "CoreMinimal.h"
#include "Planet/EvoGeneratedMeshComponent.h"
#include "Planet/EvoTerrainSurface.h"
#include "Core/EvoTypes.h"
#include "EvoPlanetTerrainComponent.generated.h"

struct FEvoHexGrid;
class AEvoPlanet;
class UEvoSimulationSubsystem;
class UMaterialInstanceDynamic;

/**
 * Each cell is a fan of triangles from its centre to its corners, every fan triangle subdivided
 * into a finer grid whose vertices sit on the smooth terrain surface (FEvoTerrainSurface): soft
 * hills, curved coastlines and smooth normals, while each cell centre keeps the cell's altitude.
 * Vertex colours blend the cells (biome colour, heatmaps); their alpha carries the snow cover that
 * the material turns into snowfields on gentle slopes. Only the chunks whose relief changed are
 * rebuilt; colours are refreshed a few times per second.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoPlanetTerrainComponent : public UEvoGeneratedMeshComponent
{
	GENERATED_BODY()

public:
	UEvoPlanetTerrainComponent(const FObjectInitializer& ObjectInitializer);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Index in UEvoSimulationSubsystem::GetHeatmapLayers() (0 = biomes). */
	/** Of every vertex and triangle as they were built (checks). */
	uint32 GetGeometryPrint() const;

	void SetHeatmapLayer(int32 LayerIndex);
	int32 GetHeatmapLayer() const { return HeatmapLayer; }

	/** Builds geometry and colours from raw data (editor preview). */
	void BuildPreview(const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes);

	/** Rendered ground radius in a direction (planet space, unit vector) inside or next to Cell; negative before the first build. */
	float GetSurfaceRadius(const FVector& LocalDir, int32 Cell) const;

	/** Changes whenever the rendered relief changes (cached heights of other visuals must be refreshed). */
	int32 GetSurfaceVersion() const { return Surface.GetVersion(); }

	/**
	 * A point of the rendered ground inside Cell, in planet space, exactly on the drawn triangles: Sector (0..1) picks one
	 * of the cell's fan triangles, A and B (0..1) a uniform point in it. Gives the position, the smooth normal and the
	 * current vertex colour (alpha: snow cover, 0 while a heatmap is shown). False while the cell has no geometry.
	 */
	bool SampleCell(int32 Cell, float Sector, float A, float B, FVector& OutPosition, FVector& OutNormal, FLinearColor& OutColor) const;

	/** True while a heatmap replaces the biome colours. */
	bool IsShowingHeatmap() const { return ActiveLayer.Source != EEvoHeatmapSource::Biomes; }

	/** Shape of the rendered relief (copied by the painter of the small planet). */
	const FEvoTerrainSurface& GetSurface() const { return Surface; }
	/** How this relief is made out of the altitudes, for a globe painted apart. */
	FEvoTerrainSurfaceSettings GetSurfaceSettings() const;

	/** Natural colour of a land cell, whatever map is shown, and its snow cover (0..1). */
	FLinearColor GetNaturalGround(const UEvoSimulationSubsystem& Simulation, int32 Cell, float& OutSnow) const;

	/** The map shown (its source and key), read by the wind arrows. */
	const FEvoHeatmapLayer& GetActiveLayer() const { return ActiveLayer; }

	/**
	 * Colours of a map from its least to its most, exactly as they are painted (the legend shows the same), and whether the relief stays in
	 * grey where there is nothing. False for the planet as it is and for the maps painted by kinds (weather, ground, health).
	 */
	bool GetRamp(const FEvoHeatmapLayer& Layer, FEvoColorRamp& OutRamp, bool& bOutOverRelief) const;

	/** Real seconds between colour refreshes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	float ColorRefreshInterval = 0.35f;

	/**
	 * Real seconds over which a colour refresh sends the chunks to the graphics card, a few per frame (0: all in one frame, which
	 * then takes 10 to 15 ms). Changes made by the player and map switches always show at once.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain", meta = (ClampMin = "0"))
	float ColorRefreshSpread = 0.2f;

	/** Each fan triangle of a cell is split into this many rows (finer coastlines and slopes, more vertices). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Shape", meta = (ClampMin = "1", ClampMax = "8"))
	int32 CellSubdivisions = 4;

	/** Radius of the smoothing between cells, in cell spacings (about 1.3: soft relief, cell centres keep their altitude). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Shape", meta = (ClampMin = "0.8", ClampMax = "1.8"))
	float SmoothRadius = 1.35f;

	/** Rolling hills on land, as a fraction of the relief height (faded out at the shore). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Shape", meta = (ClampMin = "0", ClampMax = "0.5"))
	float DetailAmplitude = 0.15f;

	/** Size of the hills: features per planet radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Shape", meta = (ClampMin = "1", ClampMax = "40"))
	float DetailFrequency = 9.f;

	/** Ridges and peaks on high ground, as a fraction of the relief height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Shape", meta = (ClampMin = "0", ClampMax = "0.8"))
	float MountainDetail = 0.3f;

	/** Per-cell brightness and warmth variation (organic patchwork). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain", meta = (ClampMin = "0", ClampMax = "0.4"))
	float CellJitter = 0.08f;

	/** Cold cells start to get snow below this temperature (instant feedback when cooling). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	float FrostStartTemperature = 2.f;

	/** Full snow cover below this temperature (steep slopes still show their rock). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	float FrostFullTemperature = -12.f;

	/** Material scalar set to 1 while a heatmap is displayed (emissive boost, cell outlines). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FName HeatmapParameterName = TEXT("HeatmapAmount");

	/** Heatmaps blend neighbouring cells with weights raised to this power (high: crisp cells). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps", meta = (ClampMin = "1", ClampMax = "16"))
	float HeatmapSharpness = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp FoodRamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp DensityRamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp PredatorRamp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp MutationRamp;

	/** Tree cover 0..1 (the canopy starts at the simulation's MinCanopyCover). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp TreeRamp;

	/** Fields of the world (phase 7E): light, wind, noise, scents, body heat, 0..1. Weather and ground have their own colours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	FEvoColorRamp FieldRamp;

	/** Weather map, over the relief: fog, rain, storm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	TArray<FLinearColor> SkyColors = { FLinearColor(0.15f, 0.19f, 0.26f), FLinearColor(0.02f, 0.21f, 0.55f), FLinearColor(0.23f, 0.03f, 0.42f) };

	/** Health map, over the relief: fever, parasites. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain|Heatmaps")
	TArray<FLinearColor> IllnessColors = { FLinearColor(0.60f, 0.03f, 0.02f), FLinearColor(0.20f, 0.05f, 0.50f) };

protected:
	virtual void OnRegister() override;
	virtual void SendRenderTransform_Concurrent() override;

private:
	struct FChunkMesh
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		TArray<FLinearColor> Colors;
		TArray<FColor> SentColors;			// as last sent to the section
		bool bColorsChanged = false;		// SentColors differ from what the section shows
		bool bGeometryChanged = false;		// rebuilt since the section was last sent
		TArray<FIntVector> VertexCells;		// cells blended into the vertex colour
		TArray<FVector3f> VertexWeights;	// their smooth weights (sum 1)
		int32 Subdivisions = 0;				// rows of each fan triangle when built
		bool bCreated = false;
	};

	AEvoPlanet* GetPlanet() const;
	void RebuildSurface(const FEvoHexGrid& Grid, TConstArrayView<float> Altitudes, TArray<int32>* OutDirtyChunks);
	/** Vertices of these chunks: the cells are shared between threads by small groups, whatever the chunk. */
	void BuildChunks(TConstArrayView<int32> Dirty, const FEvoHexGrid& Grid);
	void ComputeCellColors();
	/** Blends the cell colours into the vertices of these chunks and sends the chunks that look different. */
	void ApplyColors(int32 FirstChunk, int32 LastChunk);
	void SubmitChunk(int32 Chunk);
	void EnsureMaterialInstance();

	FEvoTerrainSurface Surface;
	TArray<float> PreviousCellRadius;
	TArray<FChunkMesh> Chunks;
	/** First vertex of each cell in its chunk mesh (INDEX_NONE before it is built). */
	TArray<int32> CellFirstVertex;
	TArray<FLinearColor> CellColors;
	TArray<float> CellSnow;

	int32 HeatmapLayer = 0;
	FEvoHeatmapLayer ActiveLayer;
	int32 BuiltWorldGeneration = INDEX_NONE;
	TArray<int32> BuiltChunkVersions;
	int64 LastColoredStep = -1;
	int32 LastExperimentVersion = INDEX_NONE;
	float ColorTimer = 0.f;
	/** Next chunk of the refresh under way (INDEX_NONE: none), and the fraction of a chunk owed to the next frame. */
	int32 NextColorChunk = INDEX_NONE;
	float ColorChunkShare = 0.f;
	/** What the renderer last heard of the place of the planet. */
	const FPrimitiveSceneProxy* PlacedProxy = nullptr;
	FMatrix PlacedMatrix = FMatrix::Identity;
	FBoxSphereBounds PlacedBounds = FBoxSphereBounds(ForceInit);
	/** A new relief casts new shadows even inside the same bounds. */
	bool bReliefSent = false;
	bool bColorsDirty = true;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MaterialInstance;
};
