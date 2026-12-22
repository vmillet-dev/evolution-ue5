// Evolution — decorative flora.

#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoCellParticlesComponent.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Ecology/EvoFoodResource.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Async/ParallelFor.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

namespace EvoVegetationPrivate
{
	static const FTransform HiddenTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);

	static void Sync(UInstancedStaticMeshComponent* Ism, const TArray<FTransform>& Transforms, const TArray<float>& CustomData)
	{
		const int32 Desired = Transforms.Num();
		int32 Current = Ism->GetInstanceCount();
		if (Current > Desired * 2 + 512)
		{
			Ism->ClearInstances();
			Current = 0;
		}
		if (Current < Desired)
		{
			TArray<FTransform> Extra;
			Extra.Init(HiddenTransform, Desired - Current + 64);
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
			Full.Add(HiddenTransform);
		}
		Ism->BatchUpdateInstancesTransforms(0, Full, false, false, true);

		TArray<float> Data;
		Data.Reserve(Current * 4);
		Data.Append(CustomData);
		Data.SetNumZeroed(Current * 4);
		// UE already queues the instance update. Recreating the primitive discards its render history.
		Ism->SetCustomData(0, Current - 1, Data, false);
	}
}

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

int32 UEvoVegetationComponent::GetDrawnInstances(int32 TypeIndex) const
{
	if (!Types.IsValidIndex(TypeIndex))
	{
		return 0;
	}
	int32 Count = 0;
	for (int32 M = Types[TypeIndex].FirstMesh; M < Types[TypeIndex].FirstMesh + Types[TypeIndex].NumMeshes; ++M)
	{
		Count += Meshes[M].Transforms.Num();
	}
	return Count;
}

void UEvoVegetationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld() || !Flora)
	{
		return;
	}

	if (BuiltWorldGeneration != Simulation->GetWorldGeneration())
	{
		BuiltWorldGeneration = Simulation->GetWorldGeneration();
		BuildSlots();
		UpdateSlots(10.f);
		return;
	}

	Timer -= DeltaTime;
	if (Timer <= 0.f)
	{
		UpdateSlots(UpdateInterval - Timer);
		Timer = UpdateInterval;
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
			UInstancedStaticMeshComponent* Ism = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::Flora, bAffectIndirectLighting);
			Ism->SetupAttachment(Planet->GetRootComponent());
			Ism->SetStaticMesh(Model);
			if (Type.Material)
			{
				Ism->SetMaterial(0, Type.Material);
			}
			Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Ism->SetGenerateOverlapEvents(false);
			Ism->SetCanEverAffectNavigation(false);
			Ism->SetCastShadow(Type.bCastShadow);
			Ism->NumCustomDataFloats = 4;
			if (Type.CullDistance > 0.f)
			{
				Ism->SetCullDistances(0, FMath::RoundToInt(Type.CullDistance));
			}
			Ism->RegisterComponent();
			Meshes.AddDefaulted_GetRef().Ism = Ism;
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
	const int32 NumChunks = FMath::Clamp(FPlatformMisc::NumberOfCoresIncludingHyperthreads(), 1, 16);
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

bool UEvoVegetationComponent::IsEligible(const FEvoFloraType& Type, uint8 Biome, float Temperature, float Altitude) const
{
	const bool bWater = Altitude < 0.f;
	const bool bAquatic = Type.Layer == EEvoFloraLayer::Aquatic || Type.Anchor == EEvoFloraAnchor::WaterSurface;
	return bAquatic == bWater && Biome < EvoBiomeCount && Type.BiomeWeights[Biome] > 0.f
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
		if (bAquatic == bWater && Biome < EvoBiomeCount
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
	if (!Crowns.IsValidIndex(Cell) || Crowns[Cell].IsEmpty())
	{
		return false;
	}
	double Best = UE_BIG_NUMBER;
	for (int32 Index = 0; Index < Crowns[Cell].Num(); ++Index)
	{
		const FVector& Crown = Crowns[Cell][Index];
		const double Distance = FVector::DistSquared(Crown, Position);
		if (Distance < Best)
		{
			Best = Distance;
			OutCrown = Crown;
			OutBase = CrownBases.IsValidIndex(Cell) && CrownBases[Cell].IsValidIndex(Index) ? CrownBases[Cell][Index] : Crown;
		}
	}
	return true;
}

void UEvoVegetationComponent::UpdateSlots(float DeltaTime)
{
	const double StartSeconds = FPlatformTime::Seconds();
	ON_SCOPE_EXIT { LastUpdateMs = static_cast<float>((FPlatformTime::Seconds() - StartSeconds) * 1000.0); };
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet->GetSimulation();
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
	const float Margin = ShoreMargin * Spacing;

	for (FMeshRuntime& Mesh : Meshes)
	{
		Mesh.Transforms.Reset();
		Mesh.CustomData.Reset();
	}

	// Food stocks and what each cell could grow, read once per update for the foods shown.
	const TArray<FEvoPlanting>& Plantings = Simulation->GetPlantings();
	const int32 FirstPlanting = Simulation->GetNumFoods();
	const int32 NumFoods = FirstPlanting + Plantings.Num();
	FoodStockRatio.SetNum(NumFoods);
	FoodPotentialRatio.SetNum(NumFoods);
	for (int32 F = 0; F < NumFoods; ++F)
	{
		FoodStockRatio[F].Reset();
		FoodPotentialRatio[F].Reset();
	}
	for (const FTypeRuntime& Type : Types)
	{
		const int32 F = Type.Food;
		if (F == INDEX_NONE || !FoodStockRatio.IsValidIndex(F) || FoodStockRatio[F].Num() == Grid.Num())
		{
			continue;
		}
		if (F >= FirstPlanting)
		{
			const TArray<float>& Cover = Plantings[F - FirstPlanting].Cover;
			FoodStockRatio[F] = Cover;
			FoodStockRatio[F].SetNumZeroed(Grid.Num());
			FoodPotentialRatio[F].Init(1.f, Grid.Num());
			continue;
		}
		const float DisplayMax = Simulation->GetFoodDisplayMax(F);
		FoodStockRatio[F].SetNumUninitialized(Grid.Num());
		FoodPotentialRatio[F].SetNumUninitialized(Grid.Num());
		for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
		{
			FoodStockRatio[F][Cell] = Simulation->GetFoodAmount(F, Cell) / DisplayMax;
			FoodPotentialRatio[F][Cell] = Simulation->GetFoodPotential(F, Cell) / DisplayMax;
		}
	}
	const float WaterRadius = Planet->GetWaterRadius();

	// Following a creature: what stands between the camera and the animal steps aside (rendering only).
	bool bClearView = false;
	FVector ClearFrom = FVector::ZeroVector, ClearTo = FVector::ZeroVector;
	const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const AEvoOrbitCameraPawn* Pawn = Controller ? Cast<AEvoOrbitCameraPawn>(Controller->GetPawn()) : nullptr;
	FVector Followed;
	if (Pawn && Pawn->IsFollowing() && Controller->PlayerCameraManager && Planet->GetCreatureLocation(Pawn->GetFollowedCreature(), Followed))
	{
		bClearView = ClearViewRadius > 0.f;
		ClearFrom = Planet->GetActorTransform().InverseTransformPosition(Controller->PlayerCameraManager->GetCameraLocation());
		ClearTo = Planet->GetActorTransform().InverseTransformPosition(Followed);
	}
	const float ClearRadius = ClearViewRadius * Spacing;
	auto BlocksView = [&](const FVector& Point)
	{
		const FVector Segment = ClearTo - ClearFrom;
		const float T = FMath::Clamp(((Point - ClearFrom) | Segment) / FMath::Max(Segment.SizeSquared(), 1.f), 0.f, 1.f);
		return T < 0.98f && FVector::DistSquared(Point, ClearFrom + Segment * T) < FMath::Square(ClearRadius)
			&& FVector::DistSquared(Point, ClearTo) > FMath::Square(0.22f * Spacing);
	};

	const float Step = GrowthSpeed * DeltaTime;
	Crowns.SetNum(Grid.Num());
	for (auto& CellCrowns : Crowns) { CellCrowns.Reset(); }
	CrownBases.SetNum(Grid.Num());
	for (auto& CellBases : CrownBases) { CellBases.Reset(); }
	TArray<bool, TInlineAllocator<64>> TypeActive;
	TypeActive.SetNum(Types.Num());
	for (int32 T = 0; T < Types.Num(); ++T)
	{
		TypeActive[T] = Types[T].NumMeshes > 0;
	}

	// Fixed ranges of whole cells, processed in parallel; outputs are joined in range order so instances keep their order.
	ChunkOutputs.SetNum(ChunkStarts.Num() > 0 ? ChunkStarts.Num() - 1 : 0);
	ParallelFor(ChunkOutputs.Num(), [&](int32 Chunk)
	{
	FChunkOutput& Out = ChunkOutputs[Chunk];
	Out.Transforms.SetNum(Meshes.Num());
	Out.CustomData.SetNum(Meshes.Num());
	for (int32 M = 0; M < Meshes.Num(); ++M)
	{
		Out.Transforms[M].Reset();
		Out.CustomData[M].Reset();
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
			Desired = IsEligible(Flora->Types[Slot.FixedType], Biomes[Cell], Temperature, Altitude) ? Slot.FixedType : INDEX_NONE;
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
			if (Type.Anchor == EEvoFloraAnchor::TreeCrown && Crowns[Cell].IsEmpty())
			{
				Growth = 0.f;
			}
			const float Presence = bFollows ? Growth * Type.Density : Type.Density;
			bVisible = Presence >= Slot.Threshold;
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
		const bool bRipeness = Slot.Type == Desired && Types[Slot.Type].Food != INDEX_NONE && Type.FoodDisplay == EEvoFoodDisplay::Ripeness;

		// Position on the rendered ground (smooth terrain surface), on the sea surface or around a tree crown.
		const FVector3f& W = Slot.Barycentric;
		const FVector Dir = (FVector(Grid.GetCellCenter(Cell)) * W.X + FVector(Grid.GetCorner(Slot.CornerA)) * W.Y + FVector(Grid.GetCorner(Slot.CornerB)) * W.Z).GetSafeNormal();
		if (Slot.GroundVersion != SurfaceVersion)
		{
			Slot.GroundRadius = Planet->GetSurfaceRadius(Dir, Cell);
			Slot.GroundVersion = SurfaceVersion;
		}
		FVector Position = Dir * Slot.GroundRadius;
		float Sink = Type.Sink;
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
			if (Crowns[Cell].IsEmpty())
			{
				continue;
			}
			const FVector& Crown = Crowns[Cell][FMath::Min(FMath::FloorToInt(Slot.Pick * Crowns[Cell].Num()), Crowns[Cell].Num() - 1)];
			const FVector CrownUp = Crown.GetSafeNormal();
			const FVector Side = FVector::CrossProduct(CrownUp, FMath::Abs(CrownUp.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
			const FVector Front = FVector::CrossProduct(CrownUp, Side);
			const float Spread = Type.AnchorSpread * Spacing;
			Position = Crown + (Side * Slot.Tilt.X + Front * Slot.Tilt.Y) * Spread - CrownUp * (0.35f * Spread * (1.f - Slot.Tilt.SizeSquared() * 0.5f));
			Sink = 0.f;
		}
		const FVector Up = Position.GetSafeNormal();
		const FQuat Upright = FRotationMatrix::MakeFromZ(Up).ToQuat();
		const FQuat Tilt = FQuat(FVector(Slot.Tilt.X, Slot.Tilt.Y, 0.f).GetSafeNormal(), FMath::DegreesToRadians(Type.TiltDegrees * Slot.Tilt.Size()));
		const FQuat Rotation = Upright * Tilt * FQuat(FVector::UpVector, Slot.Yaw);
		const float Eased = Slot.Scale * Slot.Scale * (3.f - 2.f * Slot.Scale);
		const float RipeScale = bRipeness ? FMath::Lerp(Type.DepletedScale, 1.f, Ripeness) : 1.f;
		// Young plants where they barely grow (thin woods, forest edges), tall ones where they thrive.
		const float GrowthScale = Slot.Type == Desired ? FMath::Lerp(1.f - Type.SizeFromGrowth, 1.f, DesiredGrowth) : 1.f;
		const float Height = Type.Size * Spacing * FMath::Lerp(Type.SizeJitter.X, Type.SizeJitter.Y, Slot.SizeJitter) * Eased * RipeScale * GrowthScale;
		const float Scale = Height / FMath::Max(Type.MeshHeight, 1.f);
		const float Width = FMath::Lerp(Type.WidthJitter.X, Type.WidthJitter.Y, Slot.WidthPick);
		const FTypeRuntime& Runtime = Types[Slot.Type];
		const int32 MeshIndex = Runtime.FirstMesh + FMath::Min(FMath::FloorToInt(Slot.VariantPick * Runtime.NumMeshes), Runtime.NumMeshes - 1);

		const FVector Base = Position - Up * (Height * Sink + 1.f);
		if (Slot.Layer == static_cast<uint8>(EEvoFloraLayer::Canopy) && Slot.Scale >= 0.75f)
		{
			Crowns[Cell].Add(Base + Rotation.GetUpVector() * (Height * 0.89f));
			CrownBases[Cell].Add(Base);
		}
		if (bClearView && (Slot.Layer == static_cast<uint8>(EEvoFloraLayer::Canopy) || Slot.Layer == static_cast<uint8>(EEvoFloraLayer::Understory) || Type.Anchor == EEvoFloraAnchor::TreeCrown)
			&& BlocksView(Base + Up * (Height * 0.6f)))
		{
			continue;
		}
		Out.Transforms[MeshIndex].Add(FTransform(Rotation, Base, FVector(Scale * Width, Scale * Width, Scale)));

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
		Data.Add(1.f);
	}
	});
	for (const FChunkOutput& Out : ChunkOutputs)
	{
		for (int32 M = 0; M < Meshes.Num() && M < Out.Transforms.Num(); ++M)
		{
			Meshes[M].Transforms.Append(Out.Transforms[M]);
			Meshes[M].CustomData.Append(Out.CustomData[M]);
		}
	}

	const double SyncStart = FPlatformTime::Seconds();
	LastLoopMs = static_cast<float>((SyncStart - StartSeconds) * 1000.0);
	for (FMeshRuntime& Mesh : Meshes)
	{
		if (UInstancedStaticMeshComponent* Ism = Mesh.Ism.Get())
		{
			EvoVegetationPrivate::Sync(Ism, Mesh.Transforms, Mesh.CustomData);
		}
	}
}
