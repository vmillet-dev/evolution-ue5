// Evolution — instanced creature rendering driven by visual sets.

#include "Creatures/EvoCreatureRendererComponent.h"
#include "Core/EvoOptions.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Creatures/EvoCreatureActor.h"
#include "Creatures/EvoCreatureSkeleton.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Ecology/EvoFoodResource.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Async/ParallelFor.h"

namespace EvoRendererCVars
{
	/** Feet kept planted between frames near the camera (phase 7C). 0: feet follow the step cycle only (cost comparison). */
	static TAutoConsoleVariable<int32> FootAnchors(TEXT("evo.FootAnchors"), 1, TEXT("1: planted feet stay where they touched the ground (phase 7C); 0: they follow the step cycle only"));
	/** Signature of the regulation of heat on the bodies (phase 7E-3). 0: every body drawn as before it (cost comparison). */
	static TAutoConsoleVariable<int32> RegulationLook(TEXT("evo.RegulationLook"), 1, TEXT("1: coat, bare skin, raised coat and flushed extremities from the thermal response (phase 7E-3); 0: off"));
	/** Springs of the bodies (EvoMotion). 0: every thing an animal does starts and stops at once, as before them (comparison). */
	static TAutoConsoleVariable<int32> EasedPoses(TEXT("evo.EasedPoses"), 1, TEXT("1: animals ease from one thing to the next, head first and tail last in a turn; 0: at once, as before"));
	/** Motion of the pieces for the temporal anti-aliasing. 0: the engine takes them for still (comparison of the image and of the cost). */
	static TAutoConsoleVariable<int32> PieceMotion(TEXT("evo.PieceMotion"), 1, TEXT("1: each piece of the animals says where it was last frame, for the anti-aliasing (seen with: show VisualizeMotionBlur); 0: off, as before"));
}

namespace EvoCreaturePrivate
{
	/** Shares of the animals handed to the worker threads, more than there are threads so that none waits for the last one. */
	static constexpr int32 MaxDrawChunks = 24;

	static float Hash01(uint32 X)
	{
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return float(X & 0xFFFFFF) / float(0xFFFFFF);
	}

	static const FTransform HiddenTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);

	static void MakeTangentBasis(const FVector& Up, FVector& OutT1, FVector& OutT2)
	{
		const FVector Ref = FMath::Abs(Up.Z) < 0.99 ? FVector::UpVector : FVector::ForwardVector;
		OutT1 = FVector::CrossProduct(Ref, Up).GetSafeNormal();
		OutT2 = FVector::CrossProduct(Up, OutT1);
	}

	/** Local rotation pointing the mesh's Z axis along Direction (parent space). */
	static FQuat DirectionToQuat(const FVector& Direction)
	{
		const FVector Dir = Direction.GetSafeNormal();
		if (Dir.IsNearlyZero() || Dir.Equals(FVector::UpVector, 1e-3))
		{
			return FQuat::Identity;
		}
		if (FMath::Abs(Dir.X) > 0.95f)
		{
			return FRotationMatrix::MakeFromZY(Dir, FVector::RightVector).ToQuat();
		}
		return FRotationMatrix::MakeFromZX(Dir, FVector::ForwardVector).ToQuat();
	}
}

UEvoCreatureRendererComponent::UEvoCreatureRendererComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

AEvoPlanet* UEvoCreatureRendererComponent::GetPlanet() const
{
	return Cast<AEvoPlanet>(GetOwner());
}

void UEvoCreatureRendererComponent::OnUnregister()
{
	for (UInstancedStaticMeshComponent* Ism : PartMeshes)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	PartMeshes.Reset();
	Visuals.Reset();
	if (PerceptionRing) { PerceptionRing->DestroyComponent(); PerceptionRing = nullptr; }
	if (RouteMeshes) { RouteMeshes->DestroyComponent(); RouteMeshes = nullptr; }
	Super::OnUnregister();
}

// ------------------------------------------------------------------------------------------------
// Visual sets -> instanced meshes

void UEvoCreatureRendererComponent::BuildVisuals()
{
	AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	const UEvoGenomeConfig* GenomeConfig = Simulation ? Simulation->GetGenomeConfig() : nullptr;
	if (!Simulation || !GenomeConfig)
	{
		return;
	}

	for (UInstancedStaticMeshComponent* Ism : PartMeshes)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	PartMeshes.Reset();
	Visuals.Reset();
	Visuals.SetNum(Simulation->GetNumArchetypes());
	NumBuffers = 0;
	LastChunks.Reset();

	for (int32 ArchetypeIndex = 0; ArchetypeIndex < Simulation->GetNumArchetypes(); ++ArchetypeIndex)
	{
		const UEvoSpeciesArchetype* Archetype = Simulation->GetArchetype(ArchetypeIndex);
		const UEvoCreatureVisualSet* Set = (Archetype && Archetype->Visuals) ? Archetype->Visuals.Get() : FallbackVisuals.Get();
		FVisualRuntime& Visual = Visuals[ArchetypeIndex];
		Visual.Set = Set;
		if (!Set)
		{
			UE_LOG(LogEvolution, Warning, TEXT("Archetype %s has no visual set: its creatures are invisible."), *GetNameSafe(Archetype));
			continue;
		}

		Visual.SizeGene = GenomeConfig->FindGene(Set->SizeGene);
		Visual.LegGene = GenomeConfig->FindGene(Set->LegLengthGene);
		Visual.SaturationGene = GenomeConfig->FindGene(Set->SaturationGene);
		Visual.BreathRateGene = GenomeConfig->FindGene(Set->BreathRateGene);
		Visual.BreathDepthGene = GenomeConfig->FindGene(Set->BreathDepthGene);
		Visual.FurGene = GenomeConfig->FindGene(Set->FurGene);
		Visual.LegsModule = GenomeConfig->GetLegsModuleIndex();
		Visual.CloseUpClass = Set->CloseUpActorClass.LoadSynchronous();
		const FEvoSkeletonLook& Skeleton = Set->Skeleton;
		Visual.bSkeleton = Skeleton.bEnabled && Skeleton.BeadMesh != nullptr;
		if (Visual.bSkeleton)
		{
			UStaticMesh* PieceMeshes[FVisualRuntime::NumPieces] = { Skeleton.BeadMesh, Skeleton.LimbMesh, Skeleton.HeadMesh, Skeleton.FootMesh };
			for (int32 Piece = 0; Piece < FVisualRuntime::NumPieces; ++Piece)
			{
				UInstancedStaticMeshComponent* Ism = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::Creatures, bAffectIndirectLighting);
				Ism->SetupAttachment(Planet->GetRootComponent());
				Ism->SetStaticMesh(PieceMeshes[Piece] ? PieceMeshes[Piece] : Skeleton.BeadMesh.Get());
				if (Skeleton.Material) { Ism->SetMaterial(0, Skeleton.Material); }
				Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Ism->SetGenerateOverlapEvents(false);
				Ism->SetCanEverAffectNavigation(false);
				Ism->NumCustomDataFloats = 6;
				Ism->RegisterComponent();
				Visual.SkeletonIsm[Piece] = Ism;
				PartMeshes.Add(Ism);
			}
			for (const FEvoGeneScaleDriver& Driver : Skeleton.TrunkScale) { Visual.TrunkDrivers.Add(GenomeConfig->FindGene(Driver.Gene)); }
			for (const FEvoGeneScaleDriver& Driver : Skeleton.HeadScale) { Visual.HeadDrivers.Add(GenomeConfig->FindGene(Driver.Gene)); }
		}
		auto Replaced = [&](FName Name)
		{
			const int32 Index = Set->FindPart(Name);
			return Visual.bSkeleton && (Skeleton.ReplacedParts.Contains(Name) || (Index != INDEX_NONE && Set->Parts[Index].Layout == EEvoPartLayout::LegPairs));
		};
		auto BoneOf = [](FName Name) -> uint8
		{
			return Name == TEXT("Body") || Name == TEXT("Trunk") ? 1 : Name == TEXT("Head") ? 2 : Name == TEXT("Tail") ? 3 : 0;
		};

		const int32 NumParts = Set->Parts.Num();
		Visual.Parts.SetNum(NumParts);
		Visual.FirstBuffer = NumBuffers;
		NumBuffers += FVisualRuntime::NumPieces + NumParts;
		for (int32 PartIndex = 0; PartIndex < NumParts; ++PartIndex)
		{
			const FEvoCreaturePart& Part = Set->Parts[PartIndex];
			FPartRuntime& Runtime = Visual.Parts[PartIndex];
			Runtime.Parent = Set->FindPart(Part.Parent);
			if (Runtime.Parent == PartIndex)
			{
				Runtime.Parent = INDEX_NONE;
			}
			// With a skeleton, the body, head, neck, tail and legs are its own: parts hung on them ride on its bones.
			Runtime.bReplaced = Replaced(Part.Name) || Part.Layout == EEvoPartLayout::LegPairs && Visual.bSkeleton;
			if (Visual.bSkeleton && (Runtime.Parent == INDEX_NONE || Replaced(Part.Parent)))
			{
				Runtime.Bone = BoneOf(Part.Parent);
				Runtime.Parent = INDEX_NONE;
			}
			Runtime.VisibilityGene = GenomeConfig->FindGene(Part.VisibilityGene);
			Runtime.OffsetGene = GenomeConfig->FindGene(Part.OffsetGene);
			Runtime.Module = GenomeConfig->FindModule(Part.Module);
			for (const FEvoGeneScaleDriver& Driver : Part.GeneScale)
			{
				Runtime.DriverGenes.Add(GenomeConfig->FindGene(Driver.Gene));
			}
			Runtime.NumCustomFloats = Part.ColorMode == EEvoPartColor::Material ? 0 : 4;

			if (!Part.Mesh || Runtime.bReplaced)
			{
				continue;
			}
			UInstancedStaticMeshComponent* Ism = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::Creatures, bAffectIndirectLighting);
			Ism->SetupAttachment(Planet->GetRootComponent());
			Ism->SetStaticMesh(Part.Mesh);
			if (Part.Material)
			{
				Ism->SetMaterial(0, Part.Material);
			}
			Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Ism->SetGenerateOverlapEvents(false);
			Ism->SetCanEverAffectNavigation(false);
			Ism->SetCastShadow(Part.bCastShadow);
			Ism->NumCustomDataFloats = Runtime.NumCustomFloats;
			Ism->RegisterComponent();
			Runtime.Ism = Ism;
			Runtime.bHasMesh = true;
			PartMeshes.Add(Ism);
		}

		// Behaviour effects: a fixed pool of instances per effect.
		Visual.Effects.SetNum(Set->BehaviourEffects.Num());
		for (auto& List : Visual.CueEffects)
		{
			List.Reset();
		}
		for (int32 EffectIndex = 0; EffectIndex < Set->BehaviourEffects.Num(); ++EffectIndex)
		{
			const FEvoBehaviourEffect& Def = Set->BehaviourEffects[EffectIndex];
			if (!Def.Mesh || Set->MaxBehaviourParticles <= 0)
			{
				continue;
			}
			UInstancedStaticMeshComponent* Ism = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::Particles, false);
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
			TArray<FTransform> Pool;
			Pool.Init(EvoCreaturePrivate::HiddenTransform, Set->MaxBehaviourParticles);
			Ism->AddInstances(Pool, false, false, false);
			Visual.Effects[EffectIndex].Ism = Ism;
			PartMeshes.Add(Ism);
			Visual.CueEffects[static_cast<int32>(Def.Cue)].Add(EffectIndex);
		}

		// Parents before children (a few passes are enough for shallow hierarchies).
		TArray<bool> Placed;
		Placed.Init(false, NumParts);
		for (int32 Pass = 0; Pass < NumParts && Visual.Order.Num() < NumParts; ++Pass)
		{
			for (int32 PartIndex = 0; PartIndex < NumParts; ++PartIndex)
			{
				const int32 Parent = Visual.Parts[PartIndex].Parent;
				if (!Placed[PartIndex] && (Parent == INDEX_NONE || Placed[Parent]))
				{
					Placed[PartIndex] = true;
					Visual.Order.Add(PartIndex);
				}
			}
		}
	}

	// Migration markers: one pool for every species, from the first look that defines them.
	if (RouteMeshes) { RouteMeshes->DestroyComponent(); RouteMeshes = nullptr; }
	for (const FVisualRuntime& Visual : Visuals)
	{
		const UEvoCreatureVisualSet* Set = Visual.Set.Get();
		if (Set && Set->RouteMarkerMesh)
		{
			RouteMeshes = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::Particles, false);
			RouteMeshes->SetupAttachment(Planet->GetRootComponent());
			RouteMeshes->SetStaticMesh(Set->RouteMarkerMesh);
			if (Set->RouteMarkerMaterial) { RouteMeshes->SetMaterial(0, Set->RouteMarkerMaterial); }
			RouteMeshes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			RouteMeshes->SetCanEverAffectNavigation(false);
			RouteMeshes->SetCastShadow(false);
			RouteMeshes->NumCustomDataFloats = 4;
			RouteMeshes->RegisterComponent();
			TArray<FTransform> Pool;
			Pool.Init(EvoCreaturePrivate::HiddenTransform, 800);
			RouteMeshes->AddInstances(Pool, false, false, false);
			break;
		}
	}
}

UEvoCreatureRendererComponent::FVisualRuntime* UEvoCreatureRendererComponent::GetVisual(int32 Archetype)
{
	return (Visuals.IsValidIndex(Archetype) && Visuals[Archetype].Set.IsValid()) ? &Visuals[Archetype] : nullptr;
}

// ------------------------------------------------------------------------------------------------
// Placement on the planet

FVector UEvoCreatureRendererComponent::CellPosition(int32 Cell, uint8 Layer, int32 CreatureId) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const FEvoHexGrid& Grid = *Planet->GetGrid();
	const FVector Dir = FVector(Grid.GetCellCenter(Cell));
	const bool bLandCell = Planet->GetAltitudes()[Cell] >= 0.f;
	const float WaterRadius = Planet->GetWaterRadius();

	FVector T1, T2;
	EvoCreaturePrivate::MakeTangentBasis(Dir, T1, T2);
	const float Angle = EvoCreaturePrivate::Hash01(uint32(CreatureId) * 2654435761u) * 2.f * PI;
	const float Distance = CellScatter * CachedSpacing * (0.25f + 0.75f * EvoCreaturePrivate::Hash01(uint32(CreatureId) * 40503u + 17u));
	FVector Offset = (T1 * FMath::Cos(Angle) + T2 * FMath::Sin(Angle)) * Distance;
	// Stand on the rendered ground; on a land cell, step back towards the centre rather than into the sea.
	FVector GroundDir = (Dir * Planet->PlanetRadius + Offset).GetSafeNormal();
	float Radius = Planet->GetSurfaceRadius(GroundDir, Cell);
	for (int32 Try = 0; Try < 2 && bLandCell && Radius < WaterRadius; ++Try)
	{
		Offset *= 0.45f;
		GroundDir = (Dir * Planet->PlanetRadius + Offset).GetSafeNormal();
		Radius = Planet->GetSurfaceRadius(GroundDir, Cell);
	}
	if (bLandCell)
	{
		Radius = FMath::Max(Radius, WaterRadius);
	}
	const FVector Ground = GroundDir * Radius;
	if (Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy))
	{
		FVector Crown;
		if (Planet->GetVegetation() && Planet->GetVegetation()->FindNearestCrown(Cell, Ground, Crown))
		{
			return Crown + Offset * 0.18f;
		}
		return Ground + Dir * (CanopyHeight * CachedSpacing);
	}
	switch (static_cast<EEvoHabitatLayer>(Layer))
	{
	case EEvoHabitatLayer::Air: return Ground + Dir * (1.45f * CanopyHeight * CachedSpacing);
	case EEvoHabitatLayer::Understory: return Ground + Dir * (0.08f * CachedSpacing);
	case EEvoHabitatLayer::Burrow: return Ground - Dir * (0.04f * CachedSpacing);
	case EEvoHabitatLayer::Seabed: return GroundDir * Planet->GetSurfaceRadius(GroundDir, Cell);
	case EEvoHabitatLayer::Water: return Ground.GetSafeNormal() * Planet->GetWaterRadius();
	default: break;
	}
	return Ground;
}

void UEvoCreatureRendererComponent::ComputeGroundAndForward(int32 Cell, uint8 Layer, int32 TargetCell, uint8 TargetLayer, bool bGliding,
	int32 FacingCell, float Progress, int32 Id, FVector& OutGround, FVector& OutForward, FVector& OutUp) const
{
	const FEvoHexGrid& Grid = *GetPlanet()->GetGrid();
	const FVector P0 = CellPosition(Cell, Layer, Id);
	FVector Forward;
	if (Grid.IsValidCell(TargetCell) && TargetCell != Cell)
	{
		const FVector P1 = CellPosition(TargetCell, TargetLayer, Id);
		const FVector Mid = FMath::Lerp(P0, P1, Progress);
		const float Arc = bGliding ? CachedSpacing * 0.32f * Progress * (1.f - Progress) : 0.f;
		OutGround = Mid.GetSafeNormal() * (FMath::Lerp(P0.Size(), P1.Size(), Progress) + Arc);
		Forward = P1 - P0;
	}
	else
	{
		OutGround = TargetCell == Cell ? FMath::Lerp(P0, CellPosition(Cell, TargetLayer, Id), Progress) : P0;
		const int32 Facing = Grid.IsValidCell(FacingCell) ? FacingCell : Grid.GetNeighbors(Cell)[0];
		Forward = FVector(Grid.GetCellCenter(Facing)) - FVector(Grid.GetCellCenter(Cell));
	}
	OutUp = OutGround.GetSafeNormal();
	OutForward = (Forward - OutUp * (Forward | OutUp)).GetSafeNormal();
	if (OutForward.IsNearlyZero())
	{
		FVector T2;
		EvoCreaturePrivate::MakeTangentBasis(OutUp, OutForward, T2);
	}
}

bool UEvoCreatureRendererComponent::SolveLayerMove(const FEvoCreature& C, float Progress, const FVector& Heading, const FVector& BodySize, FEvoLayerMovePose& Out) const
{
	const AEvoPlanet* Planet = GetPlanet();
	if (C.TargetCell == INDEX_NONE || !Planet || !Planet->GetGrid()->IsValidCell(C.TargetCell) || !Planet->GetGrid()->IsValidCell(C.Cell))
	{
		return false;
	}
	FEvoLayerMoveInput Move;
	Move.Kind = EvoLayerMoves::Classify(C.Layer, C.TargetLayer, C.TargetCell == C.Cell, C.State == EEvoCreatureState::Gliding, Move.bReverse);
	if (Move.Kind == EEvoLayerMove::None)
	{
		return false;
	}
	Move.Progress = Progress;
	Move.Start = CellPosition(C.Cell, C.Layer, C.Id);
	Move.End = CellPosition(C.TargetCell, C.TargetLayer, C.Id);
	Move.Heading = Heading;
	Move.BodyLength = BodySize.X;
	Move.BodyHeight = BodySize.Y;
	Move.FrontReach = BodySize.Z;
	if (const FVisualRuntime* Visual = Visuals.IsValidIndex(C.Archetype) && Visuals[C.Archetype].Set.IsValid() ? &Visuals[C.Archetype] : nullptr)
	{
		Move.Look = Visual->Set->Skeleton.LayerMoves;
	}
	if (Move.Kind == EEvoLayerMove::Climb)
	{
		// The tree drawn under the crown the animal sits in (or would sit in); without one, a trunk straight under it.
		const int32 TreeCell = Move.bReverse ? C.Cell : C.TargetCell;
		const FVector Crown = Move.bReverse ? Move.Start : Move.End;
		FVector Top = Crown, Base = Crown;
		if (!Planet->GetVegetation() || !Planet->GetVegetation()->FindNearestTree(TreeCell, Crown, Top, Base))
		{
			Top = Base = Crown;
		}
		const FVector BaseDir = Base.GetSafeNormal();
		Move.TreeBase = BaseDir * Planet->GetGroundOrWaterRadius(BaseDir, TreeCell);
		Move.TreeTop = Top;
		Move.TrunkRadius = TrunkRadiusRatio * FVector::Dist(Move.TreeTop, Move.TreeBase) / 0.89f;
	}
	EvoLayerMoves::Solve(Move, Out);
	return true;
}

bool UEvoCreatureRendererComponent::GetCreatureLocation(int32 CreatureId, FVector& OutLocation) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return false;
	}
	const FEvoCreature* C = Simulation->FindCreature(CreatureId);
	if (!C)
	{
		return false;
	}
	const float Alpha = Simulation->GetInterpolationAlpha();
	const float Progress = C->TargetCell != INDEX_NONE ? FMath::Min(1.f, C->MoveProgress + Simulation->GetCreatureMoveRate(*C) * Simulation->GetStepDuration() * Alpha) : 0.f;
	FVector Ground, Forward, Up;
	ComputeGroundAndForward(C->Cell, C->Layer, C->TargetCell, C->TargetLayer, C->State == EEvoCreatureState::Gliding,
		C->FacingCell, Progress, C->Id, Ground, Forward, Up);
	// Up a trunk, into the air or the sea: the camera follows the body along its path.
	const FRenderState* State = States.Find(CreatureId);
	FEvoLayerMovePose Move;
	if (State && State->MoveKey != 0 && SolveLayerMove(*C, Progress, State->MoveHeading, State->MoveBody, Move))
	{
		Ground = Move.Origin;
	}
	OutLocation = Planet->GetActorTransform().TransformPosition(Ground);
	return true;
}

bool UEvoCreatureRendererComponent::GetCreatureHeading(int32 CreatureId, FVector& OutAhead) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	const FEvoCreature* C = Simulation && Simulation->HasWorld() ? Simulation->FindCreature(CreatureId) : nullptr;
	if (!C) { return false; }
	FVector Ground, Forward, Up;
	ComputeGroundAndForward(C->Cell, C->Layer, C->TargetCell, C->TargetLayer, C->State == EEvoCreatureState::Gliding, C->FacingCell, C->TargetCell != INDEX_NONE ? C->MoveProgress : 0.f, C->Id, Ground, Forward, Up);
	// Drawn, it turns little by little.
	if (const FRenderState* State = States.Find(CreatureId)) { Forward = State->Forward; }
	OutAhead = Planet->GetActorTransform().TransformVectorNoScale(FVector::VectorPlaneProject(Forward, Up)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	return true;
}

bool UEvoCreatureRendererComponent::GetCreatureSize(int32 CreatureId, float& OutHalfLength, float& OutMiddle) const
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	const FEvoCreature* C = Simulation ? Simulation->FindCreature(CreatureId) : nullptr;
	const FVisualRuntime* Visual = C && Visuals.IsValidIndex(C->Archetype) ? &Visuals[C->Archetype] : nullptr;
	if (!Visual || !Visual->Set.IsValid()) { return false; }
	FPose Pose;
	Pose.Growth = FMath::Lerp(Visual->Set->NewbornScale, 1.f, FMath::Clamp(C->Age / FMath::Max(C->Phenotype.MaturityAge, 0.1f), 0.f, 1.f));
	const float Scale = ComputeCreatureScale(*Visual, C->Genome, Pose);
	if (!Visual->bSkeleton) { OutHalfLength = 3.f * Scale; OutMiddle = 1.2f * Scale; return true; }
	const FEvoBodyPlan& Body = C->Phenotype.Body;
	const float G = Visual->Set->Skeleton.GirthScale * Scale;
	OutHalfLength = G * (0.5f * FMath::Max(0.3f, Body.TrunkLength) + 0.5f * Body.NeckLength + 0.25f * Body.TailLength);
	// As EvoSkeleton::Build stands the trunk on its legs, or lays it on the ground.
	const float Trunk = 0.5f * FMath::Max(0.2f, Body.Girth) * G;
	OutMiddle = Body.LegPairs > 0 ? 0.9f * Body.LegLength * Visual->Set->Skeleton.LegScale * G + 0.45f * Trunk : Trunk;
	return true;
}

bool UEvoCreatureRendererComponent::GetCreatureReach(int32 CreatureId, float& OutAhead, float& OutBehind, float& OutTop) const
{
	float Half = 0.f, Middle = 0.f;
	if (!GetCreatureSize(CreatureId, Half, Middle)) { return false; }
	const FEvoCreature* C = GetPlanet()->GetSimulation()->FindCreature(CreatureId);
	if (!Visuals[C->Archetype].bSkeleton) { OutAhead = OutBehind = Half; OutTop = 2.2f * Middle; return true; }
	// From the half length measured above: the same girth for every piece.
	const FEvoBodyPlan& Body = C->Phenotype.Body;
	const float Trunk = FMath::Max(0.3f, Body.TrunkLength), G = Half / (0.5f * Trunk + 0.5f * Body.NeckLength + 0.25f * Body.TailLength), Head = 0.7f * FMath::Max(0.2f, Body.Girth);
	OutAhead = G * (0.5f * Trunk + 0.8f * Body.NeckLength + Head);
	OutBehind = G * (0.5f * Trunk + 0.9f * Body.TailLength);
	OutTop = Middle + G * (0.4f * Body.Girth + 0.85f * Body.NeckLength + Head);
	return true;
}

// ------------------------------------------------------------------------------------------------
// Frame

void UEvoCreatureRendererComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AEvoPlanet* Planet = GetPlanet();
	UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}
	if (BuiltWorldGeneration != Simulation->GetWorldGeneration() || Visuals.Num() != Simulation->GetNumArchetypes())
	{
		BuiltWorldGeneration = Simulation->GetWorldGeneration();
		BuildVisuals();
	}
	for (FVisualRuntime& Visual : Visuals)
	{
		Visual.CloseUpUsed = 0;
	}
	DrawnCreatures = DetailedCreatures = SkeletonBeads = 0;
	const double UpdateStart = FPlatformTime::Seconds();
	ActorsTouched.Reset();

	CachedSpacing = Planet->GetCellSpacing();
	++FrameCounter;
	int32 FollowedId = INDEX_NONE;
	if (const APlayerController* Controller = GetWorld()->GetFirstPlayerController(); Controller && Controller->PlayerCameraManager)
	{
		CameraLocation = Controller->PlayerCameraManager->GetCameraLocation();
		if (const AEvoOrbitCameraPawn* Pawn = Cast<AEvoOrbitCameraPawn>(Controller->GetPawn()))
		{
			FollowedId = Pawn->GetFollowedCreature();
		}
	}
	CameraLocal = Planet->GetActorTransform().InverseTransformPosition(CameraLocation);
	Emitters.Reset();

	Frame.Simulation = Simulation;
	Frame.DeltaTime = DeltaTime;
	Frame.Alpha = Simulation->GetInterpolationAlpha();
	Frame.StepDt = Simulation->GetStepDuration();
	Frame.AnimScale = FMath::Min(Simulation->GetTimeScale(), 4.f);
	Frame.RealTime = GetWorld()->GetTimeSeconds();
	Frame.TurnAlpha = 1.f - FMath::Exp(-TurnSpeed * DeltaTime * FMath::Max(Frame.AnimScale, 0.25f));
	Frame.FollowedId = FollowedId;
	Frame.bRegulation = EvoRendererCVars::RegulationLook.GetValueOnGameThread() != 0;
	Frame.bFootAnchors = EvoRendererCVars::FootAnchors.GetValueOnGameThread() != 0;
	Frame.bEased = EvoRendererCVars::EasedPoses.GetValueOnGameThread() != 0;
	Frame.EaseDt = DeltaTime * FMath::Max(Frame.AnimScale, 0.25f);
	Frame.bPieceMotion = EvoRendererCVars::PieceMotion.GetValueOnGameThread() != 0;
	EffectTimeScale = Frame.AnimScale;
	// Creatures beyond the horizon of the planet are not drawn (a little margin for tall bodies and the limb).
	const float CameraDistance = CameraLocal.Size();
	Frame.HorizonCos = CameraDistance > Planet->PlanetRadius * 1.02f ? Planet->PlanetRadius / CameraDistance - 0.12f : -2.f;
	Frame.CameraDir = CameraLocal.GetSafeNormal();

	// The living, with their render state. The table grows first: the passes below keep pointers to its entries.
	const auto& Creatures = Simulation->GetCreatures();
	States.Reserve(States.Num() + Creatures.Num());
	Items.Reset(Creatures.Num());
	HeldItems.Reset();
	for (const FEvoCreature& C : Creatures)
	{
		if (FVisualRuntime* Visual = C.bAlive ? GetVisual(C.Archetype) : nullptr)
		{
			if (C.CarrierId != INDEX_NONE) { HeldItems.Add(Items.Num()); }
			FDrawItem& Item = Items.AddDefaulted_GetRef();
			Item.Creature = &C;
			Item.Visual = Visual;
			Item.State = &States.FindOrAdd(C.Id);
		}
	}
	if (Poses.Num() < Items.Num()) { Poses.SetNum(Items.Num()); }

	// Poses, on worker threads. A young held waits for its carrier to be drawn.
	const int32 PoseChunks = FMath::Clamp(Items.Num() / 32, 1, EvoCreaturePrivate::MaxDrawChunks);
	ParallelFor(PoseChunks, [this, PoseChunks](int32 Chunk)
	{
		const int32 End = Items.Num() * (Chunk + 1) / PoseChunks;
		for (int32 Index = Items.Num() * Chunk / PoseChunks; Index < End; ++Index)
		{
			if (Items[Index].Creature->CarrierId == INDEX_NONE) { PoseCreature(Items[Index], Poses[Index]); }
		}
	});
	int32 Planted = HeldItems.Num();
	for (const FDrawItem& Item : Items) { Planted += Item.bWantAnchors ? 1 : 0; }
	NearAnchors.Reserve(NearAnchors.Num() + Planted);
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Items[Index].Creature->CarrierId == INDEX_NONE) { FinishPose(Items[Index], Poses[Index]); }
	}

	// Death: discreet shrink-and-sink fade.
	TArray<FEvoDeathRecord> NewDeaths;
	Simulation->ConsumeDeathRecords(NewDeaths);
	for (const FEvoDeathRecord& Record : NewDeaths)
	{
		const FVisualRuntime* Visual = GetVisual(Record.Archetype);
		if (!Visual) { continue; }
		FGhost& Ghost = Ghosts.AddDefaulted_GetRef();
		Ghost.Record = Record;
		if (const FRenderState* State = States.Find(Record.CreatureId))
		{
			Ghost.Forward = State->Forward;
			Ghost.Motion = State->Motion;
			Ghost.WalkPhase = State->WalkPhase;
			Ghost.Pieces = State->Pieces;
		}
		if (Visual->bSkeleton && Simulation->GetGenomeConfig()) { Ghost.Body = Simulation->GetGenomeConfig()->ComputeBodyPlan(Record.Genome); }
	}
	for (int32 Index = Ghosts.Num() - 1; Index >= 0; --Index)
	{
		FGhost& Ghost = Ghosts[Index];
		Ghost.Age += DeltaTime;
		if (Ghost.Age >= FMath::Max(DeathFadeDuration, 0.05f) || !GetVisual(Ghost.Record.Archetype) || !Planet->GetGrid()->IsValidCell(Ghost.Record.Cell))
		{
			Ghosts.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}

	// Bodies, on worker threads: the living then the dead, each chunk in its own buffers.
	const double AppendStart = FPlatformTime::Seconds();
	const int32 Total = Items.Num() + Ghosts.Num();
	const int32 DrawChunks = FMath::Clamp(Total / 32, 1, EvoCreaturePrivate::MaxDrawChunks);
	UsedChunks = DrawChunks + (HeldItems.IsEmpty() ? 0 : 1);
	Swap(Chunks, LastChunks);
	if (Chunks.Num() < UsedChunks) { Chunks.SetNum(UsedChunks); }
	for (int32 Chunk = 0; Chunk < UsedChunks; ++Chunk) { Chunks[Chunk].Index = Chunk; }
	ParallelFor(DrawChunks, [this, DrawChunks, Total](int32 Chunk)
	{
		FDrawChunk& Out = Chunks[Chunk];
		Out.Reset(NumBuffers);
		const int32 End = Total * (Chunk + 1) / DrawChunks;
		for (int32 Index = Total * Chunk / DrawChunks; Index < End; ++Index)
		{
			if (Index >= Items.Num()) { DrawGhost(Ghosts[Index - Items.Num()], Out); }
			else if (Items[Index].bDraw) { DrawItem(Items[Index], Poses[Index], Out); }
		}
	});
	// The young held, in the arms their carriers were just drawn with.
	if (!HeldItems.IsEmpty())
	{
		FDrawChunk& Out = Chunks[DrawChunks];
		Out.Reset(NumBuffers);
		for (const int32 Index : HeldItems)
		{
			PoseCreature(Items[Index], Poses[Index]);
			FinishPose(Items[Index], Poses[Index]);
			if (Items[Index].bDraw) { DrawItem(Items[Index], Poses[Index], Out); }
		}
	}
	uint64 BuildCycles = 0;
	for (int32 Chunk = 0; Chunk < UsedChunks; ++Chunk)
	{
		DrawnCreatures += Chunks[Chunk].Drawn;
		DetailedCreatures += Chunks[Chunk].Detailed;
		SkeletonBeads += Chunks[Chunk].Beads;
		BuildCycles += Chunks[Chunk].BuildCycles;
	}
	LastAppendMs = static_cast<float>((FPlatformTime::Seconds() - AppendStart) * 1000.0);
	LastBuildMs = static_cast<float>(FPlatformTime::ToMilliseconds64(BuildCycles));

	ReleaseUnusedActors();

	// What the animals did since the last frame: births, hunts, shares, watches, escapes, sickness, seeds.
	Simulation->ConsumeActionRecords(ActionRecords);
	EmitActionCues(ActionRecords);

	// Forget creatures that disappeared.
	if (FrameCounter % 30 == 0)
	{
		for (auto It = States.CreateIterator(); It; ++It)
		{
			if (It->Value.Frame != FrameCounter)
			{
				if (It->Value.bAnchors) { NearAnchors.Remove(It->Key); }
				It.RemoveCurrent();
			}
		}
	}

	const double FlushStart = FPlatformTime::Seconds();
	Flush();
	LastFlushMs = static_cast<float>((FPlatformTime::Seconds() - FlushStart) * 1000.0);
	LastUpdateMs = static_cast<float>((FPlatformTime::Seconds() - UpdateStart) * 1000.0);
	UpdateBehaviourEffects(DeltaTime);
	UpdatePerceptionRing();
	UpdateRoutes();
}

void UEvoCreatureRendererComponent::FDrawChunk::Reset(int32 NumBuffers)
{
	Buffers.SetNum(NumBuffers, EAllowShrinking::No);
	for (FInstanceBuffer& Buffer : Buffers)
	{
		Buffer.Instances.Reset();
		Buffer.Previous.Reset();
		Buffer.Data.Reset();
	}
	Ranges.Reset();
	Stands.Reset();
	Drawn = Detailed = Beads = 0;
	BuildCycles = 0;
	bLastHeld = false;
}

void UEvoCreatureRendererComponent::PoseCreature(FDrawItem& Item, FPose& Pose) const
{
	const FFrameContext& F = Frame;
	const UEvoSimulationSubsystem* Simulation = F.Simulation;
	const FEvoCreature& C = *Item.Creature;
	const FVisualRuntime* Visual = Item.Visual;
	FRenderState& State = *Item.State;
	const float Alpha = F.Alpha;
	Pose = FPose();

	const bool bWalking = C.TargetCell != INDEX_NONE;
	const float MoveRate = bWalking ? Simulation->GetCreatureMoveRate(C) : 0.f;
	const float Progress = bWalking ? FMath::Min(1.f, C.MoveProgress + MoveRate * F.StepDt * Alpha) : 0.f;

	FVector TargetForward;
	const bool bGliding = C.State == EEvoCreatureState::Gliding;
	ComputeGroundAndForward(C.Cell, C.Layer, C.TargetCell, C.TargetLayer, bGliding,
		C.FacingCell, Progress, C.Id, Pose.Ground, TargetForward, Pose.Up);

	if (State.Frame == 0)
	{
		State.Forward = TargetForward;
	}
	// Signed turn this frame around the local up (+ to the right), for feet that land ahead on the arc; and what is left of it, for the head.
	float TurnThisFrame = 0.f, ToTurn = 0.f;
	if (F.bEased)
	{
		TurnThisFrame = EvoMotion::Turn(State.Forward, TargetForward, Pose.Up, 1.f / FMath::Max(TurnSpeed, 0.1f), Visual->Set->Skeleton.Motion.MaxTurnRate, F.EaseDt, State.TurnRate, ToTurn);
	}
	else
	{
		FVector Smoothed = State.Forward - Pose.Up * (State.Forward | Pose.Up);
		Smoothed = FMath::Lerp(Smoothed.GetSafeNormal(), TargetForward, F.TurnAlpha).GetSafeNormal();
		const FVector PreviousForward = State.Forward;
		State.Forward = Smoothed.IsNearlyZero() ? TargetForward : Smoothed;
		TurnThisFrame = FMath::Atan2((PreviousForward ^ State.Forward) | Pose.Up, PreviousForward | State.Forward);
	}
	if (bWalking && !Visual->bSkeleton)
	{
		State.WalkPhase += 2.f * PI * Visual->Set->StridesPerCell * C.Phenotype.Speed * F.AnimScale * F.DeltaTime;
	}
	State.Frame = FrameCounter;
	Item.bVisible = C.Id == F.FollowedId || F.IsAboveHorizon(Pose.Ground);

	Pose.Forward = State.Forward;
	Pose.WalkAmount = bWalking && !bGliding ? 1.f : 0.f;
	Pose.GlideAmount = bGliding ? FMath::SmoothStep(0.f, 0.22f, FMath::Min(Progress, 1.f - Progress)) : 0.f;
	if (C.Layer == static_cast<uint8>(EEvoHabitatLayer::Air))
	{
		Pose.WalkAmount = 0.f;
		Pose.GlideAmount = 0.83f + 0.17f * FMath::Sin(C.Age * 14.f);
		Pose.FlyAmount = 1.f;
	}
	Pose.EatAmount = C.State == EEvoCreatureState::Eating ? 1.f : 0.f;
	// Free limbs (phase 7D-2), from the action the simulation keeps: reach out, close the digits, hold in front of the chest.
	if (C.Action.IsBusy())
	{
		const UEvoSimulationConfig* SimConfig = Simulation->GetConfig();
		const float Approach = SimConfig ? FMath::Max(1, SimConfig->ApproachSteps) : 2.f;
		const float Close = SimConfig ? FMath::Max(1, SimConfig->GraspSteps) : 2.f;
		const float Sub = FMath::Clamp(Alpha, 0.f, 1.f);
		switch (C.Action.Phase)
		{
		case EEvoActionPhase::Approach: Pose.ReachAmount = FMath::SmoothStep(0.f, 1.f, 1.f - (C.Action.Timer - Sub) / Approach); break;
		case EEvoActionPhase::Grasp: Pose.ReachAmount = 1.f; Pose.GraspClose = FMath::Clamp(1.f - (C.Action.Timer - Sub) / Close, 0.f, 1.f); break;
		default: Pose.HoldAmount = 1.f; Pose.GraspClose = 1.f; break;
		}
		const UEvoFoodResource* Food = C.Action.Kind == EEvoActionKind::Food ? Simulation->GetFood(C.Action.Food) : nullptr;
		// Up and out to the tips of the branches in a crown, down to the ground for grass and tubers.
		Pose.ReachHigh = Food && Food->Layer == EEvoHabitatLayer::Canopy ? 1.f : -1.f;
		if (Food && C.Action.IsHolding())
		{
			const float Capacity = Simulation->GetCarryCapacity(C);
			Pose.HeldSize = 0.12f + 0.12f * (Capacity > 0.f ? FMath::Clamp(C.Action.Amount / Capacity, 0.f, 1.f) : 1.f);
		}
	}
	Pose.WrestleAmount = FMath::Clamp(1.f - (F.RealTime - State.WrestleTime) / 0.8f, 0.f, 1.f);
	Pose.Time = F.RealTime;
	Pose.Growth = FMath::Lerp(Visual->Set->NewbornScale, 1.f, FMath::Clamp(C.Age / FMath::Max(C.Phenotype.MaturityAge, 0.1f), 0.f, 1.f));
	Pose.Id = C.Id;
	// Swimmers float at the surface, sentinels keep their head up for a moment after an attack.
	Pose.SwimAmount = C.Layer == static_cast<uint8>(EEvoHabitatLayer::Water) ? 1.f : 0.f;
	Pose.AlertAmount = FMath::Clamp(1.f - (F.RealTime - State.AlertTime) / FMath::Max(Visual->Set->AlertSeconds, 0.1f), 0.f, 1.f);
	Pose.Cell = C.Cell;
	Pose.bDetail = FVector::DistSquared(Pose.Ground, CameraLocal) < FMath::Square(Visual->Set->Skeleton.DetailDistance * CachedSpacing);
	Pose.bOnGround = C.Layer == static_cast<uint8>(EEvoHabitatLayer::Ground) || C.Layer == static_cast<uint8>(EEvoHabitatLayer::Seabed);
	// A move between layers follows its own path (to the trunk and up the bark, into a burrow, the air or the sea), with the
	// heading it began with (phase 7C).
	bool bLayerMove = false;
	// Only a change of layer or a leap between crowns takes this path: most animals walk the ground (0.1 ms at 800 animals).
	if (bWalking && !bGliding && (C.TargetLayer != C.Layer || (C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy) && C.TargetCell != C.Cell)))
	{
		const uint64 Key = (uint64(uint32(C.Cell)) << 32) ^ (uint64(uint32(C.TargetCell)) << 8) ^ (uint64(C.Layer) << 4) ^ uint64(C.TargetLayer) ^ (1ull << 63);
		const float Scale = ComputeCreatureScale(*Visual, C.Genome, Pose);
		if (State.MoveKey != Key)
		{
			const FEvoBodyPlan& Body = C.Phenotype.Body;
			const float G = Visual->Set->Skeleton.GirthScale * Scale;
			State.MoveKey = Key;
			State.MoveHeading = State.Forward;
			State.MoveBody = Visual->bSkeleton
				? FVector(G * (FMath::Max(0.3f, Body.TrunkLength) + 0.5f * Body.NeckLength),
					G * (Body.LegPairs > 0 ? Body.LegLength * Visual->Set->Skeleton.LegScale : 0.f) + 0.5f * G * FMath::Max(0.2f, Body.Girth),
					G * (0.5f * FMath::Max(0.3f, Body.TrunkLength) + 0.5f * Body.NeckLength) + 0.25f * G * FMath::Max(0.2f, Body.Girth))
				: FVector(3.f, 1.5f, 1.5f) * Scale;
		}
		FEvoLayerMovePose Move;
		if (SolveLayerMove(C, Progress, State.MoveHeading, State.MoveBody, Move))
		{
			bLayerMove = true;
			Pose.Ground = Move.Origin;
			Pose.Forward = Move.Forward;
			Pose.Up = Move.Up;
			Pose.WalkAmount = Move.Walk;
			Pose.SwimAmount = Move.Swim;
			Pose.GlideAmount = Move.Glide * (0.83f + 0.17f * FMath::Sin(C.Age * 14.f));
			// Taking off into the air or landing from it: the wings beat as they open.
			const uint8 AirLayer = static_cast<uint8>(EEvoHabitatLayer::Air);
			Pose.FlyAmount = C.Layer == AirLayer || C.TargetLayer == AirLayer ? Move.Glide : 0.f;
			Pose.LeapAmount = Move.Leap;
			Pose.Grip = Move.Grip;
			Pose.Support = Move.Support;
			Pose.bOnGround = Move.bRelief;
			Pose.bUnderWater = Move.bUnderWater;
			// The heading the path ends with stays after the move: no turn on arrival.
			const FVector Radial = Move.Origin.GetSafeNormal();
			const FVector Flat = Move.Forward - Radial * (Move.Forward | Radial);
			if (Flat.SizeSquared() > 0.09f) { State.Forward = Flat.GetSafeNormal(); }
		}
	}
	else
	{
		State.MoveKey = 0;
	}
	// A young held (phase 7D-2) is drawn in its carrier's arms, across its chest: the carrier, earlier in the array (an older
	// Id), has already been drawn this frame and left where its hand was.
	if (C.CarrierId != INDEX_NONE)
	{
		const FRenderState* Carrier = States.Find(C.CarrierId);
		if (Carrier && Carrier->HeldFrame == FrameCounter)
		{
			const float Scale = ComputeCreatureScale(*Visual, C.Genome, Pose);
			Pose.Up = Carrier->Held.GetSafeNormal();
			const FVector Across = (Pose.Up ^ Carrier->Forward).GetSafeNormal();
			Pose.Forward = Across.IsNearlyZero() ? Carrier->Forward : Across;
			Pose.Ground = Carrier->Held - Pose.Up * (0.9f * Scale);
			Pose.WalkAmount = 0.f;
			Pose.bOnGround = false;
			Pose.Support = FEvoLayerSupport();
			State.Forward = Pose.Forward;
		}
	}
	// Somewhere else since the last frame (a teleport, a reload, time skipped): nothing of its motion goes on.
	const bool bJumped = State.bHasLastGround && FVector::DistSquared(Pose.Ground, State.LastGround) > FMath::Square(2.f * CachedSpacing);
	if (Visual->bSkeleton)
	{
		// Step cycles advance with the distance really covered: planted feet do not slip.
		if (bWalking && !bGliding)
		{
			float Distance = MoveRate * CachedSpacing * F.AnimScale * F.DeltaTime;
			// The cycle follows the distance the body is really drawn to cover, in the tangent plane on the ground (a turn, a
			// slope bonus or a time speed above what the animal follows no longer makes planted feet slip), along its path
			// between layers (up the bark, into the water).
			if (State.bHasLastGround)
			{
				const FVector Moved = Pose.Ground - State.LastGround;
				const FVector Tangent = bLayerMove ? Moved : Moved - Pose.Up * (Moved | Pose.Up);
				// A jump (new cell after a pause, a teleport, a reload) releases the feet instead of spinning the legs.
				if (Tangent.SizeSquared() < FMath::Square(2.f * CachedSpacing)) { Distance = Tangent.Size(); }
				else if (State.bAnchors) { Item.bDropAnchors = true; State.bAnchors = false; }
			}
			const float Cycle = EvoSkeleton::CycleLength(Visual->Set->Skeleton, C.Phenotype.Body, ComputeCreatureScale(*Visual, C.Genome, Pose));
			// At most half a step per frame: beyond it no foot can be planted anyway (x100), the limbs are not stretched.
			const float Advance = FMath::Min(Distance / FMath::Max(Cycle, 1e-3f), 0.5f);
			State.WalkPhase += Advance;
			// Turn per step cycle, smoothed over a few frames (a single frame of turning is noise).
			const float Turn = !bLayerMove && Advance > 1e-4f ? FMath::Clamp(TurnThisFrame / Advance, -2.f, 2.f) : 0.f;
			State.TurnPerCycle = FMath::Lerp(State.TurnPerCycle, Turn, 0.2f);
			State.WalkPhase = FMath::Fmod(State.WalkPhase, 1024.f);
		}
		// Far away, in the air, the water or a leap the feet follow the cycle: anchors are dropped, set again on a support.
		if (!Pose.bDetail || (!Pose.bOnGround && !Pose.Support.IsSet()))
		{
			if (State.bAnchors) { Item.bDropAnchors = true; State.bAnchors = false; }
		}
		else
		{
			Item.bWantAnchors = true;
			State.bAnchors = true;
		}
		Pose.TurnPerCycle = State.TurnPerCycle;
		Pose.DeltaTime = F.bEased ? F.DeltaTime * F.AnimScale : 0.f;
	}
	State.LastGround = Pose.Ground;
	State.bHasLastGround = true;
	Pose.WalkPhase = State.WalkPhase;
	if (F.bEased)
	{
		// What the animal does now is where its springs go; its pose shows where they are.
		FEvoMotionInput Motion;
		Motion.Now.Walk = Pose.WalkAmount;
		Motion.Now.Eat = Pose.EatAmount;
		Motion.Now.Swim = Pose.SwimAmount;
		Motion.Now.Alert = Pose.AlertAmount;
		Motion.Now.Reach = Pose.ReachAmount;
		Motion.Now.Hold = Pose.HoldAmount;
		Motion.Now.Wrestle = Pose.WrestleAmount;
		Motion.DeltaTime = F.EaseDt;
		// On a path between layers, or in the arms of another, the way it goes and faces is not its own.
		Motion.bOnPath = bLayerMove || C.CarrierId != INDEX_NONE;
		if (Motion.bOnPath) { State.TurnRate = 0.f; }
		else
		{
			Motion.Turned = TurnThisFrame;
			Motion.ToTurn = ToTurn;
			Motion.TurnPerCycle = State.TurnPerCycle;
		}
		Motion.bSnap = bJumped || !Item.bVisible;
		FEvoPoseAmounts Shown;
		EvoMotion::Advance(Visual->Set->Skeleton.Motion, Motion, State.Motion, Shown, Pose.Sway);
		Pose.WalkAmount = Shown.Walk;
		Pose.EatAmount = Shown.Eat;
		Pose.SwimAmount = Shown.Swim;
		Pose.AlertAmount = Shown.Alert;
		Pose.ReachAmount = Shown.Reach;
		Pose.HoldAmount = Shown.Hold;
		Pose.WrestleAmount = Shown.Wrestle;
	}

	Item.bNear = C.Id == F.FollowedId || FVector::DistSquared(Pose.Ground, CameraLocal) < FMath::Square(Visual->Set->BehaviourDistance);
	if (Item.bVisible && F.bRegulation)
	{
		// What its regulation of heat does in this cell (phase 7E-3): the same response the metabolism applies.
		const FEvoThermalResponse Thermal = Simulation->EvaluateThermal(C.Phenotype, C.Cell, C.Layer < EvoLayerCount ? C.Layer : 0);
		Pose.bThermal = true;
		Pose.Regulation = Thermal.Regulation;
		Pose.Cold = Thermal.Cold;
		Pose.Heat = Thermal.Heat;
	}
}

void UEvoCreatureRendererComponent::FinishPose(FDrawItem& Item, FPose& Pose)
{
	const FEvoCreature& C = *Item.Creature;
	if (Item.bDropAnchors) { NearAnchors.Remove(C.Id); }
	// Room was made for every addition of the frame: the table does not move until the bodies are drawn.
	if (Item.bWantAnchors) { Pose.Anchors = &NearAnchors.FindOrAdd(C.Id); }
	// Behaviour particles only for animals near the camera (and the followed one): the cost stays bounded.
	if (Item.bNear)
	{
		FEmitter& Emitter = Emitters.Add(C.Id);
		Emitter.Ground = Pose.Ground;
		Emitter.Up = Pose.Up;
		Emitter.Forward = Pose.Forward;
		Emitter.Scale = ComputeCreatureScale(*Item.Visual, C.Genome, Pose);
		Emitter.Archetype = C.Archetype;
		EmitContinuousCues(*Item.Visual, C, Emitter, Frame.DeltaTime);
	}
	Item.bDraw = Item.bVisible && !TryCloseUp(*Item.Visual, C, Pose, Frame.DeltaTime);
}

void UEvoCreatureRendererComponent::DrawItem(const FDrawItem& Item, const FPose& Pose, FDrawChunk& Out) const
{
	const FEvoCreature& C = *Item.Creature;
	AppendTraced(*Item.Visual, C.Genome, C.Phenotype.Body, Pose, Item.State->Pieces, Out);
	// Where its hand holds a young this frame (the young is drawn after every other animal).
	if (Out.bLastHeld && C.Action.Kind == EEvoActionKind::Young)
	{
		Item.State->Held = Out.LastHeld;
		Item.State->HeldFrame = FrameCounter;
	}
}

void UEvoCreatureRendererComponent::DrawGhost(FGhost& Ghost, FDrawChunk& Out) const
{
	const FVisualRuntime& Visual = Visuals[Ghost.Record.Archetype];
	const float T = Ghost.Age / FMath::Max(DeathFadeDuration, 0.05f);
	FPose Pose;
	FVector Forward;
	ComputeGroundAndForward(Ghost.Record.Cell, Ghost.Record.Layer, Ghost.Record.TargetCell, Ghost.Record.TargetLayer, Ghost.Record.bGliding,
		Ghost.Record.FacingCell, Ghost.Record.MoveProgress, Ghost.Record.CreatureId, Pose.Ground, Forward, Pose.Up);
	if (!Frame.IsAboveHorizon(Pose.Ground)) { return; }
	Pose.GlideAmount = Ghost.Record.bGliding ? 1.f - T : 0.f;
	Pose.Forward = Ghost.Forward.IsNearlyZero() ? Forward : (Ghost.Forward - Pose.Up * (Ghost.Forward | Pose.Up)).GetSafeNormal();
	Pose.Time = Frame.RealTime;
	Pose.Growth = FMath::Lerp(Visual.Set->NewbornScale, 1.f, Ghost.Record.GrowthRatio);
	Pose.Fade = 1.f - T;
	Pose.Id = Ghost.Record.CreatureId;
	Pose.Cell = Ghost.Record.Cell;
	if (Frame.bEased)
	{
		// It leaves what it was doing as it fades, drawn as closely as the frame before.
		Pose.WalkPhase = Ghost.WalkPhase;
		Pose.WalkAmount = Ghost.Motion.Walk.Value * (1.f - T);
		Pose.EatAmount = Ghost.Motion.Eat.Value * (1.f - T);
		Pose.AlertAmount = Ghost.Motion.Alert.Value * (1.f - T);
		Pose.SwimAmount = Ghost.Motion.Swim.Value;
		Pose.Sway.Head = Ghost.Motion.Head.Value * (1.f - T);
		Pose.bDetail = FVector::DistSquared(Pose.Ground, CameraLocal) < FMath::Square(Visual.Set->Skeleton.DetailDistance * CachedSpacing);
		Pose.bOnGround = Ghost.Record.Layer == static_cast<uint8>(EEvoHabitatLayer::Ground) || Ghost.Record.Layer == static_cast<uint8>(EEvoHabitatLayer::Seabed);
	}
	AppendTraced(Visual, Ghost.Record.Genome, Ghost.Body, Pose, Ghost.Pieces, Out);
}

void UEvoCreatureRendererComponent::AppendTraced(const FVisualRuntime& Visual, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FPose& Pose, FPieceTrace& Trace, FDrawChunk& Out) const
{
	if (!Frame.bPieceMotion)
	{
		AppendCreature(Visual, Genome, Body, Pose, Out);
		return;
	}
	const int32 NumMeshes = FVisualRuntime::NumPieces + Visual.Parts.Num();
	const int32 First = Out.Ranges.Num();
	for (int32 Mesh = 0; Mesh < NumMeshes; ++Mesh) { Out.Ranges.Add(Out.Buffers[Visual.FirstBuffer + Mesh].Instances.Num()); }
	AppendCreature(Visual, Genome, Body, Pose, Out);

	const FMatrix Stand = FTransform(FRotationMatrix::MakeFromXZ(Pose.Forward, Pose.Up).ToQuat(), Pose.Ground).ToMatrixWithScale();
	// Drawn last frame, and not on the other side of the planet since.
	const FDrawChunk* Last = Trace.Frame + 1 == FrameCounter && LastChunks.IsValidIndex(Trace.Chunk) ? &LastChunks[Trace.Chunk] : nullptr;
	if (Last && FVector::DistSquared(Last->Stands[Trace.Stand].GetOrigin(), Pose.Ground) > FMath::Square(2.f * CachedSpacing)) { Last = nullptr; }
	const FMatrix Carried = Last ? Stand.Inverse() * Last->Stands[Trace.Stand] : FMatrix::Identity;
	for (int32 Mesh = 0; Mesh < NumMeshes; ++Mesh)
	{
		FInstanceBuffer& Buffer = Out.Buffers[Visual.FirstBuffer + Mesh];
		const int32 Start = Out.Ranges[First + Mesh], Count = Buffer.Instances.Num() - Start;
		Out.Ranges.Add(Count);
		if (Last && Last->Ranges[Trace.FirstRange + NumMeshes + Mesh] == Count)
		{
			// The same pieces in the same order: each one where it was.
			const FInstanceBuffer& Before = Last->Buffers[Visual.FirstBuffer + Mesh];
			const int32 From = Last->Ranges[Trace.FirstRange + Mesh];
			for (int32 Index = 0; Index < Count; ++Index) { Buffer.Previous.Add(Before.Instances[From + Index].Transform); }
		}
		else
		{
			// One more bead along the spine, a hand that has just taken something: carried by the body. An animal just met has not moved.
			for (int32 Index = 0; Index < Count; ++Index) { Buffer.Previous.Add(Last ? Buffer.Instances[Start + Index].Transform * Carried : Buffer.Instances[Start + Index].Transform); }
		}
	}
	Trace.Chunk = Out.Index;
	Trace.FirstRange = First;
	Trace.Stand = Out.Stands.Add(Stand);
	Trace.Frame = FrameCounter;
}

float UEvoCreatureRendererComponent::ComputeCreatureScale(const FVisualRuntime& Visual, const FEvoGenome& Genome, const FPose& Pose) const
{
	const UEvoCreatureVisualSet& Set = *Visual.Set;
	const float FadeScale = 0.35f + 0.65f * Pose.Fade;
	return Set.BodyRadius * CachedSpacing * FMath::Lerp(Set.SizeScaleRange.X, Set.SizeScaleRange.Y, Genome.Get(Visual.SizeGene)) * Pose.Growth * FadeScale;
}

FLinearColor UEvoCreatureRendererComponent::ComputeBaseColour(const FVisualRuntime& Visual, const FEvoGenome& Genome)
{
	// Lineage hue, saturation from metabolism, slightly darker when big, paler fur in the cold.
	const UEvoCreatureVisualSet& Set = *Visual.Set;
	const float SizeGene = Genome.Get(Visual.SizeGene);
	const FLinearColor Hsv(Genome.Hue * 360.f, FMath::Lerp(Set.SaturationRange.X, Set.SaturationRange.Y, Genome.Get(Visual.SaturationGene)), FMath::Lerp(Set.ValueRange.X, Set.ValueRange.Y, 1.f - SizeGene * 0.35f));
	FLinearColor Base = Hsv.HSVToLinearRGB();
	// Another scale for eyes that see fewer colours: only what is shown changes, the hue of the genome stays. Large bodies stay a little darker.
	if (FLinearColor Seen; UEvoOptions::MapHue(Genome.Hue, Seen)) { Base = (Seen * FMath::Lerp(1.f, 0.72f, SizeGene)).CopyWithNewOpacity(1.f); }
	return Visual.FurGene == INDEX_NONE ? Base : FMath::Lerp(Base, Set.FurColor, Genome.Get(Visual.FurGene) * Set.FurBlend);
}

FLinearColor UEvoCreatureRendererComponent::GetBodyColour(int32 Archetype, const FEvoGenome& Genome) const
{
	return Visuals.IsValidIndex(Archetype) && Visuals[Archetype].Set.IsValid() ? ComputeBaseColour(Visuals[Archetype], Genome) : FLinearColor::Gray;
}

void UEvoCreatureRendererComponent::AppendCreature(const FVisualRuntime& Visual, const FEvoGenome& Genome, const FEvoBodyPlan& Body, const FPose& Pose, FDrawChunk& Out) const
{
	using namespace EvoCreaturePrivate;
	const UEvoCreatureVisualSet& Set = *Visual.Set;
	const float IdHash = Hash01(uint32(Pose.Id) * 9781u + 3u);

	const float S = ComputeCreatureScale(Visual, Genome, Pose);
	Out.bLastHeld = false;
	// Body plan: from no legs (the body lies on the ground) to four pairs spread along the trunk.
	// The legs the body plan bears (the graph's, not the Legs module read again), for visual sets drawn by parts.
	const int32 LegPairs = Visual.bSkeleton || Visual.LegsModule != INDEX_NONE ? FMath::Clamp(Body.bLegPlaces ? Body.NumLegs : Body.LegPairs, 0, 8) : 2;
	const float LegLength = LegPairs == 0 ? S * Set.CrawlHeight : S * FMath::Lerp(Set.LegLengthRange.X, Set.LegLengthRange.Y, Genome.Get(Visual.LegGene));
	const float Bob = Pose.WalkAmount * FMath::Abs(FMath::Sin(Pose.WalkPhase)) * 0.09f * S;
	const float Sink = (1.f - Pose.Fade) * (LegLength + S) * 0.9f + Pose.SwimAmount * Set.SwimSink * (LegLength + S);
	const float EatDip = Pose.EatAmount * (0.55f + 0.45f * FMath::Sin(Pose.Time * 6.5f + IdHash * 20.f)) - 0.75f * Pose.AlertAmount;
	const float Breath = 1.f + (0.025f + 0.03f * Genome.Get(Visual.BreathDepthGene)) * FMath::Sin(Pose.Time * (1.6f + Genome.Get(Visual.BreathRateGene) * 2.f) + IdHash * 10.f);
	const float BlinkPhase = FMath::Frac(Pose.Time * 0.23f + IdHash);
	const float Blink = BlinkPhase > 0.965f ? 0.12f : 1.f;
	const float Wag = FMath::Sin(Pose.Time * 9.f + IdHash * 6.f) * (0.15f + 0.35f * Pose.WalkAmount);

	FLinearColor Base = ComputeBaseColour(Visual, Genome);
	// Signature of the regulation of heat (phase 7E-3): coat or bare skin, raised in the cold, extremities flushed in the heat.
	FLinearColor Extremities = Base;
	float Girth = 1.f;
	if (Pose.bThermal)
	{
		const FLinearColor Lineage = Base;
		Set.Regulation.Apply(Lineage, Pose.Regulation, Pose.Cold, Pose.Heat, Base, Extremities, Girth);
	}

	// Root frame: on the hips (ground + leg length), facing forward.
	FPartFrame Root;
	Root.Rotation = FRotationMatrix::MakeFromXZ(Pose.Forward, Pose.Up).ToQuat();
	Root.Origin = Pose.Ground - Pose.Up * Sink + Pose.Up * (LegLength + Bob);
	Root.Extent = FVector(S);
	++Out.Drawn;

	// Skeleton: the body plan assembled and posed; its trunk, head and tail are the frames parts ride on.
	FPartFrame BoneFrames[4];
	if (Visual.bSkeleton)
	{
		const FEvoSkeletonLook& Look = Set.Skeleton;
		// Between layers the pose already faces along the path (up a trunk: belly against the bark).
		const FQuat Rotation = Root.Rotation;
		const FVector Origin = Pose.Ground;
		FEvoSkeletonInput In;
		In.Body = Body;
		In.Scale = S;
		In.Cycle = Pose.WalkPhase;
		In.WalkAmount = Pose.WalkAmount;
		In.EatAmount = Pose.EatAmount;
		In.AlertAmount = Pose.AlertAmount;
		In.SwimAmount = Pose.SwimAmount;
		In.GlideAmount = Pose.GlideAmount;
		In.FlyAmount = Pose.FlyAmount;
		In.LeapAmount = Pose.LeapAmount;
		In.Grip = Pose.Grip;
		In.ReachAmount = Pose.ReachAmount;
		In.ReachHigh = Pose.ReachHigh;
		In.GraspClose = Pose.GraspClose;
		In.HoldAmount = Pose.HoldAmount;
		In.HeldSize = Pose.HeldSize;
		In.WrestleAmount = Pose.WrestleAmount;
		In.Fade = Pose.Fade;
		In.Time = Pose.Time;
		In.IdHash = IdHash;
		In.Breath = Breath;
		In.SwimSink = Set.SwimSink;
		In.bDetail = Pose.bDetail;
		for (int32 D = 0; D < Visual.TrunkDrivers.Num() && D < Look.TrunkScale.Num(); ++D)
		{
			In.TrunkScale *= FMath::Lerp(Look.TrunkScale[D].ScaleAtZero, Look.TrunkScale[D].ScaleAtOne, Genome.Get(Visual.TrunkDrivers[D]));
		}
		for (int32 D = 0; D < Visual.HeadDrivers.Num() && D < Look.HeadScale.Num(); ++D)
		{
			In.HeadScale *= FMath::Lerp(Look.HeadScale[D].ScaleAtZero, Look.HeadScale[D].ScaleAtOne, Genome.Get(Visual.HeadDrivers[D]));
		}
		// Insulation of the coat, raised in the cold (phase 7E-3): the girth of the trunk, never its length.
		In.TrunkScale *= FVector(1.f, Girth, Girth);
		const AEvoPlanet* Planet = GetPlanet();
		const bool bSupport = Pose.Support.IsSet();
		if (Pose.bDetail && (Pose.bOnGround || bSupport) && Planet && Planet->GetGrid()->IsValidCell(Pose.Cell))
		{
			++Out.Detailed;
			if (bSupport)
			{
				// At the foot of a tree and on its bark: the ground and the trunk under a local point, along the body's down.
				const FTransform BodyToWorld(Rotation, Origin);
				const float Ceiling = LegLength + S;
				In.GroundHeight = [Support = Pose.Support, BodyToWorld, Ceiling](const FVector& Local) { return Support.HeightAt(BodyToWorld, Local, Ceiling, 0.f); };
				In.PushOut = [Support = Pose.Support, BodyToWorld](const FVector& Local, float Radius) { return BodyToWorld.InverseTransformPosition(Support.PushOut(BodyToWorld.TransformPosition(Local), Radius)); };
			}
			else
			{
				// Height of the rendered relief under a local point (never below the sea for animals on dry land).
				const bool bAboveSea = !Pose.bUnderWater && Origin.Size() >= Planet->GetWaterRadius() - 1.f;
				const int32 Cell = Pose.Cell;
				In.GroundHeight = [Planet, Rotation, Origin, bAboveSea, Cell](const FVector& Local)
				{
					const FVector Dir = (Origin + Rotation.RotateVector(FVector(Local.X, Local.Y, 0.f))).GetSafeNormal();
					const float Radius = bAboveSea ? Planet->GetGroundOrWaterRadius(Dir, Cell) : Planet->GetSurfaceRadius(Dir, Cell);
					return Rotation.UnrotateVector(Dir * Radius - Origin).Z;
				};
			}
			// Feet planted where they touched the relief, in the frame of the planet (phase 7C).
			In.Anchors = Frame.bFootAnchors ? Pose.Anchors : nullptr;
			In.BodyToWorld = FTransform(Rotation, Origin);
			In.TurnPerCycle = Pose.TurnPerCycle;
			In.DeltaTime = Pose.DeltaTime;
		}
		In.Sway = Pose.Sway;
		// Its lists keep their memory from one animal to the next; the rest starts afresh.
		FEvoSkeletonPose& Skeleton = Out.Skeleton;
		Skeleton.Trunk = Skeleton.Head = Skeleton.Tail = FEvoSkeletonFrame();
		Skeleton.bHeld = Skeleton.bReach = false;
		const uint64 BuildStart = FPlatformTime::Cycles64();
		EvoSkeleton::Build(Look, In, Skeleton);
		Out.BuildCycles += FPlatformTime::Cycles64() - BuildStart;
		const float InvExtent = 1.f / FMath::Max(Look.MeshExtent, KINDA_SMALL_NUMBER);
		for (const FEvoSkeletonBead& Bead : Skeleton.Beads)
		{
			const int32 Piece = static_cast<int32>(Bead.Piece);
			FInstanceBuffer& Buffer = Out.Buffers[Visual.FirstBuffer + Piece];
			Buffer.Instances.Emplace(FTransform(Rotation * Bead.Rotation, Origin + Rotation.RotateVector(Bead.Center), Bead.Extent * InvExtent).ToMatrixWithScale());
			// Limbs, feet and head are the zones that shed heat: they flush when a regulating body is too hot.
			const bool bExtremity = Bead.Piece == EEvoSkeletonPiece::Limb || Bead.Piece == EEvoSkeletonPiece::Foot || Bead.Piece == EEvoSkeletonPiece::Head;
			const FLinearColor Color = (bExtremity ? Extremities : Base) * Bead.Shade;
			Buffer.Data.Append({ Color.R, Color.G, Color.B, Pose.Fade, Bead.Tube, Bead.Slope });
		}
		Out.Beads += Skeleton.Beads.Num();
		if (Skeleton.bHeld)
		{
			Out.bLastHeld = true;
			Out.LastHeld = Origin + Rotation.RotateVector(Skeleton.HeldPoint);
		}
		const FEvoSkeletonFrame* Bones[4] = { nullptr, &Skeleton.Trunk, &Skeleton.Head, &Skeleton.Tail };
		for (int32 Bone = 1; Bone < 4; ++Bone)
		{
			BoneFrames[Bone].Origin = Origin + Rotation.RotateVector(Bones[Bone]->Origin);
			BoneFrames[Bone].Rotation = Rotation * Bones[Bone]->Rotation;
			BoneFrames[Bone].Extent = Bones[Bone]->Extent;
		}
		BoneFrames[0] = Root;
	}

	// Frames of the instances placed so far, per part (children attach to every instance of their parent).
	TArray<TArray<FPartFrame, TInlineAllocator<6>>>& Frames = Out.Frames;
	if (Frames.Num() < Set.Parts.Num()) { Frames.SetNum(Set.Parts.Num()); }
	for (TArray<FPartFrame, TInlineAllocator<6>>& Placed : Frames) { Placed.Reset(); }

	for (const int32 PartIndex : Visual.Order)
	{
		const FEvoCreaturePart& Part = Set.Parts[PartIndex];
		const FPartRuntime& Runtime = Visual.Parts[PartIndex];
		if (Runtime.bReplaced)
		{
			continue;
		}
		FInstanceBuffer& PartBuffer = Out.Buffers[Visual.FirstBuffer + FVisualRuntime::NumPieces + PartIndex];

		// Visibility gene: the part grows in once the gene passes its threshold.
		float Visibility = 1.f;
		if (Runtime.VisibilityGene != INDEX_NONE)
		{
			Visibility = FMath::Clamp((Genome.Get(Runtime.VisibilityGene) - Part.VisibilityThreshold) / FMath::Max(1.f - Part.VisibilityThreshold, 0.05f), 0.f, 1.f);
			if (Visibility <= 0.01f)
			{
				continue;
			}
		}

		FVector GeneScale = FVector::OneVector;
		if (!Part.Module.IsNone())
		{
			const int32 ModuleLevel = Genome.GetModule(Runtime.Module);
			if (ModuleLevel == 0) { continue; }
			GeneScale += Part.GrowthPerLevel * (ModuleLevel - 1);
		}
		for (int32 D = 0; D < Part.GeneScale.Num(); ++D)
		{
			const float Value = Genome.Get(Runtime.DriverGenes[D]);
			GeneScale *= FMath::Lerp(Part.GeneScale[D].ScaleAtZero, Part.GeneScale[D].ScaleAtOne, Value);
		}

		const FVector PartOffset = Runtime.OffsetGene != INDEX_NONE ? FMath::Lerp(Part.Offset, Part.OffsetAtOne, Genome.Get(Runtime.OffsetGene)) : Part.Offset;
		// A part on a skeleton bone is placed like a child of that bone (offsets in its half extents).
		const bool bBoneParent = Visual.bSkeleton && Runtime.Parent == INDEX_NONE && Runtime.Bone != 0;
		const bool bRootParent = Runtime.Parent == INDEX_NONE && !bBoneParent;
		const int32 NumParents = Runtime.Parent == INDEX_NONE ? 1 : Frames[Runtime.Parent].Num();

		for (int32 ParentInstance = 0; ParentInstance < NumParents; ++ParentInstance)
		{
			const FPartFrame& ParentFrame = bBoneParent ? BoneFrames[Runtime.Bone] : bRootParent ? Root : Frames[Runtime.Parent][ParentInstance];

			// Instances of this part under this parent instance: (offset, side, leg phase).
			struct FPlacement { FVector Offset; float Side; float Phase; };
			TArray<FPlacement, TInlineAllocator<8>> Placements;
			switch (Part.Layout)
			{
			case EEvoPartLayout::Single:
				Placements.Add({ PartOffset * FVector(1.f, ParentFrame.Side, 1.f), ParentFrame.Side, 0.f });
				break;
			case EEvoPartLayout::MirroredPair:
				Placements.Add({ FVector(PartOffset.X, FMath::Abs(PartOffset.Y), PartOffset.Z), 1.f, 0.f });
				Placements.Add({ FVector(PartOffset.X, -FMath::Abs(PartOffset.Y), PartOffset.Z), -1.f, PI });
				break;
			case EEvoPartLayout::LegPairs:
			{
				const int32 Pairs = LegPairs;
				for (int32 Pair = 0; Pair < Pairs; ++Pair)
				{
					const float X = Pairs == 1 ? 0.f : FMath::Lerp(0.6f, -0.6f, float(Pair) / (Pairs - 1));
					for (const float Side : { 1.f, -1.f })
					{
						Placements.Add({ FVector(X, Side * FMath::Abs(Part.Offset.Y), Part.Offset.Z), Side, PI * (Pair % 2) + (Side > 0.f ? PI : 0.f) });
					}
				}
				break;
			}
			}

			for (const FPlacement& Placement : Placements)
			{
				FPartFrame Placed;
				Placed.Side = Placement.Side;

				// Size in world units (half extents).
				FVector Extent = Part.Size * (Part.bSizeRelativeToParent ? ParentFrame.Extent : FVector(S)) * GeneScale * Visibility;

				// Position: children in parent half extents, legs spread along the parent but hung from the hips.
				FVector LocalOffset = Placement.Offset * (bRootParent ? FVector(S) : ParentFrame.Extent);
				FVector Origin;
				FQuat ParentRotation = ParentFrame.Rotation;
				if (Part.Layout == EEvoPartLayout::LegPairs)
				{
					Extent.Z = LegLength;
					const FVector Along = bRootParent ? FVector(S) : ParentFrame.Extent;
					Origin = Root.Origin + Root.Rotation.RotateVector(FVector(Placement.Offset.X * Along.X, Placement.Offset.Y * Along.Y, Placement.Offset.Z * S) - FVector(0.f, 0.f, Bob * 0.5f));
					ParentRotation = Root.Rotation;
				}
				else
				{
					Origin = ParentFrame.Origin + ParentFrame.Rotation.RotateVector(LocalOffset);
				}

				FVector Direction = Part.Direction;
				Direction.Y *= Placement.Side;
				FQuat Local = DirectionToQuat(Direction);

				switch (Part.Animation)
				{
				case EEvoPartAnimation::LegSwing:
					Local = FQuat(FVector::RightVector, FMath::DegreesToRadians(Set.LegSwingDegrees) * Pose.WalkAmount * FMath::Sin(Pose.WalkPhase + Placement.Phase)) * Local;
					Local = FQuat(FVector::ForwardVector, Placement.Side * Pose.GlideAmount * 1.35f) * Local;
					break;
				case EEvoPartAnimation::Spread:
					Extent *= FMath::Lerp(FVector::OneVector, Part.GlideScale, Pose.GlideAmount);
					break;
				case EEvoPartAnimation::TailWag:
					Local = FQuat(FVector::UpVector, Wag * 0.9f) * Local;
					break;
				case EEvoPartAnimation::Blink:
					Extent.Z *= Blink;
					break;
				case EEvoPartAnimation::Breathe:
					Extent.Z *= Breath;
					break;
				case EEvoPartAnimation::Graze:
					Local = FQuat(FVector::RightVector, FMath::DegreesToRadians(Set.GrazeDipDegrees * EatDip)) * Local;
					Origin -= ParentRotation.GetUpVector() * (EatDip * (bRootParent ? S : ParentFrame.Extent.Z) * 0.85f);
					break;
				default:
					break;
				}

				Placed.Rotation = ParentRotation * Local;
				Placed.Origin = Origin;
				Placed.Extent = Extent;
				Frames[PartIndex].Add(Placed);

				if (!Runtime.bHasMesh)
				{
					continue;
				}
				const FVector MeshExtent = Part.MeshExtent.ComponentMax(FVector(KINDA_SMALL_NUMBER));
				PartBuffer.Instances.Emplace(FTransform(Placed.Rotation, Placed.Origin, Extent / MeshExtent).ToMatrixWithScale());
				if (Runtime.NumCustomFloats == 4)
				{
					const FLinearColor Color = Part.ColorMode == EEvoPartColor::Fixed ? Part.FixedColor : Base * Part.ColorMultiplier;
					PartBuffer.Data.Append({ Color.R, Color.G, Color.B, Pose.Fade });
				}
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Pictures of the interface

bool UEvoCreatureRendererComponent::MakeStill(int32 Archetype, const FEvoGenome& Genome, const FEvoBodyPlan& Body, float Regulation, float Step, FStill& Out) const
{
	Out.Meshes.Reset();
	Out.Shape.Reset();
	const FVisualRuntime* Visual = Visuals.IsValidIndex(Archetype) && Visuals[Archetype].Set.IsValid() ? &Visuals[Archetype] : nullptr;
	if (!Visual) { return false; }
	FPose Pose;
	// Eyes open, breath at rest, head a little raised: an animal that looks up.
	Pose.Time = 1.f;
	Pose.AlertAmount = 0.35f;
	Pose.WalkAmount = Step;
	Pose.WalkPhase = 0.12f;
	Pose.bDetail = true;
	Pose.bThermal = EvoRendererCVars::RegulationLook.GetValueOnGameThread() != 0;
	Pose.Regulation = Regulation;
	FDrawChunk Chunk;
	Chunk.Reset(NumBuffers);
	AppendCreature(*Visual, Genome, Body, Pose, Chunk);
	Out.Head = Chunk.Skeleton.Head.Origin;
	Out.HeadExtent = Chunk.Skeleton.Head.Extent;

	// Beads, haunches and limbs leave their pieces: they become the volumes of one skin. Membranes, hands, feet and head stay as they are.
	const FEvoSkeletonPose& Skeleton = Chunk.Skeleton;
	if (Visual->bSkeleton && Skeleton.SpineNum > 2)
	{
		FInstanceBuffer& Segments = Chunk.Buffers[Visual->FirstBuffer + static_cast<int32>(EEvoSkeletonPiece::Segment)];
		FInstanceBuffer& Limbs = Chunk.Buffers[Visual->FirstBuffer + static_cast<int32>(EEvoSkeletonPiece::Limb)];
		const int32 Floats = Segments.Data.Num() / FMath::Max(Segments.Instances.Num(), 1);
		float Lightest = UE_KINDA_SMALL_NUMBER;
		int32 Seen = 0;
		FInstanceBuffer Kept;
		for (int32 I = 0; I < Skeleton.Beads.Num(); ++I)
		{
			const FEvoSkeletonBead& Bead = Skeleton.Beads[I];
			const FVector3f Centre(Bead.Center), Extent(Bead.Extent);
			const FQuat4f Rotation(Bead.Rotation);
			if (Bead.Piece == EEvoSkeletonPiece::Limb)
			{
				// The piece made in Blender: round ends, thick at the upper joint, six tenths of that at the other.
				FEvoStillLimb& Limb = Out.Shape.Limbs.AddDefaulted_GetRef();
				const FVector3f Along = Rotation.GetAxisX();
				Limb.RadiusA = 0.97f * Extent.Z;
				Limb.RadiusB = 0.6f * Extent.Z;
				Limb.A = Centre - Along * FMath::Max(Extent.X - Limb.RadiusA, 0.f);
				Limb.B = Centre + Along * FMath::Max(Extent.X - Limb.RadiusB, 0.f);
				Limb.ShadeA = Limb.ShadeB = Bead.Shade;
			}
			if (Bead.Piece != EEvoSkeletonPiece::Segment) { continue; }
			const int32 Instance = Seen++;
			const float* Data = &Segments.Data[Instance * Floats];
			if (I >= Skeleton.SpineFirst && I < Skeleton.SpineFirst + Skeleton.SpineNum)
			{
				Out.Shape.Spine.Add({ Centre, Rotation.GetAxisY(), Rotation.GetAxisZ(), Extent.Y, Extent.Z, Bead.Shade });
				if (Bead.Shade > Lightest) { Lightest = Bead.Shade; Out.SkinColour = FLinearColor(Data[0], Data[1], Data[2]); }
			}
			else if (Bead.Tube > 0.f) { Out.Shape.Masses.Add({ Centre, Rotation, Extent, Bead.Shade }); }
			else
			{
				Kept.Instances.Add(Segments.Instances[Instance]);
				Kept.Data.Append(Data, Floats);
			}
		}
		for (FEvoSpineRing& Ring : Out.Shape.Spine) { Ring.Shade /= Lightest; }
		for (FEvoStillMass& Mass : Out.Shape.Masses) { Mass.Shade /= Lightest; }
		for (int32 I = 0; I < Out.Shape.Limbs.Num(); ++I)
		{
			FEvoStillLimb& Limb = Out.Shape.Limbs[I];
			Limb.ShadeA /= Lightest;
			Limb.ShadeB /= Lightest;
			// The first bone of a limb leaves the flank with the shade of the body.
			const bool bNext = I > 0 && FVector3f::Dist(Out.Shape.Limbs[I - 1].B, Limb.A) < 2.f * Limb.RadiusA;
			if (!bNext) { Limb.ShadeA = 1.f; }
		}
		// The collar at the top of a foot goes under the skin: the leg comes down into it, an ankle joins them. Not a palm, wider than long.
		const int32 Bones = Out.Shape.Limbs.Num();
		for (const FEvoSkeletonBead& Bead : Skeleton.Beads)
		{
			if (Bead.Piece != EEvoSkeletonPiece::Foot || Bead.Extent.X < Bead.Extent.Y) { continue; }
			FEvoStillLimb Ankle;
			Ankle.A = FVector3f(Bead.Center + Bead.Rotation.RotateVector(FVector(-0.36, 0., 0.6) * Bead.Extent));
			Ankle.B = FVector3f(Bead.Center + Bead.Rotation.RotateVector(FVector(-0.02, 0., -0.15) * Bead.Extent));
			Ankle.RadiusA = 0.72f * Bead.Extent.Y;
			Ankle.RadiusB = 0.58f * Bead.Extent.Y;
			for (int32 I = 0; I < Bones; ++I)
			{
				FEvoStillLimb& Shin = Out.Shape.Limbs[I];
				if (FVector3f::Dist(Shin.B, FVector3f(Bead.Center)) < 1.3f * Bead.Extent.X) { Shin.B = Ankle.A; Shin.RadiusB = 0.6f * Bead.Extent.Y; }
			}
			FEvoStillLimb& Added = Out.Shape.Limbs.Add_GetRef(Ankle);
			Added.ShadeA = Added.ShadeB = Bead.Shade / Lightest;
		}
		Out.SkinLike = Visual->SkeletonIsm[static_cast<int32>(EEvoSkeletonPiece::Segment)];
		Segments.Instances = MoveTemp(Kept.Instances);
		Segments.Data = MoveTemp(Kept.Data);
		Limbs.Instances.Reset();
		Limbs.Data.Reset();
	}

	auto Take = [&](int32 Buffer, UInstancedStaticMeshComponent* Like, bool bHead)
	{
		FInstanceBuffer& From = Chunk.Buffers[Buffer];
		if (!Like || From.Instances.IsEmpty()) { return; }
		FStill::FMesh& To = Out.Meshes.AddDefaulted_GetRef();
		To.Like = Like;
		To.Instances = MoveTemp(From.Instances);
		To.Data = MoveTemp(From.Data);
		To.bHead = bHead;
	};
	for (int32 Piece = 0; Piece < FVisualRuntime::NumPieces; ++Piece)
	{
		Take(Visual->FirstBuffer + Piece, Visual->SkeletonIsm[Piece].Get(), Piece == static_cast<int32>(EEvoSkeletonPiece::Head));
	}
	for (int32 Part = 0; Part < Visual->Parts.Num(); ++Part)
	{
		// Up to the bone it hangs from.
		int32 Root = Part;
		while (Visual->Parts[Root].Parent != INDEX_NONE) { Root = Visual->Parts[Root].Parent; }
		Take(Visual->FirstBuffer + FVisualRuntime::NumPieces + Part, Visual->Parts[Part].Ism.Get(), Visual->Parts[Root].Bone == 2);
	}
	return !Out.Meshes.IsEmpty();
}

void UEvoCreatureRendererComponent::GetVisibleGenes(int32 Archetype, TArray<int32>& Out) const
{
	Out.Reset();
	if (!Visuals.IsValidIndex(Archetype)) { return; }
	const FVisualRuntime& Visual = Visuals[Archetype];
	auto Add = [&Out](int32 Gene) { if (Gene != INDEX_NONE) { Out.AddUnique(Gene); } };
	for (const int32 Gene : { Visual.SizeGene, Visual.LegGene, Visual.SaturationGene, Visual.FurGene }) { Add(Gene); }
	for (const int32 Gene : Visual.TrunkDrivers) { Add(Gene); }
	for (const int32 Gene : Visual.HeadDrivers) { Add(Gene); }
	for (const FPartRuntime& Part : Visual.Parts)
	{
		Add(Part.VisibilityGene);
		Add(Part.OffsetGene);
		for (const int32 Gene : Part.DriverGenes) { Add(Gene); }
	}
}

// ------------------------------------------------------------------------------------------------
// Close-up actors

bool UEvoCreatureRendererComponent::TryCloseUp(FVisualRuntime& Visual, const FEvoCreature& Creature, const FPose& Pose, float DeltaTime)
{
	if (!Visual.CloseUpClass || Visual.CloseUpUsed >= Visual.Set->MaxCloseUpActors)
	{
		return false;
	}
	const AEvoPlanet* Planet = GetPlanet();
	const FTransform& PlanetTransform = Planet->GetActorTransform();
	const FVector WorldGround = PlanetTransform.TransformPosition(Pose.Ground);
	if (FVector::DistSquared(WorldGround, CameraLocation) > FMath::Square(Visual.Set->CloseUpDistance))
	{
		return false;
	}

	TObjectPtr<AEvoCreatureActor>* Found = ActiveActors.Find(Creature.Id);
	AEvoCreatureActor* Actor = Found ? Found->Get() : nullptr;
	if (!Actor)
	{
		while (FreeActors.Num() > 0 && !Actor)
		{
			Actor = FreeActors.Pop();
			if (Actor && !Actor->IsA(Visual.CloseUpClass))
			{
				Actor->Destroy();
				Actor = nullptr;
			}
		}
		if (!Actor)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Params.ObjectFlags |= RF_Transient;
			Actor = GetWorld()->SpawnActor<AEvoCreatureActor>(Visual.CloseUpClass, FTransform::Identity, Params);
		}
		if (!Actor)
		{
			return false;
		}
		ActiveActors.Add(Creature.Id, Actor);
		Actor->SetActorHiddenInGame(false);
		FEvoCreatureView View;
		if (const UEvoSimulationSubsystem* Simulation = Planet->GetSimulation())
		{
			Simulation->GetCreatureView(Creature.Id, View);
		}
		Actor->OnCreatureAssigned(View);
	}

	const FQuat Rotation = PlanetTransform.TransformRotation(FRotationMatrix::MakeFromXZ(Pose.Forward, Pose.Up).ToQuat());
	Actor->SetCreatureScale(ComputeCreatureScale(Visual, Creature.Genome, Pose));
	Actor->SetActorLocationAndRotation(WorldGround, Rotation);
	Actor->OnCreaturePose(Creature.Phenotype.Speed, Creature.TargetCell != INDEX_NONE, Creature.State == EEvoCreatureState::Eating, Pose.Growth, DeltaTime);
	ActorsTouched.Add(Creature.Id);
	++Visual.CloseUpUsed;
	return true;
}

void UEvoCreatureRendererComponent::ReleaseUnusedActors()
{
	for (auto It = ActiveActors.CreateIterator(); It; ++It)
	{
		if (!ActorsTouched.Contains(It->Key))
		{
			if (AEvoCreatureActor* Actor = It->Value.Get())
			{
				Actor->OnCreatureReleased();
				Actor->SetActorHiddenInGame(true);
				FreeActors.Add(Actor);
			}
			It.RemoveCurrent();
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Instances

void UEvoCreatureRendererComponent::WriteInstances(UInstancedStaticMeshComponent* Ism, int32 Buffer, int32 NumCustomFloats)
{
	UEvoInstancedMeshComponent* Mesh = Cast<UEvoInstancedMeshComponent>(Ism);
	if (!Mesh)
	{
		return;
	}
	int32 Count = 0;
	for (int32 Chunk = 0; Chunk < UsedChunks; ++Chunk) { Count += Chunks[Chunk].Buffers[Buffer].Instances.Num(); }
	Mesh->BeginWrite(Count, NumCustomFloats, Frame.bPieceMotion);
	for (int32 Chunk = 0; Chunk < UsedChunks; ++Chunk)
	{
		FInstanceBuffer& Source = Chunks[Chunk].Buffers[Buffer];
		Mesh->Write(Source.Instances, Source.Data, Source.Previous);
	}
	Mesh->EndWrite();
}

void UEvoCreatureRendererComponent::Flush()
{
	for (FVisualRuntime& Visual : Visuals)
	{
		for (int32 Piece = 0; Piece < FVisualRuntime::NumPieces; ++Piece)
		{
			WriteInstances(Visual.SkeletonIsm[Piece].Get(), Visual.FirstBuffer + Piece, 6);
		}
		for (int32 PartIndex = 0; PartIndex < Visual.Parts.Num(); ++PartIndex)
		{
			WriteInstances(Visual.Parts[PartIndex].Ism.Get(), Visual.FirstBuffer + FVisualRuntime::NumPieces + PartIndex, Visual.Parts[PartIndex].NumCustomFloats);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Behaviours (rendering only: nothing here is read by the simulation)

void UEvoCreatureRendererComponent::EmitCue(FVisualRuntime& Visual, EEvoBehaviourCue Cue, const FEmitter& Emitter, float Amount, const FLinearColor* Tint, int32 FollowId)
{
	const UEvoCreatureVisualSet* Set = Visual.Set.Get();
	if (!Set)
	{
		return;
	}
	const FVector Side = FVector::CrossProduct(Emitter.Up, Emitter.Forward);
	for (const int32 EffectIndex : Visual.CueEffects[static_cast<int32>(Cue)])
	{
		const FEvoBehaviourEffect& Def = Set->BehaviourEffects[EffectIndex];
		FEffectRuntime& Effect = Visual.Effects[EffectIndex];
		// Stochastic rounding: a continuous cue of 3 particles per second emits on average 3 per second.
		const float Expected = Def.Amount * Amount;
		int32 Count = FMath::FloorToInt(Expected);
		Count += EffectRng.FRand() < Expected - Count ? 1 : 0;
		for (int32 K = 0; K < Count && Effect.Particles.Num() < Set->MaxBehaviourParticles; ++K)
		{
			FCueParticle& P = Effect.Particles.AddDefaulted_GetRef();
			const float S = Emitter.Scale;
			const FVector Jitter = (Emitter.Forward * EffectRng.FRandRange(-1.f, 1.f) + Side * EffectRng.FRandRange(-1.f, 1.f)) * (Def.Spread * S)
				+ Emitter.Up * (EffectRng.FRand() * Def.Spread * S * 0.5f);
			P.Position = Emitter.Ground + (Emitter.Forward * Def.Offset.X + Side * Def.Offset.Y + Emitter.Up * Def.Offset.Z) * S + Jitter;
			P.Up = Emitter.Up;
			P.Life = Def.Lifetime * EffectRng.FRandRange(0.8f, 1.2f);
			P.Size = Def.Size * S;
			P.Color = (Tint ? *Tint : Def.Color) * EffectRng.FRandRange(0.85f, 1.15f);
			P.Phase = EffectRng.FRandRange(0.f, 2.f * PI);
			P.FollowId = Def.Motion == EEvoCueMotion::Orbit ? FollowId : INDEX_NONE;
			const FVector Tangent = (Emitter.Forward * EffectRng.FRandRange(-1.f, 1.f) + Side * EffectRng.FRandRange(-1.f, 1.f)).GetSafeNormal();
			const float Speed = Def.Speed * S;
			switch (Def.Motion)
			{
			case EEvoCueMotion::Rise: P.Velocity = Emitter.Up * Speed * EffectRng.FRandRange(0.7f, 1.3f) + Tangent * Speed * 0.15f; break;
			case EEvoCueMotion::Fall: P.Velocity = (Emitter.Up * EffectRng.FRandRange(0.8f, 1.2f) + Tangent * 0.7f) * Speed; break;
			case EEvoCueMotion::Burst: P.Velocity = (Tangent + Emitter.Up * EffectRng.FRandRange(0.2f, 1.f)).GetSafeNormal() * Speed * EffectRng.FRandRange(0.6f, 1.2f); break;
			default: break;
			}
		}
	}
}

void UEvoCreatureRendererComponent::EmitContinuousCues(FVisualRuntime& Visual, const FEvoCreature& C, const FEmitter& Emitter, float DeltaTime)
{
	using L = EEvoHabitatLayer;
	const float Dt = DeltaTime * EffectTimeScale;
	if (Dt <= 0.f)
	{
		return;
	}
	const bool bMoving = C.TargetCell != INDEX_NONE;
	const bool bGliding = C.State == EEvoCreatureState::Gliding;
	const bool bEating = C.State == EEvoCreatureState::Eating;
	const L Layer = static_cast<L>(C.Layer);
	if (bMoving && !bGliding && C.TargetCell != C.Cell && Layer == L::Ground) { EmitCue(Visual, EEvoBehaviourCue::Footsteps, Emitter, Dt, nullptr, C.Id); }
	if (bMoving && Layer == L::Water) { EmitCue(Visual, EEvoBehaviourCue::Wake, Emitter, Dt, nullptr, C.Id); }
	if (Layer == L::Seabed) { EmitCue(Visual, EEvoBehaviourCue::Bubbles, Emitter, Dt, nullptr, C.Id); }
	if ((Layer == L::Burrow || (bMoving && static_cast<L>(C.TargetLayer) == L::Burrow)) && (bMoving || bEating)) { EmitCue(Visual, EEvoBehaviourCue::Clods, Emitter, Dt, nullptr, C.Id); }
	if (bMoving && C.TargetCell == C.Cell) { EmitCue(Visual, EEvoBehaviourCue::Bark, Emitter, Dt, nullptr, C.Id); }
	if (Layer == L::Air) { EmitCue(Visual, EEvoBehaviourCue::Wingbeat, Emitter, Dt, nullptr, C.Id); }
	if (bEating && C.MealFood != -1)
	{
		// Bites in the colour of what is eaten: grass, fruit, seeds, algae... or prey.
		const UEvoSimulationSubsystem* Simulation = GetPlanet()->GetSimulation();
		const UEvoFoodResource* Food = C.MealFood >= 0 && Simulation ? Simulation->GetFood(C.MealFood) : nullptr;
		const FLinearColor Tint = Food ? Food->DisplayColor : Visual.Set->MeatColor;
		EmitCue(Visual, EEvoBehaviourCue::Bite, Emitter, Dt, &Tint, C.Id);
	}
	if (C.Ecology.Fever > 0.f) { EmitCue(Visual, EEvoBehaviourCue::Fever, Emitter, Dt, nullptr, C.Id); }
	if (C.Ecology.Parasite > 0.f && C.Ecology.ParasiteHost == C.SpeciesId) { EmitCue(Visual, EEvoBehaviourCue::Parasites, Emitter, Dt, nullptr, C.Id); }
	if (C.Ecology.SeedLife > 0.f) { EmitCue(Visual, EEvoBehaviourCue::Seeds, Emitter, Dt, nullptr, C.Id); }
}

void UEvoCreatureRendererComponent::EmitActionCues(const TArray<FEvoActionRecord>& Records)
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || Records.IsEmpty())
	{
		return;
	}
	for (const FEvoActionRecord& Record : Records)
	{
		// The animal as drawn this frame, or (dead, far, just born) where the record says it was.
		FEmitter Emitter;
		if (const FEmitter* Found = Emitters.Find(Record.CreatureId))
		{
			Emitter = *Found;
		}
		else
		{
			if (!Planet->GetGrid()->IsValidCell(Record.Cell))
			{
				continue;
			}
			Emitter.Ground = CellPosition(Record.Cell, Record.Layer, Record.CreatureId);
			if (FVector::DistSquared(Emitter.Ground, CameraLocal) > FMath::Square(3500.f))
			{
				continue;
			}
			Emitter.Up = Emitter.Ground.GetSafeNormal();
			FVector T2;
			EvoCreaturePrivate::MakeTangentBasis(Emitter.Up, Emitter.Forward, T2);
			Emitter.Scale = 0.068f * CachedSpacing;
			const FEvoCreature* C = Simulation->FindCreature(Record.CreatureId);
			Emitter.Archetype = C ? C->Archetype : 0;
		}
		FVisualRuntime* Visual = GetVisual(Emitter.Archetype);
		if (!Visual)
		{
			continue;
		}
		EEvoBehaviourCue Cue = EEvoBehaviourCue::Birth;
		switch (Record.Action)
		{
		case EEvoCreatureAction::Birth: Cue = EEvoBehaviourCue::Birth; break;
		case EEvoCreatureAction::Hunt: Cue = EEvoBehaviourCue::Hunt; break;
		case EEvoCreatureAction::PackHunt: Cue = EEvoBehaviourCue::PackHunt; break;
		case EEvoCreatureAction::Capture: Cue = EEvoBehaviourCue::Capture; break;
		case EEvoCreatureAction::Share: Cue = EEvoBehaviourCue::Share; break;
		case EEvoCreatureAction::Watch:
			Cue = EEvoBehaviourCue::Watch;
			if (FRenderState* State = States.Find(Record.CreatureId)) { State->AlertTime = GetWorld()->GetTimeSeconds(); }
			break;
		case EEvoCreatureAction::Flee: Cue = EEvoBehaviourCue::Flee; break;
		case EEvoCreatureAction::Defend: Cue = EEvoBehaviourCue::Defend; break;
		case EEvoCreatureAction::Sick: Cue = EEvoBehaviourCue::Fever; break;
		case EEvoCreatureAction::Seeds: Cue = EEvoBehaviourCue::Seeds; break;
		// Free limbs (phase 7D-2): gestures of the skeleton, no particle.
		case EEvoCreatureAction::Wrestle:
			if (FRenderState* State = States.Find(Record.CreatureId)) { State->WrestleTime = GetWorld()->GetTimeSeconds(); }
			continue;
		case EEvoCreatureAction::Grasp: case EEvoCreatureAction::Drop: case EEvoCreatureAction::TakeYoung:
			continue;
		}
		// Events emit their particles at once; sickness and seeds use a short burst of their continuous effect.
		const bool bContinuous = Cue == EEvoBehaviourCue::Fever || Cue == EEvoBehaviourCue::Seeds;
		EmitCue(*Visual, Cue, Emitter, bContinuous ? 1.5f : 1.f, nullptr, Record.CreatureId);
	}
}

void UEvoCreatureRendererComponent::UpdateBehaviourEffects(float DeltaTime)
{
	BehaviourParticles = 0;
	const float Gravity = 4.f;
	for (FVisualRuntime& Visual : Visuals)
	{
		const UEvoCreatureVisualSet* Set = Visual.Set.Get();
		if (!Set)
		{
			continue;
		}
		for (int32 EffectIndex = 0; EffectIndex < Visual.Effects.Num() && EffectIndex < Set->BehaviourEffects.Num(); ++EffectIndex)
		{
			FEffectRuntime& Effect = Visual.Effects[EffectIndex];
			UInstancedStaticMeshComponent* Ism = Effect.Ism.Get();
			if (!Ism)
			{
				continue;
			}
			const FEvoBehaviourEffect& Def = Set->BehaviourEffects[EffectIndex];
			Effect.Transforms.Reset();
			Effect.Colors.Reset();
			for (int32 Index = Effect.Particles.Num() - 1; Index >= 0; --Index)
			{
				FCueParticle& P = Effect.Particles[Index];
				P.Age += DeltaTime;
				if (P.Age >= P.Life)
				{
					Effect.Particles.RemoveAtSwap(Index);
					continue;
				}
				const float Speed = Def.Speed * P.Size / FMath::Max(Def.Size, 0.01f);
				switch (Def.Motion)
				{
				case EEvoCueMotion::Rise:
				case EEvoCueMotion::Burst:
					P.Velocity *= FMath::Exp(-(Def.Motion == EEvoCueMotion::Burst ? 2.5f : 0.4f) * DeltaTime);
					P.Position += P.Velocity * DeltaTime;
					break;
				case EEvoCueMotion::Fall:
					P.Velocity -= P.Up * (Gravity * Speed * DeltaTime);
					P.Position += P.Velocity * DeltaTime;
					break;
				case EEvoCueMotion::Orbit:
				{
					const FEmitter* Owner = Emitters.Find(P.FollowId);
					if (!Owner)
					{
						Effect.Particles.RemoveAtSwap(Index);
						continue;
					}
					const FVector Side = FVector::CrossProduct(Owner->Up, Owner->Forward);
					const float Angle = P.Phase + P.Age * Def.Speed * 2.f * PI;
					P.Up = Owner->Up;
					P.Position = Owner->Ground + Owner->Up * (Def.Offset.Z * Owner->Scale) + Owner->Forward * (Def.Offset.X * Owner->Scale)
						+ (Owner->Forward * FMath::Cos(Angle) + Side * FMath::Sin(Angle)) * (Def.Spread * Owner->Scale);
					break;
				}
				default:
					break;
				}
			}
			for (const FCueParticle& P : Effect.Particles)
			{
				const float T = P.Age / P.Life;
				float Life = 1.f - T;
				switch (Def.Motion)
				{
				case EEvoCueMotion::Burst:
				case EEvoCueMotion::Fall: Life = 1.f - T * T; break;
				case EEvoCueMotion::Orbit: Life = FMath::Sin(FMath::Min(T, 0.999f) * PI); break;
				default: break;
				}
				Effect.Transforms.Add(FTransform(FRotationMatrix::MakeFromZ(P.Up).ToQuat(), P.Position, FVector(P.Size * Life / FMath::Max(Def.MeshSize, 1.f))));
				Effect.Colors.Append({ P.Color.R, P.Color.G, P.Color.B, 1.f });
			}
			BehaviourParticles += Effect.Particles.Num();
			const bool bEmpty = Effect.Particles.IsEmpty();
			if (bEmpty && Effect.bWasEmpty)
			{
				continue;
			}
			Effect.bWasEmpty = bEmpty;
			const int32 Pool = Ism->GetInstanceCount();
			while (Effect.Transforms.Num() < Pool)
			{
				Effect.Transforms.Add(EvoCreaturePrivate::HiddenTransform);
			}
			Effect.Colors.SetNumZeroed(Pool * 4);
			if (Pool > 0 && Effect.Transforms.Num() == Pool)
			{
				Ism->BatchUpdateInstancesTransforms(0, Effect.Transforms, false, true, true);
				Ism->SetCustomData(0, Pool - 1, Effect.Colors, true);
			}
		}
	}
}

void UEvoCreatureRendererComponent::UpdatePerceptionRing()
{
	AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const AEvoOrbitCameraPawn* Pawn = Controller ? Cast<AEvoOrbitCameraPawn>(Controller->GetPawn()) : nullptr;
	int32 Subject = INDEX_NONE;
	float Wide = 0.f;
	const int32 Followed = Pawn && !bBare && !Pawn->GetCloseUp(Subject, Wide) ? Pawn->GetFollowedCreature() : INDEX_NONE;
	const FEvoCreature* C = Simulation && Followed != INDEX_NONE ? Simulation->FindCreature(Followed) : nullptr;
	const FEmitter* Emitter = C ? Emitters.Find(Followed) : nullptr;
	const FVisualRuntime* Visual = C ? GetVisual(C->Archetype) : nullptr;
	const UEvoCreatureVisualSet* Set = Visual ? Visual->Set.Get() : nullptr;
	// At night an animal without night vision sees one ring of cells less (as in the simulation's choice of destination).
	if (!Emitter || !Set || !Set->PerceptionRingMesh || !Simulation->IsCellNight(C->Cell))
	{
		if (PerceptionRing) { PerceptionRing->SetVisibility(false); }
		return;
	}
	if (!PerceptionRing)
	{
		PerceptionRing = NewObject<UStaticMeshComponent>(Planet, NAME_None, RF_Transient);
		PerceptionRing->SetupAttachment(Planet->GetRootComponent());
		PerceptionRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PerceptionRing->SetCastShadow(false);
		PerceptionRing->RegisterComponent();
	}
	if (PerceptionRing->GetStaticMesh() != Set->PerceptionRingMesh)
	{
		PerceptionRing->SetStaticMesh(Set->PerceptionRingMesh);
		PerceptionMaterial = Set->PerceptionRingMaterial ? UMaterialInstanceDynamic::Create(Set->PerceptionRingMaterial, this) : nullptr;
		if (PerceptionMaterial) { PerceptionRing->SetMaterial(0, PerceptionMaterial); }
	}
	const int32 Rings = FMath::Max(1, C->Phenotype.VisionRings - (UEvoSimulationSubsystem::HasAbility(*C, EEvoAdaptation::NightVision) ? 0 : 1));
	const float Radius = Rings * CachedSpacing * 0.92f;
	const float Scale = Radius / FMath::Max(Set->PerceptionRingMeshRadius, 1.f);
	const float Pulse = 0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.5f);
	if (PerceptionMaterial)
	{
		PerceptionMaterial->SetVectorParameterValue(TEXT("Color"), Set->PerceptionRingColor);
		PerceptionMaterial->SetScalarParameterValue(TEXT("Opacity"), Pulse);
	}
	PerceptionRing->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromZ(Emitter->Up).ToQuat(), Emitter->Ground + Emitter->Up * (0.03f * CachedSpacing), FVector(Scale, Scale, 1.f)));
	PerceptionRing->SetVisibility(true);
}

void UEvoCreatureRendererComponent::UpdateRoutes()
{
	const int32 MarkersBefore = RouteMarkers;
	RouteMarkers = 0;
	AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!RouteMeshes || !Simulation)
	{
		return;
	}
	const FEvoHexGrid& Grid = *Planet->GetGrid();
	const float Now = Simulation->GetSimTime();
	const float Time = GetWorld()->GetTimeSeconds();
	const int32 Pool = RouteMeshes->GetInstanceCount();
	TArray<FTransform> Transforms;
	TArray<float> Colors;
	auto Ground = [&](int32 Cell)
	{
		const FVector Dir(Grid.GetCellCenter(Cell));
		return Dir * (Planet->GetGroundOrWaterRadius(Dir, Cell) + 0.02f * CachedSpacing);
	};
	// The last migration of each species, along the path its group really took: a pulse runs from departure to arrival.
	for (const FEvoSpecies& S : Simulation->GetAllSpecies())
	{
		const FVisualRuntime* Visual = GetVisual(S.Archetype);
		const UEvoCreatureVisualSet* Set = Visual ? Visual->Set.Get() : nullptr;
		if (bBare || S.bExtinct || !Set || S.Ecology.Routes.IsEmpty())
		{
			continue;
		}
		const FEvoRoute& Route = S.Ecology.Routes.Last();
		const float Age = Now - Route.Time;
		if (Age < 0.f || Age > Set->RouteSeconds || Route.Cells.Num() < 2)
		{
			continue;
		}
		FLinearColor Lineage = FLinearColor(S.MeanHue * 360.f, 0.6f, 0.9f).HSVToLinearRGB();
		UEvoOptions::MapHue(S.MeanHue, Lineage);
		const FLinearColor Color = FMath::Lerp(Set->RouteColor, Lineage, 0.35f);
		const float Fade = 1.f - Age / Set->RouteSeconds;
		for (int32 I = 0; I + 1 < Route.Cells.Num(); ++I)
		{
			if (!Grid.IsValidCell(Route.Cells[I]) || !Grid.IsValidCell(Route.Cells[I + 1]))
			{
				continue;
			}
			const FVector A = Ground(Route.Cells[I]);
			const FVector B = Ground(Route.Cells[I + 1]);
			for (int32 K = 0; K < 3 && Transforms.Num() < Pool; ++K)
			{
				const float Step = I * 3 + K;
				const FVector P = FMath::Lerp(A, B, K / 3.f);
				const float Pulse = 0.55f + 0.45f * FMath::Sin(Time * 3.f - Step * 0.7f);
				const float Size = Set->RouteMarkerSize * CachedSpacing * Pulse * Fade / 100.f;
				Transforms.Add(FTransform(FRotationMatrix::MakeFromZ(P.GetSafeNormal()).ToQuat(), P, FVector(Size)));
				Colors.Append({ Color.R, Color.G, Color.B, 1.f });
			}
		}
	}
	RouteMarkers = Transforms.Num();
	if (RouteMarkers == 0 && MarkersBefore == 0) { return; }
	while (Transforms.Num() < Pool)
	{
		Transforms.Add(EvoCreaturePrivate::HiddenTransform);
	}
	Colors.SetNumZeroed(Pool * 4);
	if (Pool > 0)
	{
		RouteMeshes->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
		RouteMeshes->SetCustomData(0, Pool - 1, Colors, true);
	}
}
