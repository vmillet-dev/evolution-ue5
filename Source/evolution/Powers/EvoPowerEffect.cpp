// Evolution — power visual effects.

#include "Powers/EvoPowerEffect.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace EvoEffectPrivate
{
	static float EaseOutCubic(float T) { const float U = 1.f - T; return 1.f - U * U * U; }

	static void ConfigureCosmetic(UPrimitiveComponent* Component)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(false);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
	}
}

AEvoPowerEffect::AEvoPowerEffect()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Ring = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ring"));
	Ring->SetupAttachment(Root);
	EvoEffectPrivate::ConfigureCosmetic(Ring);

	Particles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Particles"));
	Particles->SetupAttachment(Root);
	EvoEffectPrivate::ConfigureCosmetic(Particles);
}

void AEvoPowerEffect::Setup(const FLinearColor& InColor, float InRadius, float InDelay)
{
	Color = InColor;
	Radius = FMath::Max(InRadius, 10.f);
	Delay = FMath::Max(InDelay, 0.f);
}

void AEvoPowerEffect::BeginPlay()
{
	Super::BeginPlay();

	if (Ring->GetStaticMesh())
	{
		RingMaterial = Ring->CreateDynamicMaterialInstance(0);
	}
	if (Particles->GetStaticMesh())
	{
		ParticleMaterial = Particles->CreateDynamicMaterialInstance(0);
	}
	if (RingMaterial)
	{
		RingMaterial->SetVectorParameterValue(ColorParameter, Color * RingIntensity);
	}
	if (ParticleMaterial)
	{
		ParticleMaterial->SetVectorParameterValue(ColorParameter, Color * ParticleIntensity);
	}

	ParticleSeeds.Reset(ParticleCount);
	ParticleTransforms.Reset(ParticleCount);
	for (int32 Index = 0; Index < ParticleCount; ++Index)
	{
		const FVector2D Disc = FMath::RandPointInCircle(1.f);
		ParticleSeeds.Add(FVector(Disc.X, Disc.Y, FMath::FRandRange(0.f, 1.f)));
		ParticleTransforms.Add(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
	}
	Particles->ClearInstances();
	if (ParticleCount > 0 && Particles->GetStaticMesh())
	{
		Particles->AddInstances(ParticleTransforms, false);
	}

	UpdateEffect(0.f);
	SetLifeSpan(Delay + Duration + 1.f);
	OnEffectStarted(Color, Radius);
}

void AEvoPowerEffect::Tick(float DeltaSeconds)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_DrawPowerEffect);
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float T = (Age - Delay) / FMath::Max(Duration, 0.01f);
	if (T >= 0.f)
	{
		UpdateEffect(FMath::Min(T, 1.f));
	}
	if (T >= 1.f)
	{
		Destroy();
	}
}

void AEvoPowerEffect::UpdateEffect(float T)
{
	const float Scale = FMath::Lerp(RingStartScale, RingEndScale, EvoEffectPrivate::EaseOutCubic(T)) * Radius / FMath::Max(RingMeshRadius, 1.f);
	Ring->SetRelativeScale3D(FVector(Scale, Scale, Scale * 0.5f));
	if (RingMaterial)
	{
		RingMaterial->SetScalarParameterValue(OpacityParameter, FMath::Pow(1.f - T, 1.5f));
	}
	UpdateParticles(T);
}

void AEvoPowerEffect::UpdateParticles(float T)
{
	if (ParticleSeeds.Num() == 0 || Particles->GetInstanceCount() != ParticleSeeds.Num())
	{
		return;
	}

	const float Elapsed = T * Duration;
	const float Life = FMath::Max(Duration - ParticleStagger, 0.1f);
	const float Travel = ParticleTravel * Radius;
	const float BaseScale = ParticleSize / FMath::Max(ParticleMeshRadius, 1.f);

	for (int32 Index = 0; Index < ParticleSeeds.Num(); ++Index)
	{
		const FVector& Seed = ParticleSeeds[Index];
		const float Speed = 0.7f + 0.6f * FMath::Frac(Seed.Z * 7.31f);
		const float P = FMath::Clamp((Elapsed - Seed.Z * ParticleStagger) / Life, 0.f, 1.f);
		const FVector2D Disc(Seed.X * Radius * 0.8f, Seed.Y * Radius * 0.8f);

		FVector Position;
		switch (ParticleMotion)
		{
		case EEvoParticleMotion::Rise:
			Position = FVector(Disc.X, Disc.Y, P * Travel * Speed);
			break;
		case EEvoParticleMotion::Fall:
			Position = FVector(Disc.X, Disc.Y, (1.f - P) * Travel * Speed);
			break;
		case EEvoParticleMotion::Burst:
		{
			const FVector2D Dir = Disc.GetSafeNormal();
			const float Distance = EvoEffectPrivate::EaseOutCubic(P) * Radius * Speed;
			Position = FVector(Dir.X * Distance, Dir.Y * Distance, FMath::Sin(P * PI) * Travel * 0.5f);
			break;
		}
		case EEvoParticleMotion::Swirl:
		default:
		{
			const float Angle = FMath::Atan2(Disc.Y, Disc.X) + P * 2.f * PI * Speed;
			const float R = Disc.Size() * (1.f - 0.5f * P) + Radius * 0.1f;
			Position = FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, P * Travel * 0.6f);
			break;
		}
		}

		const float Envelope = (P <= 0.f || P >= 1.f) ? 0.f : FMath::Sin(P * PI);
		const float S = BaseScale * Envelope * Speed;
		ParticleTransforms[Index] = FTransform(FRotator(P * 360.f * Speed, Seed.Z * 360.f, 0.f), Position, FVector(S));
	}
	Particles->BatchUpdateInstancesTransforms(0, ParticleTransforms, false, true, true);

	if (ParticleMaterial)
	{
		ParticleMaterial->SetScalarParameterValue(OpacityParameter, 1.f - T * T);
	}
}

// ------------------------------------------------------------------------------------------------

AEvoMeteorEffect::AEvoMeteorEffect()
{
	Rock = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rock"));
	Rock->SetupAttachment(Root);
	EvoEffectPrivate::ConfigureCosmetic(Rock);

	Flash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flash"));
	Flash->SetupAttachment(Root);
	EvoEffectPrivate::ConfigureCosmetic(Flash);

	Trail = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Trail"));
	Trail->SetupAttachment(Root);
	EvoEffectPrivate::ConfigureCosmetic(Trail);

	ParticleMotion = EEvoParticleMotion::Burst;
	Duration = 2.2f;
	ParticleCount = 40;
}

void AEvoMeteorEffect::BeginPlay()
{
	// Slanted entry, so the fall reads well from an orbital camera.
	const FVector Tilt = FVector(FMath::FRandRange(-0.6f, 0.6f), FMath::FRandRange(-0.6f, 0.6f), 1.f).GetSafeNormal();
	FallDirection = Tilt;

	Super::BeginPlay();

	if (Flash->GetStaticMesh())
	{
		FlashMaterial = Flash->CreateDynamicMaterialInstance(0);
		FlashMaterial->SetVectorParameterValue(ColorParameter, Color * 8.f);
	}
	Flash->SetVisibility(false);
	Ring->SetVisibility(false);
	Particles->SetVisibility(false);

	TrailPositions.Init(FallDirection * FallHeight * Radius, TrailLength);
	TArray<FTransform> Transforms;
	Transforms.Init(FTransform(FQuat::Identity, FallDirection * FallHeight * Radius, FVector::ZeroVector), TrailLength);
	Trail->ClearInstances();
	if (Trail->GetStaticMesh())
	{
		Trail->AddInstances(Transforms, false);
	}
}

void AEvoMeteorEffect::Tick(float DeltaSeconds)
{
	if (!bImpacted && Age < Delay)
	{
		// Accelerating fall.
		const float Alpha = FMath::Clamp((Age + DeltaSeconds) / FMath::Max(Delay, 0.01f), 0.f, 1.f);
		const FVector Position = FallDirection * FallHeight * Radius * (1.f - Alpha * Alpha);
		const float RockScale = RockSize * Radius / 50.f;
		Rock->SetRelativeLocation(Position);
		Rock->SetRelativeScale3D(FVector(RockScale));
		Rock->AddLocalRotation(FRotator(220.f * DeltaSeconds, 140.f * DeltaSeconds, 0.f));

		TrailPositions.Insert(Position, 0);
		TrailPositions.SetNum(TrailLength);
		if (Trail->GetInstanceCount() == TrailLength)
		{
			TArray<FTransform> Transforms;
			Transforms.Reserve(TrailLength);
			for (int32 Index = 0; Index < TrailLength; ++Index)
			{
				const float Fade = 1.f - float(Index) / TrailLength;
				Transforms.Add(FTransform(FQuat::Identity, TrailPositions[Index], FVector(RockScale * 0.9f * Fade)));
			}
			Trail->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
		}
	}
	else if (!bImpacted)
	{
		bImpacted = true;
		Rock->SetVisibility(false);
		Trail->SetVisibility(false);
		Flash->SetVisibility(true);
		Ring->SetVisibility(true);
		Particles->SetVisibility(true);
		OnImpact();
	}
	Super::Tick(DeltaSeconds);
}

void AEvoMeteorEffect::UpdateEffect(float T)
{
	Super::UpdateEffect(T);
	if (bImpacted)
	{
		const float FlashT = FMath::Clamp(T * 4.f, 0.f, 1.f);
		const float Scale = FlashScale * Radius / 50.f * EvoEffectPrivate::EaseOutCubic(FlashT);
		Flash->SetRelativeScale3D(FVector(Scale));
		if (FlashMaterial)
		{
			FlashMaterial->SetScalarParameterValue(OpacityParameter, FMath::Pow(1.f - FlashT, 2.f));
		}
	}
}
