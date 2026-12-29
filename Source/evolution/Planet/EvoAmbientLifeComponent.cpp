// Evolution — decorative wildlife.

#include "Planet/EvoAmbientLifeComponent.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

UEvoAmbientLifeComponent::UEvoAmbientLifeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

AEvoPlanet* UEvoAmbientLifeComponent::GetPlanet() const
{
	return Cast<AEvoPlanet>(GetOwner());
}

void UEvoAmbientLifeComponent::OnUnregister()
{
	for (UInstancedStaticMeshComponent* Ism : FlockMeshes)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	FlockMeshes.Reset();
	Runtime.Reset();
	Super::OnUnregister();
}

bool UEvoAmbientLifeComponent::IsInHabitat(const FEvoAmbientFlock& Flock, const FVector& Direction, int32& InOutHint) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const FEvoHexGrid* Grid = Planet->GetGrid();
	InOutHint = Grid->FindNearestCell(FVector3f(Direction), InOutHint);
	const float Altitude = Planet->GetAltitudes()[InOutHint];
	return Flock.Habitat == EEvoAmbientHabitat::Land ? Altitude >= 0.f : Altitude < -0.03f;
}

void UEvoAmbientLifeComponent::Build()
{
	AEvoPlanet* Planet = GetPlanet();
	for (UInstancedStaticMeshComponent* Ism : FlockMeshes)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	FlockMeshes.Reset();
	Runtime.Reset();
	Runtime.SetNum(Flocks.Num());
	Rng.Initialize(4242);

	const FEvoHexGrid* Grid = Planet->GetGrid();
	for (int32 FlockIndex = 0; FlockIndex < Flocks.Num(); ++FlockIndex)
	{
		const FEvoAmbientFlock& Flock = Flocks[FlockIndex];
		FFlockRuntime& Data = Runtime[FlockIndex];
		if (!Flock.Mesh)
		{
			continue;
		}
		UInstancedStaticMeshComponent* Ism = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::Particles, false);
		Ism->SetupAttachment(Planet->GetRootComponent());
		Ism->SetStaticMesh(Flock.Mesh);
		if (Flock.Material)
		{
			Ism->SetMaterial(0, Flock.Material);
		}
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ism->SetCanEverAffectNavigation(false);
		Ism->SetCastShadow(Flock.bCastShadow);
		Ism->NumCustomDataFloats = 4;
		Ism->RegisterComponent();
		Data.Ism = Ism;
		FlockMeshes.Add(Ism);

		// Groups start in their habitat.
		for (int32 G = 0; G < Flock.Groups; ++G)
		{
			FGroup& Group = Data.Groups.AddDefaulted_GetRef();
			for (int32 Try = 0; Try < 200; ++Try)
			{
				Group.Direction = Rng.GetUnitVector();
				if (IsInHabitat(Flock, Group.Direction, Group.CellHint))
				{
					break;
				}
			}
			const FVector Side = FVector::CrossProduct(Group.Direction, FMath::Abs(Group.Direction.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
			Group.Heading = Side.RotateAngleAxis(Rng.FRandRange(0.f, 360.f), Group.Direction);
			Group.TurnTimer = Rng.FRandRange(0.f, Flock.TurnInterval);
			Group.Phase = Rng.FRandRange(0.f, 2.f * PI);
		}

		// Formation: a loose V for birds, a jittered blob for fish.
		for (int32 M = 0; M < Flock.PerGroup; ++M)
		{
			if (Flock.Habitat == EEvoAmbientHabitat::Land)
			{
				const int32 Rank = (M + 1) / 2;
				const float Side = (M % 2 == 0) ? 1.f : -1.f;
				Data.MemberOffsets.Add(FVector2f(-0.55f * Rank + Rng.FRandRange(-0.1f, 0.1f), Side * 0.45f * Rank + Rng.FRandRange(-0.1f, 0.1f)));
			}
			else
			{
				const float Angle = Rng.FRandRange(0.f, 2.f * PI);
				const float Radius = FMath::Sqrt(Rng.FRand());
				Data.MemberOffsets.Add(FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
		}

		TArray<float> Colors;
		const int32 Total = Flock.Groups * Flock.PerGroup;
		for (int32 Index = 0; Index < Total; ++Index)
		{
			const float V = Rng.FRandRange(0.85f, 1.1f);
			const FLinearColor C = FMath::Lerp(Flock.Color, SilhouetteColor, SilhouetteBlend) * V;
			Colors.Append({ C.R, C.G, C.B, 1.f });
		}
		TArray<FTransform> Initial;
		Initial.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Total);
		Ism->AddInstances(Initial, false, false, false);
		if (Total > 0)
		{
			Ism->SetCustomData(0, Total - 1, Colors, true);
		}
	}
	(void)Grid;
}

void UEvoAmbientLifeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_DrawAmbientLife);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}
	if (BuiltWorldGeneration != Simulation->GetWorldGeneration())
	{
		BuiltWorldGeneration = Simulation->GetWorldGeneration();
		Build();
	}

	const float Spacing = Planet->GetCellSpacing();
	const float Radius = Planet->PlanetRadius;
	const float Time = GetWorld()->GetTimeSeconds();
	const float Dt = FMath::Min(DeltaTime, 0.1f);

	// Close to the ground only the simulated animals remain on screen.
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const float CameraAltitude = (FVector::Dist(Camera->GetCameraLocation(), Planet->GetActorLocation()) - Radius) / FMath::Max(Radius, 1.f);
		Visibility = FMath::Clamp((CameraAltitude - HideBelowAltitude) / FMath::Max(FadeAltitudeRange, 0.01f), 0.f, 1.f);
	}
	const bool bWasHidden = bHidden;
	bHidden = Visibility <= 0.f;
	if (bHidden && bWasHidden)
	{
		return;
	}

	for (int32 FlockIndex = 0; FlockIndex < Flocks.Num(); ++FlockIndex)
	{
		const FEvoAmbientFlock& Flock = Flocks[FlockIndex];
		FFlockRuntime& Data = Runtime[FlockIndex];
		UInstancedStaticMeshComponent* Ism = Data.Ism.Get();
		if (!Ism)
		{
			continue;
		}
		const float ShellRadius = Flock.Habitat == EEvoAmbientHabitat::Land ? Radius * (1.f + Flock.Height) : Planet->GetWaterRadius() - Radius * Flock.Height;
		const float AngularSpeed = Flock.Speed * Spacing / ShellRadius;
		const float Scale = Flock.Size * Spacing / FMath::Max(Flock.MeshLength, 1.f) * Visibility;
		const float GroupRadius = Flock.Spread * Spacing;

		Data.Transforms.Reset();
		for (FGroup& Group : Data.Groups)
		{
			// Wander, and turn back towards home when the group leaves its habitat.
			Group.TurnTimer -= Dt;
			if (Group.TurnTimer <= 0.f)
			{
				Group.TurnTimer = Flock.TurnInterval * Rng.FRandRange(0.6f, 1.4f);
				Group.TurnRate = Rng.FRandRange(-0.5f, 0.5f);
			}
			const FVector Ahead = (Group.Direction + Group.Heading * AngularSpeed * 3.f).GetSafeNormal();
			int32 AheadHint = Group.CellHint;
			if (!IsInHabitat(Flock, Ahead, AheadHint))
			{
				Group.TurnRate = 1.6f * FMath::Sign(Group.TurnRate == 0.f ? 1.f : Group.TurnRate);
			}
			Group.Heading = Group.Heading.RotateAngleAxisRad(Group.TurnRate * Dt, Group.Direction);
			Group.Direction = Group.Direction.RotateAngleAxisRad(AngularSpeed * Dt, FVector::CrossProduct(Group.Direction, Group.Heading).GetSafeNormal());
			Group.Direction.Normalize();
			Group.Heading = (Group.Heading - Group.Direction * (Group.Heading | Group.Direction)).GetSafeNormal();
			IsInHabitat(Flock, Group.Direction, Group.CellHint);

			const FVector Up = Group.Direction;
			const FVector Forward = Group.Heading;
			const FVector Right = FVector::CrossProduct(Up, Forward);
			for (int32 M = 0; M < Data.MemberOffsets.Num(); ++M)
			{
				const FVector2f& Offset = Data.MemberOffsets[M];
				const float Wobble = FMath::Sin(Time * (Flock.Habitat == EEvoAmbientHabitat::Land ? 2.3f : 6.f) + Group.Phase + M * 1.7f);
				const FVector Local = Forward * Offset.X * GroupRadius + Right * Offset.Y * GroupRadius + Up * Wobble * GroupRadius * 0.08f;
				const FVector Position = (Up * ShellRadius + Local).GetSafeNormal() * ShellRadius;
				const FVector MemberUp = Position.GetSafeNormal();
				FQuat Rotation = FRotationMatrix::MakeFromXZ(Forward, MemberUp).ToQuat();
				const float Angle = FMath::DegreesToRadians(Flock.WobbleDegrees * Wobble);
				Rotation = Rotation * (Flock.Habitat == EEvoAmbientHabitat::Land ? FQuat(FVector::ForwardVector, Angle + Group.TurnRate * 0.5f) : FQuat(FVector::UpVector, Angle));
				Data.Transforms.Add(FTransform(Rotation, Position, FVector(Scale)));
			}
		}
		if (Data.Transforms.Num() == Ism->GetInstanceCount() && Data.Transforms.Num() > 0)
		{
			Ism->BatchUpdateInstancesTransforms(0, Data.Transforms, false, false, true);
		}
	}
}
