// Evolution — the skin of one animal near the camera (prototype).

#include "Creatures/EvoSkinComponent.h"
#include "Creatures/EvoCreatureSkin.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

UEvoSkinComponent::UEvoSkinComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Sent to the graphics card even when it was not on screen the frame before: an animal that comes into view must not show an old pose.
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

UEvoSkinComponent* UEvoSkinComponent::Make(AActor* Planet, USkeletalMesh* Mesh, UMaterialInterface* Material, bool bIndirectLighting)
{
	UEvoSkinComponent* Skin = NewObject<UEvoSkinComponent>(Planet, NAME_None, RF_Transient);
	Skin->SetupAttachment(Planet->GetRootComponent());
	Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Skin->SetGenerateOverlapEvents(false);
	Skin->SetCanEverAffectNavigation(false);
	Skin->SetAffectDynamicIndirectLighting(bIndirectLighting);
	Skin->SetAffectDistanceFieldLighting(bIndirectLighting);
	Skin->Dress(Mesh, Material);
	Skin->RegisterComponent();
	return Skin;
}

void UEvoSkinComponent::Dress(USkeletalMesh* Mesh, UMaterialInterface* Material)
{
	SetSkinnedAssetAndUpdate(Mesh, true);
	SetMaterial(0, Material);
}

void UEvoSkinComponent::SetPose(const FTransform& Stand, TConstArrayView<FTransform> Bones, const FLinearColor& Color)
{
	// The mesh of the asset was made for other bones: made again by the content builder once it is deleted.
	if (BoneSpaceTransforms.Num() != Bones.Num() + 1) { return; }
	float Farthest = 0.f;
	for (int32 Bone = 0; Bone < Bones.Num(); ++Bone)
	{
		// Every bone hangs from the root, which never moves: its place relative to its parent is its place in the body.
		BoneSpaceTransforms[Bone + 1] = Bones[Bone];
		Farthest = FMath::Max(Farthest, static_cast<float>(Bones[Bone].GetTranslation().Size() + 1.5 * EvoSkin::Radius * Bones[Bone].GetScale3D().GetAbsMax()));
	}
	// In steps, so that a body that breathes keeps its bounds.
	const float Needed = 25.f * FMath::CeilToFloat(Farthest / 25.f);
	const bool bBounds = Needed != Reach;
	Reach = Needed;
	SetRelativeTransform(Stand);
	if (bBounds)
	{
		UpdateBounds();
		MarkRenderTransformDirty();
	}
	SetCustomPrimitiveDataVector4(0, FVector4(Color.R, Color.G, Color.B, Color.A));
	RefreshBoneTransforms(nullptr);
	MarkRenderDynamicDataDirty();
}

FBoxSphereBounds UEvoSkinComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	return FBoxSphereBounds(FVector::ZeroVector, FVector(Reach), Reach).TransformBy(LocalToWorld);
}
