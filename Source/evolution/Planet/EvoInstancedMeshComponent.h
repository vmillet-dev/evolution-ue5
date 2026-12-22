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

private:
	EEvoInstanceFamily Family = EEvoInstanceFamily::Creatures;
	bool bWantsIndirectLighting = false;
};
