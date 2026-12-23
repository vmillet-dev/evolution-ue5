// Evolution — draws every creature with instanced parts described by its archetype's visual set.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Simulation/EvoSimulationTypes.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Creatures/EvoCreatureMotion.h"
#include "Creatures/EvoCreatureSkeleton.h"
#include "Creatures/EvoCreatureSkin.h"
#include "Creatures/EvoLayerMoves.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "EvoCreatureRendererComponent.generated.h"

class AEvoPlanet;
class AEvoCreatureActor;
class UEvoCreatureVisualSet;
class UEvoSimulationSubsystem;
class UEvoSkinComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * No actor per creature: for every archetype, the parts listed in its UEvoCreatureVisualSet
 * (body, head, eyes, ears, legs, horns...) become instanced static meshes whose transforms are
 * rewritten every frame from the genome and a procedural pose (walk, graze, blink, breathe).
 * Creatures near the camera can use a pooled Blueprint actor instead (CloseUpActorClass).
 * Poses and bodies are computed on worker threads, a chunk of the animals each, then written in the order of the chunks.
 * Nothing in a pose starts or stops at once: each animal keeps the springs of EvoMotion between frames. Every piece also says where it was the
 * frame before, which the temporal anti-aliasing needs of anything that moves.
 * Prototype (evo.BodySkin 1): near the camera the spine is one skin on bones (EvoSkin, UEvoSkinComponent) instead of a row of beads.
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

	/** Half of its length, and how high the middle of its body stands, as they are drawn (world units): for what the interface draws around it. */
	bool GetCreatureSize(int32 CreatureId, float& OutHalfLength, float& OutMiddle) const;

	/**
	 * One animal standing still in a space of its own (X ahead, Z up, feet at the origin), as instances of the meshes the planet shows: same
	 * assembly, close-up detail, neutral response to heat. For the pictures of the interface (UEvoPortraitSubsystem).
	 */
	struct FStill
	{
		struct FMesh
		{
			/** The mesh of the planet it is like: geometry, material, number of custom values. */
			TWeakObjectPtr<UInstancedStaticMeshComponent> Like;
			TArray<FInstancedStaticMeshInstanceData> Instances;
			TArray<float> Data;
			/** Head, or something it carries (eyes, ears, horns): what a portrait frames. */
			bool bHead = false;
		};
		TArray<FMesh> Meshes;
		FVector Head = FVector::ZeroVector;
		FVector HeadExtent = FVector::OneVector;
	};
	bool MakeStill(int32 Archetype, const FEvoGenome& Genome, const FEvoBodyPlan& Body, float Regulation, FStill& Out) const;

	/** Colour of a body: lineage hue, saturation, coat. For the marks of the interface that stand for animals. */
	FLinearColor GetBodyColour(int32 Archetype, const FEvoGenome& Genome) const;

	/** Genes that change what an animal of this archetype looks like (size, colour, coat, parts). */
	void GetVisibleGenes(int32 Archetype, TArray<int32>& Out) const;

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

	/** Radius of the trunks animals climb, relative to the tree's height (their feet grip the bark). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures")
	float TrunkRadiusRatio = 0.045f;

	/** Bodies take part in indirect lighting (Lumen, distance fields). Off: they move every frame, and thousands of them cost
	 *  several milliseconds of the render thread and of the GPU there; direct light and shadows do not change. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creatures")
	bool bAffectIndirectLighting = false;

	/** Behaviour particles alive this frame (all looks), for budget checks. */
	int32 GetBehaviourParticles() const { return BehaviourParticles; }
	int32 GetRouteMarkers() const { return RouteMarkers; }
	/** Creatures drawn this frame, those assembled in detail (feet on the relief), and skeleton beads. */
	int32 GetDrawnCreatures() const { return DrawnCreatures; }
	int32 GetDetailedCreatures() const { return DetailedCreatures; }
	int32 GetSkeletonBeads() const { return SkeletonBeads; }
	/** Animals whose spine is a skin on bones (evo.BodySkin). */
	int32 GetDrawnSkins() const { return DrawnSkins; }
	/** CPU time of the last creature update (poses, skeletons, instance buffers), in milliseconds. */
	float GetLastUpdateMs() const { return LastUpdateMs; }
	/** Parts of it: assembling the drawn creatures, writing the instance buffers; and the time of the skeletons summed over the threads. */
	float GetLastAppendMs() const { return LastAppendMs; }
	float GetLastBuildMs() const { return LastBuildMs; }
	float GetLastFlushMs() const { return LastFlushMs; }

private:
	struct FPose
	{
		FVector Ground = FVector::ZeroVector;
		FVector Up = FVector::UpVector;
		FVector Forward = FVector::ForwardVector;
		float WalkPhase = 0.f;
		float WalkAmount = 0.f;
		float GlideAmount = 0.f;
		/** Powered flight (0..1): wings of the body graph beat (phase 7D). */
		float FlyAmount = 0.f;
		float EatAmount = 0.f;
		/** Head raised by a sentinel after an attack (0..1). */
		float AlertAmount = 0.f;
		/** Floating at the water surface (0..1). */
		float SwimAmount = 0.f;
		/** Legs stretched in a leap between crowns (0..1), half width of the feet on a trunk. */
		float LeapAmount = 0.f;
		float Grip = 0.f;
		/** Ground at the foot of a tree and its trunk, under a body changing layer (phase 7C); unset elsewhere. */
		FEvoLayerSupport Support;
		/** Wading or settling on the sea floor: the relief is the bottom, not the water surface. */
		bool bUnderWater = false;
		float Time = 0.f;
		float Growth = 1.f;
		float Fade = 1.f;
		int32 Id = 0;
		/** Cell the creature stands in (ground height of the skeleton's feet). */
		int32 Cell = INDEX_NONE;
		/** Near the camera: close beads, knees, feet and spine set on the relief. */
		bool bDetail = false;
		/** Its spine is a skin on bones instead of beads (evo.BodySkin). */
		bool bSkin = false;
		/** Contacts of this animal kept between frames (its render state), used near the camera on the ground. */
		FEvoFootAnchors* Anchors = nullptr;
		float TurnPerCycle = 0.f;
		/** What the body keeps of its motion, and the seconds of animation since the last frame (0: paused, a still). */
		FEvoBodySway Sway;
		float DeltaTime = 0.f;
		/** Standing on the rendered ground (ground or seabed layer): feet follow its height. */
		bool bOnGround = false;
		/** Free limbs (phase 7D-2): reaching for a stock (up in the crowns or down to the ground), closing on it, holding a
		 *  load (its size relative to the body, 0 for a young drawn by itself), arms locked in a wrestle. */
		float ReachAmount = 0.f;
		float ReachHigh = 0.f;
		float GraspClose = 0.f;
		float HoldAmount = 0.f;
		float HeldSize = 0.f;
		float WrestleAmount = 0.f;
		/** Thermal response of the step (phase 7E-3, FEvoRegulationLook): regulation, cold and heat felt; unset for the dead. */
		bool bThermal = false;
		float Regulation = 0.5f;
		float Cold = 0.f;
		float Heat = 0.f;
	};

	/** Where the pieces of an animal are in the buffers of a frame (FDrawChunk::Ranges, Stands), to find where each of them was. */
	struct FPieceTrace
	{
		int32 Chunk = INDEX_NONE;
		int32 FirstRange = 0;
		int32 Stand = 0;
		uint32 Frame = 0;
	};

	struct FGhost
	{
		FEvoDeathRecord Record;
		float Age = 0.f;
		FVector Forward = FVector::ForwardVector;
		/** Its body plan, computed once: it no longer changes. */
		FEvoBodyPlan Body;
		/** What it was doing when it died, which it leaves as it fades, and where its pieces were. */
		FEvoMotionState Motion;
		float WalkPhase = 0.f;
		FPieceTrace Pieces;
		bool bSkin = false;
	};

	struct FRenderState
	{
		FVector Forward = FVector::ForwardVector;
		/** Speed of its turn (radians per second), and the springs of its body. */
		float TurnRate = 0.f;
		FEvoMotionState Motion;
		FPieceTrace Pieces;
		/** Wears a skin on bones (last frame drawn). */
		bool bSkin = false;
		float WalkPhase = 0.f;
		/** Where the body was drawn last frame: step cycles follow the distance really shown (phase 7C). */
		FVector LastGround = FVector::ZeroVector;
		bool bHasLastGround = false;
		/** Has feet kept planted in NearAnchors (drawn in detail on a support). */
		bool bAnchors = false;
		/** Heading change per step cycle, smoothed (feet land ahead in a turn). */
		float TurnPerCycle = 0.f;
		/** The move between layers under way (cells and layers) and the heading it began with. */
		uint64 MoveKey = 0;
		FVector MoveHeading = FVector::ForwardVector;
		/** Length, height and front reach of the body (world units) for the path between layers. */
		FVector MoveBody = FVector(1.f, 0.5f, 0.5f);
		float AlertTime = -1000.f;
		/** Last wrestle (phase 7D-2), and where its holding hand was drawn this frame (a young held is drawn there). */
		float WrestleTime = -1000.f;
		FVector Held = FVector::ZeroVector;
		uint32 HeldFrame = 0;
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
		/** Skeleton bone the part rides on (0 none, 1 trunk, 2 head, 3 tail), or skipped because the skeleton draws it. */
		uint8 Bone = 0;
		bool bReplaced = false;
		TArray<int32, TInlineAllocator<4>> DriverGenes;
		int32 NumCustomFloats = 4;
		bool bHasMesh = false;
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
		/** Body assembled from the body plan (FEvoSkeletonLook): one instanced mesh per piece (segment, limb, head, foot). */
		bool bSkeleton = false;
		static constexpr int32 NumPieces = static_cast<int32>(EEvoSkeletonPiece::Count);
		TWeakObjectPtr<UInstancedStaticMeshComponent> SkeletonIsm[NumPieces];
		/** Its instance buffers in each chunk: the pieces, then the parts. */
		int32 FirstBuffer = 0;
		TArray<int32, TInlineAllocator<4>> TrunkDrivers;
		TArray<int32, TInlineAllocator<4>> HeadDrivers;
		TSubclassOf<AEvoCreatureActor> CloseUpClass;
		int32 CloseUpUsed = 0;
		/** Skins on bones given this frame. */
		int32 SkinsUsed = 0;
		/** One runtime per behaviour effect of the set, and the effects of each cue. */
		TArray<FEffectRuntime> Effects;
		TArray<int32, TInlineAllocator<2>> CueEffects[static_cast<int32>(EEvoBehaviourCue::Seeds) + 1];
	};

	/** Instances one chunk of animals adds to one mesh. */
	struct FInstanceBuffer
	{
		TArray<FInstancedStaticMeshInstanceData> Instances;
		/** Where each of them was last frame (evo.PieceMotion). */
		TArray<FMatrix> Previous;
		TArray<float> Data;
	};

	/** The skin of one animal (evo.BodySkin): where the body stands on the planet and its bones, given to its component by the game thread. */
	struct FSkinDraw
	{
		int32 Id = 0;
		const UEvoCreatureVisualSet* Set = nullptr;
		FTransform Stand;
		FLinearColor Color = FLinearColor::White;
		FTransform Bones[EvoSkin::NumBones];
	};

	/** What a worker thread builds: instances per mesh (FVisualRuntime::FirstBuffer), scratch memory and counters. */
	struct FDrawChunk
	{
		TArray<FInstanceBuffer> Buffers;
		TArray<FSkinDraw> Skins;
		/** Its place among the chunks of the frame. */
		int32 Index = 0;
		/** Per animal drawn: for each mesh of its look, its first instance here, then for each mesh how many; and where the animal stood. */
		TArray<int32> Ranges;
		TArray<FMatrix> Stands;
		TArray<TArray<FPartFrame, TInlineAllocator<6>>> Frames;
		FEvoSkeletonPose Skeleton;
		int32 Drawn = 0;
		int32 Detailed = 0;
		int32 Beads = 0;
		uint64 BuildCycles = 0;
		/** Where the last creature appended held something with a hand (planet space), if it did (phase 7D-2). */
		FVector LastHeld = FVector::ZeroVector;
		bool bLastHeld = false;

		void Reset(int32 NumBuffers);
	};

	/** One living animal of the frame; its pose is at the same index of Poses. */
	struct FDrawItem
	{
		const FEvoCreature* Creature = nullptr;
		FVisualRuntime* Visual = nullptr;
		FRenderState* State = nullptr;
		bool bVisible = false;
		/** Near the camera, or followed: behaviour particles. */
		bool bNear = false;
		/** Planted feet to forget, to keep (NearAnchors is only touched by the game thread). */
		bool bDropAnchors = false;
		bool bWantAnchors = false;
		bool bDraw = false;
	};

	/** What every pose of the frame reads. */
	struct FFrameContext
	{
		const UEvoSimulationSubsystem* Simulation = nullptr;
		float DeltaTime = 0.f;
		float Alpha = 0.f;
		float StepDt = 0.f;
		float AnimScale = 1.f;
		float RealTime = 0.f;
		float TurnAlpha = 1.f;
		float HorizonCos = -2.f;
		FVector CameraDir = FVector::UpVector;
		int32 FollowedId = INDEX_NONE;
		bool bRegulation = true;
		bool bFootAnchors = true;
		/** Springs between what the animals do (evo.EasedPoses), and the seconds they advance by: a paused game lets them come to rest. */
		bool bEased = true;
		float EaseDt = 0.f;
		/** Each piece says where it was last frame (evo.PieceMotion). */
		bool bPieceMotion = true;
		/** Skins on bones near the camera (evo.BodySkin). */
		bool bSkins = false;

		bool IsAboveHorizon(const FVector& Ground) const { return (Ground.GetSafeNormal() | CameraDir) >= HorizonCos; }
	};

	AEvoPlanet* GetPlanet() const;
	void BuildVisuals();
	FVisualRuntime* GetVisual(int32 Archetype);
	FVector CellPosition(int32 Cell, uint8 Layer, int32 CreatureId) const;
	void ComputeGroundAndForward(int32 Cell, uint8 Layer, int32 TargetCell, uint8 TargetLayer, bool bGliding,
		int32 FacingCell, float Progress, int32 Id, FVector& OutGround, FVector& OutForward, FVector& OutUp) const;
	float ComputeCreatureScale(const FVisualRuntime& Visual, const FEvoGenome& Genome, const FPose& Pose) const;
	static FLinearColor ComputeBaseColour(const FVisualRuntime& Visual, const FEvoGenome& Genome);
	/** Where a body changing layer is drawn (up a trunk, into a burrow, the air or the sea); false for a plain walk. */
	bool SolveLayerMove(const FEvoCreature& C, float Progress, const FVector& Heading, const FVector& BodySize, FEvoLayerMovePose& Out) const;
	/** Pose of a living animal; only writes its own item, pose and state (any thread). */
	void PoseCreature(FDrawItem& Item, FPose& Pose) const;
	/** What must stay on the game thread: planted feet, behaviour particles, close-up actors. */
	void FinishPose(FDrawItem& Item, FPose& Pose);
	void DrawItem(const FDrawItem& Item, const FPose& Pose, FDrawChunk& Out) const;
	void DrawGhost(FGhost& Ghost, FDrawChunk& Out) const;
	/** Adds the instances of one animal to a chunk, and where each of them was last frame (any thread; Trace: of this animal, updated). */
	void AppendTraced(const FVisualRuntime& Visual, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FPose& Pose, FPieceTrace& Trace, FDrawChunk& Out) const;
	/** Adds the instances of one animal to a chunk (any thread). */
	void AppendCreature(const FVisualRuntime& Visual, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FPose& Pose, FDrawChunk& Out) const;
	bool TryCloseUp(FVisualRuntime& Visual, const FEvoCreature& Creature, const FPose& Pose, float DeltaTime);
	void ReleaseUnusedActors();
	void Flush();
	/** Gives the skins of the frame to their components, and puts away those nobody wears any more. */
	void FlushSkins();
	void DestroySkins();
	void EmitCue(FVisualRuntime& Visual, EEvoBehaviourCue Cue, const FEmitter& Emitter, float Amount, const FLinearColor* Tint, int32 FollowId);
	void EmitContinuousCues(FVisualRuntime& Visual, const FEvoCreature& C, const FEmitter& Emitter, float DeltaTime);
	void EmitActionCues(const TArray<FEvoActionRecord>& Records);
	void UpdateBehaviourEffects(float DeltaTime);
	void UpdatePerceptionRing();
	void UpdateRoutes();
	void WriteInstances(UInstancedStaticMeshComponent* Ism, int32 Buffer, int32 NumCustomFloats);

	/** One entry per simulation archetype. */
	TArray<FVisualRuntime> Visuals;
	int32 NumBuffers = 0;

	/** Of the frame, kept from one to the next for their memory. */
	FFrameContext Frame;
	TArray<FDrawItem> Items;
	TArray<FPose> Poses;
	TArray<int32> HeldItems;
	/** Of this frame and of the one before, exchanged every frame: where the pieces were. */
	TArray<FDrawChunk> Chunks, LastChunks;
	int32 UsedChunks = 0;
	int32 BuiltWorldGeneration = INDEX_NONE;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> PartMeshes;

	/** Close-up actors: in use (by creature id) and free. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<AEvoCreatureActor>> ActiveActors;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AEvoCreatureActor>> FreeActors;

	TSet<int32> ActorsTouched;

	/** Skins on bones (evo.BodySkin): worn (by creature id) and put away. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UEvoSkinComponent>> ActiveSkins;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UEvoSkinComponent>> FreeSkins;

	TSet<int32> SkinsTouched;
	TArray<FGhost> Ghosts;
	TMap<int32, FRenderState> States;
	/** Feet kept planted, only for the animals drawn in detail near the camera (a few dozen): kept apart from States, whose
	 *  entries every animal reads each frame, so these stay small (anchors in every state cost 0.15 ms at 800 animals). */
	TMap<int32, FEvoFootAnchors> NearAnchors;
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
	int32 DrawnCreatures = 0;
	int32 DetailedCreatures = 0;
	int32 SkeletonBeads = 0;
	int32 DrawnSkins = 0;
	float LastUpdateMs = 0.f;
	float LastAppendMs = 0.f, LastBuildMs = 0.f, LastFlushMs = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> PerceptionRing;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> RouteMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PerceptionMaterial;
};
