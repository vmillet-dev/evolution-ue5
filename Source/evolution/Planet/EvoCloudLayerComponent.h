// Evolution — slowly drifting low poly clouds.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "EvoCloudLayerComponent.generated.h"

class UInstancedStaticMeshComponent;

/**
 * Rotating shell holding clusters of puffs (instanced mesh attached below it). Clouds cast soft
 * shadows on the planet and breathe a little.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoCloudLayerComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UEvoCloudLayerComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void SetPuffMesh(UInstancedStaticMeshComponent* InPuffs) { Puffs = InPuffs; }

	/** Builds the clouds for a planet radius (called by the planet). */
	void BuildClouds(float PlanetRadius);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds", meta = (ClampMin = "0", ClampMax = "200"))
	int32 CloudCount = 34;

	/** Cloud altitude relative to the planet radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	float Altitude = 1.11f;

	/** Puff size relative to the planet radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	float PuffSize = 0.03f;

	/** Degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	float DriftSpeed = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	FVector DriftAxis = FVector(0.2f, 0.1f, 1.f);

	/** Mesh radius in its own units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	float MeshRadius = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	int32 RandomSeed = 4242;

private:
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Puffs;

	float Angle = 0.f;
};
