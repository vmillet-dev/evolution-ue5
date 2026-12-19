// Evolution — base class for procedural meshes rebuilt at load time.

#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "EvoGeneratedMeshComponent.generated.h"

/**
 * Procedural mesh whose geometry is always regenerated (on registration, construction or
 * BeginPlay). Its sections are left out of saved packages so levels stay small and diffable:
 * a planet preview alone would otherwise add tens of megabytes to every map.
 */
UCLASS(Abstract, ClassGroup = (Evolution))
class EVOLUTION_API UEvoGeneratedMeshComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UEvoGeneratedMeshComponent(const FObjectInitializer& ObjectInitializer);

	virtual void Serialize(FArchive& Ar) override;
};
