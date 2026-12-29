// Evolution — base class for procedural meshes rebuilt at load time.

#include "Planet/EvoGeneratedMeshComponent.h"

void UEvoGeneratedMeshComponent::Serialize(FArchive& Ar)
{
	// Written to a package: the geometry steps aside for the time of the writing, empty sections stand in its place.
	TArray<FProcMeshSection> Aside;
	if (Ar.IsSaving() && Ar.IsPersistent() && !Ar.IsTransacting() && !Ar.IsObjectReferenceCollector() && !Ar.IsCountingMemory())
	{
		for (int32 Index = 0; Index < GetNumSections(); ++Index)
		{
			FProcMeshSection& Section = *GetProcMeshSection(Index);
			Aside.Add(MoveTemp(Section));
			Section.Reset();
		}
	}
	Super::Serialize(Ar);
	for (int32 Index = 0; Index < Aside.Num(); ++Index) { *GetProcMeshSection(Index) = MoveTemp(Aside[Index]); }
}
