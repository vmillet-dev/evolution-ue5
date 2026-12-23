// Evolution — dense small plants around the camera close to the ground (grass blades, clover, flowers, litter, stones).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvoGroundCoverComponent.generated.h"

class AEvoPlanet;
class UEvoFloraSet;
class UInstancedStaticMeshComponent;

/**
 * Close to the ground, the few slots of each cell (UEvoVegetationComponent) are too sparse to read as a meadow: this
 * component scatters many small items (DA_Flora > Ground cover) on the rendered terrain triangles around the point the
 * camera looks at. Each cell draws a stable set of items from a hash (same places every time); their number follows the
 * cell's grass, dryness or trees, its biome and temperature, and they thin out and shrink towards the edge of the area.
 * Leaves items take the terrain colour under them, so the carpet melts into the ground farther away. Rebuilt when the
 * camera moves or once a second for growth and grazing. Rendering only: it never writes to the simulation.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoGroundCoverComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvoGroundCoverComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

	/** Items drawn at the last rebuild, and its cost (rendering budget checks, evo.Visuals). */
	int32 GetDrawnItems() const { return DrawnItems; }

	/** Items drawn of one type of DA_Flora > GroundCover (index), at the last rebuild. */
	int32 GetDrawnItems(int32 Type) const
	{
		int32 Count = 0;
		if (TypeMeshes.IsValidIndex(Type))
		{
			for (int32 M = TypeMeshes[Type].X; M < TypeMeshes[Type].X + TypeMeshes[Type].Y && Meshes.IsValidIndex(M); ++M) { Count += Meshes[M].Transforms.Num(); }
		}
		return Count;
	}
	float GetLastUpdateMs() const { return LastUpdateMs; }

	/** Real seconds between two rebuilds while the camera stays still (grass growing or grazed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover", meta = (ClampMin = "0.1"))
	float RefreshInterval = 1.f;

	/** The area is rebuilt when its centre moves by this share of its radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover", meta = (ClampMin = "0.02", ClampMax = "0.5"))
	float MoveThreshold = 0.08f;

	/** Items lean towards the terrain slope by this much (0: upright, 1: perpendicular to the ground). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover", meta = (ClampMin = "0", ClampMax = "1"))
	float AlignToGround = 0.5f;

	/** Share of the items kept at the edge of the area (they thin out from a third of the radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover", meta = (ClampMin = "0", ClampMax = "1"))
	float EdgeDensity = 0.3f;

	/** The small items take part in indirect lighting (Lumen, distance fields); off, like the plants. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground cover")
	bool bAffectIndirectLighting = false;

private:
	struct FMeshRuntime
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Ism;
		TArray<FTransform> Transforms;
		TArray<float> CustomData;
	};

	AEvoPlanet* GetPlanet() const;
	void BuildMeshes(const UEvoFloraSet& Flora);
	void Rebuild(const UEvoFloraSet& Flora, const FVector& Center, float Radius);
	void Clear();
	void DestroyMeshes();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> MeshComponents;

	TArray<FMeshRuntime> Meshes;
	/** Per ground cover type: its first mesh and number of models. */
	TArray<FIntPoint> TypeMeshes;

	TWeakObjectPtr<const UEvoFloraSet> BuiltFlora;
	int32 BuiltWorldGeneration = INDEX_NONE;
	FVector BuiltCenter = FVector::ZeroVector;
	float BuiltRadius = 0.f;
	int32 LastCell = INDEX_NONE;
	bool bBuilt = false;
	/** Options read for what stands now (UEvoOptions::GetSerial). */
	int32 BuiltOptions = 0;
	float Timer = 0.f;
	int32 DrawnItems = 0;
	float LastUpdateMs = 0.f;
};
