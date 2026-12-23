// Evolution — instanced meshes of the planet: creatures, flora, ground cover, particles.

#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EvoInstancedMeshComponent.generated.h"

/** What an instanced mesh of the planet draws (bits of evo.IndirectLighting). */
enum class EEvoInstanceFamily : uint8
{
	Creatures,
	Flora,
	GroundCover,
	/** Specks, markers, decorative flocks. */
	Particles
};

/**
 * Instanced mesh whose instances are rewritten often (every frame for the creatures). Rendering only.
 *
 * Every rewritten instance that takes part in indirect lighting is uploaded again to the distance field scene and has its
 * Lumen cards captured again: thousands of small moving bodies cost far more there than what they bounce onto the scene.
 * A family that moves therefore stays out of both (direct light, shadows and screen traces still see it).
 */
UCLASS(Transient)
class EVOLUTION_API UEvoInstancedMeshComponent : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	/** A new unregistered mesh owned by the planet; bIndirectLighting: takes part in Lumen and the distance fields. */
	static UEvoInstancedMeshComponent* Make(AActor* Planet, EEvoInstanceFamily Family, bool bIndirectLighting);

	/** Applies evo.IndirectLighting (comparisons), or the setting the mesh was made with. */
	void ApplyIndirectLighting();

	/**
	 * Rewrites the instances: the count, then consecutive blocks, then the end. Only what is shown, or was, is uploaded. bMotion: each block also says
	 * where its instances were last frame (same order). Without it the engine takes instances that move for the still ground behind them, and the
	 * temporal anti-aliasing smears them.
	 */
	void BeginWrite(int32 Count, int32 NumCustomFloats, bool bMotion = false);
	void Write(TArrayView<FInstancedStaticMeshInstanceData> Instances, TConstArrayView<float> CustomData, TConstArrayView<FMatrix> Previous = TConstArrayView<FMatrix>());
	void EndWrite();
	/** The same in one block, from transforms. */
	void WriteAll(const TArray<FTransform>& Transforms, TConstArrayView<float> CustomData, int32 NumCustomFloats);

	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	/** Radius around the centre of the planet that holds every instance, 0: bounds of the instances (always for translucent materials). The
	 *  engine computes the bounds again after every change, from all the instances. */
	float PlanetBounds = 0.f;
	/** Instances shown by the last write (the others are collapsed), and where the current write has got to. */
	int32 NumShown = 0;
	int32 Cursor = 0;
	/** The instances have a previous transform each (PerInstancePrevTransform). */
	bool bTracksMotion = false;
	EEvoInstanceFamily Family = EEvoInstanceFamily::Creatures;
	bool bWantsIndirectLighting = false;
};
