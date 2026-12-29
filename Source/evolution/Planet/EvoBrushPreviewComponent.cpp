// Evolution — brush preview.

#include "Planet/EvoBrushPreviewComponent.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoHexGrid.h"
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

void UEvoBrushPreviewComponent::ShowCells(TConstArrayView<int32> Cells, TConstArrayView<float> Weights, const FLinearColor& Color, const TMap<int32, FLinearColor>* Marks)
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
	uint32 MarksHash = 0;
	if (Marks)
	{
		for (const auto& Mark : *Marks) { MarksHash += HashCombine(GetTypeHash(Mark.Key), GetTypeHash(Mark.Value)); }
	}
	if (ShownCells == Cells && ShownWeights == Weights && ShownMarks == MarksHash && ShownColor.Equals(Color) && ShownTerrainVersion == TerrainVersion)
	{
		return;
	}
	ShownCells = TArray<int32>(Cells.GetData(), Cells.Num());
	ShownWeights = TArray<float>(Weights.GetData(), Weights.Num());
	ShownMarks = MarksHash;
	ShownColor = Color;
	ShownTerrainVersion = TerrainVersion;

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Indices;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;

	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const int32 Cell = Cells[Index];
		const float Weight = Weights.IsValidIndex(Index) ? Weights[Index] : 1.f;
		const FVector Up = FVector(Grid->GetCellCenter(Cell));
		// The cap follows the rendered ground (smooth relief) or the sea surface, through a ring of midpoints.
		auto Lift = [&](const FVector& Dir) { return Dir * (Planet->GetGroundOrWaterRadius(Dir, Cell) + SurfaceOffset); };
		const FVector Center = Lift(Up);
		const FLinearColor* Mark = Marks ? Marks->Find(Cell) : nullptr;
		FLinearColor VertexColor = Mark ? *Mark : Color;
		VertexColor.A = Mark ? Mark->A : Weight;

		const int32 CenterIndex = Positions.Add(Center);
		Normals.Add(Up);
		UVs.Add(FVector2D(0.f, 0.f));
		Colors.Add(VertexColor);

		const TConstArrayView<int32> Corners = Grid->GetCellCorners(Cell);
		const int32 Count = Corners.Num();
		const int32 FirstMid = Positions.Num();
		for (const int32 Corner : Corners)
		{
			// Each corner pulled towards the centre so caps don't touch: the gaps outline the cells.
			const FVector CornerDir = FMath::Lerp(Up, FVector(Grid->GetCorner(Corner)), CapScale).GetSafeNormal();
			Positions.Add(Lift(FMath::Lerp(Up, CornerDir, 0.5f).GetSafeNormal()));
			Normals.Add(Up);
			UVs.Add(FVector2D(0.5f, 0.f));
			Colors.Add(VertexColor);
		}
		const int32 FirstCorner = Positions.Num();
		for (const int32 Corner : Corners)
		{
			const FVector CornerDir = FMath::Lerp(Up, FVector(Grid->GetCorner(Corner)), CapScale).GetSafeNormal();
			Positions.Add(Lift(CornerDir));
			Normals.Add(Up);
			UVs.Add(FVector2D(1.f, 0.f));
			Colors.Add(VertexColor);
		}
		auto AddTriangle = [&](int32 A, int32 B, int32 C)
		{
			if ((FVector::CrossProduct(Positions[B] - Positions[A], Positions[C] - Positions[A]) | Up) > 0.f)
			{
				Swap(B, C);
			}
			Indices.Append({ A, B, C });
		};
		for (int32 K = 0; K < Count; ++K)
		{
			const int32 M0 = FirstMid + K, M1 = FirstMid + (K + 1) % Count;
			const int32 C0 = FirstCorner + K, C1 = FirstCorner + (K + 1) % Count;
			AddTriangle(CenterIndex, M0, M1);
			AddTriangle(M0, C0, C1);
			AddTriangle(M0, C1, M1);
		}
	}

	UMaterialInterface* Material = GetMaterial(0);
	CreateMeshSection_LinearColor(0, Positions, Indices, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false, false);
	if (Material)
	{
		SetMaterial(0, Material);
	}
}
