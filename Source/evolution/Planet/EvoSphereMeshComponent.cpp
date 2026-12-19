// Evolution — procedural geodesic sphere.

#include "Planet/EvoSphereMeshComponent.h"

namespace EvoSpherePrivate
{
	static void BuildIcosphere(int32 Subdivisions, TArray<FVector>& OutVertices, TArray<FIntVector>& OutTriangles)
	{
		const float T = (1.f + FMath::Sqrt(5.f)) * 0.5f;
		OutVertices = {
			{-1, T, 0}, {1, T, 0}, {-1, -T, 0}, {1, -T, 0}, {0, -1, T}, {0, 1, T},
			{0, -1, -T}, {0, 1, -T}, {T, 0, -1}, {T, 0, 1}, {-T, 0, -1}, {-T, 0, 1} };
		for (FVector& V : OutVertices) { V.Normalize(); }
		OutTriangles = {
			{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
			{3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1} };

		for (int32 Level = 0; Level < Subdivisions; ++Level)
		{
			TMap<uint64, int32> Midpoints;
			auto Midpoint = [&](int32 A, int32 B)
			{
				const uint64 Key = (uint64(FMath::Min(A, B)) << 32) | uint64(FMath::Max(A, B));
				if (const int32* Found = Midpoints.Find(Key)) { return *Found; }
				const int32 Index = OutVertices.Add(((OutVertices[A] + OutVertices[B]) * 0.5f).GetSafeNormal());
				Midpoints.Add(Key, Index);
				return Index;
			};
			TArray<FIntVector> Next;
			Next.Reserve(OutTriangles.Num() * 4);
			for (const FIntVector& Tri : OutTriangles)
			{
				const int32 AB = Midpoint(Tri.X, Tri.Y);
				const int32 BC = Midpoint(Tri.Y, Tri.Z);
				const int32 CA = Midpoint(Tri.Z, Tri.X);
				Next.Add(FIntVector(Tri.X, AB, CA));
				Next.Add(FIntVector(Tri.Y, BC, AB));
				Next.Add(FIntVector(Tri.Z, CA, BC));
				Next.Add(FIntVector(AB, BC, CA));
			}
			OutTriangles = MoveTemp(Next);
		}
	}
}

UEvoSphereMeshComponent::UEvoSphereMeshComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bUseAsyncCooking = false;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UEvoSphereMeshComponent::OnRegister()
{
	Super::OnRegister();
	if (GetNumSections() == 0 || BuiltRadius != SphereRadius || BuiltSubdivisions != Subdivisions)
	{
		Rebuild();
	}
}

#if WITH_EDITOR
void UEvoSphereMeshComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	Rebuild();
}
#endif

void UEvoSphereMeshComponent::SetSphereRadius(float NewRadius)
{
	if (!FMath::IsNearlyEqual(NewRadius, BuiltRadius))
	{
		SphereRadius = NewRadius;
		Rebuild();
	}
}

void UEvoSphereMeshComponent::Rebuild()
{
	TArray<FVector> UnitVertices;
	TArray<FIntVector> Triangles;
	EvoSpherePrivate::BuildIcosphere(FMath::Clamp(Subdivisions, 0, 6), UnitVertices, Triangles);

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Indices;
	TArray<FVector2D> UVs;

	auto UVFor = [](const FVector& Dir)
	{
		return FVector2D(0.5f + FMath::Atan2(Dir.Y, Dir.X) / (2.f * PI), 0.5f - FMath::Asin(FMath::Clamp(Dir.Z, -1.0, 1.0)) / PI);
	};

	for (const FIntVector& Tri : Triangles)
	{
		int32 A = Tri.X, B = Tri.Y, C = Tri.Z;
		const FVector PA = UnitVertices[A] * SphereRadius;
		FVector PB = UnitVertices[B] * SphereRadius;
		FVector PC = UnitVertices[C] * SphereRadius;
		const FVector Outward = (PA + PB + PC).GetSafeNormal();

		// Unreal front faces: geometric cross product points away from the viewer.
		const bool bCrossOutward = (FVector::CrossProduct(PB - PA, PC - PA) | Outward) > 0.f;
		const bool bWantViewerOutside = !bInvertFaces;
		if (bCrossOutward == bWantViewerOutside)
		{
			Swap(B, C);
			Swap(PB, PC);
		}

		const int32 Base = Positions.Num();
		const FVector FaceNormal = bInvertFaces ? -Outward : Outward;
		const int32 TriVerts[3] = { A, B, C };
		const FVector TriPositions[3] = { PA, PB, PC };
		for (int32 K = 0; K < 3; ++K)
		{
			const FVector Unit = UnitVertices[TriVerts[K]];
			Positions.Add(TriPositions[K]);
			Normals.Add(bFlatShading ? FaceNormal : (bInvertFaces ? -Unit : Unit));
			UVs.Add(UVFor(Unit));
			Indices.Add(Base + K);
		}
	}

	ClearAllMeshSections();
	CreateMeshSection_LinearColor(0, Positions, Indices, Normals, UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
	BuiltRadius = SphereRadius;
	BuiltSubdivisions = Subdivisions;
}
