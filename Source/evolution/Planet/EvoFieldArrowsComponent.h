// Evolution — arrows of the wind over the "World" wind map (phase 7E-3): where the air goes and how hard, as the simulation
// last computed it (the map never computes anything).

#pragma once

#include "CoreMinimal.h"
#include "Planet/EvoGeneratedMeshComponent.h"
#include "EvoFieldArrowsComponent.generated.h"

class UMaterialInterface;

/**
 * One flat arrow per cell, lying just above the ground or the sea, pointing where the wind of the cell blows; its length and
 * colour follow the speed. Drawn only while the wind map is shown, rebuilt when the wind field is computed again, when the
 * relief changes, or when the levers of the player change it. Visual only: reads the published wind, never the camera in the model.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoFieldArrowsComponent : public UEvoGeneratedMeshComponent
{
	GENERATED_BODY()

public:
	UEvoFieldArrowsComponent(const FObjectInitializer& ObjectInitializer);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Translucent unlit material with vertex colours (alpha = opacity, U = along the arrow, from tail to tip). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	TSoftObjectPtr<UMaterialInterface> ArrowMaterial;

	/** Height above the ground or the sea (world units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float SurfaceOffset = 22.f;

	/** Length of the arrows at the strongest wind and at the calmest drawn, in cell spacings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float LengthAtFull = 0.95f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float MinLength = 0.3f;

	/** Width of the shaft, in cell spacings (the head is HeadWidth times wider). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float Width = 0.13f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float HeadWidth = 2.6f;

	/** Dark rim drawn under each arrow so that it reads on the bright and the dark colours of the map (cell spacings). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float RimWidth = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	FLinearColor RimColor = FLinearColor(0.02f, 0.03f, 0.06f, 0.8f);

	/** Share of the arrow taken by its head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float HeadLength = 0.38f;

	/** Speed (cells per second) drawn at full length; below CalmSpeed no arrow is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float FullSpeed = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float CalmSpeed = 0.015f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	FLinearColor CalmColor = FLinearColor(0.8f, 0.9f, 1.f, 0.75f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	FLinearColor StrongColor = FLinearColor(1.f, 0.97f, 0.75f, 1.f);

	/** Real seconds between two rebuilds at most (at x100 the wind is computed many times a second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrows")
	float MinRebuildInterval = 0.25f;

	/** Arrows drawn in the last build (tests, evo.Fields). */
	int32 GetArrowCount() const { return ArrowCount; }

	/** Rebuilds now if the wind map is shown (tests and captures call it without waiting for a tick). */
	void Refresh(bool bForce);

private:
	void Build();
	void Hide();

	int64 BuiltWindStep = -1;
	int32 BuiltTerrainVersion = INDEX_NONE;
	int32 BuiltWorldGeneration = INDEX_NONE;
	int32 BuiltLeverVersion = INDEX_NONE;
	bool bShown = false;
	float SinceBuild = 0.f;
	int32 ArrowCount = 0;
};
