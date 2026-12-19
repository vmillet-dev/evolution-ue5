// Evolution — brush preview.

#include "Planet/EvoBrushPreviewComponent.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoSimulationSubsystem.h"

UEvoBrushPreviewComponent::UEvoBrushPreviewComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bUseAsyncCooking = false;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	TranslucencySortPriority = 10;
}

void UEvoBrushPreviewComponent::Hide()
{
	if (ShownCells.Num() > 0)
	{
		ShownCells.Reset();
		ClearAllMeshSections();
	}
}

void UEvoBrushPreviewComponent::ShowCells(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, const FLinearColor& Color)
{
	const AEvoPlanet* Planet = Cast<AEvoPlanet>(GetOwner());
	const FEvoHexGrid* Grid = Planet ? Planet->GetGrid() : nullptr;
	const UEvoSimulationSubsystem* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	if (!Grid || Cells.Num() == 0)
	{
		Hide();
		return;
	}

	const int32 TerrainVersion = Simulation ? Simulation->GetTerrainVersion() : 0;
	if (ShownCells == Cells && ShownColor.Equals(Color) && ShownTerrainVersion == TerrainVersion)
	{
		return;
	}
	ShownCells = TArray<int32>(Cells.GetData(), Cells.Num());
	ShownColor = Color;
	ShownTerrainVersion = TerrainVersion;

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Indices;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	const TConstArrayView<float> Altitudes = Planet->GetAltitudes();

	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		const FVector Up = FVector(Grid->GetCellCenter(Cell));
		const float Radius = FMath::Max(Planet->AltitudeToRadius(Altitudes[Cell]), Planet->GetWaterRadius()) + SurfaceOffset;
		const FVector Center = Up * Radius;
		FLinearColor VertexColor = Color;
		VertexColor.A = Weight;

		const int32 CenterIndex = Positions.Add(Center);
		Normals.Add(Up);
		UVs.Add(FVector2D(0.f, 0.f));
		Colors.Add(VertexColor);

		const TConstArrayView<int32> Corners = Grid->GetCellCorners(Cell);
		const int32 FirstCorner = Positions.Num();
		for (const int32 Corner : Corners)
		{
			// Each corner pulled towards the centre so caps don't touch: the gaps outline the cells.
			const FVector CornerDir = FMath::Lerp(Up, FVector(Grid->GetCorner(Corner)), CapScale).GetSafeNormal();
			Positions.Add(CornerDir * Radius);
			Normals.Add(Up);
			UVs.Add(FVector2D(1.f, 0.f));
			Colors.Add(VertexColor);
		}
		for (int32 K = 0; K < Corners.Num(); ++K)
		{
			int32 A = FirstCorner + K;
			int32 B = FirstCorner + (K + 1) % Corners.Num();
			if ((FVector::CrossProduct(Positions[A] - Center, Positions[B] - Center) | Up) > 0.f)
			{
				Swap(A, B);
			}
			Indices.Add(CenterIndex);
			Indices.Add(A);
			Indices.Add(B);
		}
	}

	UMaterialInterface* Material = GetMaterial(0);
	CreateMeshSection_LinearColor(0, Positions, Indices, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false, false);
	if (Material)
	{
		SetMaterial(0, Material);
	}
}
