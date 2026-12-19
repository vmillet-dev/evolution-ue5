// Evolution — instanced decorative flora that follows the simulation's plants, biomes and climate.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Planet/EvoFloraSet.h"
#include "EvoVegetationComponent.generated.h"

class AEvoPlanet;
class UEvoFloraSet;
class UInstancedStaticMeshComponent;

/**
 * Each cell owns a few slots per layer (canopy, understory, ground cover, rocks, aquatic). A slot
 * shows the plant type of its layer best suited to the cell (biome weights, temperature, depth),
 * and smoothly grows or withers with the cell's biomass: watering a zone visibly greens it up.
 * Types, meshes and densities come from the flora set (DA_Flora).
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoVegetationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvoVegetationComponent();

	/** Positions on visible tree crowns, in planet space. Rendering only. */
	bool FindNearestCrown(int32 Cell, const FVector& Position, FVector& OutCrown) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	TObjectPtr<UEvoFloraSet> Flora;

	/** Real seconds between two updates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float UpdateInterval = 0.12f;

	/** Growth / wither speed of a slot (scale units per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float GrowthSpeed = 1.2f;

private:
	struct FSlot
	{
		int32 Cell = INDEX_NONE;
		int32 CornerA = INDEX_NONE;
		int32 CornerB = INDEX_NONE;
		FVector3f Barycentric = FVector3f(1.f, 0.f, 0.f);
		float Yaw = 0.f;
		FVector2f Tilt = FVector2f::ZeroVector;
		float SizeJitter = 1.f;
		float Threshold = 0.5f;		// plants ratio (or density) needed to appear
		float Pick = 0.f;			// stable random value used to choose the type
		float Scale = 0.f;			// current animated scale
		int16 Type = INDEX_NONE;
		uint8 Layer = 0;
	};

	struct FTypeRuntime
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Ism;
		TArray<FTransform> Transforms;
		TArray<float> CustomData;
		/** Simulation food resource it follows (FEvoFloraType::FoodResource), INDEX_NONE for plants and minerals. */
		int32 Food = INDEX_NONE;
	};

	AEvoPlanet* GetPlanet() const;
	void BuildSlots();
	void UpdateSlots(float DeltaTime);
	int32 ChooseType(const FSlot& Slot, uint8 Biome, float Temperature, float Altitude) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> TypeMeshes;

	TArray<FTypeRuntime> Types;
	/** Candidate types per layer. */
	TArray<int32> LayerTypes[static_cast<int32>(EEvoFloraLayer::Count)];
	TArray<FSlot> Slots;
	TArray<TArray<FVector, TInlineAllocator<4>>> Crowns;
	int32 BuiltWorldGeneration = INDEX_NONE;
	float Timer = 0.f;
	TArray<float> CornerRadius;
};
