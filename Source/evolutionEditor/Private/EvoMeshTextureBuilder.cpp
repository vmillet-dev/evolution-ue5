// Evolution — procedural low poly meshes and power icons.

#include "EvoContentBuilder.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// ------------------------------------------------------------------------------------------------
// Geometry helpers

void FEvoMeshData::AddTriangle(const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& OutwardHint, const FLinearColor& Color, bool bSmooth,
	const FVector3f& NormalA, const FVector3f& NormalB, const FVector3f& NormalC)
{
	FVector3f P0 = A, P1 = B, P2 = C;
	FVector3f N0 = NormalA, N1 = NormalB, N2 = NormalC;
	FVector3f Cross = FVector3f::CrossProduct(P1 - P0, P2 - P0);

	// Unreal front faces: the geometric cross product points away from the viewer.
	if ((Cross | OutwardHint) > 0.f)
	{
		Swap(P1, P2);
		Swap(N1, N2);
		Cross = -Cross;
	}
	const FVector3f FaceNormal = (-Cross).GetSafeNormal();

	Positions.Append({ P0, P1, P2 });
	if (bSmooth)
	{
		Normals.Append({ N0.GetSafeNormal(), N1.GetSafeNormal(), N2.GetSafeNormal() });
	}
	else
	{
		Normals.Append({ FaceNormal, FaceNormal, FaceNormal });
	}
	UVs.Append({ FVector2f(0.f, 0.f), FVector2f(1.f, 0.f), FVector2f(0.f, 1.f) });
	Colors.Append({ Color, Color, Color });
}

namespace EvoMeshPrivate
{
	static float Hash01(uint32 X)
	{
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return float(X & 0xFFFFFF) / float(0xFFFFFF);
	}

	static void UnitIcosphere(int32 Subdivisions, TArray<FVector3f>& OutVertices, TArray<FIntVector>& OutTriangles)
	{
		const float Phi = (1.f + FMath::Sqrt(5.f)) * 0.5f;
		OutVertices = {
			{-1, Phi, 0}, {1, Phi, 0}, {-1, -Phi, 0}, {1, -Phi, 0}, {0, -1, Phi}, {0, 1, Phi},
			{0, -1, -Phi}, {0, 1, -Phi}, {Phi, 0, -1}, {Phi, 0, 1}, {-Phi, 0, -1}, {-Phi, 0, 1} };
		for (FVector3f& V : OutVertices) { V.Normalize(); }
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
			for (const FIntVector& Tri : OutTriangles)
			{
				const int32 AB = Midpoint(Tri.X, Tri.Y), BC = Midpoint(Tri.Y, Tri.Z), CA = Midpoint(Tri.Z, Tri.X);
				Next.Append({ FIntVector(Tri.X, AB, CA), FIntVector(Tri.Y, BC, AB), FIntVector(Tri.Z, CA, BC), FIntVector(AB, BC, CA) });
			}
			OutTriangles = MoveTemp(Next);
		}
	}
}

void FEvoMeshData::AddIcosphere(const FVector3f& Center, const FVector3f& Radii, int32 Subdivisions, const FLinearColor& Color, float Jitter, int32 Seed, bool bInvert)
{
	TArray<FVector3f> Unit;
	TArray<FIntVector> Triangles;
	EvoMeshPrivate::UnitIcosphere(Subdivisions, Unit, Triangles);

	TArray<FVector3f> Points;
	Points.Reserve(Unit.Num());
	for (int32 Index = 0; Index < Unit.Num(); ++Index)
	{
		const float Noise = 1.f + Jitter * (EvoMeshPrivate::Hash01(uint32(Index) * 7919u + uint32(Seed) * 104729u) * 2.f - 1.f);
		Points.Add(Center + Unit[Index] * Radii * Noise);
	}
	for (const FIntVector& Tri : Triangles)
	{
		const FVector3f Centroid = (Points[Tri.X] + Points[Tri.Y] + Points[Tri.Z]) / 3.f;
		const FVector3f Outward = (Centroid - Center) * (bInvert ? -1.f : 1.f);
		AddTriangle(Points[Tri.X], Points[Tri.Y], Points[Tri.Z], Outward, Color);
	}
}

void FEvoMeshData::AddCylinder(const FVector3f& Base, float Height, float RadiusBottom, float RadiusTop, int32 Sides, const FLinearColor& Color, bool bCaps)
{
	const FVector3f Top = Base + FVector3f(0.f, 0.f, Height);
	const float CapSign = Height >= 0.f ? 1.f : -1.f;
	for (int32 Side = 0; Side < Sides; ++Side)
	{
		const float A0 = 2.f * PI * Side / Sides;
		const float A1 = 2.f * PI * (Side + 1) / Sides;
		const FVector3f D0(FMath::Cos(A0), FMath::Sin(A0), 0.f);
		const FVector3f D1(FMath::Cos(A1), FMath::Sin(A1), 0.f);
		const FVector3f B0 = Base + D0 * RadiusBottom, B1 = Base + D1 * RadiusBottom;
		const FVector3f T0 = Top + D0 * RadiusTop, T1 = Top + D1 * RadiusTop;
		const FVector3f Outward = (D0 + D1).GetSafeNormal();
		AddTriangle(B0, B1, T1, Outward, Color);
		AddTriangle(B0, T1, T0, Outward, Color);
		if (bCaps)
		{
			AddTriangle(Top, T0, T1, FVector3f(0.f, 0.f, CapSign), Color);
			AddTriangle(Base, B0, B1, FVector3f(0.f, 0.f, -CapSign), Color);
		}
	}
}

void FEvoMeshData::AddCone(const FVector3f& Base, float Height, float Radius, int32 Sides, const FLinearColor& Color)
{
	const FVector3f Tip = Base + FVector3f(0.f, 0.f, Height);
	for (int32 Side = 0; Side < Sides; ++Side)
	{
		const float A0 = 2.f * PI * Side / Sides;
		const float A1 = 2.f * PI * (Side + 1) / Sides;
		const FVector3f D0(FMath::Cos(A0), FMath::Sin(A0), 0.f);
		const FVector3f D1(FMath::Cos(A1), FMath::Sin(A1), 0.f);
		const FVector3f P0 = Base + D0 * Radius, P1 = Base + D1 * Radius;
		const FVector3f Outward = ((D0 + D1).GetSafeNormal() * Height + FVector3f(0.f, 0.f, Radius)).GetSafeNormal();
		AddTriangle(P0, P1, Tip, Outward, Color);
		AddTriangle(Base, P0, P1, FVector3f(0.f, 0.f, -1.f), Color);
	}
}

void FEvoMeshData::AddRing(float InnerRadius, float OuterRadius, int32 Segments, float Z, const FLinearColor& Color)
{
	for (int32 Segment = 0; Segment < Segments; ++Segment)
	{
		const float A0 = 2.f * PI * Segment / Segments;
		const float A1 = 2.f * PI * (Segment + 1) / Segments;
		const FVector3f D0(FMath::Cos(A0), FMath::Sin(A0), 0.f);
		const FVector3f D1(FMath::Cos(A1), FMath::Sin(A1), 0.f);
		const FVector3f I0 = D0 * InnerRadius + FVector3f(0, 0, Z), I1 = D1 * InnerRadius + FVector3f(0, 0, Z);
		const FVector3f O0 = D0 * OuterRadius + FVector3f(0, 0, Z), O1 = D1 * OuterRadius + FVector3f(0, 0, Z);
		AddTriangle(I0, O0, O1, FVector3f(0.f, 0.f, 1.f), Color);
		AddTriangle(I0, O1, I1, FVector3f(0.f, 0.f, 1.f), Color);
	}
}

bool FEvoMeshData::AppendEvoMesh(const FString& FilePath)
{
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *FilePath))
	{
		return false;
	}
	TArray<FVector3f> P, N;
	TArray<FLinearColor> C;
	for (const FString& Line : Lines)
	{
		if (Line.IsEmpty() || Line[0] == TEXT('#'))
		{
			continue;
		}
		TArray<FString> Parts;
		Line.ParseIntoArrayWS(Parts);
		if (Parts.Num() < 10)
		{
			continue;
		}
		float V[10];
		for (int32 K = 0; K < 10; ++K) { V[K] = FCString::Atof(*Parts[K]); }
		// Blender is right handed: mirroring Y gives Unreal axes (and turns front faces the Unreal way).
		P.Add(FVector3f(V[0], -V[1], V[2]));
		N.Add(FVector3f(V[3], -V[4], V[5]));
		C.Add(FLinearColor(V[6], V[7], V[8], V[9]));
	}
	for (int32 I = 0; I + 2 < P.Num(); I += 3)
	{
		// AddTriangle keeps the Unreal winding against the averaged corner normals; colours stay per corner.
		const int32 First = Positions.Num();
		AddTriangle(P[I], P[I + 1], P[I + 2], N[I] + N[I + 1] + N[I + 2], C[I], true, N[I], N[I + 1], N[I + 2]);
		const bool bSwapped = Positions[First + 1] != P[I + 1];
		Colors[First + 1] = bSwapped ? C[I + 2] : C[I + 1];
		Colors[First + 2] = bSwapped ? C[I + 1] : C[I + 2];
	}
	return P.Num() >= 3;
}

// ------------------------------------------------------------------------------------------------
// Meshes. Vertex colour conventions for vegetation: R = leaf mask, G = ambient occlusion.

void FEvoContentBuilder::BuildMeshes()
{
	const FLinearColor White = FLinearColor::White;

	{
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f::ZeroVector, FVector3f(50.f), 1, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_LowPolySphere"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f::ZeroVector, FVector3f(50.f), 2, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_CreatureBody"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f::ZeroVector, FVector3f(50.f), 2, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_CreatureHead"), Mesh);
	}
	{
		// Leg: pivot at the hip, 100 units down, with a rounded foot.
		FEvoMeshData Mesh;
		Mesh.AddCylinder(FVector3f::ZeroVector, -92.f, 50.f, 36.f, 6, White);
		Mesh.AddIcosphere(FVector3f(10.f, 0.f, -94.f), FVector3f(58.f, 46.f, 26.f), 1, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_CreatureLeg"), Mesh);
	}
	{
		// Paired patagia. Two curved skins meet along the scalloped outline between the limbs.
		FEvoMeshData Mesh;
		for (float Side : { -1.f, 1.f })
		{
			const FVector3f Rim[] = {
				{42, 0, 0}, {45, Side * 36, 1}, {39, Side * 50, 0},
				{14, Side * 44, -3}, {-12, Side * 43, -4}, {-39, Side * 48, -1},
				{-50, Side * 20, 0}, {-44, 0, 0}
			};
			const FVector3f Ridge(4.f, Side * 27.f, 7.f);
			const FVector3f Keel(4.f, Side * 27.f, -5.f);
			for (int32 I = 0; I + 1 < UE_ARRAY_COUNT(Rim); ++I)
			{
				Mesh.AddTriangle(Ridge, Rim[I], Rim[I + 1], FVector3f::UpVector, White);
				Mesh.AddTriangle(Keel, Rim[I], Rim[I + 1], -FVector3f::UpVector, White);
			}
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Membrane"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddCone(FVector3f::ZeroVector, 100.f, 50.f, 7, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Cone"), Mesh);
	}
	// Models made in Blender (Tools/Art/Blender/build_flora.py, exported to Tools/Art/Meshes): soft shading, baked
	// occlusion. Without the exported file, a procedural stand-in is built.
	const FString ArtDir = FPaths::ProjectDir() / TEXT("Tools/Art/Meshes");
	auto FromArt = [&ArtDir](const TCHAR* Name, FEvoMeshData& Mesh) { return Mesh.AppendEvoMesh(ArtDir / FString(Name) + TEXT(".evomesh")); };
	{
		FEvoMeshData Mesh;
		if (!FromArt(TEXT("TreePine"), Mesh))
		{
			const FLinearColor Trunk(0.f, 0.35f, 0.f);
			Mesh.AddCylinder(FVector3f(0.f, 0.f, -6.f), 32.f, 9.f, 6.f, 6, Trunk);
			Mesh.AddCone(FVector3f(0.f, 0.f, 16.f), 44.f, 40.f, 7, FLinearColor(1.f, 0.55f, 0.f));
			Mesh.AddCone(FVector3f(0.f, 0.f, 38.f), 38.f, 31.f, 7, FLinearColor(1.f, 0.78f, 0.f));
			Mesh.AddCone(FVector3f(0.f, 0.f, 58.f), 42.f, 22.f, 7, FLinearColor(1.f, 1.f, 0.f));
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_TreePine"), Mesh, true);
	}
	{
		FEvoMeshData Mesh;
		if (!FromArt(TEXT("TreeRound"), Mesh))
		{
			const FLinearColor Trunk(0.f, 0.35f, 0.f);
			Mesh.AddCylinder(FVector3f(0.f, 0.f, -6.f), 48.f, 8.f, 6.f, 6, Trunk);
			Mesh.AddIcosphere(FVector3f(0.f, 0.f, 64.f), FVector3f(36.f, 36.f, 32.f), 1, FLinearColor(1.f, 1.f, 0.f), 0.12f, 1);
			Mesh.AddIcosphere(FVector3f(16.f, 8.f, 48.f), FVector3f(22.f, 22.f, 20.f), 1, FLinearColor(1.f, 0.75f, 0.f), 0.12f, 2);
			Mesh.AddIcosphere(FVector3f(-13.f, -11.f, 52.f), FVector3f(20.f, 20.f, 18.f), 1, FLinearColor(1.f, 0.8f, 0.f), 0.12f, 3);
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_TreeRound"), Mesh, true);
	}
	// Two more tree shapes for varied forests: a slender fir (cold forests, mountains) and a wide crowned broadleaf (plains, edges).
	for (const TCHAR* Name : { TEXT("TreeFir"), TEXT("TreeBroad") })
	{
		FEvoMeshData Mesh;
		if (!FromArt(Name, Mesh))
		{
			const FLinearColor Trunk(0.f, 0.35f, 0.f);
			Mesh.AddCylinder(FVector3f(0.f, 0.f, -6.f), 40.f, 6.f, 4.f, 6, Trunk);
			Mesh.AddIcosphere(FVector3f(0.f, 0.f, 62.f), FVector3f(30.f, 30.f, 32.f), 1, FLinearColor(1.f, 1.f, 0.f), 0.12f, 9);
		}
		CreateStaticMesh(FString(TEXT("/Game/Meshes/SM_")) + Name, Mesh, true);
	}
	{
		FEvoMeshData Mesh;
		if (!FromArt(TEXT("Bush"), Mesh))
		{
			Mesh.AddIcosphere(FVector3f(0.f, 0.f, 24.f), FVector3f(36.f, 36.f, 28.f), 1, FLinearColor(1.f, 0.95f, 0.f), 0.1f, 4);
			Mesh.AddIcosphere(FVector3f(24.f, 10.f, 16.f), FVector3f(24.f, 24.f, 19.f), 1, FLinearColor(1.f, 0.8f, 0.f), 0.1f, 5);
			Mesh.AddIcosphere(FVector3f(-20.f, -9.f, 14.f), FVector3f(22.f, 22.f, 17.f), 1, FLinearColor(1.f, 0.75f, 0.f), 0.1f, 6);
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Bush"), Mesh, true);
	}
	{
		FEvoMeshData Mesh;
		if (!FromArt(TEXT("CloudPuff"), Mesh))
		{
			Mesh.AddIcosphere(FVector3f::ZeroVector, FVector3f(50.f), 1, White, 0.08f, 7);
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_CloudPuff"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddRing(84.f, 100.f, 48, 0.f, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Ring"), Mesh);
	}
	{
		// Thin ring (perception range of the followed creature at night).
		FEvoMeshData Mesh;
		Mesh.AddRing(97.f, 100.f, 96, 0.f, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_ThinRing"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f::ZeroVector, FVector3f(50.f), 1, White, 0.28f, 8);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Meteor"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f::ZeroVector, FVector3f(100.f), 3, White, 0.f, 0, true);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_SkyDome"), Mesh);
	}

	// ---- Flora (100 units tall unless noted; R = leaf mask, G = ambient occlusion)
	{
		// Grass tuft: a few thin blades of different heights.
		FEvoMeshData Mesh;
		const FVector3f Blades[] = { {0.f, 0.f, 100.f}, {9.f, 4.f, 78.f}, {-8.f, 6.f, 84.f}, {3.f, -9.f, 70.f}, {-5.f, -6.f, 92.f}, {12.f, -4.f, 62.f}, {-12.f, -1.f, 66.f} };
		for (const FVector3f& Blade : Blades)
		{
			Mesh.AddCone(FVector3f(Blade.X, Blade.Y, -4.f), Blade.Z, 4.5f, 4, FLinearColor(1.f, 0.55f, 0.f));
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_GrassTuft"), Mesh);
	}
	{
		// Flower: thin stem, a leaf, a round blossom (the blossom takes the instance colour).
		FEvoMeshData Mesh;
		Mesh.AddCylinder(FVector3f(0.f, 0.f, -4.f), 74.f, 3.f, 2.5f, 5, FLinearColor(0.f, 0.6f, 0.f));
		Mesh.AddIcosphere(FVector3f(9.f, 0.f, 30.f), FVector3f(10.f, 4.f, 3.f), 1, FLinearColor(0.f, 0.5f, 0.f));
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 80.f), FVector3f(20.f, 20.f, 11.f), 1, FLinearColor(1.f, 1.f, 0.f), 0.12f, 11);
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 86.f), FVector3f(7.f, 7.f, 6.f), 1, FLinearColor(0.f, 1.f, 0.f));
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Flower"), Mesh);
	}
	{
		// Rock: a jittered boulder and a pebble (instance colour, plain material).
		FEvoMeshData Mesh;
		if (!FromArt(TEXT("Rock"), Mesh))
		{
			Mesh.AddIcosphere(FVector3f(0.f, 0.f, 30.f), FVector3f(62.f, 50.f, 42.f), 1, White, 0.22f, 12);
			Mesh.AddIcosphere(FVector3f(52.f, 26.f, 10.f), FVector3f(24.f, 20.f, 16.f), 1, White, 0.25f, 13);
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Rock"), Mesh, true);
	}
	{
		// Remains: a spine, a few ribs and a skull lying on the ground (instance colour: pale bone).
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 8.f), FVector3f(62.f, 6.f, 6.f), 1, White);
		for (int32 Rib = 0; Rib < 4; ++Rib)
		{
			Mesh.AddIcosphere(FVector3f(-30.f + Rib * 17.f, 0.f, 16.f), FVector3f(4.f, 30.f - Rib * 3.f, 14.f), 1, White, 0.05f, 30 + Rib);
		}
		Mesh.AddIcosphere(FVector3f(70.f, 0.f, 14.f), FVector3f(19.f, 14.f, 13.f), 1, White, 0.1f, 40);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Remains"), Mesh);
	}
	{
		// Cactus: a ribbed column with two arms.
		FEvoMeshData Mesh;
		const FLinearColor Green(1.f, 0.85f, 0.f);
		Mesh.AddCylinder(FVector3f(0.f, 0.f, -6.f), 92.f, 13.f, 11.f, 7, Green);
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 86.f), FVector3f(11.f, 11.f, 9.f), 1, Green);
		Mesh.AddIcosphere(FVector3f(-15.f, 0.f, 40.f), FVector3f(12.f, 8.f, 8.f), 1, Green);
		Mesh.AddCylinder(FVector3f(-24.f, 0.f, 38.f), 30.f, 8.f, 7.f, 6, Green);
		Mesh.AddIcosphere(FVector3f(-24.f, 0.f, 68.f), FVector3f(7.f, 7.f, 6.f), 1, Green);
		Mesh.AddIcosphere(FVector3f(14.f, 0.f, 54.f), FVector3f(11.f, 7.f, 7.f), 1, Green);
		Mesh.AddCylinder(FVector3f(22.f, 0.f, 52.f), 22.f, 7.f, 6.f, 6, Green);
		Mesh.AddIcosphere(FVector3f(22.f, 0.f, 74.f), FVector3f(6.f, 6.f, 5.f), 1, Green);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Cactus"), Mesh);
	}
	{
		// Reeds: tall blades and two brown cattails.
		FEvoMeshData Mesh;
		const FVector3f Stems[] = { {0.f, 0.f, 100.f}, {10.f, 6.f, 84.f}, {-9.f, 5.f, 90.f}, {4.f, -10.f, 76.f}, {-6.f, -8.f, 95.f} };
		for (const FVector3f& Stem : Stems)
		{
			Mesh.AddCone(FVector3f(Stem.X, Stem.Y, -4.f), Stem.Z, 3.5f, 4, FLinearColor(1.f, 0.6f, 0.f));
		}
		Mesh.AddCylinder(FVector3f(0.f, 0.f, 70.f), 18.f, 4.5f, 4.5f, 6, FLinearColor(0.f, 0.8f, 0.f));
		Mesh.AddCylinder(FVector3f(-6.f, -8.f, 66.f), 16.f, 4.f, 4.f, 6, FLinearColor(0.f, 0.8f, 0.f));
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Reed"), Mesh);
	}
	{
		// Kelp: two wavy strands of stacked leaves.
		FEvoMeshData Mesh;
		for (int32 Strand = 0; Strand < 2; ++Strand)
		{
			const float BaseX = Strand == 0 ? 0.f : 14.f;
			for (int32 Leaf = 0; Leaf < 5; ++Leaf)
			{
				const float Z = 10.f + Leaf * 19.f - Strand * 10.f;
				const float X = BaseX + FMath::Sin(Leaf * 1.3f + Strand) * 7.f;
				Mesh.AddIcosphere(FVector3f(X, Strand * 6.f, Z), FVector3f(9.f, 5.f, 14.f), 1, FLinearColor(1.f, 0.3f + Leaf * 0.15f, 0.f), 0.1f, 20 + Leaf + Strand * 7);
			}
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Kelp"), Mesh);
	}
	{
		// Coral: branches with round tips.
		FEvoMeshData Mesh;
		const FVector4f Branches[] = { FVector4f(0.f, 0.f, 70.f, 9.f), FVector4f(16.f, 6.f, 52.f, 7.f), FVector4f(-14.f, 8.f, 58.f, 7.f), FVector4f(6.f, -15.f, 46.f, 6.f), FVector4f(-8.f, -10.f, 64.f, 6.f) };
		for (const FVector4f& B : Branches)
		{
			Mesh.AddCylinder(FVector3f(B.X * 0.3f, B.Y * 0.3f, -4.f), B.Z, B.W, B.W * 0.7f, 6, White);
			Mesh.AddIcosphere(FVector3f(B.X * 0.3f, B.Y * 0.3f, B.Z - 4.f), FVector3f(B.W * 1.3f), 1, White);
			Mesh.AddCylinder(FVector3f(B.X * 0.3f, B.Y * 0.3f, B.Z * 0.5f), B.Z * 0.45f, B.W * 0.6f, B.W * 0.5f, 5, White);
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Coral"), Mesh);
	}
	{
		// Mushrooms: a big one and a small one (cap takes the instance colour).
		FEvoMeshData Mesh;
		const FLinearColor Stem(0.f, 0.9f, 0.f);
		const FLinearColor Cap(1.f, 1.f, 0.f);
		Mesh.AddCylinder(FVector3f(0.f, 0.f, -4.f), 62.f, 11.f, 9.f, 6, Stem);
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 64.f), FVector3f(36.f, 36.f, 20.f), 1, Cap);
		Mesh.AddCylinder(FVector3f(34.f, 14.f, -4.f), 34.f, 7.f, 6.f, 6, Stem);
		Mesh.AddIcosphere(FVector3f(34.f, 14.f, 34.f), FVector3f(20.f, 20.f, 12.f), 1, Cap);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Mushroom"), Mesh);
	}
	{
		// Palm tree: bent trunk and a crown of drooping leaves (Blender model when exported).
		FEvoMeshData Mesh;
		if (FromArt(TEXT("PalmTree"), Mesh))
		{
			CreateStaticMesh(TEXT("/Game/Meshes/SM_PalmTree"), Mesh);
		}
		else
		{
		const FLinearColor Trunk(0.f, 0.4f, 0.f);
		Mesh.AddCylinder(FVector3f(0.f, 0.f, -6.f), 36.f, 8.f, 7.f, 6, Trunk);
		Mesh.AddCylinder(FVector3f(4.f, 0.f, 28.f), 32.f, 7.f, 6.f, 6, Trunk);
		Mesh.AddCylinder(FVector3f(11.f, 0.f, 58.f), 30.f, 6.f, 5.f, 6, Trunk);
		for (int32 Leaf = 0; Leaf < 7; ++Leaf)
		{
			const float A = Leaf * 2.f * PI / 7.f;
			const FVector3f Dir(FMath::Cos(A), FMath::Sin(A), 0.f);
			Mesh.AddIcosphere(FVector3f(17.f, 0.f, 88.f) + Dir * 26.f - FVector3f(0.f, 0.f, 6.f), FVector3f(28.f, 28.f, 4.f) * FVector3f(FMath::Abs(Dir.X) * 0.7f + 0.3f, FMath::Abs(Dir.Y) * 0.7f + 0.3f, 1.f), 1, FLinearColor(1.f, 0.8f, 0.f), 0.1f, 40 + Leaf);
		}
		Mesh.AddIcosphere(FVector3f(17.f, 0.f, 88.f), FVector3f(9.f), 1, FLinearColor(0.f, 0.5f, 0.f));
		CreateStaticMesh(TEXT("/Game/Meshes/SM_PalmTree"), Mesh);
		}
	}

	// ---- Food plants (they follow a food stock: R = 1 takes the instance colour, R = 0 the trunk colour)
	{
		// Fruit: a hanging bunch of round fruits on a short stalk.
		FEvoMeshData Mesh;
		Mesh.AddCylinder(FVector3f(0.f, 0.f, 70.f), 30.f, 4.f, 3.f, 5, FLinearColor(0.f, 0.6f, 0.f));
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 50.f), FVector3f(24.f), 1, FLinearColor(1.f, 1.f, 0.f), 0.06f, 50);
		Mesh.AddIcosphere(FVector3f(20.f, 10.f, 34.f), FVector3f(21.f), 1, FLinearColor(1.f, 0.85f, 0.f), 0.06f, 51);
		Mesh.AddIcosphere(FVector3f(-18.f, 12.f, 30.f), FVector3f(20.f), 1, FLinearColor(1.f, 0.8f, 0.f), 0.06f, 52);
		Mesh.AddIcosphere(FVector3f(2.f, -18.f, 22.f), FVector3f(19.f), 1, FLinearColor(1.f, 0.75f, 0.f), 0.06f, 53);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Fruit"), Mesh);
	}
	{
		// Browse: low leafy branches spreading from the ground (not a round bush).
		FEvoMeshData Mesh;
		for (int32 Branch = 0; Branch < 5; ++Branch)
		{
			const float A = Branch * 2.f * PI / 5.f + 0.4f;
			const FVector3f Dir(FMath::Cos(A), FMath::Sin(A), 0.f);
			const float Reach = 28.f + 10.f * (Branch % 2);
			Mesh.AddCylinder(FVector3f(0.f, 0.f, -4.f), 46.f + 8.f * (Branch % 3), 4.f, 2.5f, 4, FLinearColor(0.f, 0.4f, 0.f));
			Mesh.AddIcosphere(Dir * Reach + FVector3f(0.f, 0.f, 44.f + 10.f * (Branch % 3)), FVector3f(22.f, 22.f, 13.f), 1, FLinearColor(1.f, 0.7f + 0.06f * Branch, 0.f), 0.18f, 60 + Branch);
		}
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 78.f), FVector3f(20.f, 20.f, 14.f), 1, FLinearColor(1.f, 1.f, 0.f), 0.18f, 66);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Browse"), Mesh);
	}
	{
		// Ears of grain: thin stalks topped with long seed heads (the heads take the instance colour).
		FEvoMeshData Mesh;
		const FVector3f Stalks[] = { {0.f, 0.f, 100.f}, {10.f, 5.f, 86.f}, {-9.f, 6.f, 92.f}, {4.f, -10.f, 80.f}, {-6.f, -7.f, 96.f} };
		for (const FVector3f& Stalk : Stalks)
		{
			Mesh.AddCylinder(FVector3f(Stalk.X * 0.4f, Stalk.Y * 0.4f, -4.f), Stalk.Z - 26.f, 2.2f, 1.6f, 4, FLinearColor(0.75f, 0.5f, 0.f));
			Mesh.AddIcosphere(FVector3f(Stalk.X * 0.4f, Stalk.Y * 0.4f, Stalk.Z - 14.f), FVector3f(5.f, 5.f, 15.f), 1, FLinearColor(1.f, 0.9f, 0.f), 0.12f, 70);
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_GrainEar"), Mesh);
	}
	{
		// Tuber plant: a rosette of spiky leaves over a swollen root showing above the soil.
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 6.f), FVector3f(30.f, 30.f, 22.f), 1, FLinearColor(0.f, 0.5f, 0.f), 0.15f, 80);
		for (int32 Leaf = 0; Leaf < 7; ++Leaf)
		{
			const float A = Leaf * 2.f * PI / 7.f;
			const FVector3f Dir(FMath::Cos(A), FMath::Sin(A), 0.f);
			Mesh.AddCone(Dir * 10.f + FVector3f(0.f, 0.f, 18.f), 70.f + 12.f * (Leaf % 3), 7.f, 4, FLinearColor(1.f, 0.65f + 0.05f * Leaf, 0.f));
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_TuberPlant"), Mesh);
	}
	{
		// Algae mat: flat floating patches (10 units thick, 100 wide).
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 4.f), FVector3f(38.f, 30.f, 4.f), 1, FLinearColor(1.f, 1.f, 0.f), 0.1f, 90);
		Mesh.AddIcosphere(FVector3f(30.f, 18.f, 4.f), FVector3f(22.f, 18.f, 3.5f), 1, FLinearColor(1.f, 0.85f, 0.f), 0.12f, 91);
		Mesh.AddIcosphere(FVector3f(-28.f, 16.f, 4.f), FVector3f(20.f, 16.f, 3.5f), 1, FLinearColor(1.f, 0.9f, 0.f), 0.12f, 92);
		Mesh.AddIcosphere(FVector3f(-6.f, -30.f, 4.f), FVector3f(24.f, 16.f, 3.5f), 1, FLinearColor(1.f, 0.8f, 0.f), 0.12f, 93);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_AlgaeMat"), Mesh);
	}
	{
		// Seedling: a thin stem with two round leaves and a bud.
		FEvoMeshData Mesh;
		Mesh.AddCylinder(FVector3f(0.f, 0.f, -4.f), 80.f, 4.f, 3.f, 5, FLinearColor(0.f, 0.6f, 0.f));
		Mesh.AddIcosphere(FVector3f(14.f, 0.f, 52.f), FVector3f(16.f, 9.f, 4.f), 1, FLinearColor(1.f, 0.8f, 0.f));
		Mesh.AddIcosphere(FVector3f(-14.f, 0.f, 64.f), FVector3f(16.f, 9.f, 4.f), 1, FLinearColor(1.f, 0.8f, 0.f));
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 82.f), FVector3f(8.f, 8.f, 12.f), 1, FLinearColor(1.f, 1.f, 0.f));
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Sapling"), Mesh);
	}
	{
		// Speck: the particle of insects, flies, embers and sparkles (100 units across).
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f::ZeroVector, FVector3f(50.f, 50.f, 35.f), 0, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Speck"), Mesh);
	}

	// ---- Ambient wildlife (X forward, 100 units long)
	{
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 0.f), FVector3f(30.f, 9.f, 8.f), 1, White);
		Mesh.AddIcosphere(FVector3f(30.f, 0.f, 4.f), FVector3f(9.f, 7.f, 7.f), 1, White);
		for (const float Side : { 1.f, -1.f })
		{
			const FVector3f A(14.f, 0.f, 2.f), B(-12.f, 0.f, 2.f), C(-6.f, Side * 50.f, 9.f);
			Mesh.AddTriangle(A, B, C, FVector3f(0.f, 0.f, 1.f), White);
			Mesh.AddTriangle(A, B, C, FVector3f(0.f, 0.f, -1.f), White);
		}
		const FVector3f T0(-26.f, 0.f, 1.f), T1(-46.f, 10.f, 2.f), T2(-46.f, -10.f, 2.f);
		Mesh.AddTriangle(T0, T1, T2, FVector3f(0.f, 0.f, 1.f), White);
		Mesh.AddTriangle(T0, T1, T2, FVector3f(0.f, 0.f, -1.f), White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Bird"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f(4.f, 0.f, 0.f), FVector3f(34.f, 10.f, 15.f), 1, White);
		const FVector3f T0(-24.f, 0.f, 0.f), T1(-48.f, 0.f, 16.f), T2(-48.f, 0.f, -16.f);
		Mesh.AddTriangle(T0, T1, T2, FVector3f(0.f, 1.f, 0.f), White);
		Mesh.AddTriangle(T0, T1, T2, FVector3f(0.f, -1.f, 0.f), White);
		const FVector3f D0(10.f, 0.f, 12.f), D1(-12.f, 0.f, 12.f), D2(-6.f, 0.f, 24.f);
		Mesh.AddTriangle(D0, D1, D2, FVector3f(0.f, 1.f, 0.f), White);
		Mesh.AddTriangle(D0, D1, D2, FVector3f(0.f, -1.f, 0.f), White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Fish"), Mesh);
	}
}

// ------------------------------------------------------------------------------------------------
// Icons: white shapes with anti-aliased edges, drawn in a 128-unit design space.

namespace EvoIconPrivate
{
	static float Fill(float SignedDistance) { return FMath::Clamp(0.5f - SignedDistance, 0.f, 1.f); }

	static float Circle(float X, float Y, float CX, float CY, float R)
	{
		return Fill(FVector2f(X - CX, Y - CY).Size() - R);
	}

	static float Segment(float X, float Y, float AX, float AY, float BX, float BY, float Width)
	{
		const FVector2f P(X, Y), A(AX, AY), B(BX, BY);
		const FVector2f AB = B - A;
		const float T = FMath::Clamp(FVector2f::DotProduct(P - A, AB) / FMath::Max(AB.SizeSquared(), 1e-4f), 0.f, 1.f);
		return Fill((P - (A + AB * T)).Size() - Width * 0.5f);
	}

	static float Triangle(float X, float Y, FVector2f P0, FVector2f P1, FVector2f P2)
	{
		const FVector2f P(X, Y);
		auto EdgeDistance = [&](const FVector2f& A, const FVector2f& B)
		{
			const FVector2f E = B - A;
			const FVector2f N = FVector2f(E.Y, -E.X).GetSafeNormal();
			return FVector2f::DotProduct(P - A, N);
		};
		// Orient edges so the inside is negative.
		const float Area = (P1.X - P0.X) * (P2.Y - P0.Y) - (P1.Y - P0.Y) * (P2.X - P0.X);
		if (Area < 0.f) { Swap(P1, P2); }
		const float D = FMath::Max3(EdgeDistance(P0, P1), EdgeDistance(P1, P2), EdgeDistance(P2, P0));
		return Fill(D);
	}

	static float Ellipse(float X, float Y, float CX, float CY, float RX, float RY, float AngleDegrees)
	{
		const float A = FMath::DegreesToRadians(AngleDegrees);
		const float LX = (X - CX) * FMath::Cos(A) + (Y - CY) * FMath::Sin(A);
		const float LY = -(X - CX) * FMath::Sin(A) + (Y - CY) * FMath::Cos(A);
		const float K = FVector2f(LX / RX, LY / RY).Size();
		return Fill((K - 1.f) * FMath::Min(RX, RY));
	}

	static float FilledRect(float X, float Y, float X0, float Y0, float X1, float Y1)
	{
		const float D = FMath::Max(FMath::Max(X0 - X, X - X1), FMath::Max(Y0 - Y, Y - Y1));
		return Fill(D);
	}
}

void FEvoContentBuilder::BuildTextures()
{
	using namespace EvoIconPrivate;
	constexpr int32 Size = 128;

	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Dark"), Size, [](float X, float Y)
	{
		return FMath::Max(Circle(X,Y,61,65,43) * (1.f - Circle(X,Y,81,48,38)), Circle(X,Y,85,44,7));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Sanctuary"), Size, [](float X, float Y)
	{
		const float Shield = FMath::Max(FilledRect(X,Y,26,24,102,72), Triangle(X,Y,{26,71},{102,71},{64,114}));
		return Shield * (1.f - FMath::Max(FilledRect(X,Y,58,39,70,83), FilledRect(X,Y,42,55,86,67)));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Ice"), Size, [](float X, float Y)
	{
		return FMath::Max3(Triangle(X,Y,{12,103},{31,43},{45,103}), Triangle(X,Y,{37,103},{64,12},{82,103}), Triangle(X,Y,{74,103},{95,34},{116,103}));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Forest"), Size, [](float X, float Y)
	{
		return FMath::Max3(Triangle(X,Y,{19,91},{64,12},{109,91}), Triangle(X,Y,{29,61},{64,10},{99,61}), FilledRect(X,Y,56,89,72,114));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Lab"), Size, [](float X, float Y)
	{
		const float Neck = FMath::Max(FilledRect(X,Y,42,16,86,25), FilledRect(X,Y,49,22,79,67));
		const float Flask = FMath::Max(Neck, Triangle(X,Y,{14,108},{64,33},{114,108}));
		return Flask * (1.f - FMath::Max3(FilledRect(X,Y,58,25,70,72), Circle(X,Y,50,87,7), Circle(X,Y,74,96,5)));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Bless"), Size, [](float X, float Y)
	{
		const float Star = FMath::Max(Ellipse(X,Y,60,67,12,48,0), Ellipse(X,Y,60,67,43,12,0));
		return FMath::Max3(Star, Circle(X,Y,93,30,9), Circle(X,Y,27,98,6));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Pair"), Size, [](float X, float Y)
	{
		const float DX = FMath::Abs(X - 64.f);
		return FMath::Max3(Circle(DX,Y,27,46,16), Ellipse(DX,Y,27,86,23,16,0), Segment(DX,Y,0,45,12,45,5));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Water"), Size, [](float X, float Y)
	{
		return FMath::Max(Circle(X, Y, 64.f, 78.f, 30.f), Triangle(X, Y, FVector2f(64.f, 14.f), FVector2f(35.f, 70.f), FVector2f(93.f, 70.f)));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Raise"), Size, [](float X, float Y)
	{
		const float Big = Triangle(X, Y, FVector2f(10.f, 106.f), FVector2f(54.f, 30.f), FVector2f(98.f, 106.f));
		const float Small = Triangle(X, Y, FVector2f(54.f, 106.f), FVector2f(88.f, 52.f), FVector2f(122.f, 106.f));
		const float Arrow = FMath::Max(Segment(X, Y, 100.f, 40.f, 100.f, 14.f, 8.f), Triangle(X, Y, FVector2f(100.f, 4.f), FVector2f(88.f, 20.f), FVector2f(112.f, 20.f)));
		return FMath::Max3(Big, Small, Arrow);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Cold"), Size, [](float X, float Y)
	{
		float C = 0.f;
		for (int32 Arm = 0; Arm < 6; ++Arm)
		{
			const float A = FMath::DegreesToRadians(Arm * 60.f + 90.f);
			const FVector2f Dir(FMath::Cos(A), FMath::Sin(A));
			const FVector2f End = FVector2f(64.f, 64.f) + Dir * 50.f;
			C = FMath::Max(C, Segment(X, Y, 64.f, 64.f, End.X, End.Y, 8.f));
			const FVector2f Mid = FVector2f(64.f, 64.f) + Dir * 32.f;
			const FVector2f Side(-Dir.Y, Dir.X);
			C = FMath::Max(C, Segment(X, Y, Mid.X, Mid.Y, Mid.X + (Dir.X + Side.X) * 12.f, Mid.Y + (Dir.Y + Side.Y) * 12.f, 6.f));
			C = FMath::Max(C, Segment(X, Y, Mid.X, Mid.Y, Mid.X + (Dir.X - Side.X) * 12.f, Mid.Y + (Dir.Y - Side.Y) * 12.f, 6.f));
		}
		return C;
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Heat"), Size, [](float X, float Y)
	{
		float C = Circle(X, Y, 64.f, 64.f, 24.f);
		for (int32 Ray = 0; Ray < 8; ++Ray)
		{
			const float A = FMath::DegreesToRadians(Ray * 45.f);
			const FVector2f Dir(FMath::Cos(A), FMath::Sin(A));
			C = FMath::Max(C, Segment(X, Y, 64.f + Dir.X * 36.f, 64.f + Dir.Y * 36.f, 64.f + Dir.X * 54.f, 64.f + Dir.Y * 54.f, 9.f));
		}
		return C;
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Rain"), Size, [](float X, float Y)
	{
		float C = FMath::Max3(Circle(X, Y, 42.f, 52.f, 20.f), Circle(X, Y, 66.f, 40.f, 26.f), Circle(X, Y, 90.f, 54.f, 18.f));
		C = FMath::Max(C, FilledRect(X, Y, 30.f, 52.f, 100.f, 72.f));
		for (int32 Drop = 0; Drop < 3; ++Drop)
		{
			const float BX = 44.f + Drop * 22.f;
			C = FMath::Max(C, Segment(X, Y, BX, 84.f, BX - 8.f, 110.f, 7.f));
		}
		return C;
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Seed"), Size, [](float X, float Y)
	{
		const float Stem = Segment(X, Y, 64.f, 112.f, 64.f, 58.f, 8.f);
		const float LeafL = Ellipse(X, Y, 44.f, 56.f, 24.f, 12.f, 30.f);
		const float LeafR = Ellipse(X, Y, 84.f, 44.f, 26.f, 13.f, -35.f);
		const float Ground = Ellipse(X, Y, 64.f, 114.f, 34.f, 7.f, 0.f);
		return FMath::Max(FMath::Max(Stem, Ground), FMath::Max(LeafL, LeafR));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Life"), Size, [](float X, float Y)
	{
		const float Pad = Ellipse(X, Y, 64.f, 82.f, 28.f, 23.f, 0.f);
		const float Toes = FMath::Max(FMath::Max(Circle(X, Y, 30.f, 54.f, 12.f), Circle(X, Y, 50.f, 34.f, 12.f)), FMath::Max(Circle(X, Y, 78.f, 34.f, 12.f), Circle(X, Y, 98.f, 54.f, 12.f)));
		return FMath::Max(Pad, Toes);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Drought"), Size, [](float X, float Y)
	{
		// Sun over cracked earth.
		float C = Circle(X, Y, 64.f, 38.f, 20.f);
		for (int32 Ray = 0; Ray < 8; ++Ray)
		{
			const float A = FMath::DegreesToRadians(Ray * 45.f);
			C = FMath::Max(C, Segment(X, Y, 64.f + FMath::Cos(A) * 28.f, 38.f + FMath::Sin(A) * 28.f, 64.f + FMath::Cos(A) * 38.f, 38.f + FMath::Sin(A) * 38.f, 6.f));
		}
		const float Ground = FilledRect(X, Y, 14.f, 86.f, 114.f, 114.f);
		const float Crack = FMath::Max3(Segment(X, Y, 40.f, 86.f, 50.f, 100.f, 5.f), Segment(X, Y, 50.f, 100.f, 44.f, 114.f, 5.f), Segment(X, Y, 84.f, 86.f, 76.f, 104.f, 5.f));
		return FMath::Max(C, Ground * (1.f - Crack));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Predator"), Size, [](float X, float Y)
	{
		// Three claw marks.
		float C = 0.f;
		for (int32 Claw = 0; Claw < 3; ++Claw)
		{
			const float O = (Claw - 1) * 26.f;
			C = FMath::Max(C, Segment(X, Y, 44.f + O, 18.f, 80.f + O, 110.f, 12.f - FMath::Abs(Claw - 1) * 2.f));
		}
		return C;
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Mutation"), Size, [](float X, float Y)
	{
		// Double helix.
		float C = 0.f;
		const int32 Steps = 14;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			const float T0 = float(Step) / Steps, T1 = float(Step + 1) / Steps;
			const float Y0 = 12.f + T0 * 104.f, Y1 = 12.f + T1 * 104.f;
			const float A0 = T0 * 2.f * PI * 1.25f, A1 = T1 * 2.f * PI * 1.25f;
			C = FMath::Max(C, Segment(X, Y, 64.f + 26.f * FMath::Sin(A0), Y0, 64.f + 26.f * FMath::Sin(A1), Y1, 9.f));
			C = FMath::Max(C, Segment(X, Y, 64.f - 26.f * FMath::Sin(A0), Y0, 64.f - 26.f * FMath::Sin(A1), Y1, 9.f));
			if (Step % 2 == 1)
			{
				C = FMath::Max(C, Segment(X, Y, 64.f + 24.f * FMath::Sin(A0), Y0, 64.f - 24.f * FMath::Sin(A0), Y0, 5.f));
			}
		}
		return C;
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Epidemic"), Size, [](float X, float Y)
	{
		// Virus: a round body with knobbed spikes.
		float C = Circle(X, Y, 64.f, 64.f, 28.f);
		for (int32 Spike = 0; Spike < 8; ++Spike)
		{
			const float A = FMath::DegreesToRadians(Spike * 45.f + 22.5f);
			const FVector2f Dir(FMath::Cos(A), FMath::Sin(A));
			C = FMath::Max(C, Segment(X, Y, 64.f + Dir.X * 26.f, 64.f + Dir.Y * 26.f, 64.f + Dir.X * 46.f, 64.f + Dir.Y * 46.f, 6.f));
			C = FMath::Max(C, Circle(X, Y, 64.f + Dir.X * 50.f, 64.f + Dir.Y * 50.f, 8.f));
		}
		return C * (1.f - Circle(X, Y, 56.f, 58.f, 6.f)) * (1.f - Circle(X, Y, 74.f, 70.f, 5.f));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Volcano"), Size, [](float X, float Y)
	{
		// Cone with a crater, plume above.
		const float Cone = Triangle(X, Y, FVector2f(8.f, 116.f), FVector2f(64.f, 40.f), FVector2f(120.f, 116.f));
		const float Crater = Triangle(X, Y, FVector2f(48.f, 62.f), FVector2f(64.f, 40.f), FVector2f(80.f, 62.f));
		const float Plume = FMath::Max3(Circle(X, Y, 58.f, 26.f, 11.f), Circle(X, Y, 76.f, 18.f, 13.f), Circle(X, Y, 94.f, 24.f, 9.f));
		return FMath::Max(Cone * (1.f - Crater * 0.85f), Plume);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Meteor"), Size, [](float X, float Y)
	{
		const float Rock = Circle(X, Y, 82.f, 46.f, 22.f);
		const float Trail1 = Segment(X, Y, 66.f, 62.f, 18.f, 110.f, 12.f);
		const float Trail2 = Segment(X, Y, 60.f, 40.f, 26.f, 74.f, 7.f);
		const float Trail3 = Segment(X, Y, 88.f, 70.f, 54.f, 104.f, 7.f);
		return FMath::Max(FMath::Max(Rock, Trail1), FMath::Max(Trail2, Trail3));
	});
}
