// Evolution — the small particles that show what the animals do.

#include "Creatures/EvoCreatureEffects.h"
#include "Creatures/EvoCreatureLook.h"
#include "Creatures/EvoCreaturePlacement.h"
#include "Ecology/EvoFoodResource.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"

namespace EvoCreatureEffectsPrivate
{
	const FTransform Hidden(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	/** Pull of the ground on what falls, relative to the speed of the effect. */
	constexpr float Gravity = 4.f;
	/** What an animal that is not drawn near the camera does is shown up to there (world units). */
	constexpr float ActionDistance = 3500.f;

	/** Free limbs show in the skeleton: no particle. */
	bool FindCue(EEvoCreatureAction Action, EEvoBehaviourCue& Out)
	{
		switch (Action)
		{
		case EEvoCreatureAction::Birth: Out = EEvoBehaviourCue::Birth; return true;
		case EEvoCreatureAction::Hunt: Out = EEvoBehaviourCue::Hunt; return true;
		case EEvoCreatureAction::PackHunt: Out = EEvoBehaviourCue::PackHunt; return true;
		case EEvoCreatureAction::Capture: Out = EEvoBehaviourCue::Capture; return true;
		case EEvoCreatureAction::Share: Out = EEvoBehaviourCue::Share; return true;
		case EEvoCreatureAction::Watch: Out = EEvoBehaviourCue::Watch; return true;
		case EEvoCreatureAction::Flee: Out = EEvoBehaviourCue::Flee; return true;
		case EEvoCreatureAction::Defend: Out = EEvoBehaviourCue::Defend; return true;
		case EEvoCreatureAction::Sick: Out = EEvoBehaviourCue::Fever; return true;
		case EEvoCreatureAction::Seeds: Out = EEvoBehaviourCue::Seeds; return true;
		default: return false;
		}
	}
}

void FEvoCreatureEffects::Build(AEvoPlanet& Planet, TConstArrayView<FEvoCreatureLook> Looks)
{
	Clear();
	Sets.SetNum(Looks.Num());
	for (int32 Archetype = 0; Archetype < Looks.Num(); ++Archetype)
	{
		const UEvoCreatureVisualSet* Set = Looks[Archetype].Set.Get();
		if (!Set)
		{
			continue;
		}
		FSet& Out = Sets[Archetype];
		Out.Set = Set;
		Out.Effects.SetNum(Set->BehaviourEffects.Num());
		for (int32 Index = 0; Index < Set->BehaviourEffects.Num(); ++Index)
		{
			const FEvoBehaviourEffect& Effect = Set->BehaviourEffects[Index];
			if (!Effect.Mesh || Set->MaxBehaviourParticles <= 0)
			{
				continue;
			}
			UInstancedStaticMeshComponent* Mesh = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::Particles, Effect.Mesh, Effect.Material, 4, false, false);
			Mesh->RegisterComponent();
			TArray<FTransform> Pool;
			Pool.Init(EvoCreatureEffectsPrivate::Hidden, Set->MaxBehaviourParticles);
			Mesh->AddInstances(Pool, false, false, false);
			Meshes.Add(Mesh);
			Out.Effects[Index].Mesh = Mesh;
			Out.OfCue[static_cast<int32>(Effect.Cue)].Add(Index);
		}
	}
}

void FEvoCreatureEffects::Clear()
{
	for (UInstancedStaticMeshComponent* Mesh : Meshes)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	Meshes.Reset();
	Sets.Reset();
}

// ------------------------------------------------------------------------------------------------ What comes out of the animals

void FEvoCreatureEffects::Add(const FEvoCreature& Creature, const FEvoEmitter& Emitter, const UEvoSimulation& Simulation, float DeltaTime)
{
	using L = EEvoHabitatLayer;
	Emitters.Add(Creature.Id, Emitter);
	if (DeltaTime <= 0.f || !Sets.IsValidIndex(Emitter.Archetype))
	{
		return;
	}
	FSet& Set = Sets[Emitter.Archetype];
	auto Show = [&](EEvoBehaviourCue Cue, const FLinearColor* Tint = nullptr) { Emit(Set, Cue, Emitter, DeltaTime, Tint, Creature.Id); };
	const bool bMoving = Creature.TargetCell != INDEX_NONE;
	const bool bGliding = Creature.State == EEvoCreatureState::Gliding;
	const bool bEating = Creature.State == EEvoCreatureState::Eating;
	const L Layer = static_cast<L>(Creature.Layer);
	if (bMoving && !bGliding && Creature.TargetCell != Creature.Cell && Layer == L::Ground)
	{
		Show(EEvoBehaviourCue::Footsteps);
	}
	if (bMoving && Layer == L::Water)
	{
		Show(EEvoBehaviourCue::Wake);
	}
	if (Layer == L::Seabed)
	{
		Show(EEvoBehaviourCue::Bubbles);
	}
	if ((Layer == L::Burrow || (bMoving && static_cast<L>(Creature.TargetLayer) == L::Burrow)) && (bMoving || bEating))
	{
		Show(EEvoBehaviourCue::Clods);
	}
	if (bMoving && Creature.TargetCell == Creature.Cell)
	{
		Show(EEvoBehaviourCue::Bark);
	}
	if (Layer == L::Air)
	{
		Show(EEvoBehaviourCue::Wingbeat);
	}
	if (bEating && Creature.MealFood != -1)
	{
		// Bites in the colour of what is eaten: grass, fruit, seeds, algae... or prey.
		const UEvoFoodResource* Food = Creature.MealFood >= 0 ? Simulation.GetFood(Creature.MealFood) : nullptr;
		const FLinearColor Tint = Food ? Food->DisplayColor : Set.Set->MeatColor;
		Show(EEvoBehaviourCue::Bite, &Tint);
	}
	if (Creature.Ecology.Fever > 0.f)
	{
		Show(EEvoBehaviourCue::Fever);
	}
	if (Creature.Ecology.Parasite > 0.f && Creature.Ecology.ParasiteHost == Creature.SpeciesId)
	{
		Show(EEvoBehaviourCue::Parasites);
	}
	if (Creature.Ecology.SeedLife > 0.f)
	{
		Show(EEvoBehaviourCue::Seeds);
	}
}

bool FEvoCreatureEffects::Show(const FEvoActionRecord& Record, const UEvoSimulation& Simulation, const FEvoCreaturePlacement& Placement, const FVector& Camera)
{
	using namespace EvoCreatureEffectsPrivate;
	FEvoEmitter Emitter;
	if (const FEvoEmitter* Drawn = Emitters.Find(Record.CreatureId))
	{
		Emitter = *Drawn;
	}
	else
	{
		if (!Placement.Planet->GetGrid()->IsValidCell(Record.Cell))
		{
			return false;
		}
		Emitter.Ground = Placement.FindPlace(Record.Cell, Record.Layer, Record.CreatureId);
		if (FVector::DistSquared(Emitter.Ground, Camera) > FMath::Square(ActionDistance))
		{
			return false;
		}
		Emitter.Up = Emitter.Ground.GetSafeNormal();
		FVector Other;
		EvoPlacement::MakeTangentBasis(Emitter.Up, Emitter.Forward, Other);
		const FEvoCreature* Creature = Simulation.FindCreature(Record.CreatureId);
		Emitter.Archetype = Creature ? Creature->Archetype : 0;
		// Not drawn, or no longer there: the size of an ordinary one.
		const UEvoCreatureVisualSet* Set = Sets.IsValidIndex(Emitter.Archetype) ? Sets[Emitter.Archetype].Set.Get() : nullptr;
		Emitter.Scale = Set ? Set->BodyRadius * Placement.Spacing : 0.f;
	}
	if (!Sets.IsValidIndex(Emitter.Archetype) || !Sets[Emitter.Archetype].Set.IsValid())
	{
		return false;
	}
	if (EEvoBehaviourCue Cue; FindCue(Record.Action, Cue))
	{
		// Events emit their particles at once; sickness and seeds use a short burst of their continuous effect.
		const bool bContinuous = Cue == EEvoBehaviourCue::Fever || Cue == EEvoBehaviourCue::Seeds;
		Emit(Sets[Emitter.Archetype], Cue, Emitter, bContinuous ? 1.5f : 1.f, nullptr, Record.CreatureId);
	}
	return true;
}

void FEvoCreatureEffects::Emit(FSet& From, EEvoBehaviourCue Cue, const FEvoEmitter& Emitter, float Amount, const FLinearColor* Tint, int32 FollowId)
{
	const UEvoCreatureVisualSet* Set = From.Set.Get();
	if (!Set)
	{
		return;
	}
	for (const int32 Index : From.OfCue[static_cast<int32>(Cue)])
	{
		const FEvoBehaviourEffect& Effect = Set->BehaviourEffects[Index];
		TArray<FParticle>& Particles = From.Effects[Index].Particles;
		// Stochastic rounding: a continuous cue of 3 particles per second emits on average 3 per second.
		const float Expected = Effect.Amount * Amount;
		int32 Count = FMath::FloorToInt(Expected);
		Count += Random.FRand() < Expected - Count ? 1 : 0;
		for (int32 Made = 0; Made < Count && Particles.Num() < Set->MaxBehaviourParticles; ++Made)
		{
			Particles.Add(MakeParticle(Effect, Emitter, Tint, FollowId));
		}
	}
}

FEvoCreatureEffects::FParticle FEvoCreatureEffects::MakeParticle(const FEvoBehaviourEffect& Effect, const FEvoEmitter& Emitter, const FLinearColor* Tint, int32 FollowId)
{
	const FVector Side = FVector::CrossProduct(Emitter.Up, Emitter.Forward);
	const float Scale = Emitter.Scale;
	FParticle Out;
	const FVector Jitter = (Emitter.Forward * Random.FRandRange(-1.f, 1.f) + Side * Random.FRandRange(-1.f, 1.f)) * (Effect.Spread * Scale)
		+ Emitter.Up * (Random.FRand() * Effect.Spread * Scale * 0.5f);
	Out.Position = Emitter.Ground + (Emitter.Forward * Effect.Offset.X + Side * Effect.Offset.Y + Emitter.Up * Effect.Offset.Z) * Scale + Jitter;
	Out.Up = Emitter.Up;
	Out.Life = Effect.Lifetime * Random.FRandRange(0.8f, 1.2f);
	Out.Size = Effect.Size * Scale;
	Out.Color = (Tint ? *Tint : Effect.Color) * Random.FRandRange(0.85f, 1.15f);
	Out.Phase = Random.FRandRange(0.f, 2.f * PI);
	Out.FollowId = Effect.Motion == EEvoCueMotion::Orbit ? FollowId : INDEX_NONE;
	const FVector Tangent = (Emitter.Forward * Random.FRandRange(-1.f, 1.f) + Side * Random.FRandRange(-1.f, 1.f)).GetSafeNormal();
	const float Speed = Effect.Speed * Scale;
	switch (Effect.Motion)
	{
	case EEvoCueMotion::Rise: Out.Velocity = Emitter.Up * Speed * Random.FRandRange(0.7f, 1.3f) + Tangent * Speed * 0.15f; break;
	case EEvoCueMotion::Fall: Out.Velocity = (Emitter.Up * Random.FRandRange(0.8f, 1.2f) + Tangent * 0.7f) * Speed; break;
	case EEvoCueMotion::Burst: Out.Velocity = (Tangent + Emitter.Up * Random.FRandRange(0.2f, 1.f)).GetSafeNormal() * Speed * Random.FRandRange(0.6f, 1.2f); break;
	default: break;
	}
	return Out;
}

// ------------------------------------------------------------------------------------------------ What becomes of them

bool FEvoCreatureEffects::Move(const FEvoBehaviourEffect& Effect, FParticle& Particle, float DeltaTime) const
{
	Particle.Age += DeltaTime;
	if (Particle.Age >= Particle.Life)
	{
		return false;
	}
	const float Speed = Effect.Speed * Particle.Size / FMath::Max(Effect.Size, 0.01f);
	switch (Effect.Motion)
	{
	case EEvoCueMotion::Rise:
	case EEvoCueMotion::Burst:
		Particle.Velocity *= FMath::Exp(-(Effect.Motion == EEvoCueMotion::Burst ? 2.5f : 0.4f) * DeltaTime);
		Particle.Position += Particle.Velocity * DeltaTime;
		return true;
	case EEvoCueMotion::Fall:
		Particle.Velocity -= Particle.Up * (EvoCreatureEffectsPrivate::Gravity * Speed * DeltaTime);
		Particle.Position += Particle.Velocity * DeltaTime;
		return true;
	case EEvoCueMotion::Orbit:
	{
		const FEvoEmitter* Owner = Emitters.Find(Particle.FollowId);
		if (!Owner)
		{
			return false;
		}
		const FVector Side = FVector::CrossProduct(Owner->Up, Owner->Forward);
		const float Angle = Particle.Phase + Particle.Age * Effect.Speed * 2.f * PI;
		Particle.Up = Owner->Up;
		Particle.Position = Owner->Ground + Owner->Up * (Effect.Offset.Z * Owner->Scale) + Owner->Forward * (Effect.Offset.X * Owner->Scale)
			+ (Owner->Forward * FMath::Cos(Angle) + Side * FMath::Sin(Angle)) * (Effect.Spread * Owner->Scale);
		return true;
	}
	default:
		return true;
	}
}

void FEvoCreatureEffects::Send(const FEvoBehaviourEffect& Effect, FEffect& To)
{
	const bool bEmpty = To.Particles.IsEmpty();
	if (bEmpty && To.bWasEmpty)
	{
		return;
	}
	To.bWasEmpty = bEmpty;
	To.Transforms.Reset();
	To.Colors.Reset();
	for (const FParticle& Particle : To.Particles)
	{
		const float T = Particle.Age / Particle.Life;
		float Life = 1.f - T;
		switch (Effect.Motion)
		{
		case EEvoCueMotion::Burst:
		case EEvoCueMotion::Fall: Life = 1.f - T * T; break;
		case EEvoCueMotion::Orbit: Life = FMath::Sin(FMath::Min(T, 0.999f) * PI); break;
		default: break;
		}
		To.Transforms.Add(FTransform(FRotationMatrix::MakeFromZ(Particle.Up).ToQuat(), Particle.Position, FVector(Particle.Size * Life / FMath::Max(Effect.MeshSize, 1.f))));
		To.Colors.Append({ Particle.Color.R, Particle.Color.G, Particle.Color.B, 1.f });
	}
	UInstancedStaticMeshComponent* Mesh = To.Mesh.Get();
	const int32 Pool = Mesh->GetInstanceCount();
	while (To.Transforms.Num() < Pool)
	{
		To.Transforms.Add(EvoCreatureEffectsPrivate::Hidden);
	}
	To.Colors.SetNumZeroed(Pool * 4);
	if (Pool > 0 && To.Transforms.Num() == Pool)
	{
		Mesh->BatchUpdateInstancesTransforms(0, To.Transforms, false, true, true);
		Mesh->SetCustomData(0, Pool - 1, To.Colors, true);
	}
}

void FEvoCreatureEffects::Update(float DeltaTime)
{
	Alive = 0;
	for (FSet& One : Sets)
	{
		const UEvoCreatureVisualSet* Set = One.Set.Get();
		for (int32 Index = 0; Set && Index < One.Effects.Num() && Index < Set->BehaviourEffects.Num(); ++Index)
		{
			FEffect& Effect = One.Effects[Index];
			if (!Effect.Mesh.IsValid())
			{
				continue;
			}
			const FEvoBehaviourEffect& Kind = Set->BehaviourEffects[Index];
			for (int32 K = Effect.Particles.Num() - 1; K >= 0; --K)
			{
				if (!Move(Kind, Effect.Particles[K], DeltaTime))
				{
					Effect.Particles.RemoveAtSwap(K);
				}
			}
			Alive += Effect.Particles.Num();
			Send(Kind, Effect);
		}
	}
}
