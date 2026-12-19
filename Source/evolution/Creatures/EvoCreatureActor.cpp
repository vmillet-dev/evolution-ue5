// Evolution — close-up creature actor.

#include "Creatures/EvoCreatureActor.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"

AEvoCreatureActor::AEvoCreatureActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetActorEnableCollision(false);
}

void AEvoCreatureActor::OnCreatureAssigned_Implementation(const FEvoCreatureView& View)
{
	Creature = View;
}

void AEvoCreatureActor::OnCreaturePose_Implementation(float Speed, bool bWalking, bool bEating, float Growth, float DeltaSeconds)
{
}

void AEvoCreatureActor::OnCreatureReleased_Implementation()
{
}

float AEvoCreatureActor::GetGeneValue(FName GeneId) const
{
	const UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const UEvoGenomeConfig* GenomeConfig = Simulation ? Simulation->GetGenomeConfig() : nullptr;
	return GenomeConfig ? GenomeConfig->GetGeneValue(Creature.Genome, GeneId) : 0.5f;
}
