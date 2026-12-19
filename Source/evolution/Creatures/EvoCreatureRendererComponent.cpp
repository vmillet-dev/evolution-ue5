// Evolution — instanced creature rendering driven by visual sets.

#include "Creatures/EvoCreatureRendererComponent.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Creatures/EvoCreatureActor.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

namespace EvoCreaturePrivate
{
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
		Visual.FurGene = GenomeConfig->FindGene(Set->FurGene);
		Visual.LegsModule = GenomeConfig->GetLegsModuleIndex();
		Visual.CloseUpClass = Set->CloseUpActorClass.LoadSynchronous();

		const int32 NumParts = Set->Parts.Num();
		Visual.Parts.SetNum(NumParts);
		for (int32 PartIndex = 0; PartIndex < NumParts; ++PartIndex)
		{
			const FEvoCreaturePart& Part = Set->Parts[PartIndex];
			FPartRuntime& Runtime = Visual.Parts[PartIndex];
			Runtime.Parent = Set->FindPart(Part.Parent);
			if (Runtime.Parent == PartIndex)
			{
				Runtime.Parent = INDEX_NONE;
			}
			Runtime.VisibilityGene = GenomeConfig->FindGene(Part.VisibilityGene);
			Runtime.Module = GenomeConfig->FindModule(Part.Module);
			for (const FEvoGeneScaleDriver& Driver : Part.GeneScale)
			{
				Runtime.DriverGenes.Add(GenomeConfig->FindGene(Driver.Gene));
			}
			Runtime.NumCustomFloats = Part.ColorMode == EEvoPartColor::Material ? 0 : 4;

			if (!Part.Mesh)
			{
				continue;
			}
			UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(Planet, NAME_None, RF_Transient);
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
			PartMeshes.Add(Ism);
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
	const float Radius = Planet->AltitudeToRadius(FMath::Max(Planet->GetAltitudes()[Cell], 0.f));

	FVector T1, T2;
	EvoCreaturePrivate::MakeTangentBasis(Dir, T1, T2);
	const float Angle = EvoCreaturePrivate::Hash01(uint32(CreatureId) * 2654435761u) * 2.f * PI;
	const float Distance = CellScatter * CachedSpacing * (0.25f + 0.75f * EvoCreaturePrivate::Hash01(uint32(CreatureId) * 40503u + 17u));
	const FVector Offset = (T1 * FMath::Cos(Angle) + T2 * FMath::Sin(Angle)) * Distance;
	const FVector Ground = (Dir * Radius + Offset).GetSafeNormal() * Radius;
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
	case EEvoHabitatLayer::Seabed: return Ground.GetSafeNormal() * Planet->AltitudeToRadius(Planet->GetAltitudes()[Cell]);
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
	OutLocation = Planet->GetActorTransform().TransformPosition(Ground);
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
		for (FPartRuntime& Part : Visual.Parts)
		{
			Part.Transforms.Reset();
			Part.CustomData.Reset();
		}
	}
	ActorsTouched.Reset();

	CachedSpacing = Planet->GetCellSpacing();
	++FrameCounter;
	if (const APlayerController* Controller = GetWorld()->GetFirstPlayerController(); Controller && Controller->PlayerCameraManager)
	{
		CameraLocation = Controller->PlayerCameraManager->GetCameraLocation();
	}

	const float Alpha = Simulation->GetInterpolationAlpha();
	const float StepDt = Simulation->GetStepDuration();
	const float AnimScale = FMath::Min(Simulation->GetTimeScale(), 4.f);
	const float RealTime = GetWorld()->GetTimeSeconds();
	const float TurnAlpha = 1.f - FMath::Exp(-TurnSpeed * DeltaTime * FMath::Max(AnimScale, 0.25f));

	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		FVisualRuntime* Visual = C.bAlive ? GetVisual(C.Archetype) : nullptr;
		if (!Visual)
		{
			continue;
		}

		const bool bWalking = C.TargetCell != INDEX_NONE;
		const float Progress = bWalking ? FMath::Min(1.f, C.MoveProgress + Simulation->GetCreatureMoveRate(C) * StepDt * Alpha) : 0.f;

		FPose Pose;
		FVector TargetForward;
		const bool bGliding = C.State == EEvoCreatureState::Gliding;
		ComputeGroundAndForward(C.Cell, C.Layer, C.TargetCell, C.TargetLayer, bGliding,
			C.FacingCell, Progress, C.Id, Pose.Ground, TargetForward, Pose.Up);

		FRenderState& State = States.FindOrAdd(C.Id);
		if (State.Frame == 0)
		{
			State.Forward = TargetForward;
		}
		FVector Smoothed = State.Forward - Pose.Up * (State.Forward | Pose.Up);
		Smoothed = FMath::Lerp(Smoothed.GetSafeNormal(), TargetForward, TurnAlpha).GetSafeNormal();
		State.Forward = Smoothed.IsNearlyZero() ? TargetForward : Smoothed;
		if (bWalking)
		{
			State.WalkPhase += 2.f * PI * Visual->Set->StridesPerCell * C.Phenotype.Speed * AnimScale * DeltaTime;
		}
		State.Frame = FrameCounter;

		Pose.Forward = State.Forward;
		Pose.WalkPhase = State.WalkPhase;
		Pose.WalkAmount = bWalking && !bGliding ? 1.f : 0.f;
		Pose.GlideAmount = bGliding ? FMath::SmoothStep(0.f, 0.22f, FMath::Min(Progress, 1.f - Progress)) : 0.f;
		if (C.Layer == static_cast<uint8>(EEvoHabitatLayer::Air))
		{
			Pose.WalkAmount = 0.f;
			Pose.GlideAmount = 0.83f + 0.17f * FMath::Sin(C.Age * 14.f);
		}
		Pose.EatAmount = C.State == EEvoCreatureState::Eating ? 1.f : 0.f;
		Pose.Time = RealTime;
		Pose.Growth = FMath::Lerp(Visual->Set->NewbornScale, 1.f, FMath::Clamp(C.Age / FMath::Max(C.Phenotype.MaturityAge, 0.1f), 0.f, 1.f));
		Pose.Id = C.Id;

		if (!TryCloseUp(*Visual, C, Pose, DeltaTime))
		{
			AppendCreature(*Visual, C.Genome, Pose);
		}
	}
	ReleaseUnusedActors();

	// Forget creatures that disappeared.
	if (FrameCounter % 30 == 0)
	{
		for (auto It = States.CreateIterator(); It; ++It)
		{
			if (It->Value.Frame != FrameCounter)
			{
				It.RemoveCurrent();
			}
		}
	}

	// Death: discreet shrink-and-sink fade.
	TArray<FEvoDeathRecord> NewDeaths;
	Simulation->ConsumeDeathRecords(NewDeaths);
	for (const FEvoDeathRecord& Record : NewDeaths)
	{
		FGhost& Ghost = Ghosts.AddDefaulted_GetRef();
		Ghost.Record = Record;
		if (const FRenderState* State = States.Find(Record.CreatureId))
		{
			Ghost.Forward = State->Forward;
		}
	}
	for (int32 Index = Ghosts.Num() - 1; Index >= 0; --Index)
	{
		FGhost& Ghost = Ghosts[Index];
		Ghost.Age += DeltaTime;
		const float T = Ghost.Age / FMath::Max(DeathFadeDuration, 0.05f);
		FVisualRuntime* Visual = GetVisual(Ghost.Record.Archetype);
		if (T >= 1.f || !Visual || !Planet->GetGrid()->IsValidCell(Ghost.Record.Cell))
		{
			Ghosts.RemoveAtSwap(Index);
			continue;
		}
		FPose Pose;
		FVector Forward;
		ComputeGroundAndForward(Ghost.Record.Cell, Ghost.Record.Layer, Ghost.Record.TargetCell, Ghost.Record.TargetLayer, Ghost.Record.bGliding,
			Ghost.Record.FacingCell, Ghost.Record.MoveProgress, Ghost.Record.CreatureId, Pose.Ground, Forward, Pose.Up);
		Pose.GlideAmount = Ghost.Record.bGliding ? 1.f - T : 0.f;
		Pose.Forward = Ghost.Forward.IsNearlyZero() ? Forward : (Ghost.Forward - Pose.Up * (Ghost.Forward | Pose.Up)).GetSafeNormal();
		Pose.Time = RealTime;
		Pose.Growth = FMath::Lerp(Visual->Set->NewbornScale, 1.f, Ghost.Record.GrowthRatio);
		Pose.Fade = 1.f - T;
		Pose.Id = Ghost.Record.CreatureId;
		AppendCreature(*Visual, Ghost.Record.Genome, Pose);
	}

	Flush();
}

float UEvoCreatureRendererComponent::ComputeCreatureScale(const FVisualRuntime& Visual, const FEvoGenome& Genome, const FPose& Pose) const
{
	const UEvoCreatureVisualSet& Set = *Visual.Set;
	const float FadeScale = 0.35f + 0.65f * Pose.Fade;
	return Set.BodyRadius * CachedSpacing * FMath::Lerp(Set.SizeScaleRange.X, Set.SizeScaleRange.Y, Genome.Get(Visual.SizeGene)) * Pose.Growth * FadeScale;
}

void UEvoCreatureRendererComponent::AppendCreature(FVisualRuntime& Visual, const FEvoGenome& Genome, const FPose& Pose)
{
	using namespace EvoCreaturePrivate;
	const UEvoCreatureVisualSet& Set = *Visual.Set;
	const float IdHash = Hash01(uint32(Pose.Id) * 9781u + 3u);

	const float S = ComputeCreatureScale(Visual, Genome, Pose);
	const float LegLength = S * FMath::Lerp(Set.LegLengthRange.X, Set.LegLengthRange.Y, Genome.Get(Visual.LegGene));
	const float Bob = Pose.WalkAmount * FMath::Abs(FMath::Sin(Pose.WalkPhase)) * 0.09f * S;
	const float Sink = (1.f - Pose.Fade) * (LegLength + S) * 0.9f;
	const float EatDip = Pose.EatAmount * (0.55f + 0.45f * FMath::Sin(Pose.Time * 6.5f + IdHash * 20.f));
	const float Breath = 1.f + 0.035f * FMath::Sin(Pose.Time * (2.f + Genome.Get(Visual.SaturationGene) * 1.6f) + IdHash * 10.f);
	const float BlinkPhase = FMath::Frac(Pose.Time * 0.23f + IdHash);
	const float Blink = BlinkPhase > 0.965f ? 0.12f : 1.f;
	const float Wag = FMath::Sin(Pose.Time * 9.f + IdHash * 6.f) * (0.15f + 0.35f * Pose.WalkAmount);

	// Lineage hue, saturation from metabolism, slightly darker when big, paler fur in the cold.
	const float SizeGene = Genome.Get(Visual.SizeGene);
	const FLinearColor Hsv(Genome.Hue * 360.f, FMath::Lerp(Set.SaturationRange.X, Set.SaturationRange.Y, Genome.Get(Visual.SaturationGene)), FMath::Lerp(Set.ValueRange.X, Set.ValueRange.Y, 1.f - SizeGene * 0.35f));
	FLinearColor Base = Hsv.HSVToLinearRGB();
	if (Visual.FurGene != INDEX_NONE)
	{
		Base = FMath::Lerp(Base, Set.FurColor, Genome.Get(Visual.FurGene) * Set.FurBlend);
	}

	// Root frame: on the hips (ground + leg length), facing forward.
	FPartFrame Root;
	Root.Rotation = FRotationMatrix::MakeFromXZ(Pose.Forward, Pose.Up).ToQuat();
	Root.Origin = Pose.Ground - Pose.Up * Sink + Pose.Up * (LegLength + Bob);
	Root.Extent = FVector(S);

	// Frames of the instances placed so far, per part (children attach to every instance of their parent).
	TArray<TArray<FPartFrame, TInlineAllocator<6>>, TInlineAllocator<16>> Frames;
	Frames.SetNum(Set.Parts.Num());

	for (const int32 PartIndex : Visual.Order)
	{
		const FEvoCreaturePart& Part = Set.Parts[PartIndex];
		FPartRuntime& Runtime = Visual.Parts[PartIndex];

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

		static const TArray<FPartFrame, TInlineAllocator<6>> RootOnly = { FPartFrame() };
		const bool bRootParent = Runtime.Parent == INDEX_NONE;
		const int32 NumParents = bRootParent ? 1 : Frames[Runtime.Parent].Num();

		for (int32 ParentInstance = 0; ParentInstance < NumParents; ++ParentInstance)
		{
			const FPartFrame& ParentFrame = bRootParent ? Root : Frames[Runtime.Parent][ParentInstance];

			// Instances of this part under this parent instance: (offset, side, leg phase).
			struct FPlacement { FVector Offset; float Side; float Phase; };
			TArray<FPlacement, TInlineAllocator<6>> Placements;
			switch (Part.Layout)
			{
			case EEvoPartLayout::Single:
				Placements.Add({ Part.Offset * FVector(1.f, ParentFrame.Side, 1.f), ParentFrame.Side, 0.f });
				break;
			case EEvoPartLayout::MirroredPair:
				Placements.Add({ FVector(Part.Offset.X, FMath::Abs(Part.Offset.Y), Part.Offset.Z), 1.f, 0.f });
				Placements.Add({ FVector(Part.Offset.X, -FMath::Abs(Part.Offset.Y), Part.Offset.Z), -1.f, PI });
				break;
			case EEvoPartLayout::LegPairs:
			{
				const int32 Pairs = FMath::Clamp(Visual.LegsModule != INDEX_NONE ? Genome.GetModule(Visual.LegsModule) : 2, 1, 3);
				for (int32 Pair = 0; Pair < Pairs; ++Pair)
				{
					const float X = Pairs == 1 ? 0.f : FMath::Lerp(0.55f, -0.55f, float(Pair) / (Pairs - 1));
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
				FPartFrame Frame;
				Frame.Side = Placement.Side;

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

				Frame.Rotation = ParentRotation * Local;
				Frame.Origin = Origin;
				Frame.Extent = Extent;
				Frames[PartIndex].Add(Frame);

				if (!Runtime.Ism.IsValid())
				{
					continue;
				}
				const FVector MeshExtent = Part.MeshExtent.ComponentMax(FVector(KINDA_SMALL_NUMBER));
				Runtime.Transforms.Add(FTransform(Frame.Rotation, Frame.Origin, Extent / MeshExtent));
				if (Runtime.NumCustomFloats == 4)
				{
					const FLinearColor Color = Part.ColorMode == EEvoPartColor::Fixed ? Part.FixedColor : Base * Part.ColorMultiplier;
					Runtime.CustomData.Add(Color.R);
					Runtime.CustomData.Add(Color.G);
					Runtime.CustomData.Add(Color.B);
					Runtime.CustomData.Add(Pose.Fade);
				}
			}
		}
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

void UEvoCreatureRendererComponent::SyncInstances(UInstancedStaticMeshComponent* Ism, const TArray<FTransform>& Transforms, const TArray<float>* CustomData, int32 NumCustomFloats)
{
	if (!Ism)
	{
		return;
	}
	if (Ism->NumCustomDataFloats != NumCustomFloats)
	{
		Ism->SetNumCustomDataFloats(NumCustomFloats);
	}

	const int32 Desired = Transforms.Num();
	int32 Current = Ism->GetInstanceCount();

	// Instances only grow (unused ones are collapsed); shrink when massively oversized.
	if (Current > Desired * 2 + 256)
	{
		Ism->ClearInstances();
		Current = 0;
	}
	if (Current < Desired)
	{
		TArray<FTransform> Extra;
		Extra.Init(EvoCreaturePrivate::HiddenTransform, Desired - Current + 32);
		Ism->AddInstances(Extra, false, false, false);
		Current = Ism->GetInstanceCount();
	}
	if (Current == 0)
	{
		return;
	}

	TArray<FTransform> Full;
	Full.Reserve(Current);
	Full.Append(Transforms);
	while (Full.Num() < Current)
	{
		Full.Add(EvoCreaturePrivate::HiddenTransform);
	}
	Ism->BatchUpdateInstancesTransforms(0, Full, false, false, true);

	if (CustomData && NumCustomFloats > 0)
	{
		TArray<float> Data;
		Data.Reserve(Current * NumCustomFloats);
		Data.Append(*CustomData);
		Data.SetNumZeroed(Current * NumCustomFloats);
		Ism->SetCustomData(0, Current - 1, Data, true);
	}
}

void UEvoCreatureRendererComponent::Flush()
{
	for (FVisualRuntime& Visual : Visuals)
	{
		for (FPartRuntime& Part : Visual.Parts)
		{
			if (UInstancedStaticMeshComponent* Ism = Part.Ism.Get())
			{
				SyncInstances(Ism, Part.Transforms, &Part.CustomData, Part.NumCustomFloats);
			}
		}
	}
}
