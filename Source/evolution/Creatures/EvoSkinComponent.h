// Evolution — the skin of one animal near the camera (prototype).

#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "EvoSkinComponent.generated.h"

class USkeletalMesh;
class UMaterialInterface;

/**
 * The skin of one body: the engine's poseable mesh (a skeletal mesh whose bones the game sets itself) on the bones of EvoSkin. The graphics card bends it, and
 * the engine knows by itself how it moves (temporal anti-aliasing). One component per animal, so only for the few near the camera: the renderer of the
 * creatures keeps a pool of them (FEvoSkeletonLook::MaxSkins). Rendering only.
 */
UCLASS(Transient)
class EVOLUTION_API UEvoSkinComponent : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	UEvoSkinComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** A new skin owned by the planet; bIndirectLighting: takes part in Lumen and the distance fields. */
	static UEvoSkinComponent* Make(AActor* Planet, USkeletalMesh* Mesh, UMaterialInterface* Material, bool bIndirectLighting);

	/** Another animal wears it now. */
	void Dress(USkeletalMesh* Mesh, UMaterialInterface* Material);

	/** The bones of this frame (EvoSkin::PoseBones), in the space of a body that stands at Stand in the space of the planet, and its colour (custom primitive
	 *  data 0 to 3 of the material). */
	void SetPose(const FTransform& Stand, TConstArrayView<FTransform> Bones, const FLinearColor& Color);

	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
	/** Its bones only change in SetPose: nothing to do again in its own tick. */
	virtual bool ShouldUpdateTransform(bool bLODHasChanged) const override { return false; }

private:
	/** Radius around the origin of the body that holds the whole skin. */
	float Reach = 100.f;
};
