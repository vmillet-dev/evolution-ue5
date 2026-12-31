// Evolution — draws every creature with instanced parts described by its archetype's visual set.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Creatures/EvoCreatureAssembly.h"
#include "Creatures/EvoCreatureCloseUps.h"
#include "Creatures/EvoCreatureEffects.h"
#include "Creatures/EvoCreatureLook.h"
#include "Creatures/EvoCreaturePose.h"
#include "Creatures/EvoCreatureSigns.h"
#include "Creatures/EvoCreatureStill.h"
#include "Creatures/EvoSkinCrowd.h"
#include "Simulation/EvoCreatureTypes.h"
#include "EvoCreatureRendererComponent.generated.h"

class AEvoPlanet;
class UEvoCreatureVisualSet;
class UEvoSimulation;
struct FEvoSpecies;

/**
 * Draws the animals of the planet without an actor for each: their bodies are assembled every frame from the genome and a procedural pose, as instances of the meshes of
 * their visual set. This component runs the frame; each part of the work has its own file:
 *  - FEvoCreatureLook: a visual set read for the genome of the game, and its meshes;
 *  - FEvoCreaturePlacement: where an animal stands on the relief, in the trees, in the water;
 *  - EvoPoses: its pose, from what the simulation says it is doing;
 *  - EvoAssembly: that pose as instances, the same for the portraits (FEvoCreatureStill);
 *  - FEvoCreatureCloseUps, FEvoCreatureEffects, FEvoCreatureSigns: Blueprint actors, particles, marks around the animals.
 * Poses and bodies are computed on worker threads, a chunk of the animals each, then written in the order of the chunks. Only reads the simulation.
 * Nothing in a pose starts or stops at once: each animal keeps the springs of EvoMotion between frames.
 */
UCLASS(ClassGroup = (Evolution), meta = (BlueprintSpawnableComponent))
class EVOLUTION_API UEvoCreatureRendererComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvoCreatureRendererComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

	// ---------------------------------------------------------------- One animal, as it is drawn

	/** World position of a rendered creature, where it is drawn (follow camera, marks of the interface). */
	bool GetCreatureLocation(int32 CreatureId, FVector& OutLocation) const;
	/** Which way it faces, along the ground (world space). */
	bool GetCreatureHeading(int32 CreatureId, FVector& OutAhead) const;
	/** Half of its length, and how high the middle of its body stands (world units): for what the interface draws around it. */
	bool GetCreatureSize(int32 CreatureId, float& OutHalfLength, float& OutMiddle) const;
	/** How far it reaches from the place where it stands, neck and tail stretched: ahead, behind, and up with its head raised (world units). */
	bool GetCreatureReach(int32 CreatureId, float& OutAhead, float& OutBehind, float& OutTop) const;

	// ---------------------------------------------------------------- One body, for the pictures and the marks of the interface

	/** See FEvoCreatureStill::Read. */
	bool MakeStill(int32 Archetype, const FEvoGenome& Genome, const FEvoBodyPlan& Body, float Regulation, float Step, FEvoCreatureStill& Out) const;
	/** Colour of a body: lineage hue, saturation, coat. */
	FLinearColor GetBodyColour(int32 Archetype, const FEvoGenome& Genome) const;
	/** Genes that change what an animal of this archetype looks like (size, colour, coat, parts). */
	void GetVisibleGenes(int32 Archetype, TArray<int32>& Out) const;
	/** The living adult closest to the average of its species, in what shows of its body: the one that stands for it (null: none lives). */
	const FEvoCreature* ChooseModel(const FEvoSpecies& Species) const;

	/** The living alone: no ring of perception, no path of a migration (the player watches, or takes a photograph). */
	void SetBare(bool bInBare) { bBare = bInBare; }

	// ---------------------------------------------------------------- Settings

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

	// ---------------------------------------------------------------- What the last frame cost

	/** Behaviour particles alive, markers of the migrations. */
	int32 GetBehaviourParticles() const { return Effects.Count(); }
	int32 GetRouteMarkers() const { return Signs.CountMarkers(); }
	/** Creatures drawn, those assembled in detail (feet on the relief), and skeleton beads. */
	int32 GetDrawnCreatures() const { return Last.Drawn; }
	int32 GetDetailedCreatures() const { return Last.Detailed; }
	int32 GetSkeletonBeads() const { return Last.Beads; }
	/** CPU time of the whole update (poses, skeletons, instance buffers), in milliseconds. */
	float GetLastUpdateMs() const { return Last.UpdateMs; }
	/** Parts of it: assembling the drawn creatures, writing the instance buffers; and the time of the skeletons summed over the threads. */
	float GetLastAppendMs() const { return Last.AppendMs; }
	float GetLastBuildMs() const { return Last.BuildMs; }
	float GetLastFlushMs() const { return Last.FlushMs; }
	const FEvoSkinCrowd& GetSkins() const { return Skins; }

private:
	/** One living animal of the frame; its pose is at the same index of Poses. */
	struct FDrawItem
	{
		const FEvoCreature* Creature = nullptr;
		const FEvoCreatureLook* Look = nullptr;
		FEvoCreatureMemory* Memory = nullptr;
		FEvoPoseNeeds Needs;
		bool bDraw = false;
		/** Its whole skin, when it has one (evo.WholeSkin). */
		FEvoSkinWearer* Skin = nullptr;
	};

	/** One that has just died, for as long as it fades. */
	struct FGhost
	{
		FEvoDeathRecord Record;
		float Age = 0.f;
		/** Its body plan, computed once: it no longer changes. */
		FEvoBodyPlan Body;
		/** How it was drawn, which it goes on from. */
		FEvoCreatureMemory Memory;
		/** Its contacts, near the camera: they shrink with it, as large as Size. */
		TUniquePtr<FEvoFootAnchors> Anchors;
		float Size = 1.f;
	};

	struct FCost
	{
		int32 Drawn = 0;
		int32 Detailed = 0;
		int32 Beads = 0;
		float UpdateMs = 0.f;
		float AppendMs = 0.f;
		float BuildMs = 0.f;
		float FlushMs = 0.f;
	};

	AEvoPlanet* GetPlanet() const;
	/** Null: no planet, or nothing lives on it yet. */
	const UEvoSimulation* GetWorldSimulation() const;
	FEvoCreaturePlacement MakePlacement(const AEvoPlanet& Planet) const;
	/** False: nobody, or nothing draws it. */
	bool Measure(int32 CreatureId, FEvoBodyExtent& Out) const;
	/** Null: this archetype has no visual set. */
	const FEvoCreatureLook* FindLook(int32 Archetype) const { return Looks.IsValidIndex(Archetype) && Looks[Archetype].IsValid() ? &Looks[Archetype] : nullptr; }

	void BuildLooks(AEvoPlanet& Planet, const UEvoSimulation& Simulation);
	void ClearMeshes();

	// The steps of a frame, in this order.
	void BeginFrame(const AEvoPlanet& Planet, const UEvoSimulation& Simulation, float DeltaTime);
	void GatherLiving();
	void PoseLiving();
	void GatherDead(UEvoSimulation& Simulation);
	void DrawBodies();
	void ShowActions(UEvoSimulation& Simulation);
	void ForgetTheGone();
	void UpdateSigns(AEvoPlanet& Planet);

	/** Only writes its own item, pose and memory (any thread). */
	void PoseItem(int32 Index);
	/** What must stay on the game thread: contacts kept, behaviour particles, close-up actors. */
	void FinishItem(int32 Index);
	void DrawItem(int32 Index, FEvoDrawChunk& Out) const;
	/** Game thread, once it is known that the animal is drawn: finds its whole skin (evo.WholeSkin). */
	void DressItem(FDrawItem& Item);
	void DrawGhost(FGhost& Ghost, FEvoDrawChunk& Out) const;

	/** One entry per simulation archetype. */
	TArray<FEvoCreatureLook> Looks;
	int32 NumBuffers = 0;
	int32 BuiltWorldGeneration = INDEX_NONE;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> BodyMeshes;

	UPROPERTY(Transient)
	FEvoCreatureCloseUps CloseUps;

	UPROPERTY(Transient)
	FEvoCreatureEffects Effects;

	UPROPERTY(Transient)
	FEvoCreatureSigns Signs;

	UPROPERTY(Transient)
	FEvoSkinCrowd Skins;

	/** Of the frame, kept from one to the next for their memory. */
	FEvoPoseFrame Frame;
	FVector CameraInWorld = FVector::ZeroVector;
	TArray<FDrawItem> Items;
	TArray<FEvoCreaturePose> Poses;
	/** Items of the young held: drawn last, in the arms their carriers were just drawn with. */
	TArray<int32> HeldItems;
	FEvoDrawChunks Chunks;
	TArray<FEvoActionRecord> ActionRecords;

	TArray<FGhost> Ghosts;
	TMap<int32, FEvoCreatureMemory> Memories;
	/** Contacts kept, only for the animals drawn in detail near the camera (a few dozen): kept apart from Memories, whose
	 *  entries every animal reads each frame, so these stay small (anchors in every memory cost 0.15 ms at 800 animals). */
	TMap<int32, FEvoFootAnchors> NearAnchors;
	bool bFootAnchors = true;
	bool bBare = false;
	FCost Last;
};
