// Evolution — animated specks over the cells.

#include "Planet/EvoCellParticlesComponent.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoVegetationComponent.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Ecology/EvoFoodResource.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

namespace EvoCellParticlesPrivate
{
	static const FTransform Hidden(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);

	/** Stable pseudo-random value in [0, 1) for a cell, a particle and a channel. */
	static float Hash(int32 Cell, int32 Index, int32 Channel)
	{
		uint32 H = static_cast<uint32>(Cell) * 73856093u ^ static_cast<uint32>(Index + 1) * 19349663u ^ static_cast<uint32>(Channel + 7) * 83492791u;
		H ^= H >> 13; H *= 0x5bd1e995u; H ^= H >> 15;
		return static_cast<float>(H & 0xFFFFFFu) / static_cast<float>(0x1000000u);
	}
}

UEvoCellParticlesComponent::UEvoCellParticlesComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

AEvoPlanet* UEvoCellParticlesComponent::GetPlanet() const
{
	return Cast<AEvoPlanet>(GetOwner());
}

const UEvoFloraSet* UEvoCellParticlesComponent::GetFlora() const
{
	if (Flora)
	{
		return Flora;
	}
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoVegetationComponent* Vegetation = Planet ? Planet->GetVegetation() : nullptr;
	return Vegetation ? Vegetation->Flora.Get() : nullptr;
}

float UEvoCellParticlesComponent::ReadSignal(const UEvoSimulationSubsystem& Simulation, EEvoCellSignal Signal, int32 Food, int32 Cell)
{
	const UEvoSimulationConfig* Config = Simulation.GetConfig();
	switch (Signal)
	{
	case EEvoCellSignal::FoodStock:
		return Food == INDEX_NONE ? 0.f : FMath::Clamp(Simulation.GetFoodAmount(Food, Cell) / Simulation.GetFoodDisplayMax(Food), 0.f, 1.f);
	case EEvoCellSignal::Fire:
	{
		const TArray<float>& Heat = Simulation.GetTransientTemperatures();
		return Heat.IsValidIndex(Cell) ? FMath::Clamp(Heat[Cell] / 20.f, 0.f, 1.f) : 0.f;
	}
	case EEvoCellSignal::Mutation:
	{
		const TArray<float>& Boost = Simulation.GetMutationBoost();
		return Boost.IsValidIndex(Cell) ? FMath::Clamp(Boost[Cell] / 2.f, 0.f, 1.f) : 0.f;
	}
	case EEvoCellSignal::Seeding:
	{
		const TArray<float>& Times = Simulation.GetSeedingTimes();
		return Times.IsValidIndex(Cell) ? FMath::Clamp(1.f - (Simulation.GetSimTime() - Times[Cell]) / 60.f, 0.f, 1.f) : 0.f;
	}
	default:
		(void)Config;
		return 0.f;
	}
}

void UEvoCellParticlesComponent::OnUnregister()
{
	for (UInstancedStaticMeshComponent* Ism : EffectMeshes)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	EffectMeshes.Reset();
	Effects.Reset();
	Super::OnUnregister();
}

void UEvoCellParticlesComponent::Build()
{
	for (UInstancedStaticMeshComponent* Ism : EffectMeshes)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	EffectMeshes.Reset();
	Effects.Reset();

	AEvoPlanet* Planet = GetPlanet();
	const UEvoFloraSet* Set = GetFlora();
	BuiltFlora = Set;
	if (!Planet || !Set)
	{
		return;
	}
	const UEvoSimulationSubsystem* Simulation = Planet->GetSimulation();
	Effects.SetNum(Set->Particles.Num());
	for (int32 Index = 0; Index < Set->Particles.Num(); ++Index)
	{
		const FEvoCellParticles& Def = Set->Particles[Index];
		FEffectRuntime& Effect = Effects[Index];
		Effect.Food = Def.FoodResource.IsNone() || !Simulation ? INDEX_NONE : Simulation->FindFood(Def.FoodResource);
		if (!Def.Mesh || (Def.Signal == EEvoCellSignal::FoodStock && Effect.Food == INDEX_NONE))
		{
			continue;
		}
		UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(Planet, NAME_None, RF_Transient);
		Ism->SetupAttachment(Planet->GetRootComponent());
		Ism->SetStaticMesh(Def.Mesh);
		if (Def.Material)
		{
			Ism->SetMaterial(0, Def.Material);
		}
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ism->SetGenerateOverlapEvents(false);
		Ism->SetCanEverAffectNavigation(false);
		Ism->SetCastShadow(false);
		Ism->NumCustomDataFloats = 4;
		Ism->RegisterComponent();

		// A fixed pool of instances: the budget never grows with the planet.
		Effect.Capacity = Def.MaxCells * Def.ParticlesPerCell;
		TArray<FTransform> Initial;
		Initial.Init(EvoCellParticlesPrivate::Hidden, Effect.Capacity);
		Ism->AddInstances(Initial, false, false, false);
		TArray<float> Colors;
		Colors.Reserve(Effect.Capacity * 4);
		for (int32 K = 0; K < Effect.Capacity; ++K)
		{
			const float Mix = EvoCellParticlesPrivate::Hash(K, 3, 11);
			const FLinearColor C = FMath::Lerp(Def.Color, Def.SecondColor, Mix * Mix) * (0.85f + 0.3f * EvoCellParticlesPrivate::Hash(K, 5, 13));
			Colors.Append({ C.R, C.G, C.B, 1.f });
		}
		if (Effect.Capacity > 0)
		{
			Ism->SetCustomData(0, Effect.Capacity - 1, Colors, true);
		}
		Effect.Ism = Ism;
		EffectMeshes.Add(Ism);
	}
}

float UEvoCellParticlesComponent::GetZoomBlend(const FVector& CameraLocal) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoFloraSet* Set = GetFlora();
	if (!Planet || !Set)
	{
		return 0.f;
	}
	const float Altitude = (CameraLocal.Size() - Planet->PlanetRadius) / FMath::Max(Planet->PlanetRadius, 1.f);
	return FMath::Clamp((Altitude - Set->NearAltitude) / FMath::Max(Set->FarAltitude - Set->NearAltitude, 0.01f), 0.f, 1.f);
}

void UEvoCellParticlesComponent::Select(const UEvoSimulationSubsystem& Simulation, const FVector& CameraLocal)
{
	const UEvoFloraSet* Set = GetFlora();
	const FEvoHexGrid& Grid = Simulation.GetGrid();
	const FVector CameraDir = CameraLocal.GetSafeNormal();
	const float CameraDistance = CameraLocal.Size();
	const float Radius = GetPlanet()->PlanetRadius;
	// Cells behind the horizon are never drawn: their specks would be hidden anyway.
	const float Horizon = FMath::Clamp(Radius / FMath::Max(CameraDistance, Radius * 1.001f), 0.f, 1.f);

	struct FCandidate { int32 Cell; float Signal; float Score; };
	TArray<FCandidate> Candidates;
	for (int32 Index = 0; Index < Effects.Num() && Index < Set->Particles.Num(); ++Index)
	{
		FEffectRuntime& Effect = Effects[Index];
		const FEvoCellParticles& Def = Set->Particles[Index];
		if (!Effect.Ism.IsValid())
		{
			continue;
		}
		Candidates.Reset();
		for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
		{
			const FVector Dir(Grid.GetCellCenter(Cell));
			const float Facing = Dir | CameraDir;
			if (Facing < Horizon * 0.98f)
			{
				continue;
			}
			const float Signal = ReadSignal(Simulation, Def.Signal, Effect.Food, Cell);
			if (Signal < FMath::Max(Def.MinSignal, 0.001f))
			{
				continue;
			}
			// Strong cells first, near ones before far ones.
			const float Distance = FVector::Dist(Dir * Radius, CameraLocal) / Radius;
			Candidates.Add({ Cell, Signal, Signal / (0.15f + Distance) });
		}
		Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.Score > B.Score; });
		const int32 Kept = FMath::Min(Candidates.Num(), Def.MaxCells);

		for (FActiveCell& Active : Effect.Cells)
		{
			Active.bSelected = false;
		}
		for (int32 K = 0; K < Kept; ++K)
		{
			FActiveCell* Active = Effect.Cells.FindByPredicate([&](const FActiveCell& A) { return A.Cell == Candidates[K].Cell; });
			if (!Active)
			{
				if (Effect.Cells.Num() >= Def.MaxCells)
				{
					// Pool full: replace the faintest fading cell, or wait for one to fade out.
					int32 Weakest = INDEX_NONE;
					for (int32 J = 0; J < Effect.Cells.Num(); ++J)
					{
						if (!Effect.Cells[J].bSelected && (Weakest == INDEX_NONE || Effect.Cells[J].Alpha < Effect.Cells[Weakest].Alpha))
						{
							Weakest = J;
						}
					}
					if (Weakest == INDEX_NONE)
					{
						continue;
					}
					Effect.Cells.RemoveAtSwap(Weakest);
				}
				Active = &Effect.Cells.AddDefaulted_GetRef();
				Active->Cell = Candidates[K].Cell;
			}
			Active->Signal = Candidates[K].Signal;
			Active->bSelected = true;
		}
	}
}

void UEvoCellParticlesComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	using namespace EvoCellParticlesPrivate;

	AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}
	const UEvoFloraSet* Set = GetFlora();
	if (BuiltWorldGeneration != Simulation->GetWorldGeneration() || BuiltFlora.Get() != Set)
	{
		BuiltWorldGeneration = Simulation->GetWorldGeneration();
		Build();
		SelectTimer = 0.f;
	}
	if (!Set || Effects.IsEmpty())
	{
		return;
	}

	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}
	const FTransform& PlanetTransform = Planet->GetActorTransform();
	const FVector CameraLocal = PlanetTransform.InverseTransformPosition(Camera->GetCameraLocation());

	SelectTimer -= DeltaTime;
	if (SelectTimer <= 0.f)
	{
		SelectTimer = SelectInterval;
		Select(*Simulation, CameraLocal);
	}

	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const TArray<float>& Altitudes = Simulation->GetAltitudes();
	const float Spacing = Planet->GetCellSpacing();
	const float WaterRadius = Planet->GetWaterRadius();
	const float Zoom = GetZoomBlend(CameraLocal);
	const float Time = GetWorld()->GetTimeSeconds();
	const float FadeRate = DeltaTime / FMath::Max(FadeSeconds, 0.05f);

	DrawnParticles = 0;
	for (int32 Index = 0; Index < Effects.Num() && Index < Set->Particles.Num(); ++Index)
	{
		FEffectRuntime& Effect = Effects[Index];
		const FEvoCellParticles& Def = Set->Particles[Index];
		UInstancedStaticMeshComponent* Ism = Effect.Ism.Get();
		if (!Ism)
		{
			continue;
		}
		const float SizeWorld = Def.Size * Spacing * FMath::Lerp(1.f, Def.FarSizeScale, Zoom) / FMath::Max(Def.MeshSize, 1.f);
		const float Share = FMath::Lerp(1.f, Def.FarParticleShare, Zoom);

		Effect.Transforms.Reset();
		for (int32 C = Effect.Cells.Num() - 1; C >= 0; --C)
		{
			FActiveCell& Active = Effect.Cells[C];
			Active.Alpha = FMath::Clamp(Active.Alpha + (Active.bSelected ? FadeRate : -FadeRate), 0.f, 1.f);
			if (!Active.bSelected && Active.Alpha <= 0.f)
			{
				Effect.Cells.RemoveAtSwap(C);
			}
		}
		for (const FActiveCell& Active : Effect.Cells)
		{
			const int32 Cell = Active.Cell;
			const FVector Up(Grid.GetCellCenter(Cell));
			const FVector Side = FVector::CrossProduct(Up, FMath::Abs(Up.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
			const FVector Front = FVector::CrossProduct(Up, Side);
			// Over the sea the specks hover above the surface, over land above the terrain.
			const float Base = FMath::Max(Planet->AltitudeToRadius(Altitudes[Cell]), WaterRadius) + Def.Height * Spacing;
			const int32 Count = FMath::Min(Def.ParticlesPerCell, FMath::CeilToInt(Def.ParticlesPerCell * Share * FMath::Sqrt(Active.Signal)));
			for (int32 P = 0; P < Count && Effect.Transforms.Num() < Effect.Capacity; ++P)
			{
				const float H0 = Hash(Cell, P, 0), H1 = Hash(Cell, P, 1), H2 = Hash(Cell, P, 2), H3 = Hash(Cell, P, 3);
				float X = 0.f, Y = 0.f, Z = 0.f, Scale = Active.Alpha;
				switch (Def.Style)
				{
				case EEvoParticleStyle::Swarm:
				{
					// Each speck loops around its own centre, the whole cloud drifts slowly.
					const float W = Def.Speed * (1.5f + 2.5f * H0);
					const float CX = (H1 - 0.5f) * 1.2f, CY = (H2 - 0.5f) * 1.2f;
					X = CX + 0.45f * FMath::Sin(Time * W + H3 * 6.28f) + 0.25f * FMath::Sin(Time * Def.Speed * 0.31f + H0 * 6.28f);
					Y = CY + 0.45f * FMath::Sin(Time * W * 1.37f + H1 * 6.28f) + 0.25f * FMath::Cos(Time * Def.Speed * 0.27f + H2 * 6.28f);
					Z = 0.5f + 0.5f * FMath::Sin(Time * W * 0.83f + H2 * 6.28f);
					break;
				}
				case EEvoParticleStyle::Rise:
				{
					const float U = FMath::Frac(Time * Def.Speed * (0.6f + 0.8f * H0) + H3);
					X = (H1 - 0.5f) * 1.6f + 0.15f * FMath::Sin(Time * 2.f + H2 * 6.28f);
					Y = (H2 - 0.5f) * 1.6f + 0.15f * FMath::Cos(Time * 1.7f + H1 * 6.28f);
					Z = U;
					Scale *= FMath::Sin(U * PI);
					break;
				}
				case EEvoParticleStyle::Twinkle:
				default:
				{
					X = (H1 - 0.5f) * 2.f;
					Y = (H2 - 0.5f) * 2.f;
					Z = H0;
					Scale *= FMath::Square(FMath::Max(0.f, FMath::Sin(Time * Def.Speed * (2.f + 3.f * H3) + H0 * 6.28f)));
					break;
				}
				}
				const FVector Position = Up * (Base + Z * Def.HeightSpread * Spacing) + (Side * X + Front * Y) * Def.Radius * Spacing;
				const FQuat Rotation = FRotationMatrix::MakeFromZX(Up, Side * FMath::Cos(Time + H0 * 6.f) + Front * FMath::Sin(Time + H0 * 6.f)).ToQuat();
				Effect.Transforms.Add(FTransform(Rotation, Position, FVector(SizeWorld * FMath::Max(Scale, 0.f) * (0.7f + 0.6f * H3))));
			}
		}
		Effect.Drawn = Effect.Transforms.Num();
		DrawnParticles += Effect.Drawn;
		// Nothing to draw twice in a row: the hidden pool needs no update.
		const bool bEmpty = Effect.Drawn == 0;
		if (bEmpty && Effect.bWasEmpty)
		{
			continue;
		}
		Effect.bWasEmpty = bEmpty;
		while (Effect.Transforms.Num() < Effect.Capacity)
		{
			Effect.Transforms.Add(Hidden);
		}
		if (Ism->GetInstanceCount() == Effect.Transforms.Num() && Effect.Capacity > 0)
		{
			Ism->BatchUpdateInstancesTransforms(0, Effect.Transforms, false, true, true);
		}
	}
}
