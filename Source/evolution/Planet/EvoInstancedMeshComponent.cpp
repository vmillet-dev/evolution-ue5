// Evolution — instanced meshes of the planet: creatures, flora, ground cover, particles.

#include "Planet/EvoInstancedMeshComponent.h"
#include "HAL/IConsoleManager.h"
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

UEvoInstancedMeshComponent* UEvoInstancedMeshComponent::Make(AActor* Planet, EEvoInstanceFamily InFamily, bool bIndirectLighting)
{
	UEvoInstancedMeshComponent* Mesh = NewObject<UEvoInstancedMeshComponent>(Planet, NAME_None, RF_Transient);
	Mesh->Family = InFamily;
	Mesh->bWantsIndirectLighting = bIndirectLighting;
	Mesh->ApplyIndirectLighting();
	return Mesh;
}

void UEvoInstancedMeshComponent::ApplyIndirectLighting()
{
	const int32 Mask = EvoInstancedMeshPrivate::IndirectLighting.GetValueOnGameThread();
	const bool bTakesPart = Mask < 0 ? bWantsIndirectLighting : (Mask & (1 << static_cast<int32>(Family))) != 0;
	SetAffectDynamicIndirectLighting(bTakesPart);
	SetAffectDistanceFieldLighting(bTakesPart);
}
