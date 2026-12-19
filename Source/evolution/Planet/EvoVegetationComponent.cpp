// Evolution — instanced vegetation.

#include "Planet/EvoVegetationComponent.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"

UEvoVegetationComponent::UEvoVegetationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UEvoVegetationComponent::SetMeshes(UInstancedStaticMeshComponent* InPines, UInstancedStaticMeshComponent* InRoundTrees, UInstancedStaticMeshComponent* InBushes)
{
	Pines = InPines;
	RoundTrees = InRoundTrees;
	Bushes = InBushes;
}

AEvoPlanet* UEvoVegetationComponent::GetPlanet() const
{
	return Cast<AEvoPlanet>(GetOwner());
}

void UEvoVegetationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Simulation || !Simulation->HasWorld() || !Pines || !RoundTrees || !Bushes)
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
	const AEvoPlanet* Planet = GetPlanet();
	const FEvoHexGrid& Grid = *Planet->GetGrid();
	FRandomStream Rng(Grid.Num() * 31 + 7);

	Slots.Reset(Grid.Num() * SlotsPerCell);
	for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
	{
		const TConstArrayView<int32> Corners = Grid.GetCellCorners(Cell);
		for (int32 S = 0; S < SlotsPerCell; ++S)
		{
			FSlot& Slot = Slots.AddDefaulted_GetRef();
			Slot.Cell = Cell;
			const int32 K = Rng.RandRange(0, Corners.Num() - 1);
			Slot.CornerA = Corners[K];
			Slot.CornerB = Corners[(K + 1) % Corners.Num()];

			// Uniform point in the facet, pulled towards its centroid to stay inside the cell.
			float R1 = Rng.FRand(), R2 = Rng.FRand();
			if (R1 + R2 > 1.f) { R1 = 1.f - R1; R2 = 1.f - R2; }
			const FVector3f Bary(1.f - R1 - R2, R1, R2);
			Slot.Barycentric = FMath::Lerp(Bary, FVector3f(0.6f, 0.2f, 0.2f), 0.35f);
			Slot.Yaw = Rng.FRandRange(0.f, 2.f * PI);
			Slot.SizeJitter = Rng.FRandRange(0.75f, 1.25f);
			Slot.Threshold = (S + Rng.FRandRange(0.15f, 0.85f)) / SlotsPerCell * 0.85f + 0.05f;
		}
	}

	const int32 Count = Slots.Num();
	const FTransform Hidden(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	PineTransforms.Init(Hidden, Count);
	RoundTransforms.Init(Hidden, Count);
	BushTransforms.Init(Hidden, Count);
	PineData.Init(0.f, Count * 3);
	RoundData.Init(0.f, Count * 3);
	BushData.Init(0.f, Count * 3);

	for (UInstancedStaticMeshComponent* Ism : { Pines.Get(), RoundTrees.Get(), Bushes.Get() })
	{
		Ism->ClearInstances();
		Ism->SetNumCustomDataFloats(3);
		Ism->AddInstances(PineTransforms, false);
	}
}

void UEvoVegetationComponent::UpdateSlots(float DeltaTime)
{
	const AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet->GetSimulation();
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const TArray<float>& Altitudes = Simulation->GetAltitudes();
	const TArray<float>& Temperatures = Simulation->GetTemperatures();
	const TArray<float>& Biomass = Simulation->GetBiomass();
	const TArray<uint8>& Biomes = Simulation->GetBiomes();
	const float MaxB = Simulation->GetMaxBiomass();
	const float Spacing = Planet->GetCellSpacing();

	CornerRadius.SetNumUninitialized(Grid.NumCorners());
	for (int32 Corner = 0; Corner < Grid.NumCorners(); ++Corner)
	{
		const FIntVector& Cells = Grid.GetCornerCells(Corner);
		CornerRadius[Corner] = (Planet->AltitudeToRadius(Altitudes[Cells.X]) + Planet->AltitudeToRadius(Altitudes[Cells.Y]) + Planet->AltitudeToRadius(Altitudes[Cells.Z])) / 3.f;
	}

	const FTransform Hidden(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	const float Step = GrowthSpeed * DeltaTime;

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		FSlot& Slot = Slots[Index];
		const int32 Cell = Slot.Cell;
		const float Food = Biomass[Cell] / MaxB;
		const float Temperature = Temperatures[Cell];

		ESlotType Desired = ESlotType::None;
		float Coverage = 0.f;
		const bool bTreeSlot = (Index % 3) != 1;
		switch (static_cast<EEvoBiome>(Biomes[Cell]))
		{
		case EEvoBiome::Forest:		Desired = Temperature < PineTemperature ? ESlotType::Pine : ESlotType::Round; Coverage = 1.3f; break;
		case EEvoBiome::Plain:		Desired = (bTreeSlot && Food > 0.55f) ? (Temperature < PineTemperature ? ESlotType::Pine : ESlotType::Round) : ESlotType::Bush; Coverage = 0.95f; break;
		case EEvoBiome::Tundra:		Desired = ESlotType::Pine; Coverage = 0.8f; break;
		case EEvoBiome::Mountain:	Desired = ESlotType::Pine; Coverage = 0.45f; break;
		case EEvoBiome::Coast:		Desired = ESlotType::Bush; Coverage = 0.75f; break;
		case EEvoBiome::Desert:		Desired = ESlotType::Bush; Coverage = 0.35f; break;
		default:					break;
		}
		const bool bVisible = Desired != ESlotType::None && Altitudes[Cell] >= 0.f && Food * Coverage >= Slot.Threshold;

		// Change species only once the old plant has withered away.
		if (Desired != Slot.Type)
		{
			if (Slot.Scale > 0.02f)
			{
				Slot.Scale = FMath::Max(0.f, Slot.Scale - Step * 1.5f);
			}
			else
			{
				Slot.Type = Desired;
				Slot.Scale = 0.f;
			}
		}
		else
		{
			Slot.Scale = FMath::FInterpConstantTo(Slot.Scale, bVisible ? 1.f : 0.f, DeltaTime, GrowthSpeed);
		}

		PineTransforms[Index] = Hidden;
		RoundTransforms[Index] = Hidden;
		BushTransforms[Index] = Hidden;
		if (Slot.Type == ESlotType::None || Slot.Scale <= 0.001f)
		{
			continue;
		}

		// Position on the facet (exact terrain height).
		const FVector DirC = FVector(Grid.GetCellCenter(Cell));
		const FVector DirA = FVector(Grid.GetCorner(Slot.CornerA));
		const FVector DirB = FVector(Grid.GetCorner(Slot.CornerB));
		const FVector3f& W = Slot.Barycentric;
		const FVector Position = DirC * Planet->AltitudeToRadius(Altitudes[Cell]) * W.X + DirA * CornerRadius[Slot.CornerA] * W.Y + DirB * CornerRadius[Slot.CornerB] * W.Z;
		const FVector Up = Position.GetSafeNormal();
		const FQuat Rotation = FQuat(Up, Slot.Yaw) * FRotationMatrix::MakeFromZ(Up).ToQuat();
		const float Eased = Slot.Scale * Slot.Scale * (3.f - 2.f * Slot.Scale);
		const float BaseSize = (Slot.Type == ESlotType::Bush ? BushSize : TreeSize) * Spacing / MeshHeight;
		const FTransform Transform(Rotation, Position - Up * 3.f, FVector(BaseSize * Slot.SizeJitter * Eased));

		// Leaf colour: dry to lush with biomass, darker in the cold, yellower in the heat.
		FLinearColor Leaf = FMath::Lerp(DryLeafColor, LushLeafColor, FMath::Clamp(Food * 1.3f, 0.f, 1.f));
		Leaf = FMath::Lerp(Leaf, ColdLeafColor, FMath::Clamp((8.f - Temperature) / 16.f, 0.f, 1.f));
		Leaf = FMath::Lerp(Leaf, HotLeafColor, FMath::Clamp((Temperature - 28.f) / 12.f, 0.f, 1.f));
		Leaf *= 0.9f + 0.2f * FMath::Frac(Slot.Yaw * 3.7f);

		TArray<float>* Data = nullptr;
		switch (Slot.Type)
		{
		case ESlotType::Pine:	PineTransforms[Index] = Transform; Data = &PineData; break;
		case ESlotType::Round:	RoundTransforms[Index] = Transform; Data = &RoundData; break;
		case ESlotType::Bush:	BushTransforms[Index] = Transform; Data = &BushData; break;
		default: break;
		}
		if (Data)
		{
			(*Data)[Index * 3 + 0] = Leaf.R;
			(*Data)[Index * 3 + 1] = Leaf.G;
			(*Data)[Index * 3 + 2] = Leaf.B;
		}
	}

	const int32 Last = Slots.Num() - 1;
	if (Last < 0)
	{
		return;
	}
	Pines->BatchUpdateInstancesTransforms(0, PineTransforms, false, false, true);
	RoundTrees->BatchUpdateInstancesTransforms(0, RoundTransforms, false, false, true);
	Bushes->BatchUpdateInstancesTransforms(0, BushTransforms, false, false, true);
	Pines->SetCustomData(0, Last, PineData, true);
	RoundTrees->SetCustomData(0, Last, RoundData, true);
	Bushes->SetCustomData(0, Last, BushData, true);
}
