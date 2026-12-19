// Evolution — drifting clouds.

#include "Planet/EvoCloudLayerComponent.h"
#include "Components/InstancedStaticMeshComponent.h"

UEvoCloudLayerComponent::UEvoCloudLayerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UEvoCloudLayerComponent::BeginPlay()
{
	Super::BeginPlay();
	Angle = 0.f;
}

void UEvoCloudLayerComponent::BuildClouds(float PlanetRadius)
{
	if (!Puffs)
	{
		return;
	}
	Puffs->ClearInstances();

	FRandomStream Rng(RandomSeed);
	TArray<FTransform> Transforms;
	const float CloudRadius = PlanetRadius * Altitude;
	const float BaseSize = PlanetRadius * PuffSize / FMath::Max(MeshRadius, 1.f);

	for (int32 Cloud = 0; Cloud < CloudCount; ++Cloud)
	{
		// Fewer clouds near the poles, more over the temperate bands.
		FVector Dir = Rng.GetUnitVector();
		Dir.Z *= 0.75f;
		Dir.Normalize();

		const FVector Ref = FMath::Abs(Dir.Z) < 0.99 ? FVector::UpVector : FVector::ForwardVector;
		const FVector T1 = FVector::CrossProduct(Ref, Dir).GetSafeNormal();
		const FVector T2 = FVector::CrossProduct(Dir, T1);
		const float Heading = Rng.FRandRange(0.f, 2.f * PI);
		const FVector Along = T1 * FMath::Cos(Heading) + T2 * FMath::Sin(Heading);
		const FVector Across = FVector::CrossProduct(Dir, Along);

		// Each puff mesh is already a cluster of round lumps: a few of them, loosely grouped, make a cotton cloud.
		const int32 PuffCount = Rng.RandRange(1, 4);
		const float CloudScale = Rng.FRandRange(0.7f, 1.4f);
		for (int32 Puff = 0; Puff < PuffCount; ++Puff)
		{
			const float T = PuffCount == 1 ? 0.f : (float(Puff) / (PuffCount - 1) - 0.5f);
			const float Bulge = 1.f - FMath::Abs(T) * 1.2f;
			const FVector Offset = Along * T * PlanetRadius * PuffSize * 2.2f * CloudScale
				+ Across * Rng.FRandRange(-0.6f, 0.6f) * PlanetRadius * PuffSize * CloudScale;
			const FVector Position = (Dir * CloudRadius + Offset).GetSafeNormal() * (CloudRadius + Bulge * PlanetRadius * PuffSize * 0.4f);
			const float Size = BaseSize * CloudScale * FMath::Lerp(0.55f, 1.15f, FMath::Max(Bulge, 0.f)) * Rng.FRandRange(0.85f, 1.15f);
			const FQuat Rotation = FRotationMatrix::MakeFromZX(Position.GetSafeNormal(), Along).ToQuat();
			const FQuat Spin(Position.GetSafeNormal(), Rng.FRandRange(0.f, 2.f * PI));
			Transforms.Add(FTransform(Spin * Rotation, Position, FVector(Size * 1.1f, Size, Size * 0.8f)));
		}
	}
	Puffs->AddInstances(Transforms, false, false, false);
}

void UEvoCloudLayerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Angle = FMath::Fmod(Angle + DriftSpeed * DeltaTime, 360.f);
	SetRelativeRotation(FQuat(DriftAxis.GetSafeNormal(), FMath::DegreesToRadians(Angle)));
}
