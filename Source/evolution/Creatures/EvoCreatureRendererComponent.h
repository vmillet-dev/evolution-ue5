// Evolution — draws every creature with instanced low poly parts shaped by its genes.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Simulation/EvoSimulationTypes.h"
#include "EvoCreatureRendererComponent.generated.h"

class AEvoPlanet;
class UInstancedStaticMeshComponent;

/** Instanced meshes making up a creature body. */
USTRUCT()
struct FEvoCreaturePartMeshes
{
	GENERATED_BODY()

	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Bodies;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Heads;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Eyes;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Pupils;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Ears;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Legs;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Tails;
};

/**
 * Prototype body: one template deformed by parameters (scale, colour, number and length of
 * legs, eye size, ears, fur). No actor per creature: transforms are written into instanced
 * meshes every frame. Proportions are bounded so that nothing ugly can come out of a mutation.
 *
 *   Size            -> body scale              Speed       -> leg length
 *   Vision          -> eye size                Cold tol.   -> paler, fluffier body
 *   Heat tolerance  -> big ears                Metabolism  -> saturation, animation pace
 *   Leg pairs       -> 1 to 3 pairs of legs    Hue         -> lineage colour
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoCreatureRendererComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvoCreatureRendererComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void SetPartMeshes(const FEvoCreaturePartMeshes& InParts);

	/** World position of a rendered creature (follow camera). */
	bool GetCreatureLocation(int32 CreatureId, FVector& OutLocation) const;

	// --- Proportions (world units at body scale 1) ---
	/** Body radius of an average adult, relative to the cell spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Proportions")
	float BodyRadius = 0.068f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Proportions")
	FVector2D SizeScaleRange = FVector2D(0.75f, 1.45f);

	/** Leg length relative to body radius, for speed gene 0 and 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Proportions")
	FVector2D LegLengthRange = FVector2D(0.55f, 1.35f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Proportions")
	float LegThickness = 0.16f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Proportions")
	float HeadScale = 0.58f;

	/** Eye radius relative to head radius, for vision gene 0 and 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Proportions")
	FVector2D EyeSizeRange = FVector2D(0.2f, 0.42f);

	/** Ear size relative to head radius, for heat tolerance 0 and 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Proportions")
	FVector2D EarSizeRange = FVector2D(0.25f, 1.0f);

	/** Newborns start at this fraction of their adult size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Proportions")
	float NewbornScale = 0.45f;

	/** Distance from the cell centre where creatures stand (relative to cell spacing), so groups don't overlap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Proportions")
	float CellScatter = 0.36f;

	/** Reference sizes of the part meshes (radius or height in mesh units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Meshes")
	float SphereMeshRadius = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Meshes")
	float LegMeshLength = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Meshes")
	float LegMeshRadius = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Meshes")
	float ConeMeshHeight = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Meshes")
	float ConeMeshRadius = 50.f;

	// --- Colours ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Colors")
	FVector2D SaturationRange = FVector2D(0.42f, 0.72f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Colors")
	FVector2D ValueRange = FVector2D(0.6f, 0.88f);

	/** Fur colour blended in with cold tolerance (paler in the cold). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Colors")
	FLinearColor FurColor = FLinearColor(0.92f, 0.94f, 0.97f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Colors")
	float FurBlend = 0.6f;

	// --- Animation ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Animation")
	float LegSwingDegrees = 32.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Animation")
	float StridesPerCell = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Animation")
	float TurnSpeed = 8.f;

	/** Seconds of the death fade (shrinks and sinks: no gore). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures|Animation")
	float DeathFadeDuration = 1.2f;

private:
	struct FPose
	{
		FVector Ground = FVector::ZeroVector;
		FVector Up = FVector::UpVector;
		FVector Forward = FVector::ForwardVector;
		float WalkPhase = 0.f;
		float WalkAmount = 0.f;
		float EatAmount = 0.f;
		float Time = 0.f;
		float Growth = 1.f;
		float Fade = 1.f;
		int32 Id = 0;
	};

	struct FGhost
	{
		FEvoDeathRecord Record;
		float Age = 0.f;
		FVector Forward = FVector::ForwardVector;
	};

	struct FRenderState
	{
		FVector Forward = FVector::ForwardVector;
		float WalkPhase = 0.f;
		uint32 Frame = 0;
	};

	AEvoPlanet* GetPlanet() const;
	FVector CellPosition(int32 Cell, int32 CreatureId, float Spacing) const;
	void ComputeGroundAndForward(int32 Cell, int32 TargetCell, int32 FacingCell, float Progress, int32 Id, FVector& OutGround, FVector& OutForward, FVector& OutUp) const;
	void AppendCreature(const FEvoGenome& Genome, const FPose& Pose);
	void Flush();
	static void SyncInstances(UInstancedStaticMeshComponent* Ism, const TArray<FTransform>& Transforms, const TArray<float>* CustomData, int32 NumCustomFloats);

	UPROPERTY(Transient)
	FEvoCreaturePartMeshes Parts;

	TArray<FGhost> Ghosts;
	TMap<int32, FRenderState> States;
	uint32 FrameCounter = 0;

	// Per-frame buffers.
	TArray<FTransform> BodyT, HeadT, EyeT, PupilT, EarT, LegT, TailT;
	TArray<float> BodyC, HeadC, EarC, LegC, TailC;
	float CachedSpacing = 100.f;
};
