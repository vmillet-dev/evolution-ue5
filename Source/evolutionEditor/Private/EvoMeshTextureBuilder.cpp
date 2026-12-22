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
	// Editing tools (phase 6B).
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Flatten"), Size, [](float X, float Y)
	{
		return FMath::Max3(FilledRect(X,Y,14,70,114,86), Segment(X,Y,64,18,64,48,10), Triangle(X,Y,{46,42},{82,42},{64,62}));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Smooth"), Size, [](float X, float Y)
	{
		const float Hill = FMath::Max(Ellipse(X,Y,44,92,34,38,0), Ellipse(X,Y,86,98,32,26,0));
		return FMath::Max(Y < 96.f ? Hill : 0.f, FilledRect(X,Y,10,94,118,104));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Sea"), Size, [](float X, float Y)
	{
		auto Wave = [X, Y](float Level, float Phase) { return X > 12.f && X < 116.f ? Fill(FMath::Abs(Y - Level - 6.f * FMath::Sin(X * 0.12f + Phase)) - 5.f) : 0.f; };
		const float Arrows = FMath::Max3(Segment(X,Y,64,24,64,54,9), Triangle(X,Y,{48,32},{80,32},{64,12}), Triangle(X,Y,{48,46},{80,46},{64,64}));
		return FMath::Max3(Wave(80.f, 0.f), Wave(102.f, 1.5f), Arrows);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Climate"), Size, [](float X, float Y)
	{
		const float Glass = FMath::Max3(FilledRect(X,Y,36,22,52,82), Circle(X,Y,44,22,8), Circle(X,Y,44,92,16));
		const float Drop = FMath::Max(Circle(X,Y,88,78,17), Triangle(X,Y,{73,70},{103,70},{88,34}));
		return FMath::Max(Glass, Drop);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Soil"), Size, [](float X, float Y)
	{
		const float Sprout = FMath::Max3(Segment(X,Y,64,72,64,36,7), Ellipse(X,Y,48,34,18,9,30), Ellipse(X,Y,80,28,18,9,-30));
		const float Ground = FilledRect(X,Y,14,72,114,108) * (1.f - FMath::Max3(Circle(X,Y,36,90,5), Circle(X,Y,66,96,5), Circle(X,Y,94,87,5)));
		return FMath::Max(Sprout, Ground);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Mushroom"), Size, [](float X, float Y)
	{
		const float Cap = (Y < 62.f ? Ellipse(X,Y,64,58,48,38,0) : 0.f) * (1.f - FMath::Max3(Circle(X,Y,46,44,6), Circle(X,Y,72,36,7), Circle(X,Y,90,52,5)));
		return FMath::Max(Cap, FilledRect(X,Y,52,60,76,108));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Lichen"), Size, [](float X, float Y)
	{
		const float Rock = FMath::Max(Ellipse(X,Y,64,92,50,24,0), Ellipse(X,Y,78,74,30,26,0));
		const float Crust = FMath::Max3(Circle(X,Y,38,60,16), Circle(X,Y,60,42,14), Circle(X,Y,90,36,13));
		const float Holes = FMath::Max3(Circle(X,Y,38,60,7), Circle(X,Y,60,42,6), Circle(X,Y,90,36,6));
		return FMath::Max(Rock * (1.f - FMath::Max(Circle(X,Y,38,60,21), Circle(X,Y,60,42,19))), Crust * (1.f - Holes));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Cactus"), Size, [](float X, float Y)
	{
		const float Left = FMath::Max(Segment(X,Y,64,78,32,78,14), Segment(X,Y,32,78,32,52,14));
		const float Right = FMath::Max(Segment(X,Y,64,64,96,64,14), Segment(X,Y,96,64,96,38,14));
		return FMath::Max3(Segment(X,Y,64,108,64,26,24), Left, Right);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Thicket"), Size, [](float X, float Y)
	{
		const float Bush = FMath::Max3(Circle(X,Y,38,78,25), Circle(X,Y,64,58,29), Circle(X,Y,91,78,25));
		return FMath::Max(Bush, FilledRect(X,Y,20,86,108,104)) * (1.f - FMath::Max(Circle(X,Y,52,80,6), Circle(X,Y,76,80,6)));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Herbs"), Size, [](float X, float Y)
	{
		const float Leaf = Ellipse(X,Y,60,60,28,48,20) * (1.f - Segment(X,Y,50,96,70,26,4));
		const float Cross = FMath::Max(FilledRect(X,Y,95,22,103,50), FilledRect(X,Y,85,32,113,40));
		return FMath::Max3(Leaf, Segment(X,Y,48,98,42,116,7), Cross);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Willow"), Size, [](float X, float Y)
	{
		const float Stem = FMath::Max3(Segment(X,Y,64,110,64,66,8), Segment(X,Y,64,84,36,54,6), Segment(X,Y,64,78,92,50,6));
		const float Leaves = FMath::Max3(Ellipse(X,Y,32,46,18,10,40), Ellipse(X,Y,64,50,11,22,0), Ellipse(X,Y,96,42,18,10,-40));
		return FMath::Max(Stem, Leaves);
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
	// Levers of the world (phase 7E-3).
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Sky"), Size, [](float X, float Y)
	{
		// A sun on its tilted yearly course.
		const float Orbit = Ellipse(X, Y, 64.f, 66.f, 52.f, 22.f, -18.f) * (1.f - Ellipse(X, Y, 64.f, 66.f, 45.f, 15.f, -18.f));
		return FMath::Max(Orbit, Circle(X, Y, 98.f, 52.f, 15.f));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Wind"), Size, [](float X, float Y)
	{
		auto Gust = [X, Y](float Level, float Start, float End)
		{
			return X > Start && X < End ? Fill(FMath::Abs(Y - Level - 5.f * FMath::Sin((X - Start) * 0.09f)) - 4.5f) : 0.f;
		};
		const float Curl = Circle(X, Y, 96.f, 34.f, 13.f) * (1.f - Circle(X, Y, 96.f, 34.f, 6.f)) * (Y > 34.f || X < 96.f ? 1.f : 0.f);
		return FMath::Max3(FMath::Max(Gust(34.f, 12.f, 96.f), Curl), Gust(64.f, 22.f, 116.f), Gust(94.f, 12.f, 86.f));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Weather"), Size, [](float X, float Y)
	{
		// A sun half behind a cloud: skies made clearer or wetter.
		float Sun = Circle(X, Y, 44.f, 44.f, 18.f);
		for (int32 Ray = 0; Ray < 6; ++Ray)
		{
			const float A = FMath::DegreesToRadians(150.f + Ray * 30.f);
			Sun = FMath::Max(Sun, Segment(X, Y, 44.f + FMath::Cos(A) * 26.f, 44.f + FMath::Sin(A) * 26.f, 44.f + FMath::Cos(A) * 36.f, 44.f + FMath::Sin(A) * 36.f, 6.f));
		}
		const float Cloud = FMath::Max(FMath::Max3(Circle(X, Y, 58.f, 78.f, 18.f), Circle(X, Y, 80.f, 66.f, 24.f), Circle(X, Y, 102.f, 80.f, 16.f)), FilledRect(X, Y, 46.f, 78.f, 112.f, 96.f));
		return FMath::Max(Sun * (1.f - Cloud), Cloud);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Ground"), Size, [](float X, float Y)
	{
		// Strata of different grounds, grains in the top one.
		const float Layers = FMath::Max3(FilledRect(X, Y, 14.f, 30.f, 114.f, 50.f), FilledRect(X, Y, 14.f, 58.f, 114.f, 78.f), FilledRect(X, Y, 14.f, 86.f, 114.f, 106.f));
		const float Grains = FMath::Max3(Circle(X, Y, 34.f, 40.f, 4.f), Circle(X, Y, 64.f, 40.f, 4.f), Circle(X, Y, 94.f, 40.f, 4.f));
		return Layers * (1.f - Grains);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Noise"), Size, [](float X, float Y)
	{
		// Waves of sound from a point.
		const float D = FVector2f(X - 30.f, Y - 64.f).Size();
		const bool bAhead = X > 30.f && FMath::Abs(Y - 64.f) < (X - 30.f) * 1.2f;
		const float Rings = bAhead ? FMath::Max3(Fill(FMath::Abs(D - 34.f) - 5.f), Fill(FMath::Abs(D - 58.f) - 5.f), Fill(FMath::Abs(D - 82.f) - 5.f)) : 0.f;
		return FMath::Max(Circle(X, Y, 30.f, 64.f, 13.f), Rings);
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Scent"), Size, [](float X, float Y)
	{
		// Three wisps rising from a source.
		auto Wisp = [X, Y](float Base) { return Y > 22.f && Y < 92.f ? Fill(FMath::Abs(X - Base - 8.f * FMath::Sin(Y * 0.11f)) - 4.5f) : 0.f; };
		return FMath::Max(FMath::Max3(Wisp(40.f), Wisp(64.f), Wisp(88.f)), Ellipse(X, Y, 64.f, 104.f, 36.f, 9.f, 0.f));
	});
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_HeatSource"), Size, [](float X, float Y)
	{
		// A flame over a stone.
		const float Flame = FMath::Max(Ellipse(X, Y, 64.f, 66.f, 22.f, 30.f, 0.f), Triangle(X, Y, { 44.f, 62.f }, { 84.f, 62.f }, { 66.f, 14.f }));
		const float Core = Ellipse(X, Y, 64.f, 74.f, 9.f, 14.f, 0.f);
		return FMath::Max(Flame * (1.f - Core), Ellipse(X, Y, 64.f, 106.f, 42.f, 10.f, 0.f));
	});
}
