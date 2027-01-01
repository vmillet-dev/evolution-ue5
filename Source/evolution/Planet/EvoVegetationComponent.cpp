// Evolution — decorative flora.

#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoFieldArrowsComponent.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoCellParticlesComponent.h"
#include "Simulation/EvoRegions.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoBiomeSet.h"
#include "Ecology/EvoFoodResource.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Async/ParallelFor.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

/** A plant that has been eaten is whole again once this much more of its food is there: under a herd, the stock of a cell goes up and down all the time. */
static constexpr float RegrownMargin = 0.2f;

UEvoVegetationComponent::UEvoVegetationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

AEvoPlanet* UEvoVegetationComponent::GetPlanet() const
{
	return Cast<AEvoPlanet>(GetOwner());
}

void UEvoVegetationComponent::OnUnregister()
{
	for (UInstancedStaticMeshComponent* Ism : TypeMeshes)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	TypeMeshes.Reset();
	Types.Reset();
	Meshes.Reset();
	Super::OnUnregister();
}

void UEvoVegetationComponent::SetFlora(UEvoFloraSet* NewFlora)
{
	if (NewFlora && NewFlora != Flora)
	{
		Flora = NewFlora;
		BuiltWorldGeneration = INDEX_NONE;
	}
}

int32 UEvoVegetationComponent::GetDrawnInstances(int32 TypeIndex) const
{
	if (!Types.IsValidIndex(TypeIndex))
	{
		return 0;
	}
	int32 Count = 0;
	const FTypeRuntime& Type = Types[TypeIndex];
	for (int32 M = Type.FirstMesh; M < Type.FirstMesh + Type.NumMeshes + Type.NumEaten; ++M)
	{
		Count += Meshes[M].Drawn;
	}
	return Count;
}

void UEvoVegetationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_DrawVegetation);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld() || !Flora)
	{
		return;
	}

	if (BuiltWorldGeneration != Simulation->GetWorldGeneration())
	{
		BuiltWorldGeneration = Simulation->GetWorldGeneration();
		BuildSlots();
		// The first picture of a world is complete at once.
		PassDelta = 10.f;
		PassStep = 0;
		Timer = UpdateInterval;
		while (PassStep != INDEX_NONE) { AdvancePass(); }
		UpdateWind(DeltaTime, true);
		return;
	}
	UpdateWind(DeltaTime, false);

	Timer -= DeltaTime;
	if (PassStep == INDEX_NONE && Timer <= 0.f)
	{
		PassDelta = UpdateInterval - Timer;
		Timer = UpdateInterval;
		PassStep = 0;
	}
	// Enough steps per frame to end the update before the next one is due.
	const int32 Steps = FMath::Clamp(FMath::CeilToInt((SlotSteps + MeshSteps) * DeltaTime / FMath::Max(UpdateInterval, 0.01f)), 1, SlotSteps + MeshSteps);
	for (int32 Step = 0; Step < Steps && PassStep != INDEX_NONE; ++Step) { AdvancePass(); }
}

void UEvoVegetationComponent::UpdateWind(float DeltaTime, bool bAtOnce)
{
	if (!Flora->WindMap)
	{
		return;
	}
	const AEvoPlanet& Planet = *GetPlanet();
	// As strong as the arrows of its map draw it.
	const UEvoFieldArrowsComponent* Arrows = Planet.GetFieldArrows();
	if (Wind.Follow(*Planet.GetSimulation(), Arrows ? Arrows->FullSpeed : 0.45f, DeltaTime, bAtOnce))
	{
		Wind.Write(*Flora->WindMap, Planet.GetActorTransform());
	}
}

void UEvoVegetationComponent::AdvancePass()
{
	const double Start = FPlatformTime::Seconds();
	if (PassStep == 0) { PassSeconds = 0.0; }
	if (PassStep < SlotSteps)
	{
		const int32 Ranges = FMath::Max(0, ChunkStarts.Num() - 1);
		ChunkOutputs.SetNum(Ranges, EAllowShrinking::No);
		UpdateSlots(Ranges * PassStep / SlotSteps, Ranges * (PassStep + 1) / SlotSteps);
	}
	else
	{
		const int32 Step = PassStep - SlotSteps;
		WriteMeshes(Meshes.Num() * Step / MeshSteps, Meshes.Num() * (Step + 1) / MeshSteps);
	}
	PassSeconds += FPlatformTime::Seconds() - Start;
	if (++PassStep == SlotSteps + MeshSteps)
	{
		PassStep = INDEX_NONE;
		LastUpdateMs = static_cast<float>(PassSeconds * 1000.0);
	}
}

void UEvoVegetationComponent::WriteMeshes(int32 FirstMesh, int32 LastMesh)
{
	for (int32 M = FirstMesh; M < LastMesh; ++M)
	{
		UEvoInstancedMeshComponent* Ism = Cast<UEvoInstancedMeshComponent>(Meshes[M].Ism.Get());
		if (!Ism) { continue; }
		int32 Count = 0;
		for (const FChunkOutput& Out : ChunkOutputs) { Count += Out.Instances[M].Num(); }
		Meshes[M].Drawn = Count;
		Ism->BeginWrite(Count, 4);
		for (FChunkOutput& Out : ChunkOutputs) { Ism->Write(Out.Instances[M], Out.CustomData[M]); }
		Ism->EndWrite();
	}
}

void UEvoVegetationComponent::BuildSlots()
{
	AEvoPlanet* Planet = GetPlanet();
	const FEvoHexGrid& Grid = *Planet->GetGrid();

	// One instanced mesh per model of each flora type (its Mesh and its Variants).
	for (UInstancedStaticMeshComponent* Ism : TypeMeshes)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	TypeMeshes.Reset();
	Types.Reset();
	Meshes.Reset();
	LakesVersion = INDEX_NONE;
	Types.SetNum(Flora->Types.Num());
	for (TArray<int32>& Candidates : LayerTypes)
	{
		Candidates.Reset();
	}
	for (int32 TypeIndex = 0; TypeIndex < Flora->Types.Num(); ++TypeIndex)
	{
		const FEvoFloraType& Type = Flora->Types[TypeIndex];
		TArray<UStaticMesh*, TInlineAllocator<8>> Models;
		if (Type.Mesh)
		{
			Models.Add(Type.Mesh);
		}
		for (UStaticMesh* Variant : Type.Variants)
		{
			if (Variant)
			{
				Models.Add(Variant);
			}
		}
		if (Models.IsEmpty())
		{
			continue;
		}
		FTypeRuntime& Runtime = Types[TypeIndex];
		Runtime.FirstMesh = Meshes.Num();
		Runtime.NumMeshes = Models.Num();
		for (UStaticMesh* Model : Type.Eaten)
		{
			if (Model)
			{
				Models.Add(Model);
			}
		}
		Runtime.NumEaten = Models.Num() - Runtime.NumMeshes;
		Runtime.Food = Type.FoodResource.IsNone() ? INDEX_NONE : Planet->GetSimulation()->FindFood(Type.FoodResource);
		if (Runtime.Food == INDEX_NONE && !Type.FoodResource.IsNone())
		{
			// Not a food: a planted land feature, shown by its cover (its index comes after those of the foods).
			const FName Id = Type.FoodResource;
			const int32 Planting = Planet->GetSimulation()->GetPlantings().IndexOfByPredicate([Id](const FEvoPlanting& P) { return P.Id == Id; });
			Runtime.Food = Planting == INDEX_NONE ? INDEX_NONE : Planet->GetSimulation()->GetNumFoods() + Planting;
		}
		for (UStaticMesh* Model : Models)
		{
			UInstancedStaticMeshComponent* Ism = UEvoInstancedMeshComponent::Make(*Planet, EEvoInstanceFamily::Flora, Model, Type.Material, 4, Type.bCastShadow, bAffectIndirectLighting);
			if (Type.CullDistance > 0.f)
			{
				Ism->SetCullDistances(0, FMath::RoundToInt(Type.CullDistance));
			}
			if (Type.WindDistance > 0.f)
			{
				Ism->SetWorldPositionOffsetDisableDistance(FMath::RoundToInt(Type.WindDistance));
			}
			Ism->ShadowCacheInvalidationBehavior = Type.ShadowCache;
			Ism->RegisterComponent();
			FMeshRuntime& Made = Meshes.AddDefaulted_GetRef();
			Made.Ism = Ism;
			Made.Bears = Type.Fruit;
			const FBox Box = Model->GetBoundingBox();
			Made.Heart = FVector(Box.GetCenter().X, Box.GetCenter().Y, 0.6 * Box.Max.Z);
			Made.Reach = 0.5 * FMath::Max(Box.GetSize().X, Box.GetSize().Y);
			Made.Top = FMath::Max(1.f, static_cast<float>(Box.Max.Z));
			for (const UStaticMeshSocket* Socket : Model->Sockets)
			{
				const FString Use = Socket ? Socket->SocketName.GetPlainNameString() : FString();
				if (Use == TEXT("Perch")) { Made.Perch = Socket->RelativeLocation; }
				else if (Use == TEXT("Fruit")) { Made.Fruit.Add(Socket->RelativeLocation); }
			}
			TypeMeshes.Add(Ism);
		}
		// Types with slots of their own never compete for the shared slots of their layer.
		if (Type.OwnSlots <= 0)
		{
			LayerTypes[static_cast<int32>(Type.Layer)].Add(TypeIndex);
		}
	}

	// Slots: stable random positions inside each cell.
	FRandomStream Rng(Grid.Num() * 31 + 7);
	Slots.Reset();
	auto AddSlot = [&](int32 Cell, TConstArrayView<int32> Corners, int32 Layer, int32 S, int32 Count, int32 FixedType)
	{
		FSlot& Slot = Slots.AddDefaulted_GetRef();
		Slot.Cell = Cell;
		Slot.Layer = static_cast<uint8>(Layer);
		Slot.FixedType = static_cast<int16>(FixedType);
		const int32 K = Rng.RandRange(0, Corners.Num() - 1);
		Slot.CornerA = Corners[K];
		Slot.CornerB = Corners[(K + 1) % Corners.Num()];

		// Uniform point in the facet, pulled towards the cell centre to stay inside the cell.
		float R1 = Rng.FRand(), R2 = Rng.FRand();
		if (R1 + R2 > 1.f) { R1 = 1.f - R1; R2 = 1.f - R2; }
		const FVector3f Bary(1.f - R1 - R2, R1, R2);
		Slot.Barycentric = FMath::Lerp(Bary, FVector3f(0.6f, 0.2f, 0.2f), Layer == static_cast<int32>(EEvoFloraLayer::Canopy) ? CanopyClumping : 0.12f);
		Slot.Yaw = Rng.FRandRange(0.f, 2.f * PI);
		Slot.Tilt = FVector2f(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f));
		Slot.SizeJitter = Rng.FRand();
		Slot.WidthPick = Rng.FRand();
		Slot.VariantPick = Rng.FRand();
		Slot.Threshold = (S + Rng.FRandRange(0.15f, 0.85f)) / FMath::Max(1, Count) * 0.85f + 0.05f;
		Slot.Pick = Rng.FRand();
	};
	for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
	{
		const TConstArrayView<int32> Corners = Grid.GetCellCorners(Cell);
		for (int32 Layer = 0; Layer < static_cast<int32>(EEvoFloraLayer::Count); ++Layer)
		{
			const int32 Count = LayerTypes[Layer].Num() > 0 ? Flora->SlotsPerLayer[Layer] : 0;
			for (int32 S = 0; S < Count; ++S)
			{
				AddSlot(Cell, Corners, Layer, S, Count, INDEX_NONE);
			}
		}
		// After the canopy of the cell, so crown-anchored types find this update's crowns.
		for (int32 TypeIndex = 0; TypeIndex < Flora->Types.Num(); ++TypeIndex)
		{
			const FEvoFloraType& Type = Flora->Types[TypeIndex];
			if (Type.OwnSlots > 0 && Types[TypeIndex].NumMeshes > 0)
			{
				for (int32 S = 0; S < Type.OwnSlots; ++S)
				{
					AddSlot(Cell, Corners, static_cast<int32>(Type.Layer), S, Type.OwnSlots, TypeIndex);
				}
			}
		}
	}

	// Ranges of whole cells for the parallel update (a cell's crowns are written and read by one range only).
	ChunkStarts.Reset();
	const int32 NumChunks = FMath::Clamp(FPlatformMisc::NumberOfCoresIncludingHyperthreads(), 1, 16) * SlotSteps;
	const int32 PerChunk = FMath::DivideAndRoundUp(Slots.Num(), NumChunks);
	ChunkStarts.Add(0);
	for (int32 Index = 1; Index < Slots.Num(); ++Index)
	{
		if (Index - ChunkStarts.Last() >= PerChunk && Slots[Index].Cell != Slots[Index - 1].Cell)
		{
			ChunkStarts.Add(Index);
		}
	}
	ChunkStarts.Add(Slots.Num());
}

void UEvoVegetationComponent::FindLakesides()
{
	const UEvoSimulation& Simulation = *GetPlanet()->GetSimulation();
	const FEvoHexGrid& Grid = Simulation.GetGrid();
	const FEvoRegions Waters = FEvoRegions::Find(Grid, [&Simulation](int32 Cell) { return Simulation.GetAltitudes()[Cell] < 0.f; });
	// The sea is a region of water too, far larger.
	auto IsLake = [&](int32 Cell) { const int32 Size = Waters.GetSizeAround(Cell); return Size > 0 && Size <= Flora->LargestLake; };
	Lakesides.Init(false, Grid.Num());
	for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
	{
		Lakesides[Cell] = IsLake(Cell);
		for (const int32 Near : Grid.GetNeighbors(Cell)) { Lakesides[Cell] |= IsLake(Near); }
	}
}

bool UEvoVegetationComponent::IsEligible(const FEvoFloraType& Type, int32 Cell, uint8 Biome, float Temperature, float Altitude) const
{
	const bool bWater = Altitude < 0.f;
	const bool bAquatic = Type.Layer == EEvoFloraLayer::Aquatic || Type.Anchor == EEvoFloraAnchor::WaterSurface;
	return bAquatic == bWater && Biome < EvoBiomeCount && Type.BiomeWeights[Biome] > 0.f && (!Type.bLakeside || Lakesides[Cell]) && (!Type.bReef || !Lakesides[Cell])
		&& Temperature >= Type.TemperatureRange.X && Temperature <= Type.TemperatureRange.Y
		&& (Type.Layer != EEvoFloraLayer::Aquatic || (Altitude >= Type.DepthRange.X && Altitude <= Type.DepthRange.Y));
}

int32 UEvoVegetationComponent::ChooseType(const FSlot& Slot, uint8 Biome, float Temperature, float Altitude) const
{
	const TArray<int32>& Candidates = LayerTypes[Slot.Layer];
	const bool bWater = Altitude < 0.f;
	float Total = 0.f;
	float Weights[32];
	const int32 Num = FMath::Min(Candidates.Num(), 32);
	for (int32 K = 0; K < Num; ++K)
	{
		const FEvoFloraType& Type = Flora->Types[Candidates[K]];
		float W = 0.f;
		const bool bAquatic = Type.Layer == EEvoFloraLayer::Aquatic;
		if (bAquatic == bWater && Biome < EvoBiomeCount && (!Type.bLakeside || Lakesides[Slot.Cell]) && (!Type.bReef || !Lakesides[Slot.Cell])
			&& Temperature >= Type.TemperatureRange.X && Temperature <= Type.TemperatureRange.Y
			&& (!bAquatic || (Altitude >= Type.DepthRange.X && Altitude <= Type.DepthRange.Y)))
		{
			W = Type.BiomeWeights[Biome];
		}
		Weights[K] = W;
		Total += W;
	}
	// Weights are shares of the slots: below a total of 1, the rest of the slots stay empty.
	float Target = Slot.Pick * FMath::Max(Total, 1.f);
	if (Total <= 0.f || Target > Total)
	{
		return INDEX_NONE;
	}
	for (int32 K = 0; K < Num; ++K)
	{
		Target -= Weights[K];
		if (Target <= 0.f && Weights[K] > 0.f)
		{
			return Candidates[K];
		}
	}
	return Candidates[Num - 1];
}

bool UEvoVegetationComponent::FindNearestCrown(int32 Cell, const FVector& Position, FVector& OutCrown) const
{
	FVector Base;
	return FindNearestTree(Cell, Position, OutCrown, Base);
}

bool UEvoVegetationComponent::FindNearestTree(int32 Cell, const FVector& Position, FVector& OutCrown, FVector& OutBase) const
{
	if (!Woods.IsValidIndex(Cell) || Woods[Cell].IsEmpty())
	{
		return false;
	}
	double Best = UE_BIG_NUMBER;
	for (const FTree& Tree : Woods[Cell])
	{
		const double Distance = FVector::DistSquared(Tree.Crown, Position);
		if (Distance < Best)
		{
			Best = Distance;
			OutCrown = Tree.Crown;
			OutBase = Tree.Base;
		}
	}
	return true;
}

void UEvoVegetationComponent::UpdateSlots(int32 FirstRange, int32 LastRange)
{
	const float DeltaTime = PassDelta;
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulation* Simulation = Planet->GetSimulation();
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const TArray<float>& Altitudes = Simulation->GetAltitudes();
	const TArray<float>& Temperatures = Simulation->GetTemperatures();
	const TArray<float>& Biomass = Simulation->GetBiomass();
	const TArray<float>& Trees = Simulation->GetTreeCover();
	const TArray<uint8>& Biomes = Simulation->GetBiomes();
	const UEvoBiomeSet* BiomeSet = Simulation->GetBiomeSet();
	const float MaxB = Simulation->GetMaxBiomass();
	const float Spacing = Planet->GetCellSpacing();
	const int32 SurfaceVersion = Planet->GetSurfaceVersion();
	if (LakesVersion != SurfaceVersion)
	{
		LakesVersion = SurfaceVersion;
		FindLakesides();
	}
	const float Margin = ShoreMargin * Spacing;
	const float BeachRadius = Planet->GetWaterRadius() + Flora->GroundCoverBeachHeight * Planet->PlanetRadius * Planet->ReliefHeight;

	// Food stocks and what each cell could grow, read by each range for its cells and the foods shown.
	const TArray<FEvoPlanting>& Plantings = Simulation->GetPlantings();
	const int32 FirstPlanting = Simulation->GetNumFoods();
	const int32 NumFoods = FirstPlanting + Plantings.Num();
	FoodStockRatio.SetNum(NumFoods);
	FoodPotentialRatio.SetNum(NumFoods);
	struct FShownFood { int32 Index; float DisplayMax; };
	TArray<FShownFood, TInlineAllocator<16>> ShownFoods;
	for (const FTypeRuntime& Type : Types)
	{
		const int32 F = Type.Food;
		if (FoodStockRatio.IsValidIndex(F) && !ShownFoods.ContainsByPredicate([F](const FShownFood& Shown) { return Shown.Index == F; }))
		{
			ShownFoods.Add({ F, F < FirstPlanting ? Simulation->GetFoodDisplayMax(F) : 1.f });
			FoodStockRatio[F].SetNumZeroed(Grid.Num());
			FoodPotentialRatio[F].SetNumZeroed(Grid.Num());
		}
	}
	const float WaterRadius = Planet->GetWaterRadius();

	// Following a creature: what stands between the camera and the animal steps aside (rendering only).
	bool bClearView = false;
	FVector ClearFrom = FVector::ZeroVector, ClearTo = FVector::ZeroVector;
	const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const AEvoOrbitCameraPawn* Pawn = Controller ? Cast<AEvoOrbitCameraPawn>(Controller->GetPawn()) : nullptr;
	FVector Followed;
	int32 Subject = INDEX_NONE;
	float Wide = 0.f;
	// A close-up shows it whole: more of them do, those beside it too, unless it stands in one.
	const bool bCloseUp = Pawn && Pawn->GetCloseUp(Subject, Wide);
	if (Pawn && (bCloseUp || Pawn->IsFollowing()) && Controller->PlayerCameraManager && Planet->GetCreatureLocation(bCloseUp ? Subject : Pawn->GetFollowedCreature(), Followed))
	{
		bClearView = ClearViewRadius > 0.f;
		ClearFrom = Planet->GetActorTransform().InverseTransformPosition(Controller->PlayerCameraManager->GetCameraLocation());
		ClearTo = Planet->GetActorTransform().InverseTransformPosition(Followed);
		if (bCloseUp) { ClearTo += ClearTo.GetSafeNormal() * (0.6f * Wide); }
	}
	const FEvoCreature* SubjectCreature = bCloseUp ? Simulation->FindCreature(Subject) : nullptr;
	const bool bInTree = SubjectCreature && SubjectCreature->Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy);
	const float ClearRadius = ClearViewRadius * Spacing + (bCloseUp ? Wide : 0.f), Beside = bCloseUp && !bInTree ? 0.f : 0.22f * Spacing;
	// What touches it hides it too, wherever it stands around it.
	const float Touching = bCloseUp && !bInTree ? 0.9f * Wide + 0.5f * ClearViewRadius * Spacing : 0.f;
	// Flying low, the camera goes through the crowns of tall trees. Following an animal, they hide it from further away.
	const bool bThrough = Flora->ClearAroundCamera > 0.f && Controller && Controller->PlayerCameraManager;
	const FVector Eye = bThrough ? Planet->GetActorTransform().InverseTransformPosition(Controller->PlayerCameraManager->GetCameraLocation()) : FVector::ZeroVector;
	// Point, Reach: the middle of a plant, and how wide it is.
	auto BlocksView = [&](const FVector& Point, double Reach)
	{
		if (bThrough && FVector::DistSquared(Point, Eye) < FMath::Square(Flora->ClearAroundCamera + Reach)) { return true; }
		if (!bClearView) { return false; }
		if (FVector::DistSquared(Point, ClearTo) < FMath::Square(Touching)) { return true; }
		const double Clear = bThrough ? FMath::Max<double>(ClearRadius, 0.6 * ClearRadius + Reach) : ClearRadius;
		const FVector Segment = ClearTo - ClearFrom;
		const float T = FMath::Clamp(((Point - ClearFrom) | Segment) / FMath::Max(Segment.SizeSquared(), 1.f), 0.f, 1.f);
		return T < 0.98f && FVector::DistSquared(Point, ClearFrom + Segment * T) < FMath::Square(Clear)
			&& FVector::DistSquared(Point, ClearTo) >= FMath::Square(Beside);
	};

	const float Step = GrowthSpeed * DeltaTime;
	Woods.SetNum(Grid.Num());
	TArray<bool, TInlineAllocator<64>> TypeActive;
	TypeActive.SetNum(Types.Num());
	for (int32 T = 0; T < Types.Num(); ++T)
	{
		TypeActive[T] = Types[T].NumMeshes > 0;
	}

	// Fixed ranges of whole cells, processed in parallel; outputs are joined in range order so instances keep their order.
	ParallelFor(LastRange - FirstRange, [&](int32 Range)
	{
	const int32 Chunk = FirstRange + Range;
	FChunkOutput& Out = ChunkOutputs[Chunk];
	Out.Instances.SetNum(Meshes.Num());
	Out.CustomData.SetNum(Meshes.Num());
	for (int32 M = 0; M < Meshes.Num(); ++M)
	{
		Out.Instances[M].Reset();
		Out.CustomData[M].Reset();
	}
	if (ChunkStarts[Chunk] >= ChunkStarts[Chunk + 1]) { return; }
	const int32 LastCell = Slots[ChunkStarts[Chunk + 1] - 1].Cell;
	for (int32 Cell = Slots[ChunkStarts[Chunk]].Cell; Cell <= LastCell; ++Cell)
	{
		Woods[Cell].Reset();
		for (const FShownFood& Shown : ShownFoods)
		{
			const int32 F = Shown.Index;
			if (F >= FirstPlanting)
			{
				const TArray<float>& Cover = Plantings[F - FirstPlanting].Cover;
				FoodStockRatio[F][Cell] = Cover.IsValidIndex(Cell) ? Cover[Cell] : 0.f;
				FoodPotentialRatio[F][Cell] = 1.f;
				continue;
			}
			FoodStockRatio[F][Cell] = Simulation->GetFoodAmount(F, Cell) / Shown.DisplayMax;
			FoodPotentialRatio[F][Cell] = Simulation->GetFoodPotential(F, Cell) / Shown.DisplayMax;
		}
	}
	for (int32 SlotIndex = ChunkStarts[Chunk]; SlotIndex < ChunkStarts[Chunk + 1]; ++SlotIndex)
	{
		FSlot& Slot = Slots[SlotIndex];
		const int32 Cell = Slot.Cell;
		const float Altitude = Altitudes[Cell];
		const float Temperature = Temperatures[Cell];
		const float Food = Biomass[Cell] / MaxB;

		int32 Desired = INDEX_NONE;
		float DesiredGrowth = 1.f;
		if (Slot.FixedType != INDEX_NONE)
		{
			Desired = IsEligible(Flora->Types[Slot.FixedType], Cell, Biomes[Cell], Temperature, Altitude) ? Slot.FixedType : INDEX_NONE;
		}
		else
		{
			Desired = ChooseType(Slot, Biomes[Cell], Temperature, Altitude);
			// Coast and plain take precedence over forest in some cells. A usable canopy still needs trees.
			if (Desired == INDEX_NONE && Slot.Layer == static_cast<uint8>(EEvoFloraLayer::Canopy) && Simulation->HasCanopy(Cell))
			{
				Desired = ChooseType(Slot, static_cast<uint8>(EEvoBiome::Forest), Temperature, Altitude);
			}
		}
		bool bVisible = false;
		float Ripeness = 1.f;
		if (Desired != INDEX_NONE)
		{
			const FEvoFloraType& Type = Flora->Types[Desired];
			// Trees show the simulation's tree cover (where the canopy is), food types their resource, other plants the grass.
			const int32 FoodResource = Types[Desired].Food;
			float Growth = Type.Layer == EEvoFloraLayer::Canopy && Trees.IsValidIndex(Cell) ? Trees[Cell] : Food;
			bool bFollows = Type.bFollowsPlants;
			if (FoodResource != INDEX_NONE && FoodStockRatio.IsValidIndex(FoodResource) && FoodStockRatio[FoodResource].IsValidIndex(Cell))
			{
				bFollows = true;
				const float Stock = FoodStockRatio[FoodResource][Cell];
				if (Type.FoodDisplay == EEvoFoodDisplay::Ripeness)
				{
					// Plants stand where the food can grow; eating strips them, regrowth ripens them again.
					const float Potential = FoodPotentialRatio[FoodResource][Cell];
					Growth = Potential;
					Ripeness = Potential > KINDA_SMALL_NUMBER ? FMath::Clamp(Stock / Potential, 0.f, 1.f) : 0.f;
				}
				else
				{
					Growth = Stock;
				}
			}
			else if (Type.Signal != EEvoCellSignal::None && FoodResource == INDEX_NONE)
			{
				bFollows = true;
				Growth = UEvoCellParticlesComponent::ReadSignal(*Simulation, Type.Signal, INDEX_NONE, Cell);
			}
			if (Type.Anchor == EEvoFloraAnchor::TreeCrown && Woods[Cell].IsEmpty())
			{
				Growth = 0.f;
			}
			const float Presence = bFollows ? Growth * Type.Density : Type.Density;
			bVisible = Presence >= Slot.Threshold;
			// As many plants stay whole as there is stock left, always the same ones first.
			const float Full = FMath::Min(Presence, 1.f);
			Slot.bEaten = Types[Desired].NumEaten > 0 && Ripeness * Full < FMath::Min(Slot.Threshold + (Slot.bEaten ? RegrownMargin : 0.f), 0.9f * Full);
			DesiredGrowth = FMath::Clamp(Growth, 0.f, 1.f);
		}

		// Change type only once the old plant has withered away.
		if (Desired != Slot.Type)
		{
			if (Slot.Scale > 0.02f)
			{
				Slot.Scale = FMath::Max(0.f, Slot.Scale - Step * 1.5f);
			}
			else
			{
				Slot.Type = static_cast<int16>(Desired);
				Slot.Scale = 0.f;
			}
		}
		else
		{
			Slot.Scale = FMath::FInterpConstantTo(Slot.Scale, bVisible ? 1.f : 0.f, DeltaTime, GrowthSpeed);
		}

		if (Slot.Type == INDEX_NONE || Slot.Scale <= 0.001f || !TypeActive[Slot.Type])
		{
			continue;
		}
		const FEvoFloraType& Type = Flora->Types[Slot.Type];
		const bool bRipeness = Slot.Type == Desired && Types[Slot.Type].Food != INDEX_NONE && Type.FoodDisplay == EEvoFoodDisplay::Ripeness && Types[Slot.Type].NumEaten == 0;

		// Position on the rendered ground (smooth terrain surface), on the sea surface or around a tree crown.
		const FVector3f& W = Slot.Barycentric;
		const FVector Dir = (FVector(Grid.GetCellCenter(Cell)) * W.X + FVector(Grid.GetCorner(Slot.CornerA)) * W.Y + FVector(Grid.GetCorner(Slot.CornerB)) * W.Z).GetSafeNormal();
		if (Slot.GroundVersion != SurfaceVersion)
		{
			Slot.GroundRadius = Planet->GetSurfaceRadius(Dir, Cell);
			Slot.GroundVersion = SurfaceVersion;
			Slot.GroundNormal = FVector3f::ZeroVector;
		}
		FVector Position = Dir * Slot.GroundRadius;
		float Sink = Type.Sink;
		bool bHangs = false;
		// Which of its models hangs from that tree: each kind of tree has its own fruit.
		int32 Kind = INDEX_NONE;
		if (Type.Anchor == EEvoFloraAnchor::Ground)
		{
			// Smooth shores: land plants stay out of the water, water plants under it.
			const bool bAquaticType = Type.Layer == EEvoFloraLayer::Aquatic;
			if (bAquaticType ? Slot.GroundRadius > WaterRadius - Margin : Slot.GroundRadius < WaterRadius + Margin)
			{
				continue;
			}
		}
		if (Type.Anchor == EEvoFloraAnchor::WaterSurface)
		{
			if (Slot.GroundRadius > WaterRadius - Margin)
			{
				continue;
			}
			Position = Dir * (WaterRadius + 0.5f);
		}
		else if (Type.Anchor == EEvoFloraAnchor::TreeCrown)
		{
			const auto& Wood = Woods[Cell];
			if (Wood.IsEmpty())
			{
				continue;
			}
			int32 Pick = FMath::Min(FMath::FloorToInt(Slot.Pick * Wood.Num()), Wood.Num() - 1);
			// Dead wood has no place for fruit: the next tree has.
			for (int32 Tried = 0; Tried < Wood.Num() && Meshes[Wood[Pick].Mesh].Fruit.IsEmpty(); ++Tried) { Pick = (Pick + 1) % Wood.Num(); }
			if (const TArray<FVector>& Places = Meshes[Wood[Pick].Mesh].Fruit; !Places.IsEmpty())
			{
				if (Wood[Pick].bAside)
				{
					continue;
				}
				Position = Wood[Pick].Place.TransformPosition(Places[FMath::Min(FMath::FloorToInt(Slot.WidthPick * Places.Num()), Places.Num() - 1)]);
				bHangs = true;
				if (const UStaticMesh* Fruit = Meshes[Wood[Pick].Mesh].Bears)
				{
					Kind = Fruit == Type.Mesh ? 0 : Type.Variants.IndexOfByKey(Fruit) + 1;
				}
			}
			else
			{
				const FVector& Crown = Wood[Pick].Crown;
				const FVector CrownUp = Crown.GetSafeNormal();
				const FVector Side = FVector::CrossProduct(CrownUp, FMath::Abs(CrownUp.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
				const FVector Front = FVector::CrossProduct(CrownUp, Side);
				const float Spread = Type.AnchorSpread * Spacing;
				Position = Crown + (Side * Slot.Tilt.X + Front * Slot.Tilt.Y) * Spread - CrownUp * (0.35f * Spread * (1.f - Slot.Tilt.SizeSquared() * 0.5f));
				Sink = 0.f;
			}
		}
		const FVector Up = Position.GetSafeNormal();
		FVector Stand = Up;
		if (Type.AlignToGround > 0.f && Type.Anchor == EEvoFloraAnchor::Ground)
		{
			if (Slot.GroundNormal.IsZero())
			{
				// Slope of the rendered ground across the plant. On a bump, its middle stands above the four points around: as wide as it is, its edges would hang in the air.
				const FVector Side = FVector::CrossProduct(Dir, FMath::Abs(Dir.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal(), Front = FVector::CrossProduct(Dir, Side);
				auto Around = [&](const FVector& Way) { const FVector Point = (Dir + Way * (0.2 * Spacing / Slot.GroundRadius)).GetSafeNormal(); return Point * Planet->GetSurfaceRadius(Point, Cell); };
				const FVector East = Around(Side), West = Around(-Side), North = Around(Front), South = Around(-Front);
				const FVector Across = FVector::CrossProduct(East - West, North - South).GetSafeNormal();
				Slot.GroundNormal = FVector3f((Across | Up) < 0.0 ? -Across : Across);
				Slot.GroundBump = FMath::Max(0.f, static_cast<float>((Position - (East + West + North + South) * 0.25) | FVector(Slot.GroundNormal)));
			}
			// What lies on the ground grows where the carpet of grass does: neither on the beaches nor on steep rock.
			if (Slot.GroundRadius < BeachRadius || 1.f - (FVector(Slot.GroundNormal) | Up) > Flora->GroundCoverMaxSlope)
			{
				continue;
			}
			Stand = FMath::Lerp(Up, FVector(Slot.GroundNormal), Type.AlignToGround).GetSafeNormal();
			Position -= Up * (Slot.GroundBump * Type.AlignToGround);
		}
		const FQuat Upright = FRotationMatrix::MakeFromZ(Stand).ToQuat();
		const FQuat Tilt = FQuat(FVector(Slot.Tilt.X, Slot.Tilt.Y, 0.f).GetSafeNormal(), FMath::DegreesToRadians(Type.TiltDegrees * Slot.Tilt.Size()));
		const FQuat Rotation = Upright * Tilt * FQuat(FVector::UpVector, Slot.Yaw);
		const float Eased = Slot.Scale * Slot.Scale * (3.f - 2.f * Slot.Scale);
		const float RipeScale = bRipeness ? FMath::Lerp(Type.DepletedScale, 1.f, Ripeness) : 1.f;
		// Young plants where they barely grow (thin woods, forest edges), tall ones where they thrive.
		const float GrowthScale = Slot.Type == Desired ? FMath::Lerp(1.f - Type.SizeFromGrowth, 1.f, DesiredGrowth) : 1.f;
		const FTypeRuntime& Runtime = Types[Slot.Type];
		const bool bEaten = Slot.bEaten && Slot.Type == Desired;
		const int32 Variant = FMath::Min(Kind != INDEX_NONE ? Kind : FMath::FloorToInt(Slot.VariantPick * Runtime.NumMeshes), (bEaten ? Runtime.NumEaten : Runtime.NumMeshes) - 1);
		const int32 MeshIndex = Runtime.FirstMesh + (bEaten ? Runtime.NumMeshes : 0) + Variant;
		const FMeshRuntime& Model = Meshes[MeshIndex];
		float Height = Type.Size * Spacing * FMath::Lerp(Type.SizeJitter.X, Type.SizeJitter.Y, Slot.SizeJitter) * GrowthScale;
		// What lives under the sea stays there: a coral, and all that is eaten or planted. A rock may come out. Eaten, a plant keeps its scale: it is the smaller for it.
		if (Type.bReef || (Type.Layer == EEvoFloraLayer::Aquatic && !Type.FoodResource.IsNone()))
		{
			Height = FMath::Min(Height, 0.9f * (WaterRadius - Slot.GroundRadius) * Type.MeshHeight / Meshes[Runtime.FirstMesh + Variant].Top);
		}
		Height *= Eased * RipeScale;
		const float Scale = Height / FMath::Max(Type.MeshHeight, 1.f);
		const float Width = FMath::Lerp(Type.WidthJitter.X, Type.WidthJitter.Y, Slot.WidthPick);

		// What hangs is held by its top, from the end of a leaf, however it leans.
		const FVector Base = bHangs ? Position - Rotation.GetUpVector() * Height : Position - Up * (Height * Sink + 1.f);
		const FTransform Place(Rotation, Base, FVector(Scale * Width, Scale * Width, Scale));
		const bool bAside = (bClearView || bThrough) && (Slot.Layer == static_cast<uint8>(EEvoFloraLayer::Canopy) || Slot.Layer == static_cast<uint8>(EEvoFloraLayer::Understory) || Type.Anchor == EEvoFloraAnchor::TreeCrown)
			&& BlocksView(Place.TransformPosition(Model.Heart), Model.Reach * Scale * Width);
		if (Slot.Layer == static_cast<uint8>(EEvoFloraLayer::Canopy) && Slot.Scale >= 0.75f)
		{
			Woods[Cell].Add({ Model.Perch ? Place.TransformPosition(*Model.Perch) : Base + Rotation.GetUpVector() * (Height * 0.89f), Base, Place, MeshIndex, bAside });
		}
		if (bAside)
		{
			continue;
		}
		Out.Instances[MeshIndex].Emplace(Place.ToMatrixWithScale());

		FLinearColor Color;
		const float Variation = 0.9f + 0.2f * FMath::Frac(Slot.Yaw * 3.7f);
		switch (Type.Tint)
		{
		case EEvoFloraTint::Leaves:
		{
			Color = FMath::Lerp(Flora->DryLeafColor, Flora->LushLeafColor, FMath::Clamp(Food * 1.3f, 0.f, 1.f));
			Color = FMath::Lerp(Color, Flora->ColdLeafColor, FMath::Clamp((8.f - Temperature) / 16.f, 0.f, 1.f));
			Color = FMath::Lerp(Color, Flora->HotLeafColor, FMath::Clamp((Temperature - 28.f) / 12.f, 0.f, 1.f));
			// Each plant its own shade: brighter or darker, a little yellower or bluer (a lively canopy).
			const float Shade = FMath::Frac(Slot.Pick * 91.7f) * 2.f - 1.f;
			const float Hue = FMath::Frac(Slot.Yaw * 5.3f + Slot.SizeJitter * 0.37f) * 2.f - 1.f;
			Color *= 1.f + LeafVariation * Shade;
			Color.R *= 1.f + LeafVariation * 1.6f * Hue;
			Color.B *= 1.f - LeafVariation * 1.2f * Hue;
			break;
		}
		case EEvoFloraTint::Flowers:
			Color = Flora->FlowerColors.Num() > 0 ? Flora->FlowerColors[FMath::Min(FMath::FloorToInt(Slot.Pick * 7919.f) % Flora->FlowerColors.Num(), Flora->FlowerColors.Num() - 1)] : Type.FixedColor;
			break;
		case EEvoFloraTint::Ground:
			Color = (BiomeSet && Altitude >= 0.f) ? BiomeSet->Get(static_cast<EEvoBiome>(Biomes[Cell])).BareColor * 0.85f * Variation : Type.FixedColor * Variation;
			break;
		case EEvoFloraTint::Fixed:
		default:
			Color = Type.FixedColor * Variation;
			break;
		}
		if (bRipeness)
		{
			// An eaten plant fades to bare stalks or stripped twigs, and ripens again as its stock grows back.
			Color = FMath::Lerp(Type.DepletedColor * Variation, Color, FMath::SmoothStep(0.f, 1.f, Ripeness));
		}
		TArray<float>& Data = Out.CustomData[MeshIndex];
		Data.Add(Color.R);
		Data.Add(Color.G);
		Data.Add(Color.B);
		// The point of the wind map it reads.
		Data.Add(static_cast<float>(Cell));
	}
	});
}
