// Evolution — instanced decorative flora that follows the simulation's plants, biomes and climate.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Planet/EvoPlantWind.h"
#include "EvoVegetationComponent.generated.h"

class AEvoPlanet;
class UEvoFloraSet;
class UInstancedStaticMeshComponent;

/**
 * Each cell owns a few slots per layer (canopy, understory, ground cover, rocks, aquatic). A slot
 * shows the plant type of its layer best suited to the cell (biome weights, temperature, depth),
 * and smoothly grows or withers with the cell's biomass: watering a zone visibly greens it up.
 * Food types (fruit, browse, ears, tubers, algae, kelp, bones) have slots of their own in every
 * cell and follow the stock of their resource: they ripen, get eaten and grow back with it.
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
	/** The same crown and the foot of its trunk (where the tree stands on the ground), for animals climbing it. */
	bool FindNearestTree(int32 Cell, const FVector& Position, FVector& OutCrown, FVector& OutBase) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

	/** Instances drawn for a flora type (all its variants, whole or eaten) at the last update, and slots per planet (evo.Visuals). */
	int32 GetDrawnInstances(int32 TypeIndex) const;
	int32 GetSlotCount() const { return Slots.Num(); }
	/** Shows another flora set: every plant is placed again at the next frame. Rendering only. */
	UFUNCTION(BlueprintCallable, Category = "Vegetation")
	void SetFlora(UEvoFloraSet* NewFlora);

	/** The wind its plants feel, when the flora set asks for it (UEvoFloraSet::WindMap). */
	const FEvoPlantWind& GetWind() const { return Wind; }

	/** Milliseconds spent by the last whole update (spread over several frames). */
	float GetLastUpdateMs() const { return LastUpdateMs; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	TObjectPtr<UEvoFloraSet> Flora;

	/** Real seconds between two updates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float UpdateInterval = 0.12f;

	/** Growth / wither speed of a slot (scale units per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float GrowthSpeed = 1.2f;

	/** While the camera follows a creature, trees and bushes closer than this to the line of sight are not drawn (cell spacings). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	float ClearViewRadius = 0.3f;

	/** How far tree slots are pulled towards their cell centre (0: spread over the whole cell, closed forests; 1: clumps). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (ClampMin = "0", ClampMax = "1"))
	float CanopyClumping = 0.08f;

	/** Leaf colour variation between plants: brightness and a shift towards yellow or blue greens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (ClampMin = "0", ClampMax = "0.5"))
	float LeafVariation = 0.16f;

	/** Land plants never stand closer to the sea surface than this (cell spacings), water plants never above it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (ClampMin = "0"))
	float ShoreMargin = 0.01f;

	/** Trees and plants take part in indirect lighting (Lumen, distance fields). Off: they grow all the time, and capturing them
	 *  again took most of the GPU near the ground; the picture is the same (lighting_views.txt). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation")
	bool bAffectIndirectLighting = false;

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
		float WidthPick = 0.5f;		// stable random value: width of the plant within the type's WidthJitter
		float VariantPick = 0.f;	// stable random value: which model of the type (Mesh or one of its Variants)
		float Threshold = 0.5f;		// plants ratio (or density) needed to appear
		float Pick = 0.f;			// stable random value used to choose the type
		float Scale = 0.f;			// current animated scale
		float GroundRadius = -1.f;	// rendered ground under the slot (cached per terrain surface version)
		int32 GroundVersion = INDEX_NONE;
		FVector3f GroundNormal = FVector3f::ZeroVector;	// the same for its slope, asked for by the types that lie on it
		float GroundBump = 0.f;		// and for how far it stands above what is around
		int16 Type = INDEX_NONE;
		/** Type owning this slot (FEvoFloraType::OwnSlots), INDEX_NONE for a shared slot of its layer. */
		int16 FixedType = INDEX_NONE;
		uint8 Layer = 0;
		/** Shown eaten (FEvoFloraType::Eaten). */
		bool bEaten = false;
	};

	/** One instanced mesh: a model of a flora type (its Mesh or one of its Variants). */
	struct FMeshRuntime
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Ism;
		int32 Drawn = 0;
		/** Sockets of a tree: where an animal that climbs it stands (Perch), and where its fruit hangs (Fruit_1, Fruit_2...). Tools/Art/Blender/passage/evo_model.py. */
		TOptional<FVector> Perch;
		TArray<FVector> Fruit;
		/** What hangs there (FEvoFloraType::Fruit). */
		const UStaticMesh* Bears = nullptr;
		/** Middle of its crown, more or less, how wide it is around it, and how high the model is. */
		FVector Heart = FVector::ZeroVector;
		double Reach = 0.;
		float Top = 1.f;
	};

	/** A tree drawn in a cell, in planet space. */
	struct FTree
	{
		/** Where an animal stands in it, and its foot. */
		FVector Crown, Base;
		FTransform Place;
		int32 Mesh = INDEX_NONE;
		/** Not drawn: it stands before what the camera looks at. */
		bool bAside = false;
	};

	struct FTypeRuntime
	{
		/** Its models in Meshes: FirstMesh .. FirstMesh + NumMeshes - 1, then NumEaten more, the same ones once eaten. */
		int32 FirstMesh = 0;
		int32 NumMeshes = 0;
		int32 NumEaten = 0;
		/** Simulation food resource it follows (FEvoFloraType::FoodResource), INDEX_NONE for plants and minerals. */
		int32 Food = INDEX_NONE;
	};

	AEvoPlanet* GetPlanet() const;
	void BuildSlots();
	void UpdateWind(float DeltaTime, bool bAtOnce);
	/** An update is spread over several frames: slots by ranges of cells (in parallel), then the meshes a few at a time. */
	void AdvancePass();
	void UpdateSlots(int32 FirstRange, int32 LastRange);
	void WriteMeshes(int32 FirstMesh, int32 LastMesh);
	int32 ChooseType(const FSlot& Slot, uint8 Biome, float Temperature, float Altitude) const;
	bool IsEligible(const FEvoFloraType& Type, int32 Cell, uint8 Biome, float Temperature, float Altitude) const;
	void FindLakesides();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> TypeMeshes;

	TArray<FTypeRuntime> Types;
	TArray<FMeshRuntime> Meshes;
	/** Candidate types per layer. */
	TArray<int32> LayerTypes[static_cast<int32>(EEvoFloraLayer::Count)];
	TArray<FSlot> Slots;
	/** Trees of each cell. */
	TArray<TArray<FTree, TInlineAllocator<4>>> Woods;
	/** Cells of a lake and beside it, for the relief of that version. */
	TBitArray<> Lakesides;
	int32 LakesVersion = INDEX_NONE;
	FEvoPlantWind Wind;
	int32 BuiltWorldGeneration = INDEX_NONE;
	float Timer = 0.f;
	float LastUpdateMs = 0.f;
	static constexpr int32 SlotSteps = 8;
	static constexpr int32 MeshSteps = 4;
	/** Step of the update under way (INDEX_NONE: waiting for the next one), time it covers, its cost so far. */
	int32 PassStep = INDEX_NONE;
	float PassDelta = 0.f;
	double PassSeconds = 0.0;
	/** Per-range outputs of the parallel update (per mesh), joined in range order. */
	struct FChunkOutput
	{
		TArray<TArray<FInstancedStaticMeshInstanceData>> Instances;
		TArray<TArray<float>> CustomData;
	};
	TArray<int32> ChunkStarts;
	TArray<FChunkOutput> ChunkOutputs;

	/** Per food resource used by a type, refreshed each update: stock and potential relative to the display maximum. */
	TArray<TArray<float>> FoodStockRatio;
	TArray<TArray<float>> FoodPotentialRatio;
};
