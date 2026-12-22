// Evolution — dense ground cover near the camera.

#include "Planet/EvoGroundCoverComponent.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "Planet/EvoVegetationComponent.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Planet/EvoInstancedMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Async/ParallelFor.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

namespace EvoGroundCoverPrivate
{
	static const FTransform HiddenTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);

	static uint32 Mix(uint32 X)
	{
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return X;
	}

	/** Stable random numbers of an item: the same cell, type and index always give the same plant at the same place. */
	struct FItemRandom
	{
		uint32 Seed;
		float operator()(uint32 Channel) const { return float(Mix(Seed + Channel * 0x9E3779B9u) & 0xFFFFFF) / float(0xFFFFFF); }
	};

	static float SmoothStep(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / FMath::Max(B - A, 1e-4f), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	/** Same as the vegetation: grow the instance buffers, hide the unused instances, write transforms and colours in batch. */
	static void Sync(UInstancedStaticMeshComponent* Ism, const TArray<FTransform>& Transforms, const TArray<float>& CustomData)
	{
		const int32 Desired = Transforms.Num();
		int32 Current = Ism->GetInstanceCount();
		if (Current > Desired * 2 + 1024)
		{
			Ism->ClearInstances();
			Current = 0;
		}
		if (Current < Desired)
		{
			TArray<FTransform> Extra;
			Extra.Init(HiddenTransform, Desired - Current + 256);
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
		Ism->SetCustomData(0, Current - 1, Data, false);
	}
}

UEvoGroundCoverComponent::UEvoGroundCoverComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

AEvoPlanet* UEvoGroundCoverComponent::GetPlanet() const
{
	return Cast<AEvoPlanet>(GetOwner());
}

void UEvoGroundCoverComponent::OnUnregister()
{
	DestroyMeshes();
	Super::OnUnregister();
}

void UEvoGroundCoverComponent::DestroyMeshes()
{
	for (UInstancedStaticMeshComponent* Ism : MeshComponents)
	{
		if (Ism)
		{
			Ism->DestroyComponent();
		}
	}
	MeshComponents.Reset();
	Meshes.Reset();
	TypeMeshes.Reset();
	bBuilt = false;
}

void UEvoGroundCoverComponent::BuildMeshes(const UEvoFloraSet& Flora)
{
	DestroyMeshes();
	AEvoPlanet* Planet = GetPlanet();
	for (const FEvoGroundCoverType& Type : Flora.GroundCover)
	{
		FIntPoint& Range = TypeMeshes.Add_GetRef(FIntPoint(Meshes.Num(), 0));
		for (UStaticMesh* Model : Type.Meshes)
		{
			if (!Model)
			{
				continue;
			}
			UInstancedStaticMeshComponent* Ism = UEvoInstancedMeshComponent::Make(Planet, EEvoInstanceFamily::GroundCover, bAffectIndirectLighting);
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
			// Translucent items (spray) draw after the translucent sea they stand in.
			if (Type.Material && IsTranslucentBlendMode(Type.Material->GetBlendMode()))
			{
				Ism->TranslucencySortPriority = 1;
			}
			Ism->NumCustomDataFloats = 4;
			Ism->RegisterComponent();
			Meshes.AddDefaulted_GetRef().Ism = Ism;
			MeshComponents.Add(Ism);
			++Range.Y;
		}
	}
	BuiltFlora = &Flora;
}

void UEvoGroundCoverComponent::Clear()
{
	if (!bBuilt)
	{
		return;
	}
	for (FMeshRuntime& Mesh : Meshes)
	{
		if (UInstancedStaticMeshComponent* Ism = Mesh.Ism.Get())
		{
			Ism->ClearInstances();
		}
		Mesh.Transforms.Reset();
		Mesh.CustomData.Reset();
	}
	DrawnItems = 0;
	bBuilt = false;
}

void UEvoGroundCoverComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	const UEvoVegetationComponent* Vegetation = Planet ? Planet->GetVegetation() : nullptr;
	const UEvoFloraSet* Flora = Vegetation ? Vegetation->Flora.Get() : nullptr;
	const UEvoPlanetTerrainComponent* Terrain = Planet ? Planet->GetTerrain() : nullptr;
	if (!Simulation || !Simulation->HasWorld() || !Flora || Flora->GroundCover.IsEmpty() || !Terrain)
	{
		Clear();
		return;
	}
	if (BuiltFlora.Get() != Flora || BuiltWorldGeneration != Simulation->GetWorldGeneration())
	{
		BuildMeshes(*Flora);
		BuiltWorldGeneration = Simulation->GetWorldGeneration();
	}

	const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Controller || !Controller->PlayerCameraManager)
	{
		return;
	}
	const FTransform& PlanetTransform = Planet->GetActorTransform();
	const FVector Camera = PlanetTransform.InverseTransformPosition(Controller->PlayerCameraManager->GetCameraLocation());
	const FVector Forward = PlanetTransform.InverseTransformVectorNoScale(Controller->PlayerCameraManager->GetCameraRotation().Vector());
	const float Altitude = (Camera.Size() - Planet->GetWaterRadius()) / Planet->PlanetRadius;
	if (Altitude > Flora->GroundCoverMaxAltitude || Terrain->IsShowingHeatmap())
	{
		Clear();
		return;
	}

	// Centre of the area: the ground the camera looks at, pulled back towards the point right under the camera.
	const float Spacing = Planet->GetCellSpacing();
	const float Radius = Spacing * FMath::Lerp(Flora->GroundCoverRadius.X, Flora->GroundCoverRadius.Y, FMath::Clamp(Altitude / FMath::Max(Flora->GroundCoverMaxAltitude, 0.01f), 0.f, 1.f));
	const FVector Below = Camera.GetSafeNormal();
	FVector Look = Below;
	{
		const double R = Planet->GetWaterRadius();
		const double B = Camera | Forward;
		const double Disc = B * B - (Camera.SizeSquared() - R * R);
		if (Disc > 0.0 && -B - FMath::Sqrt(Disc) > 0.0)
		{
			Look = (Camera + Forward * (-B - FMath::Sqrt(Disc))).GetSafeNormal();
		}
	}
	const float MaxShift = 0.55f * Radius / Planet->PlanetRadius;
	const float Shift = FMath::Acos(FMath::Clamp(Below | Look, -1.0, 1.0));
	const FVector Center = (Below + (Look - Below) * (Shift > MaxShift ? MaxShift / Shift : 1.f)).GetSafeNormal();

	Timer -= DeltaTime;
	const bool bMoved = (Center - BuiltCenter).Size() * Planet->PlanetRadius > MoveThreshold * Radius || FMath::Abs(Radius - BuiltRadius) > MoveThreshold * Radius;
	if (bBuilt && !bMoved && Timer > 0.f)
	{
		return;
	}
	Timer = RefreshInterval;
	Rebuild(*Flora, Center, Radius);
}

void UEvoGroundCoverComponent::Rebuild(const UEvoFloraSet& Flora, const FVector& Center, float Radius)
{
	using namespace EvoGroundCoverPrivate;
	const double StartSeconds = FPlatformTime::Seconds();
	AEvoPlanet* Planet = GetPlanet();
	const UEvoSimulationSubsystem* Simulation = Planet->GetSimulation();
	const UEvoPlanetTerrainComponent* Terrain = Planet->GetTerrain();
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const TArray<float>& Altitudes = Simulation->GetAltitudes();
	const TArray<float>& Temperatures = Simulation->GetTemperatures();
	const TArray<float>& Biomass = Simulation->GetBiomass();
	const TArray<float>& Trees = Simulation->GetTreeCover();
	const TArray<uint8>& Biomes = Simulation->GetBiomes();
	const UEvoBiomeSet* BiomeSet = Simulation->GetBiomeSet();
	const float MaxB = FMath::Max(Simulation->GetMaxBiomass(), KINDA_SMALL_NUMBER);
	const float Spacing = Planet->GetCellSpacing();
	const float WaterRadius = Planet->GetWaterRadius();
	const float Relief = FMath::Max(Planet->PlanetRadius * Planet->ReliefHeight, 1.f);
	const int32 NumTypes = FMath::Min(Flora.GroundCover.Num(), TypeMeshes.Num());

	LastCell = Grid.FindNearestCell(FVector3f(Center), LastCell);
	TArray<int32> Cells;
	TArray<float> Weights;
	Grid.GatherCellsInRadius(LastCell, Radius / Spacing + 1.f, Cells, Weights);

	// Presence of each type in each cell (0..1), and the density scale that keeps the total under the budget.
	auto Presence = [&](const FEvoGroundCoverType& Type, int32 Cell)
	{
		const uint8 Biome = Biomes[Cell];
		const bool bShore = Type.Source == EEvoGroundCoverSource::Shore;
		const bool bAltitudeOk = bShore ? (Altitudes[Cell] >= Type.ShoreCellAltitude.X && Altitudes[Cell] <= Type.ShoreCellAltitude.Y) : Altitudes[Cell] >= 0.f;
		if (!bAltitudeOk || Biome >= EvoBiomeCount || Temperatures[Cell] < Type.TemperatureRange.X || Temperatures[Cell] > Type.TemperatureRange.Y)
		{
			return 0.f;
		}
		const float Grass = FMath::Clamp(Biomass[Cell] / MaxB, 0.f, 1.f);
		float Source = 1.f;
		switch (Type.Source)
		{
		case EEvoGroundCoverSource::Grass: Source = FMath::Clamp(Grass * 1.5f, 0.f, 1.f); break;
		case EEvoGroundCoverSource::Dryness: Source = 1.f - Grass; break;
		case EEvoGroundCoverSource::Trees: Source = Trees.IsValidIndex(Cell) ? FMath::Clamp(Trees[Cell], 0.f, 1.f) : 0.f; break;
		default: break;
		}
		return FMath::Clamp(Type.BiomeWeights[Biome] * Source, 0.f, 1.f);
	};
	float Expected = 0.f;
	for (const int32 Cell : Cells)
	{
		for (int32 T = 0; T < NumTypes; ++T)
		{
			// Shore candidates are mostly rejected (only those at the water line stay).
			const FEvoGroundCoverType& Type = Flora.GroundCover[T];
			Expected += Type.ItemsPerCell * Presence(Type, Cell) * (Type.Source == EEvoGroundCoverSource::Shore ? 0.1f : 1.f);
		}
	}
	// About half the candidates of the area survive the distance thinning.
	const float DensityScale = FMath::Min(1.f, Flora.MaxGroundCoverItems / FMath::Max(Expected * 0.5f, 1.f));

	struct FItem
	{
		int32 Mesh;
		FTransform Transform;
		FLinearColor Color;
	};
	TArray<TArray<FItem>> PerCell;
	PerCell.SetNum(Cells.Num());
	const FVector3f CenterF(Center);
	ParallelFor(Cells.Num(), [&](int32 Index)
	{
		const int32 Cell = Cells[Index];
		TArray<FItem>& Out = PerCell[Index];
		for (int32 T = 0; T < NumTypes; ++T)
		{
			const FEvoGroundCoverType& Type = Flora.GroundCover[T];
			const FIntPoint Range = TypeMeshes[T];
			const float P = Presence(Type, Cell);
			if (P <= 0.f || Range.Y <= 0)
			{
				continue;
			}
			const int32 Candidates = FMath::CeilToInt(Type.ItemsPerCell * DensityScale);
			for (int32 K = 0; K < Candidates; ++K)
			{
				const FItemRandom H{ Mix(uint32(Cell) * 2654435761u ^ Mix(uint32(T) * 40503u + uint32(K) * 9973u)) };
				const float Pick = H(0);
				if (Pick >= P)
				{
					continue;
				}
				FVector Position, Normal;
				FLinearColor Ground;
				if (!Terrain->SampleCell(Cell, H(1), H(2), H(3), Position, Normal, Ground))
				{
					break;
				}
				const float RadiusHere = Position.Size();
				const FVector Up = Position / FMath::Max(RadiusHere, 1.f);
				const float Distance = (FVector3f(Up) - CenterF).Size() * RadiusHere;
				if (Distance > Radius)
				{
					continue;
				}
				// Fewer items far from the centre, and they shrink into the ground at the edge.
				const float Keep = 1.f - (1.f - EdgeDensity) * SmoothStep(0.33f * Radius, Radius, Distance);
				if (Pick >= P * Keep)
				{
					continue;
				}
				const float Height01 = (RadiusHere - WaterRadius) / Relief;
				const bool bShore = Type.Source == EEvoGroundCoverSource::Shore;
				if (bShore)
				{
					// At the water line: the item stands on the sea surface, upright.
					if (Height01 < Type.ShoreBand.X || Height01 > Type.ShoreBand.Y)
					{
						continue;
					}
					Position = Up * FMath::Max(RadiusHere, WaterRadius);
					Normal = Up;
				}
				// Same limits as the terrain material: sand on the beaches, rock on steep slopes, snow in the cold.
				else if (Height01 < Flora.GroundCoverBeachHeight + (H(9) - 0.5f) * 0.01f || 1.f - (Normal | Up) > Flora.GroundCoverMaxSlope || Ground.A > Flora.GroundCoverMaxSnow)
				{
					continue;
				}
				const float Fade = 1.f - SmoothStep(0.8f * Radius, Radius, Distance);
				const float Height = Type.Size * Spacing * FMath::Lerp(Type.SizeJitter.X, Type.SizeJitter.Y, H(5)) * Fade;
				if (Height < 0.3f)
				{
					continue;
				}
				const FVector Align = bShore ? Up : FMath::Lerp(Up, Normal, AlignToGround).GetSafeNormal();
				const FVector2f Tilt(H(6) * 2.f - 1.f, H(7) * 2.f - 1.f);
				const FQuat Rotation = FRotationMatrix::MakeFromZ(Align).ToQuat()
					* FQuat(FVector(Tilt.X, Tilt.Y, 0.f).GetSafeNormal(), FMath::DegreesToRadians(Type.TiltDegrees * Tilt.Size() * 0.7f))
					* FQuat(FVector::UpVector, H(4) * 2.f * PI);
				const float Scale = Height / FMath::Max(Type.MeshHeight, 1.f);

				FLinearColor Color;
				const float Shade = H(8) * 2.f - 1.f;
				switch (Type.Tint)
				{
				case EEvoFloraTint::Leaves:
				{
					// The ground colour under the item, brighter, each item a little yellower or bluer.
					Color = Ground * Type.GroundBrightness * (1.f + Type.ColorVariation * Shade);
					const float Hue = H(10) * 2.f - 1.f;
					Color.R *= 1.f + Type.ColorVariation * 1.4f * Hue;
					Color.B *= 1.f - Type.ColorVariation * Hue;
					break;
				}
				case EEvoFloraTint::Flowers:
					Color = Flora.FlowerColors.Num() > 0 ? Flora.FlowerColors[FMath::Min(FMath::FloorToInt(H(10) * Flora.FlowerColors.Num()), Flora.FlowerColors.Num() - 1)] : Type.FixedColor;
					break;
				case EEvoFloraTint::Ground:
					Color = (BiomeSet ? BiomeSet->Get(static_cast<EEvoBiome>(Biomes[Cell])).BareColor * 0.85f : Type.FixedColor) * (1.f + Type.ColorVariation * Shade);
					break;
				case EEvoFloraTint::Fixed:
				default:
					Color = Type.FixedColor * (1.f + Type.ColorVariation * Shade);
					break;
				}
				const int32 Mesh = Range.X + FMath::Min(FMath::FloorToInt(H(11) * Range.Y), Range.Y - 1);
				Out.Add({ Mesh, FTransform(Rotation, Position - Align * (Height * (bShore ? 0.15f : 0.06f)), FVector(Scale)), Color });
			}
		}
	});

	for (FMeshRuntime& Mesh : Meshes)
	{
		Mesh.Transforms.Reset();
		Mesh.CustomData.Reset();
	}
	DrawnItems = 0;
	for (const TArray<FItem>& Items : PerCell)
	{
		for (const FItem& Item : Items)
		{
			FMeshRuntime& Mesh = Meshes[Item.Mesh];
			Mesh.Transforms.Add(Item.Transform);
			Mesh.CustomData.Append({ Item.Color.R, Item.Color.G, Item.Color.B, 1.f });
		}
		DrawnItems += Items.Num();
	}
	for (FMeshRuntime& Mesh : Meshes)
	{
		if (UInstancedStaticMeshComponent* Ism = Mesh.Ism.Get())
		{
			Sync(Ism, Mesh.Transforms, Mesh.CustomData);
		}
	}
	BuiltCenter = Center;
	BuiltRadius = Radius;
	bBuilt = true;
	LastUpdateMs = float((FPlatformTime::Seconds() - StartSeconds) * 1000.0);
}
