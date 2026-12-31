// Evolution — instanced creature rendering driven by visual sets.

#include "Creatures/EvoCreatureRendererComponent.h"
#include "Async/ParallelFor.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Genetics/EvoGenomeConfig.h"
#include "HAL/IConsoleManager.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSpeciesArchetype.h"

namespace EvoCreatureRendererPrivate
{
	/** Feet kept planted between frames near the camera. 0: feet follow the step cycle only (cost comparison). */
	static TAutoConsoleVariable<int32> FootAnchors(TEXT("evo.FootAnchors"), 1, TEXT("1: planted feet stay where they touched the ground; 0: they follow the step cycle only"));
	/** Signature of the regulation of heat on the bodies. 0: every body drawn as before it (cost comparison). */
	static TAutoConsoleVariable<int32> RegulationLook(TEXT("evo.RegulationLook"), 1, TEXT("1: coat, bare skin, raised coat and flushed extremities from the thermal response; 0: off"));
	/** Springs of the bodies (EvoMotion). 0: every thing an animal does starts and stops at once (comparison). */
	static TAutoConsoleVariable<int32> EasedPoses(TEXT("evo.EasedPoses"), 1, TEXT("1: animals ease from one thing to the next, head first and tail last in a turn; 0: at once"));
	/** Motion of the pieces for the temporal anti-aliasing. 0: the engine takes them for still (comparison of the image and of the cost). */
	static TAutoConsoleVariable<int32> PieceMotion(TEXT("evo.PieceMotion"), 1, TEXT("1: each piece of the animals says where it was last frame, for the anti-aliasing (seen with: show VisualizeMotionBlur); 0: off"));

	/** The animals of the 3D overhaul (Docs/Art/UNIVERS.md, section 4): one continuous skin each, instead of beads and parts. */
	static TAutoConsoleVariable<int32> WholeSkin(TEXT("evo.WholeSkin"), 0, TEXT("1: trial of the animals to come, one continuous skin each, made of placeholder pieces; 0: the animals of the game"));

	/** Shares of the animals handed to the worker threads, more than there are threads so that none waits for the last one. */
	constexpr int32 MaxChunks = 24;
	constexpr int32 AnimalsPerChunk = 32;
	/** Frames between two sweeps of the animals that are gone. */
	constexpr uint32 SweepInterval = 30;

	/** Calls Do(Chunk, Index) for each index, a chunk of consecutive ones per thread. */
	template <typename TDo>
	void ForEachInChunks(int32 Count, int32 NumChunks, TDo&& Do)
	{
		ParallelFor(NumChunks, [Count, NumChunks, &Do](int32 Chunk)
		{
			const int32 End = Count * (Chunk + 1) / NumChunks;
			for (int32 Index = Count * Chunk / NumChunks; Index < End; ++Index)
			{
				Do(Chunk, Index);
			}
		});
	}
	int32 CountChunks(int32 Count) { return FMath::Clamp(Count / AnimalsPerChunk, 1, MaxChunks); }

	float GetMilliseconds(double Since) { return static_cast<float>((FPlatformTime::Seconds() - Since) * 1000.0); }
}

UEvoCreatureRendererComponent::UEvoCreatureRendererComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

AEvoPlanet* UEvoCreatureRendererComponent::GetPlanet() const
{
	return GetOwner<AEvoPlanet>();
}

const UEvoSimulation* UEvoCreatureRendererComponent::GetWorldSimulation() const
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	return Simulation && Simulation->HasWorld() ? Simulation : nullptr;
}

FEvoCreaturePlacement UEvoCreatureRendererComponent::MakePlacement(const AEvoPlanet& Planet) const
{
	return { &Planet, Planet.GetCellSpacing(), CellScatter, CanopyHeight, TrunkRadiusRatio };
}

// ------------------------------------------------------------------------------------------------ Meshes

void UEvoCreatureRendererComponent::ClearMeshes()
{
	for (UInstancedStaticMeshComponent* Mesh : BodyMeshes)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	BodyMeshes.Reset();
	Looks.Reset();
	Chunks.Forget();
	Effects.Clear();
}

void UEvoCreatureRendererComponent::OnUnregister()
{
	Skins.Clear();
	ClearMeshes();
	Signs.Clear();
	Super::OnUnregister();
}

void UEvoCreatureRendererComponent::BuildLooks(AEvoPlanet& Planet, const UEvoSimulation& Simulation)
{
	const UEvoGenomeConfig* GenomeConfig = Simulation.GetGenomeConfig();
	if (!GenomeConfig)
	{
		return;
	}
	ClearMeshes();
	Looks.SetNum(Simulation.GetNumArchetypes());
	NumBuffers = 0;
	for (int32 Archetype = 0; Archetype < Looks.Num(); ++Archetype)
	{
		const UEvoSpeciesArchetype* Kind = Simulation.GetArchetype(Archetype);
		const UEvoCreatureVisualSet* Set = Kind && Kind->Visuals ? Kind->Visuals.Get() : FallbackVisuals.Get();
		if (!Set)
		{
			UE_LOG(LogEvolution, Warning, TEXT("Archetype %s has no visual set: its creatures are invisible."), *GetNameSafe(Kind));
			continue;
		}
		FEvoCreatureLook& Look = Looks[Archetype];
		Look.Read(*Set, *GenomeConfig);
		Look.FirstBuffer = NumBuffers;
		NumBuffers += Look.CountBuffers();
		Look.MakeMeshes(Planet, bAffectIndirectLighting, BodyMeshes);
	}
	CloseUps.Build(Looks);
	Effects.Build(Planet, Looks);
	Signs.Build(Planet, Looks);
}

// ------------------------------------------------------------------------------------------------ One animal, as it is drawn

bool UEvoCreatureRendererComponent::GetCreatureLocation(int32 CreatureId, FVector& OutLocation) const
{
	const UEvoSimulation* Simulation = GetWorldSimulation();
	const FEvoCreature* Creature = Simulation ? Simulation->FindCreature(CreatureId) : nullptr;
	if (!Creature)
	{
		return false;
	}
	const AEvoPlanet& Planet = *GetPlanet();
	const FEvoCreatureMemory* Memory = Memories.Find(CreatureId);
	if (Memory && Memory->bHasLastGround && Frame.Number - Memory->Frame <= 1)
	{
		OutLocation = Planet.GetActorTransform().TransformPosition(Memory->LastGround);
		return true;
	}
	// Not drawn yet: where the simulation has it.
	const float Progress = EvoPoses::GetProgress(*Simulation, *Creature, Simulation->GetStepDuration(), UEvoSimulationSubsystem::Get(this)->GetInterpolationAlpha());
	OutLocation = Planet.GetActorTransform().TransformPosition(MakePlacement(Planet).FindStance(FEvoCreatureWay::Of(*Creature, Progress)).Ground);
	return true;
}

bool UEvoCreatureRendererComponent::GetCreatureHeading(int32 CreatureId, FVector& OutAhead) const
{
	const UEvoSimulation* Simulation = GetWorldSimulation();
	const FEvoCreature* Creature = Simulation ? Simulation->FindCreature(CreatureId) : nullptr;
	if (!Creature)
	{
		return false;
	}
	const AEvoPlanet& Planet = *GetPlanet();
	const FEvoStance Stance = MakePlacement(Planet).FindStance(FEvoCreatureWay::Of(*Creature, Creature->TargetCell != INDEX_NONE ? Creature->MoveProgress : 0.f));
	// Drawn, it turns little by little.
	const FEvoCreatureMemory* Memory = Memories.Find(CreatureId);
	const FVector Forward = Memory ? Memory->Forward : Stance.Forward;
	OutAhead = Planet.GetActorTransform().TransformVectorNoScale(FVector::VectorPlaneProject(Forward, Stance.Up)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	return true;
}

bool UEvoCreatureRendererComponent::Measure(int32 CreatureId, FEvoBodyExtent& Out) const
{
	const UEvoSimulation* Simulation = GetWorldSimulation();
	const FEvoCreature* Creature = Simulation ? Simulation->FindCreature(CreatureId) : nullptr;
	const FEvoCreatureLook* Look = Creature ? FindLook(Creature->Archetype) : nullptr;
	if (!Look)
	{
		return false;
	}
	const float Growth = Look->GetGrowth(Creature->Age, Creature->Phenotype.MaturityAge);
	Out = Look->Measure(Creature->Phenotype.Body, Look->GetScale(Creature->Genome, Growth, 1.f, GetPlanet()->GetCellSpacing()));
	return true;
}

bool UEvoCreatureRendererComponent::GetCreatureSize(int32 CreatureId, float& OutHalfLength, float& OutMiddle) const
{
	FEvoBodyExtent Extent;
	if (!Measure(CreatureId, Extent))
	{
		return false;
	}
	OutHalfLength = Extent.HalfLength;
	OutMiddle = Extent.Middle;
	return true;
}

bool UEvoCreatureRendererComponent::GetCreatureReach(int32 CreatureId, float& OutAhead, float& OutBehind, float& OutTop) const
{
	FEvoBodyExtent Extent;
	if (!Measure(CreatureId, Extent))
	{
		return false;
	}
	OutAhead = Extent.Ahead;
	OutBehind = Extent.Behind;
	OutTop = Extent.Top;
	return true;
}

// ------------------------------------------------------------------------------------------------ One body, for the interface

bool UEvoCreatureRendererComponent::MakeStill(int32 Archetype, const FEvoGenome& Genome, const FEvoBodyPlan& Body, float Regulation, float Step, FEvoCreatureStill& Out) const
{
	const FEvoCreatureLook* Look = FindLook(Archetype);
	const AEvoPlanet* Planet = GetPlanet();
	return Look && Planet && Out.Read(*Look, Genome, Body, MakePlacement(*Planet), Regulation, Step, EvoCreatureRendererPrivate::RegulationLook.GetValueOnGameThread() != 0);
}

FLinearColor UEvoCreatureRendererComponent::GetBodyColour(int32 Archetype, const FEvoGenome& Genome) const
{
	const FEvoCreatureLook* Look = FindLook(Archetype);
	return Look ? Look->GetColour(Genome) : FLinearColor::Gray;
}

void UEvoCreatureRendererComponent::GetVisibleGenes(int32 Archetype, TArray<int32>& Out) const
{
	Out.Reset();
	if (const FEvoCreatureLook* Look = FindLook(Archetype))
	{
		Look->GetVisibleGenes(Out);
	}
}

const FEvoCreature* UEvoCreatureRendererComponent::ChooseModel(const FEvoSpecies& Species) const
{
	const UEvoSimulation* Simulation = GetWorldSimulation();
	// Without a look, its hue and its structures still tell the animals apart.
	static const FEvoCreatureLook NoLook;
	const FEvoCreatureLook* Look = FindLook(Species.Archetype);
	return Simulation ? (Look ? *Look : NoLook).ChooseModel(*Simulation, Species) : nullptr;
}

// ------------------------------------------------------------------------------------------------ Frame

void UEvoCreatureRendererComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	using namespace EvoCreatureRendererPrivate;
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_DrawCreatures);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AEvoPlanet* Planet = GetPlanet();
	UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld())
	{
		return;
	}
	if (BuiltWorldGeneration != Simulation->GetWorldGeneration() || Looks.Num() != Simulation->GetNumArchetypes())
	{
		BuiltWorldGeneration = Simulation->GetWorldGeneration();
		BuildLooks(*Planet, *Simulation);
	}

	const double Start = FPlatformTime::Seconds();
	BeginFrame(*Planet, *Simulation, DeltaTime);
	GatherLiving();
	PoseLiving();
	GatherDead(*Simulation);
	DrawBodies();
	CloseUps.EndFrame();
	ShowActions(*Simulation);
	if (Frame.Number % SweepInterval == 0)
	{
		ForgetTheGone();
	}

	const double FlushStart = FPlatformTime::Seconds();
	for (const FEvoCreatureLook& Look : Looks)
	{
		Chunks.Write(Look);
	}
	Last.FlushMs = GetMilliseconds(FlushStart);
	Last.UpdateMs = GetMilliseconds(Start);

	Effects.Update(DeltaTime);
	UpdateSigns(*Planet);
}

void UEvoCreatureRendererComponent::BeginFrame(const AEvoPlanet& Planet, const UEvoSimulation& Simulation, float DeltaTime)
{
	using namespace EvoCreatureRendererPrivate;
	CloseUps.BeginFrame();
	Effects.BeginFrame();
	bFootAnchors = FootAnchors.GetValueOnGameThread() != 0;

	Frame.FollowedId = INDEX_NONE;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->PlayerCameraManager)
	{
		CameraInWorld = Player->PlayerCameraManager->GetCameraLocation();
		const AEvoOrbitCameraPawn* Camera = Cast<AEvoOrbitCameraPawn>(Player->GetPawn());
		Frame.FollowedId = Camera ? Camera->GetFollowedCreature() : INDEX_NONE;
	}
	Frame.Camera = Planet.GetActorTransform().InverseTransformPosition(CameraInWorld);
	Frame.CameraDir = Frame.Camera.GetSafeNormal();
	// Creatures beyond the horizon of the planet are not drawn (a little margin for tall bodies and the limb).
	const float Distance = Frame.Camera.Size();
	Frame.HorizonCos = Distance > Planet.PlanetRadius * 1.02f ? Planet.PlanetRadius / Distance - 0.12f : -2.f;

	const UEvoSimulationSubsystem* Clock = UEvoSimulationSubsystem::Get(this);
	Frame.Simulation = &Simulation;
	Frame.Placement = MakePlacement(Planet);
	++Frame.Number;
	Frame.DeltaTime = DeltaTime;
	Frame.Alpha = Clock->GetInterpolationAlpha();
	Frame.StepDt = Simulation.GetStepDuration();
	Frame.AnimScale = FMath::Min(Clock->GetTimeScale(), 4.f);
	Frame.RealTime = GetWorld()->GetTimeSeconds();
	Frame.TurnAlpha = 1.f - FMath::Exp(-TurnSpeed * DeltaTime * FMath::Max(Frame.AnimScale, 0.25f));
	Frame.bRegulation = RegulationLook.GetValueOnGameThread() != 0;
	Frame.bEased = EasedPoses.GetValueOnGameThread() != 0;
	Frame.EaseDt = DeltaTime * FMath::Max(Frame.AnimScale, 0.25f);
	Frame.PlanetDt = DeltaTime * Clock->GetTimeScale();
}

void UEvoCreatureRendererComponent::GatherLiving()
{
	const auto& Creatures = Frame.Simulation->GetCreatures();
	// The table grows first: the items keep pointers to its entries.
	Memories.Reserve(Memories.Num() + Creatures.Num());
	Items.Reset(Creatures.Num());
	HeldItems.Reset();
	for (const FEvoCreature& Creature : Creatures)
	{
		const FEvoCreatureLook* Look = Creature.bAlive ? FindLook(Creature.Archetype) : nullptr;
		if (!Look)
		{
			continue;
		}
		if (Creature.CarrierId != INDEX_NONE)
		{
			HeldItems.Add(Items.Num());
		}
		FDrawItem& Item = Items.AddDefaulted_GetRef();
		Item.Creature = &Creature;
		Item.Look = Look;
		Item.Memory = &Memories.FindOrAdd(Creature.Id);
	}
	if (Poses.Num() < Items.Num())
	{
		Poses.SetNum(Items.Num());
	}
}

void UEvoCreatureRendererComponent::PoseLiving()
{
	using namespace EvoCreatureRendererPrivate;
	// A young held waits for its carrier to be drawn.
	ForEachInChunks(Items.Num(), CountChunks(Items.Num()), [this](int32, int32 Index)
	{
		if (Items[Index].Creature->CarrierId == INDEX_NONE)
		{
			PoseItem(Index);
		}
	});
	int32 Planted = HeldItems.Num();
	for (const FDrawItem& Item : Items)
	{
		Planted += Item.Needs.bWantAnchors ? 1 : 0;
	}
	// Room for every addition of the frame: the poses keep pointers to its entries until the bodies are drawn.
	NearAnchors.Reserve(NearAnchors.Num() + Planted);
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Items[Index].Creature->CarrierId == INDEX_NONE)
		{
			FinishItem(Index);
		}
	}
}

void UEvoCreatureRendererComponent::PoseItem(int32 Index)
{
	FDrawItem& Item = Items[Index];
	const int32 CarrierId = Item.Creature->CarrierId;
	EvoPoses::Make(Frame, *Item.Creature, *Item.Look, CarrierId != INDEX_NONE ? Memories.Find(CarrierId) : nullptr, *Item.Memory, Poses[Index], Item.Needs);
}

void UEvoCreatureRendererComponent::FinishItem(int32 Index)
{
	FDrawItem& Item = Items[Index];
	FEvoCreaturePose& Pose = Poses[Index];
	const FEvoCreature& Creature = *Item.Creature;
	if (Item.Needs.bDropAnchors)
	{
		NearAnchors.Remove(Creature.Id);
	}
	if (Item.Needs.bWantAnchors)
	{
		FEvoFootAnchors* Feet = NearAnchors.Find(Creature.Id);
		if (!Feet)
		{
			Feet = &NearAnchors.Add(Creature.Id);
			Feet->bFromAfar = Item.Memory->Pieces.Frame + 1 == Frame.Number;
		}
		Pose.Anchors = bFootAnchors ? Feet : nullptr;
	}
	// Behaviour particles only for animals near the camera (and the followed one): the cost stays bounded.
	if (Item.Needs.bNear)
	{
		const float Scale = Item.Look->GetScale(Creature.Genome, Pose.Growth, Pose.Fade, Frame.Placement.Spacing);
		Effects.Add(Creature, { Pose.Ground, Pose.Up, Pose.Forward, Scale, Creature.Archetype }, *Frame.Simulation, Frame.DeltaTime * Frame.AnimScale);
	}
	Item.bDraw = Item.Needs.bVisible && !CloseUps.Show(Creature, *Item.Look, Pose, Frame.Placement, CameraInWorld, Frame.DeltaTime);
}

void UEvoCreatureRendererComponent::GatherDead(UEvoSimulation& Simulation)
{
	TArray<FEvoDeathRecord> Records;
	Simulation.ConsumeDeathRecords(Records);
	for (const FEvoDeathRecord& Record : Records)
	{
		const FEvoCreatureLook* Look = FindLook(Record.Archetype);
		if (!Look)
		{
			continue;
		}
		FGhost& Ghost = Ghosts.AddDefaulted_GetRef();
		Ghost.Record = Record;
		if (const FEvoCreatureMemory* Memory = Memories.Find(Record.CreatureId))
		{
			Ghost.Memory = *Memory;
			const FEvoFootAnchors* Kept = Frame.bEased && bFootAnchors ? NearAnchors.Find(Record.CreatureId) : nullptr;
			if (Kept)
			{
				Ghost.Anchors = MakeUnique<FEvoFootAnchors>(*Kept);
			}
		}
		if (Look->bSkeleton && Simulation.GetGenomeConfig())
		{
			Ghost.Body = Simulation.GetGenomeConfig()->ComputeBodyPlan(Record.Genome);
		}
	}
	for (int32 Index = Ghosts.Num() - 1; Index >= 0; --Index)
	{
		FGhost& Ghost = Ghosts[Index];
		Ghost.Age += Frame.DeltaTime;
		if (Ghost.Age >= FMath::Max(DeathFadeDuration, 0.05f) || !FindLook(Ghost.Record.Archetype) || !Frame.Placement.Planet->GetGrid()->IsValidCell(Ghost.Record.Cell))
		{
			Ghosts.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}
}

void UEvoCreatureRendererComponent::DressItem(FDrawItem& Item)
{
	if (Skins.IsReady() && Item.bDraw && Item.Look->bSkeleton)
	{
		const FEvoCreature& Creature = *Item.Creature;
		Item.Skin = &Skins.Dress(Creature.Id, Creature.SpeciesId, Creature.Phenotype.Body, Item.Look->GetColour(Creature.Genome));
	}
}

void UEvoCreatureRendererComponent::DrawBodies()
{
	using namespace EvoCreatureRendererPrivate;
	const double Start = FPlatformTime::Seconds();
	if (WholeSkin.GetValueOnGameThread() == 0)
	{
		Skins.Clear();
	}
	else if (Skins.Prepare(*GetPlanet()))
	{
		for (FDrawItem& Item : Items)
		{
			DressItem(Item);
		}
	}
	// The living then the dead, each chunk in its own buffers.
	const int32 Total = Items.Num() + Ghosts.Num(), NumChunks = CountChunks(Total);
	Chunks.Begin(NumChunks + (HeldItems.IsEmpty() ? 0 : 1), Frame.Number, PieceMotion.GetValueOnGameThread() != 0);
	for (FEvoDrawChunk& Chunk : Chunks.Get())
	{
		Chunk.Reset(NumBuffers);
	}
	ForEachInChunks(Total, NumChunks, [this](int32 Chunk, int32 Index)
	{
		if (Index >= Items.Num())
		{
			DrawGhost(Ghosts[Index - Items.Num()], Chunks[Chunk]);
		}
		else if (Items[Index].bDraw)
		{
			DrawItem(Index, Chunks[Chunk]);
		}
	});
	for (const int32 Index : HeldItems)
	{
		PoseItem(Index);
		FinishItem(Index);
		DressItem(Items[Index]);
		if (Items[Index].bDraw)
		{
			DrawItem(Index, Chunks[NumChunks]);
		}
	}

	if (Skins.IsReady())
	{
		Skins.Write(Frame.Number);
	}

	Last = FCost();
	uint64 BuildCycles = 0;
	for (const FEvoDrawChunk& Chunk : Chunks.Get())
	{
		Last.Drawn += Chunk.Drawn;
		Last.Detailed += Chunk.Detailed;
		Last.Beads += Chunk.Beads;
		BuildCycles += Chunk.BuildCycles;
	}
	Last.AppendMs = GetMilliseconds(Start);
	Last.BuildMs = static_cast<float>(FPlatformTime::ToMilliseconds64(BuildCycles));
}

void UEvoCreatureRendererComponent::DrawItem(int32 Index, FEvoDrawChunk& Out) const
{
	const FDrawItem& Item = Items[Index];
	const FEvoCreature& Creature = *Item.Creature;
	const FEvoBodyPlan& Body = Creature.Phenotype.Body;
	if (Item.Skin)
	{
		FTransform BodyToPlanet;
		float Girth = 1.f;
		EvoAssembly::Pose(*Item.Look, Creature.Genome, Body, Poses[Index], Frame.Placement, Out, BodyToPlanet, Girth);
		Item.Skin->Pose(Out.Skeleton, Body, BodyToPlanet, Girth, Item.Look->Measure(Body, Girth / Item.Look->Set->Skeleton.GirthScale), Frame.Number);
	}
	else
	{
		Chunks.Append(*Item.Look, Creature.Genome, Body, Poses[Index], Frame.Placement, Item.Memory->Pieces, Out);
	}
	// Where its hand holds a young this frame (the young is drawn after every other animal).
	if (Out.bLastHeld && Creature.Action.Kind == EEvoActionKind::Young)
	{
		Item.Memory->Held = Out.LastHeld;
		Item.Memory->HeldFrame = Frame.Number;
	}
}

void UEvoCreatureRendererComponent::DrawGhost(FGhost& Ghost, FEvoDrawChunk& Out) const
{
	const FEvoCreatureLook& Look = Looks[Ghost.Record.Archetype];
	FEvoCreaturePose Pose;
	EvoPoses::MakeGhost(Frame, Ghost.Record, Look, Ghost.Age / FMath::Max(DeathFadeDuration, 0.05f), Ghost.Memory, Pose);
	if (!Frame.IsAboveHorizon(Pose.Ground))
	{
		return;
	}
	const float Size = FEvoCreatureLook::GetFadeScale(Pose.Fade);
	if (Ghost.Anchors && Pose.bDetail)
	{
		Ghost.Anchors->Shrink(Pose.Ground, Size / Ghost.Size);
		Pose.Anchors = Ghost.Anchors.Get();
	}
	Ghost.Size = Size;
	Chunks.Append(Look, Ghost.Record.Genome, Ghost.Body, Pose, Frame.Placement, Ghost.Memory.Pieces, Out);
}

void UEvoCreatureRendererComponent::ShowActions(UEvoSimulation& Simulation)
{
	Simulation.ConsumeActionRecords(ActionRecords);
	for (const FEvoActionRecord& Record : ActionRecords)
	{
		if (!Effects.Show(Record, Simulation, Frame.Placement, Frame.Camera))
		{
			continue;
		}
		FEvoCreatureMemory* Memory = Memories.Find(Record.CreatureId);
		if (Memory && Record.Action == EEvoCreatureAction::Watch)
		{
			Memory->AlertTime = Frame.RealTime;
		}
		else if (Memory && Record.Action == EEvoCreatureAction::Wrestle)
		{
			Memory->WrestleTime = Frame.RealTime;
		}
	}
}

void UEvoCreatureRendererComponent::ForgetTheGone()
{
	for (auto It = Memories.CreateIterator(); It; ++It)
	{
		if (It->Value.Frame != Frame.Number)
		{
			if (It->Value.bAnchors)
			{
				NearAnchors.Remove(It->Key);
			}
			It.RemoveCurrent();
		}
	}
}

void UEvoCreatureRendererComponent::UpdateSigns(AEvoPlanet& Planet)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AEvoOrbitCameraPawn* Camera = Player ? Cast<AEvoOrbitCameraPawn>(Player->GetPawn()) : nullptr;
	int32 Subject = INDEX_NONE;
	float Wide = 0.f;
	// Seen from close, for a scene, it is the whole subject.
	const bool bScene = Camera && Camera->GetCloseUp(Subject, Wide);
	const FEvoCreature* Followed = Camera && !bBare && !bScene ? Frame.Simulation->FindCreature(Camera->GetFollowedCreature()) : nullptr;
	Signs.UpdateRing(Planet, Followed, Followed ? FindLook(Followed->Archetype) : nullptr, Followed ? Effects.Find(Followed->Id) : nullptr, Frame.Placement.Spacing);
	Signs.UpdateRoutes(Planet, *Frame.Simulation, Looks, Frame.Placement.Spacing, !bBare);
}
