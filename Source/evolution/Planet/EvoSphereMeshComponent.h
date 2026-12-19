// Evolution — procedural geodesic sphere (water surface, atmosphere shell).

#pragma once

#include "CoreMinimal.h"
#include "Planet/EvoGeneratedMeshComponent.h"
#include "EvoSphereMeshComponent.generated.h"

/**
 * Icosphere built on registration, so it is visible in the editor too. Used for the water
 * surface (flat shaded low poly waves come from the material) and the atmosphere halo.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoSphereMeshComponent : public UEvoGeneratedMeshComponent
{
	GENERATED_BODY()

public:
	UEvoSphereMeshComponent(const FObjectInitializer& ObjectInitializer);

	/** Rebuilds the sphere with a new radius. */
	UFUNCTION(BlueprintCallable, Category = "Evolution|Sphere")
	void SetSphereRadius(float NewRadius);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sphere", meta = (ClampMin = "1"))
	float SphereRadius = 6000.f;

	/** Icosahedron subdivisions (4 = 5 120 triangles). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sphere", meta = (ClampMin = "0", ClampMax = "6"))
	int32 Subdivisions = 4;

	/** Duplicate vertices per triangle for a faceted look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sphere")
	bool bFlatShading = false;

	/** Normals pointing inwards and reversed winding (seen from inside). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sphere")
	bool bInvertFaces = false;

protected:
	virtual void OnRegister() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	void Rebuild();
	float BuiltRadius = -1.f;
	int32 BuiltSubdivisions = -1;
};
