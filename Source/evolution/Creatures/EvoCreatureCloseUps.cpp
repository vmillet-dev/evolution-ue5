// Evolution — Blueprint actors in place of the animals closest to the camera.

#include "Creatures/EvoCreatureCloseUps.h"
#include "Creatures/EvoCreatureActor.h"
#include "Creatures/EvoCreatureLook.h"
#include "Creatures/EvoCreaturePose.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulation.h"
#include "Engine/World.h"

void FEvoCreatureCloseUps::Build(TConstArrayView<FEvoCreatureLook> Looks)
{
	Classes.Reset();
	for (const FEvoCreatureLook& Look : Looks)
	{
		Classes.Add(Look.IsValid() ? Look.Set->CloseUpActorClass.LoadSynchronous() : nullptr);
	}
	Used.Init(0, Classes.Num());
}

void FEvoCreatureCloseUps::BeginFrame()
{
	Used.Init(0, Classes.Num());
	Shown.Reset();
}

AEvoCreatureActor* FEvoCreatureCloseUps::Take(UClass* Class, UWorld& World)
{
	while (!Free.IsEmpty())
	{
		AEvoCreatureActor* Actor = Free.Pop();
		if (Actor && Actor->IsA(Class))
		{
			return Actor;
		}
		if (Actor)
		{
			Actor->Destroy();
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	return World.SpawnActor<AEvoCreatureActor>(Class, FTransform::Identity, Params);
}

bool FEvoCreatureCloseUps::Show(const FEvoCreature& Creature, const FEvoCreatureLook& Look, const FEvoCreaturePose& Pose, const FEvoCreaturePlacement& Placement, const FVector& Camera, float DeltaTime)
{
	UClass* Class = Classes[Creature.Archetype];
	if (!Class || Used[Creature.Archetype] >= Look.Set->MaxCloseUpActors)
	{
		return false;
	}
	const AEvoPlanet& Planet = *Placement.Planet;
	const FTransform& PlanetTransform = Planet.GetActorTransform();
	const FVector Ground = PlanetTransform.TransformPosition(Pose.Ground);
	if (FVector::DistSquared(Ground, Camera) > FMath::Square(Look.Set->CloseUpDistance))
	{
		return false;
	}
	AEvoCreatureActor* Actor = Active.FindRef(Creature.Id);
	if (!Actor)
	{
		Actor = Take(Class, *Planet.GetWorld());
		if (!Actor)
		{
			return false;
		}
		Active.Add(Creature.Id, Actor);
		Actor->SetActorHiddenInGame(false);
		FEvoCreatureView View;
		if (const UEvoSimulation* Simulation = Planet.GetSimulation())
		{
			Simulation->GetCreatureView(Creature.Id, View);
		}
		Actor->OnCreatureAssigned(View);
	}
	Actor->SetCreatureScale(Look.GetScale(Creature.Genome, Pose.Growth, Pose.Fade, Placement.Spacing));
	Actor->SetActorLocationAndRotation(Ground, PlanetTransform.TransformRotation(FRotationMatrix::MakeFromXZ(Pose.Forward, Pose.Up).ToQuat()));
	Actor->OnCreaturePose(Creature.Phenotype.Speed, Creature.TargetCell != INDEX_NONE, Creature.State == EEvoCreatureState::Eating, Pose.Growth, DeltaTime);
	Shown.Add(Creature.Id);
	++Used[Creature.Archetype];
	return true;
}

void FEvoCreatureCloseUps::EndFrame()
{
	for (auto It = Active.CreateIterator(); It; ++It)
	{
		if (Shown.Contains(It->Key))
		{
			continue;
		}
		if (AEvoCreatureActor* Actor = It->Value.Get())
		{
			Actor->OnCreatureReleased();
			Actor->SetActorHiddenInGame(true);
			Free.Add(Actor);
		}
		It.RemoveCurrent();
	}
}
