// Evolution — the small particles that show what the animals do.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Math/RandomStream.h"
#include "EvoCreatureEffects.generated.h"

class AEvoPlanet;
class UEvoSimulation;
class UInstancedStaticMeshComponent;
struct FEvoActionRecord;
struct FEvoCreature;
struct FEvoCreatureLook;
struct FEvoCreaturePlacement;

/** Where an animal is drawn this frame, for what comes out of it. */
struct FEvoEmitter
{
	FVector Ground = FVector::ZeroVector;
	FVector Up = FVector::UpVector;
	FVector Forward = FVector::ForwardVector;
	float Scale = 1.f;
	uint8 Archetype = 0;
};

/**
 * Wake, bubbles, clods, bites in the colour of the food, births, hunts, watches, sickness, seeds: a fixed pool of particles per effect of the visual sets. Shows what
 * the simulation says, and has a random stream of its own: nothing here is read by a game.
 */
USTRUCT()
struct FEvoCreatureEffects
{
	GENERATED_BODY()

	/** One pool per effect of each look (indexed by archetype). */
	void Build(AEvoPlanet& Planet, TConstArrayView<FEvoCreatureLook> Looks);
	void Clear();

	/** Nobody is drawn yet. */
	void BeginFrame() { Emitters.Reset(); }
	/** An animal near the camera, and what it does for as long as it does it. DeltaTime: at the pace the animals are shown. */
	void Add(const FEvoCreature& Creature, const FEvoEmitter& Emitter, const UEvoSimulation& Simulation, float DeltaTime);
	const FEvoEmitter* Find(int32 CreatureId) const { return Emitters.Find(CreatureId); }
	/** What an animal has just done; dead, far or just born, it is where the record says. False: too far from the camera to be seen. */
	bool Show(const FEvoActionRecord& Record, const UEvoSimulation& Simulation, const FEvoCreaturePlacement& Placement, const FVector& Camera);
	/** Moves the particles and sends them to their meshes. */
	void Update(float DeltaTime);

	/** Alive this frame, all looks (budget checks). */
	int32 Count() const { return Alive; }

private:
	struct FParticle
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

	struct FEffect
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
		TArray<FParticle> Particles;
		TArray<FTransform> Transforms;
		TArray<float> Colors;
		bool bWasEmpty = false;
	};

	/** The effects of one visual set, and those of each cue. */
	struct FSet
	{
		TWeakObjectPtr<const UEvoCreatureVisualSet> Set;
		TArray<FEffect> Effects;
		TArray<int32, TInlineAllocator<2>> OfCue[static_cast<int32>(EEvoBehaviourCue::Seeds) + 1];
	};

	void Emit(FSet& From, EEvoBehaviourCue Cue, const FEvoEmitter& Emitter, float Amount, const FLinearColor* Tint, int32 FollowId);
	FParticle MakeParticle(const FEvoBehaviourEffect& Effect, const FEvoEmitter& Emitter, const FLinearColor* Tint, int32 FollowId);
	/** False: it is over. */
	bool Move(const FEvoBehaviourEffect& Effect, FParticle& Particle, float DeltaTime) const;
	void Send(const FEvoBehaviourEffect& Effect, FEffect& To);

	/** Indexed by archetype. */
	TArray<FSet> Sets;
	TMap<int32, FEvoEmitter> Emitters;
	FRandomStream Random = FRandomStream(1337);
	int32 Alive = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Meshes;
};
