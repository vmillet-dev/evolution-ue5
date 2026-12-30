// Evolution — instanced meshes of the planet: creatures, flora, ground cover, particles.

#include "Planet/EvoInstancedMeshComponent.h"
#include "Planet/EvoPlanet.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "MaterialShared.h"
#include "UObject/UObjectIterator.h"

namespace EvoInstancedMeshPrivate
{
	static void Refresh(IConsoleVariable*)
	{
		for (TObjectIterator<UEvoInstancedMeshComponent> It; It; ++It)
		{
			if (It->IsRegistered()) { It->ApplyIndirectLighting(); }
		}
	}

	/** Cost comparison in the same game: families that take part in indirect lighting (Lumen, distance fields). */
	static TAutoConsoleVariable<int32> IndirectLighting(TEXT("evo.IndirectLighting"), -1,
		TEXT("Instanced meshes in Lumen and the distance fields: -1 as set on the components, else a sum of 1 creatures, 2 flora, 4 ground cover, 8 particles and flocks (15: everything, as before)"),
		FConsoleVariableDelegate::CreateStatic(&Refresh));
}

UEvoInstancedMeshComponent* UEvoInstancedMeshComponent::Make(AEvoPlanet& Planet, EEvoInstanceFamily InFamily, UStaticMesh* Model, UMaterialInterface* Material, int32 NumCustomFloats, bool bInCastShadow, bool bIndirectLighting)
{
	UEvoInstancedMeshComponent* Mesh = NewObject<UEvoInstancedMeshComponent>(&Planet, NAME_None, RF_Transient);
	Mesh->Family = InFamily;
	Mesh->bWantsIndirectLighting = bIndirectLighting;
	// Spread over the planet anyway (CalcBounds).
	Mesh->PlanetBounds = 1.3f * Planet.PlanetRadius;
	Mesh->ApplyIndirectLighting();
	Mesh->SetupAttachment(Planet.GetRootComponent());
	Mesh->SetStaticMesh(Model);
	if (Material)
	{
		Mesh->SetMaterial(0, Material);
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(bInCastShadow);
	Mesh->NumCustomDataFloats = NumCustomFloats;
	return Mesh;
}

void UEvoInstancedMeshComponent::ApplyIndirectLighting()
{
	const int32 Mask = EvoInstancedMeshPrivate::IndirectLighting.GetValueOnGameThread();
	const bool bTakesPart = Mask < 0 ? bWantsIndirectLighting : (Mask & (1 << static_cast<int32>(Family))) != 0;
	SetAffectDynamicIndirectLighting(bTakesPart);
	SetAffectDistanceFieldLighting(bTakesPart);
}

void UEvoInstancedMeshComponent::BeginWrite(int32 Count, int32 NumCustomFloats)
{
	if (NumCustomDataFloats != NumCustomFloats) { SetNumCustomDataFloats(NumCustomFloats); }
	int32 Current = GetInstanceCount();
	// Instances only grow (unused ones are collapsed); shrink when massively oversized.
	if (Current > Count * 2 + 256)
	{
		ClearInstances();
		Current = NumShown = 0;
	}
	if (Current < Count)
	{
		// Room to spare: a change of the number of instances makes the renderer add the whole mesh again.
		TArray<FTransform> Extra;
		Extra.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Count - Current + 32 + Count / 8);
		AddInstances(Extra, false, false, false);
	}
	Cursor = 0;
}

void UEvoInstancedMeshComponent::Write(TArrayView<FInstancedStaticMeshInstanceData> Instances, TConstArrayView<float> CustomData)
{
	if (Instances.IsEmpty()) { return; }
	// A block already shown as it is stays on the GPU: nothing to upload, and the shadows cached for it remain valid.
	if (FMemory::Memcmp(&PerInstanceSMData[Cursor], Instances.GetData(), Instances.Num() * sizeof(FInstancedStaticMeshInstanceData)) != 0)
	{
		BatchUpdateInstancesData(Cursor, Instances.Num(), Instances.GetData(), false, true);
	}
	if (!CustomData.IsEmpty() && FMemory::Memcmp(&PerInstanceSMCustomData[Cursor * NumCustomDataFloats], CustomData.GetData(), CustomData.Num() * sizeof(float)) != 0)
	{
		SetCustomData(Cursor, Cursor + Instances.Num() - 1, CustomData, false);
	}
	Cursor += Instances.Num();
}

void UEvoInstancedMeshComponent::EndWrite()
{
	if (Cursor < NumShown)
	{
		TArray<FInstancedStaticMeshInstanceData> Hidden;
		Hidden.Init(FInstancedStaticMeshInstanceData(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector).ToMatrixWithScale()), NumShown - Cursor);
		BatchUpdateInstancesData(Cursor, Hidden.Num(), Hidden.GetData(), false, true);
	}
	NumShown = Cursor;
}

void UEvoInstancedMeshComponent::WriteAll(const TArray<FTransform>& Transforms, TConstArrayView<float> CustomData, int32 NumCustomFloats)
{
	TArray<FInstancedStaticMeshInstanceData> Instances;
	Instances.Reserve(Transforms.Num());
	for (const FTransform& Transform : Transforms) { Instances.Emplace(Transform.ToMatrixWithScale()); }
	BeginWrite(Instances.Num(), NumCustomFloats);
	Write(Instances, CustomData);
	EndWrite();
}

FBoxSphereBounds UEvoInstancedMeshComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	// Translucent instances keep their own bounds, which sort them against the sea.
	bool bPlanet = PlanetBounds > 0.f;
	for (int32 Slot = 0; bPlanet && Slot < GetNumMaterials(); ++Slot)
	{
		const UMaterialInterface* Material = GetMaterial(Slot);
		bPlanet = Material && IsOpaqueOrMaskedBlendMode(*Material);
	}
	return bPlanet ? FBoxSphereBounds(FVector::ZeroVector, FVector(PlanetBounds), PlanetBounds).TransformBy(LocalToWorld) : Super::CalcBounds(LocalToWorld);
}
