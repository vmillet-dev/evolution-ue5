// Evolution — instanced low poly vegetation that grows with the biomass layer.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvoVegetationComponent.generated.h"

class AEvoPlanet;
class UInstancedStaticMeshComponent;

/**
 * Each land cell owns a few fixed "slots". A slot shows a pine, a round tree or a bush depending
 * on biome and temperature, and smoothly grows or shrinks with the cell's biomass: watering a
 * zone makes it visibly green up within seconds.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoVegetationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvoVegetationComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Set by the planet: instanced meshes to drive. */
	void SetMeshes(UInstancedStaticMeshComponent* InPines, UInstancedStaticMeshComponent* InRoundTrees, UInstancedStaticMeshComponent* InBushes);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (ClampMin = "1", ClampMax = "6"))
	int32 SlotsPerCell = 3;

	/** Real seconds between two updates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float UpdateInterval = 0.1f;

	/** Growth / shrink speed of a slot (scale units per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float GrowthSpeed = 1.2f;

	/** World size of a full grown tree, relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float TreeSize = 0.42f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float BushSize = 0.22f;

	/** Size of the meshes in their own units (height of a tree mesh). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float MeshHeight = 100.f;

	/** Below this temperature trees are pines. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float PineTemperature = 9.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation|Colors")
	FLinearColor LushLeafColor = FLinearColor(0.10f, 0.42f, 0.10f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation|Colors")
	FLinearColor DryLeafColor = FLinearColor(0.55f, 0.50f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation|Colors")
	FLinearColor ColdLeafColor = FLinearColor(0.08f, 0.26f, 0.20f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation|Colors")
	FLinearColor HotLeafColor = FLinearColor(0.45f, 0.55f, 0.12f);

private:
	enum class ESlotType : uint8 { None, Pine, Round, Bush };

	struct FSlot
	{
		int32 Cell = INDEX_NONE;
		int32 CornerA = INDEX_NONE;
		int32 CornerB = INDEX_NONE;
		FVector3f Barycentric = FVector3f(1.f, 0.f, 0.f);
		float Yaw = 0.f;
		float SizeJitter = 1.f;
		float Threshold = 0.5f;		// biomass ratio needed to appear
		float Scale = 0.f;			// current animated scale
		ESlotType Type = ESlotType::None;
	};

	AEvoPlanet* GetPlanet() const;
	void BuildSlots();
	void UpdateSlots(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Pines;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> RoundTrees;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Bushes;

	TArray<FSlot> Slots;
	int32 BuiltWorldGeneration = INDEX_NONE;
	float Timer = 0.f;

	TArray<FTransform> PineTransforms, RoundTransforms, BushTransforms;
	TArray<float> PineData, RoundData, BushData;
	TArray<float> CornerRadius;
};
