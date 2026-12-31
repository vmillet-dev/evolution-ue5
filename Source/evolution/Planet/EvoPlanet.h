// Evolution — the planet actor: builds and displays the grid, reads the simulation state.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/EvoTypes.h"
#include "EvoPlanet.generated.h"

struct FEvoHexGrid;
class UEvoSimulation;
class UEvoLevelDefinition;
class UEvoPlanetTerrainComponent;
class UEvoSphereMeshComponent;
class UEvoVegetationComponent;
class UEvoGroundCoverComponent;
class UEvoCreatureRendererComponent;
class UEvoCloudLayerComponent;
class UEvoAmbientLifeComponent;
class UEvoCellParticlesComponent;
class UEvoBrushPreviewComponent;
class UEvoFieldArrowsComponent;
class UInstancedStaticMeshComponent;

/**
 * Display side of the planet. The simulation only knows cell indices; this actor turns them into
 * a faceted low poly sphere, water, atmosphere, clouds, vegetation and creatures.
 * Every visual parameter lives on the components or the data assets they reference (DA_Flora,
 * creature visual sets): tweak them in the Blueprint child BP_Planet.
 */
UCLASS(Blueprintable)
class EVOLUTION_API AEvoPlanet : public AActor
{
	GENERATED_BODY()

public:
	AEvoPlanet();

	/** The planet of that world (null: none). Searches: whoever asks at each frame keeps the answer. */
	static AEvoPlanet* Find(const UObject* WorldContextObject);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostRegisterAllComponents() override;
	virtual void BeginPlay() override;

	// ---------------------------------------------------------------- Shape

	/** Radius of the sea level sphere (world units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet|Shape", meta = (ClampMin = "1000"))
	float PlanetRadius = 6000.f;

	/** Height of the lowest land above sea level (fraction of the radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet|Shape")
	float LandBaseHeight = 0.006f;

	/** Height of the highest peak (altitude 1) above the land base (fraction of the radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet|Shape")
	float ReliefHeight = 0.08f;

	/** Depth of the deepest abyss (altitude -1) below sea level (fraction of the radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet|Shape")
	float SeaDepth = 0.05f;

	/** Water surface above sea level (fraction of the radius), hides the shoreline seams. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet|Shape")
	float WaterLevel = 0.0035f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet|Shape")
	float AtmosphereScale = 1.13f;

	// ---------------------------------------------------------------- Editor preview

	/** The planet a game of this level opens on, without its animals, drawn in the editor viewport as the game draws it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet|Preview")
	TObjectPtr<UEvoLevelDefinition> PreviewLevel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet|Preview")
	bool bShowEditorPreview = true;

	/** With its plants. Off: the ground alone, to look at something else on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Planet|Preview", meta = (EditCondition = "bShowEditorPreview"))
	bool bShowPreviewPlants = true;

	// ---------------------------------------------------------------- Geometry API

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	float AltitudeToRadius(float Altitude) const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	float GetWaterRadius() const { return PlanetRadius * (1.f + WaterLevel); }

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	FVector GetPlanetCenter() const { return GetActorLocation(); }

	/** Surface point at the centre of a cell (world space). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	FVector GetCellWorldPosition(int32 Cell) const;

	/**
	 * Rendered ground radius (planet space) in a direction inside or next to Cell: the smooth terrain
	 * surface once built, the cell's own altitude before. Everything standing on the ground uses it.
	 */
	float GetSurfaceRadius(const FVector& LocalDir, int32 Cell) const;

	/** GetSurfaceRadius, but never below the sea surface. */
	float GetGroundOrWaterRadius(const FVector& LocalDir, int32 Cell) const { return FMath::Max(GetSurfaceRadius(LocalDir, Cell), GetWaterRadius()); }

	/** Version of the rendered relief (cached ground heights must be refreshed when it changes). */
	int32 GetSurfaceVersion() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	FVector GetCellNormal(int32 Cell) const;

	/** Mean distance between two neighbouring cell centres (world units). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	float GetCellSpacing() const;

	/** Ray / planet intersection (analytic, no physics). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Planet")
	bool TraceCell(const FVector& Origin, const FVector& Direction, int32& OutCell, FVector& OutLocation) const;

	/** Shows a heatmap: index in UEvoSimulation::GetHeatmapLayers() (0 = biomes). */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Planet")
	void SetHeatmapLayer(int32 LayerIndex);

	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	int32 GetHeatmapLayer() const;

	UFUNCTION(BlueprintCallable, Category = "Evolution|Planet")
	void ShowBrush(int32 CenterCell, float RadiusCells, FLinearColor Color);

	/** The real footprint of a gesture: Marks gives another colour to some cells (about to drown, to emerge...). */
	void ShowFootprint(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, FLinearColor Color, const TMap<int32, FLinearColor>& Marks);

	UFUNCTION(BlueprintCallable, Category = "Evolution|Planet")
	void HideBrush();

	/** Rendered position of a creature (for the follow camera). */
	UFUNCTION(BlueprintPure, Category = "Evolution|Planet")
	bool GetCreatureLocation(int32 CreatureId, FVector& OutLocation) const;

	/** Grid in use: the simulation's in game, a preview grid in the editor. */
	const FEvoHexGrid* GetGrid() const;

	/** Altitude layer matching GetGrid(). */
	TConstArrayView<float> GetAltitudes() const;

	UEvoSimulation* GetSimulation() const;

	UEvoPlanetTerrainComponent* GetTerrain() const { return Terrain; }
	UEvoVegetationComponent* GetVegetation() const { return Vegetation; }
	UEvoGroundCoverComponent* GetGroundCover() const { return GroundCover; }
	UEvoSphereMeshComponent* GetWater() const { return Water; }

	UEvoCellParticlesComponent* GetCellParticles() const { return CellParticles; }
	UEvoAmbientLifeComponent* GetAmbientLife() const { return AmbientLife; }
	UEvoCreatureRendererComponent* GetCreatureRenderer() const { return CreatureRenderer; }
	UEvoFieldArrowsComponent* GetFieldArrows() const { return FieldArrows; }

protected:
	void BuildEditorPreview();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UEvoPlanetTerrainComponent> Terrain;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UEvoSphereMeshComponent> Water;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UEvoSphereMeshComponent> Atmosphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UEvoBrushPreviewComponent> BrushPreview;

	/** Arrows of the wind, drawn while the wind map is shown. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UEvoFieldArrowsComponent> FieldArrows;

	// Vegetation
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Vegetation")
	TObjectPtr<UEvoVegetationComponent> Vegetation;

	/** Dense grass, clover, flowers, litter and stones around the camera close to the ground (DA_Flora ground cover). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Vegetation")
	TObjectPtr<UEvoGroundCoverComponent> GroundCover;

	/** Birds and fish (decorative). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Vegetation")
	TObjectPtr<UEvoAmbientLifeComponent> AmbientLife;

	/** Insects, swarms, flies, embers and sparkles over the cells (DA_Flora particles). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Vegetation")
	TObjectPtr<UEvoCellParticlesComponent> CellParticles;

	// Creatures
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Creatures")
	TObjectPtr<UEvoCreatureRendererComponent> CreatureRenderer;

	// Clouds
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Clouds")
	TObjectPtr<UEvoCloudLayerComponent> CloudLayer;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Clouds")
	TObjectPtr<UInstancedStaticMeshComponent> CloudPuffs;

private:
	/** The world of the editor viewport: it never ticks. */
	UPROPERTY(Transient, DuplicateTransient)
	TObjectPtr<UEvoSimulation> Preview;
	mutable TWeakObjectPtr<UEvoSimulation> CachedSimulation;
};
