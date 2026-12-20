// Evolution — draws every creature with instanced parts described by its archetype's visual set.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Simulation/EvoSimulationTypes.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "EvoCreatureRendererComponent.generated.h"

class AEvoPlanet;
class AEvoCreatureActor;
class UEvoCreatureVisualSet;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * No actor per creature: for every archetype, the parts listed in its UEvoCreatureVisualSet
 * (body, head, eyes, ears, legs, horns...) become instanced static meshes whose transforms are
 * rewritten every frame from the genome and a procedural pose (walk, graze, blink, breathe).
 * Creatures near the camera can use a pooled Blueprint actor instead (CloseUpActorClass).
 *
 * Behaviours are shown by small particle effects of the visual set (wake, bubbles, clods, bites in
 * the colour of the food, births, hunts, watches, sickness, seeds...), by poses (swimmers float,
 * sentinels raise their head) and, for the followed creature, by its perception range at night.
 * Recent migrations are drawn as markers along the path the group really took. Rendering only.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoCreatureRendererComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvoCreatureRendererComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

	/** World position of a rendered creature (follow camera). */
	bool GetCreatureLocation(int32 CreatureId, FVector& OutLocation) const;

	/** Used for archetypes whose visual set is missing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures")
	TObjectPtr<UEvoCreatureVisualSet> FallbackVisuals;

	/** Distance from the cell centre where creatures stand (relative to cell spacing), so groups don't overlap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures")
	float CellScatter = 0.36f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures")
	float TurnSpeed = 8.f;

	/** Seconds of the death fade (shrinks and sinks: no gore). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures")
	float DeathFadeDuration = 1.2f;

	/** Height of creatures living in the canopy, relative to the cell spacing (about the tree tops). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures")
	float CanopyHeight = 0.26f;

	/** Behaviour particles alive this frame (all looks), for budget checks. */
	int32 GetBehaviourParticles() const { return BehaviourParticles; }
	int32 GetRouteMarkers() const { return RouteMarkers; }

private:
	struct FPose
	{
		FVector Ground = FVector::ZeroVector;
		FVector Up = FVector::UpVector;
		FVector Forward = FVector::ForwardVector;
		float WalkPhase = 0.f;
		float WalkAmount = 0.f;
		float GlideAmount = 0.f;
		float EatAmount = 0.f;
		/** Head raised by a sentinel after an attack (0..1). */
		float AlertAmount = 0.f;
		/** Floating at the water surface (0..1). */
		float SwimAmount = 0.f;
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
		float AlertTime = -1000.f;
		uint32 Frame = 0;
	};

	/** Where a creature stands this frame, for its behaviour particles. */
	struct FEmitter
	{
		FVector Ground = FVector::ZeroVector;
		FVector Up = FVector::UpVector;
		FVector Forward = FVector::ForwardVector;
		float Scale = 1.f;
		uint8 Archetype = 0;
	};

	struct FCueParticle
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FVector Up = FVector::UpVector;
		FLinearColor Color = FLinearColor::White;
		float Age = 0.f;
		float Life = 1.f;
		float Size = 1.f;
		float Phase = 0.f;
		int32 FollowId = INDEX_NONE;
	};

	struct FEffectRuntime
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Ism;
		TArray<FCueParticle> Particles;
		TArray<FTransform> Transforms;
		TArray<float> Colors;
		bool bWasEmpty = false;
	};

	/** Runtime data of one part: its instanced mesh, resolved gene indices and this frame's buffers. */
	struct FPartRuntime
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Ism;
		int32 Parent = INDEX_NONE;
		int32 VisibilityGene = INDEX_NONE;
		int32 OffsetGene = INDEX_NONE;
		int32 Module = INDEX_NONE;
		TArray<int32, TInlineAllocator<4>> DriverGenes;
		int32 NumCustomFloats = 4;
		TArray<FTransform> Transforms;
		TArray<float> CustomData;
	};

	/** Frame of a placed part instance (children attach to it). */
	struct FPartFrame
	{
		FVector Origin = FVector::ZeroVector;
		FQuat Rotation = FQuat::Identity;
		FVector Extent = FVector::OneVector;
		float Side = 1.f;
	};

	struct FVisualRuntime
	{
		TWeakObjectPtr<const UEvoCreatureVisualSet> Set;
		TArray<FPartRuntime> Parts;
		/** Parts sorted so parents come first. */
		TArray<int32> Order;
		int32 SizeGene = INDEX_NONE;
		int32 LegGene = INDEX_NONE;
		int32 SaturationGene = INDEX_NONE;
		int32 BreathRateGene = INDEX_NONE;
		int32 BreathDepthGene = INDEX_NONE;
		int32 FurGene = INDEX_NONE;
		/** Module giving the number of leg pairs (LegPairs layout). */
		int32 LegsModule = INDEX_NONE;
		TSubclassOf<AEvoCreatureActor> CloseUpClass;
		int32 CloseUpUsed = 0;
		/** One runtime per behaviour effect of the set, and the effects of each cue. */
		TArray<FEffectRuntime> Effects;
		TArray<int32, TInlineAllocator<2>> CueEffects[static_cast<int32>(EEvoBehaviourCue::Seeds) + 1];
	};

	AEvoPlanet* GetPlanet() const;
	void BuildVisuals();
	FVisualRuntime* GetVisual(int32 Archetype);
	FVector CellPosition(int32 Cell, uint8 Layer, int32 CreatureId) const;
	void ComputeGroundAndForward(int32 Cell, uint8 Layer, int32 TargetCell, uint8 TargetLayer, bool bGliding,
		int32 FacingCell, float Progress, int32 Id, FVector& OutGround, FVector& OutForward, FVector& OutUp) const;
	float ComputeCreatureScale(const FVisualRuntime& Visual, const FEvoGenome& Genome, const FPose& Pose) const;
	void AppendCreature(FVisualRuntime& Visual, const FEvoGenome& Genome, const FPose& Pose);
	bool TryCloseUp(FVisualRuntime& Visual, const FEvoCreature& Creature, const FPose& Pose, float DeltaTime);
	void ReleaseUnusedActors();
	void Flush();
	void EmitCue(FVisualRuntime& Visual, EEvoBehaviourCue Cue, const FEmitter& Emitter, float Amount, const FLinearColor* Tint, int32 FollowId);
	void EmitContinuousCues(FVisualRuntime& Visual, const FEvoCreature& C, const FEmitter& Emitter, float DeltaTime);
	void EmitActionCues(const TArray<FEvoActionRecord>& Records);
	void UpdateBehaviourEffects(float DeltaTime);
	void UpdatePerceptionRing();
	void UpdateRoutes();
	static void SyncInstances(UInstancedStaticMeshComponent* Ism, const TArray<FTransform>& Transforms, const TArray<float>* CustomData, int32 NumCustomFloats);

	/** One entry per simulation archetype. */
	TArray<FVisualRuntime> Visuals;
	int32 BuiltWorldGeneration = INDEX_NONE;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> PartMeshes;

	/** Close-up actors: in use (by creature id) and free. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<AEvoCreatureActor>> ActiveActors;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AEvoCreatureActor>> FreeActors;

	TSet<int32> ActorsTouched;
	TArray<FGhost> Ghosts;
	TMap<int32, FRenderState> States;
	uint32 FrameCounter = 0;
	float CachedSpacing = 100.f;
	FVector CameraLocation = FVector::ZeroVector;
	FVector CameraLocal = FVector::ZeroVector;

	/** Behaviour particles: emitters of the frame, action records, random stream of the visuals only. */
	TMap<int32, FEmitter> Emitters;
	TArray<FEvoActionRecord> ActionRecords;
	FRandomStream EffectRng = FRandomStream(1337);
	float EffectTimeScale = 1.f;
	int32 BehaviourParticles = 0;
	int32 RouteMarkers = 0;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> PerceptionRing;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> RouteMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PerceptionMaterial;
};
