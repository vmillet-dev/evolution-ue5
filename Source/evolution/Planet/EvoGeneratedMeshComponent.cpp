// Evolution — base class for procedural meshes rebuilt at load time.

#include "Planet/EvoGeneratedMeshComponent.h"
#include "UObject/UnrealType.h"

namespace EvoGeneratedMeshPrivate
{
	/** ProcMeshSections is private in UProceduralMeshComponent: reach it through reflection. */
	static TArray<FProcMeshSection>* GetSections(UProceduralMeshComponent* Component)
	{
		static FArrayProperty* const Property = FindFProperty<FArrayProperty>(UProceduralMeshComponent::StaticClass(), TEXT("ProcMeshSections"));
		return Property ? Property->ContainerPtrToValuePtr<TArray<FProcMeshSection>>(Component) : nullptr;
	}
}

UEvoGeneratedMeshComponent::UEvoGeneratedMeshComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UEvoGeneratedMeshComponent::Serialize(FArchive& Ar)
{
	const bool bStripGeometry = Ar.IsSaving() && Ar.IsPersistent() && !Ar.IsTransacting()
		&& !Ar.IsObjectReferenceCollector() && !Ar.IsCountingMemory();

	TArray<FProcMeshSection>* Sections = bStripGeometry ? EvoGeneratedMeshPrivate::GetSections(this) : nullptr;
	if (!Sections || Sections->IsEmpty())
	{
		Super::Serialize(Ar);
		return;
	}

	TArray<FProcMeshSection> Stash = MoveTemp(*Sections);
	Sections->Reset();
	Super::Serialize(Ar);
	*Sections = MoveTemp(Stash);
}
