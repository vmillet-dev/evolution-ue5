// Evolution — decorative flora.

#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Ecology/EvoFoodResource.h"
#include "Components/InstancedStaticMeshComponent.h"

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
		Ism->SetCustomData(0, Current - 1, Data, true);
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
	Super::OnUnregister();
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

	// One instanced mesh per flora type.
	for (UInstancedStaticMeshComponent* Ism : TypeMeshes)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	TypeMeshes.Reset();
	Types.Reset();
	Types.SetNum(Flora->Types.Num());
	for (TArray<int32>& Candidates : LayerTypes)
	{
		Candidates.Reset();
	}
	for (int32 TypeIndex = 0; TypeIndex < Flora->Types.Num(); ++TypeIndex)
	{
		const FEvoFloraType& Type = Flora->Types[TypeIndex];
		if (!Type.Mesh)
		{
			continue;
		}
		UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(Planet, NAME_None, RF_Transient);
		Ism->SetupAttachment(Planet->GetRootComponent());
		Ism->SetStaticMesh(Type.Mesh);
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
		Types[TypeIndex].Ism = Ism;
		Types[TypeIndex].Food = Type.FoodResource.IsNone() ? INDEX_NONE : Planet->GetSimulation()->FindFood(Type.FoodResource);
		TypeMeshes.Add(Ism);
		LayerTypes[static_cast<int32>(Type.Layer)].Add(TypeIndex);
	}

	// Slots: stable random positions inside each cell.
	FRandomStream Rng(Grid.Num() * 31 + 7);
	Slots.Reset();
	for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
	{
		const TConstArrayView<int32> Corners = Grid.GetCellCorners(Cell);
		for (int32 Layer = 0; Layer < static_cast<int32>(EEvoFloraLayer::Count); ++Layer)
		{
			const int32 Count = LayerTypes[Layer].Num() > 0 ? Flora->SlotsPerLayer[Layer] : 0;
			for (int32 S = 0; S < Count; ++S)
			{
				FSlot& Slot = Slots.AddDefaulted_GetRef();
				Slot.Cell = Cell;
				Slot.Layer = static_cast<uint8>(Layer);
				const int32 K = Rng.RandRange(0, Corners.Num() - 1);
				Slot.CornerA = Corners[K];
				Slot.CornerB = Corners[(K + 1) % Corners.Num()];

				// Uniform point in the facet, pulled towards the cell centre to stay inside the cell.
				float R1 = Rng.FRand(), R2 = Rng.FRand();
				if (R1 + R2 > 1.f) { R1 = 1.f - R1; R2 = 1.f - R2; }
				const FVector3f Bary(1.f - R1 - R2, R1, R2);
				Slot.Barycentric = FMath::Lerp(Bary, FVector3f(0.6f, 0.2f, 0.2f), Layer == static_cast<int32>(EEvoFloraLayer::Canopy) ? 0.35f : 0.12f);
				Slot.Yaw = Rng.FRandRange(0.f, 2.f * PI);
				Slot.Tilt = FVector2f(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f));
				Slot.SizeJitter = Rng.FRand();
				Slot.Threshold = (S + Rng.FRandRange(0.15f, 0.85f)) / FMath::Max(1, Count) * 0.85f + 0.05f;
				Slot.Pick = Rng.FRand();
			}
		}
	}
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
	if (!Crowns.IsValidIndex(Cell) || Crowns[Cell].IsEmpty())
	{
		return false;
	}
	double Best = UE_BIG_NUMBER;
	for (const FVector& Crown : Crowns[Cell])
	{
		const double Distance = FVector::DistSquared(Crown, Position);
		if (Distance < Best)
		{
			Best = Distance;
			OutCrown = Crown;
		}
	}
	return true;
}

void UEvoVegetationComponent::UpdateSlots(float DeltaTime)
{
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

	CornerRadius.SetNumUninitialized(Grid.NumCorners());
	for (int32 Corner = 0; Corner < Grid.NumCorners(); ++Corner)
	{
		const FIntVector& Cells = Grid.GetCornerCells(Corner);
		CornerRadius[Corner] = (Planet->AltitudeToRadius(Altitudes[Cells.X]) + Planet->AltitudeToRadius(Altitudes[Cells.Y]) + Planet->AltitudeToRadius(Altitudes[Cells.Z])) / 3.f;
	}

	for (FTypeRuntime& Type : Types)
	{
		Type.Transforms.Reset();
		Type.CustomData.Reset();
	}

	const float Step = GrowthSpeed * DeltaTime;
	Crowns.SetNum(Grid.Num());
	for (auto& CellCrowns : Crowns) { CellCrowns.Reset(); }
	for (FSlot& Slot : Slots)
	{
		const int32 Cell = Slot.Cell;
		const float Altitude = Altitudes[Cell];
		const float Temperature = Temperatures[Cell];
		const float Food = Biomass[Cell] / MaxB;

		int32 Desired = ChooseType(Slot, Biomes[Cell], Temperature, Altitude);
		// Coast and plain take precedence over forest in some cells. A usable canopy still needs trees.
		if (Desired == INDEX_NONE && Slot.Layer == static_cast<uint8>(EEvoFloraLayer::Canopy) && Simulation->HasCanopy(Cell))
		{
			Desired = ChooseType(Slot, static_cast<uint8>(EEvoBiome::Forest), Temperature, Altitude);
		}
		bool bVisible = false;
		if (Desired != INDEX_NONE)
		{
			const FEvoFloraType& Type = Flora->Types[Desired];
			// Trees show the simulation's tree cover (where the canopy is), remains a food resource (carcasses), other plants the grass.
			const int32 FoodResource = Types[Desired].Food;
			float Growth = Type.Layer == EEvoFloraLayer::Canopy && Trees.IsValidIndex(Cell) ? Trees[Cell] : Food;
			if (const UEvoFoodResource* Resource = Simulation->GetFood(FoodResource))
			{
				Growth = Simulation->GetFoodAmount(FoodResource, Cell) / Resource->GetDisplayMax();
			}
			const float Presence = (Type.bFollowsPlants || FoodResource != INDEX_NONE) ? Growth * Type.Density : Type.Density;
			bVisible = Presence >= Slot.Threshold;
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

		if (Slot.Type == INDEX_NONE || Slot.Scale <= 0.001f || !Types[Slot.Type].Ism.IsValid())
		{
			continue;
		}
		const FEvoFloraType& Type = Flora->Types[Slot.Type];

		// Position on the facet (exact terrain height).
		const FVector DirC = FVector(Grid.GetCellCenter(Cell));
		const FVector DirA = FVector(Grid.GetCorner(Slot.CornerA));
		const FVector DirB = FVector(Grid.GetCorner(Slot.CornerB));
		const FVector3f& W = Slot.Barycentric;
		const FVector Position = DirC * Planet->AltitudeToRadius(Altitude) * W.X + DirA * CornerRadius[Slot.CornerA] * W.Y + DirB * CornerRadius[Slot.CornerB] * W.Z;
		const FVector Up = Position.GetSafeNormal();
		const FQuat Upright = FRotationMatrix::MakeFromZ(Up).ToQuat();
		const FQuat Tilt = FQuat(FVector(Slot.Tilt.X, Slot.Tilt.Y, 0.f).GetSafeNormal(), FMath::DegreesToRadians(Type.TiltDegrees * Slot.Tilt.Size()));
		const FQuat Rotation = Upright * Tilt * FQuat(FVector::UpVector, Slot.Yaw);
		const float Eased = Slot.Scale * Slot.Scale * (3.f - 2.f * Slot.Scale);
		const float Height = Type.Size * Spacing * FMath::Lerp(Type.SizeJitter.X, Type.SizeJitter.Y, Slot.SizeJitter) * Eased;
		const float Scale = Height / FMath::Max(Type.MeshHeight, 1.f);

		FTypeRuntime& Runtime = Types[Slot.Type];
		const FVector Base = Position - Up * (Height * Type.Sink + 1.f);
		Runtime.Transforms.Add(FTransform(Rotation, Base, FVector(Scale)));
		if (Slot.Layer == static_cast<uint8>(EEvoFloraLayer::Canopy) && Slot.Scale >= 0.75f)
		{
			Crowns[Cell].Add(Base + Rotation.GetUpVector() * (Height * 0.89f));
		}

		FLinearColor Color;
		const float Variation = 0.9f + 0.2f * FMath::Frac(Slot.Yaw * 3.7f);
		switch (Type.Tint)
		{
		case EEvoFloraTint::Leaves:
			Color = FMath::Lerp(Flora->DryLeafColor, Flora->LushLeafColor, FMath::Clamp(Food * 1.3f, 0.f, 1.f));
			Color = FMath::Lerp(Color, Flora->ColdLeafColor, FMath::Clamp((8.f - Temperature) / 16.f, 0.f, 1.f));
			Color = FMath::Lerp(Color, Flora->HotLeafColor, FMath::Clamp((Temperature - 28.f) / 12.f, 0.f, 1.f));
			Color *= Variation;
			break;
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
		Runtime.CustomData.Add(Color.R);
		Runtime.CustomData.Add(Color.G);
		Runtime.CustomData.Add(Color.B);
		Runtime.CustomData.Add(1.f);
	}

	for (FTypeRuntime& Type : Types)
	{
		if (UInstancedStaticMeshComponent* Ism = Type.Ism.Get())
		{
			EvoVegetationPrivate::Sync(Ism, Type.Transforms, Type.CustomData);
		}
	}
}
