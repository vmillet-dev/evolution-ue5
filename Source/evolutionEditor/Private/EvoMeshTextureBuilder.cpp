// Evolution — procedural low poly meshes and power icons.

#include "EvoContentBuilder.h"
#include "EvoFloraRecipes.h"
#include "EvoCreatureArt.h"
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

/** SM_Cone without its facets: same height, same mean radius. */
static void FineCone(FEvoMeshData& Mesh)
{
	constexpr int32 Sides = 32, Rows = 6;
	constexpr float Height = 100.f, Radius = 48.f;
	auto Point = [&](int32 Row, int32 Side)
	{
		const float Angle = 2.f * PI * Side / Sides, Down = 1.f - float(Row) / Rows;
		return FVector3f(FMath::Cos(Angle) * Radius * Down, FMath::Sin(Angle) * Radius * Down, Height * (1.f - Down));
	};
	auto Normal = [&](float Side) { const float Angle = 2.f * PI * Side / Sides; return FVector3f(FMath::Cos(Angle) * Height, FMath::Sin(Angle) * Height, Radius).GetSafeNormal(); };
	for (int32 Side = 0; Side < Sides; ++Side)
	{
		const FVector3f N0 = Normal(Side), N1 = Normal(Side + 1), Middle = Normal(Side + 0.5f);
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			const FVector3f A = Point(Row, Side), B = Point(Row, Side + 1), C = Point(Row + 1, Side + 1), D = Point(Row + 1, Side);
			if (Row + 1 < Rows)
			{
				Mesh.AddTriangle(A, B, C, Middle, FLinearColor::White, true, N0, N1, N1);
				Mesh.AddTriangle(A, C, D, Middle, FLinearColor::White, true, N0, N1, N0);
			}
			else { Mesh.AddTriangle(A, B, D, Middle, FLinearColor::White, true, N0, N1, Middle); }
		}
		Mesh.AddTriangle(FVector3f::ZeroVector, Point(0, Side), Point(0, Side + 1), FVector3f(0.f, 0.f, -1.f), FLinearColor::White);
	}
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
		// The same two shapes without facets, for the pictures of the interface (UEvoUIStyle > Portraits > FineMeshes): eyes, lips, beaks.
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f::ZeroVector, FVector3f(50.f), 4, White);
		for (int32 I = 0; I < Mesh.Positions.Num(); ++I) { Mesh.Normals[I] = Mesh.Positions[I].GetSafeNormal(); }
		CreateStaticMesh(TEXT("/Game/Meshes/SM_FineSphere"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		FineCone(Mesh);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_FineCone"), Mesh);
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
		// Bead of the procedural skeleton: a smooth sphere (vertex normals), stretched along each bone; overlapping
		// beads read as one continuous body.
		FEvoMeshData Mesh;
		const int32 Longitudes = 24, Latitudes = 14;
		auto Point = [&](int32 Lat, int32 Lon)
		{
			const float Theta = PI * Lat / Latitudes, Phi = 2.f * PI * Lon / Longitudes;
			return FVector3f(FMath::Sin(Theta) * FMath::Cos(Phi), FMath::Sin(Theta) * FMath::Sin(Phi), FMath::Cos(Theta));
		};
		for (int32 Lat = 0; Lat < Latitudes; ++Lat)
		{
			for (int32 Lon = 0; Lon < Longitudes; ++Lon)
			{
				const FVector3f A = Point(Lat, Lon), B = Point(Lat + 1, Lon), C = Point(Lat + 1, Lon + 1), D = Point(Lat, Lon + 1);
				if (Lat > 0) { Mesh.AddTriangle(A * 50.f, B * 50.f, D * 50.f, (A + B + D) / 3.f, White, true, A, B, D); }
				if (Lat < Latitudes - 1) { Mesh.AddTriangle(B * 50.f, C * 50.f, D * 50.f, (B + C + D) / 3.f, White, true, B, C, D); }
			}
		}
		CreateStaticMesh(TEXT("/Game/Meshes/SM_CreatureBead"), Mesh, true);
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
	// Flora and clouds: generated from the recipes of DA_FloraRecipes (/Game/Art: never deleted by -Force, created with the
	// project's defaults). Edit a recipe and press its Generate Meshes button, or regenerate this category.
	{
		const FString RecipesPath = TEXT("/Game/Art/DA_FloraRecipes");
		UEvoFloraRecipes* Recipes = AssetExists(RecipesPath) ? LoadAsset<UEvoFloraRecipes>(RecipesPath) : nullptr;
		if (!Recipes)
		{
			UPackage* Package = CreatePackage(*RecipesPath);
			Recipes = NewObject<UEvoFloraRecipes>(Package, TEXT("DA_FloraRecipes"), RF_Public | RF_Standalone);
			UEvoFloraRecipes::FillDefaults(Recipes->Recipes);
			Recipes->DefaultsVersion = UEvoFloraRecipes::CurrentDefaultsVersion;
			SaveAsset(Recipes);
		}
		else if (Recipes->UpgradeDefaults())
		{
			// Recipes added to the project since this asset was made (owner edits are kept).
			Recipes->MarkPackageDirty();
			SaveAsset(Recipes);
		}
		UEvoFloraRecipes::Generate(Recipes->Recipes, false);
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

	// ---- Remains (100 units long; the food plants, kelp and corals come from DA_FloraRecipes)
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
	// Creature pieces made in Blender (Tools/Art/Creatures): the meshes only, the Creatures category places them.
	{
		const UEvoCreatureArt* Art = UEvoCreatureArt::Get(false);
		TArray<FString> Log;
		UEvoCreatureArt::Import(Art ? Art->Folder : FString(TEXT("Tools/Art/Creatures")), bForce, false, Log);
	}
}
