// Evolution — procedural low poly meshes and power icons.

#include "EvoContentBuilder.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"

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
		// Leg: pivot at the hip, 100 units down, with a rounded foot.
		FEvoMeshData Mesh;
		Mesh.AddCylinder(FVector3f::ZeroVector, -92.f, 50.f, 36.f, 6, White);
		Mesh.AddIcosphere(FVector3f(10.f, 0.f, -94.f), FVector3f(58.f, 46.f, 26.f), 1, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_CreatureLeg"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddCone(FVector3f::ZeroVector, 100.f, 50.f, 7, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Cone"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		const FLinearColor Trunk(0.f, 0.35f, 0.f);
		Mesh.AddCylinder(FVector3f(0.f, 0.f, -6.f), 32.f, 9.f, 6.f, 6, Trunk);
		Mesh.AddCone(FVector3f(0.f, 0.f, 16.f), 44.f, 40.f, 7, FLinearColor(1.f, 0.55f, 0.f));
		Mesh.AddCone(FVector3f(0.f, 0.f, 38.f), 38.f, 31.f, 7, FLinearColor(1.f, 0.78f, 0.f));
		Mesh.AddCone(FVector3f(0.f, 0.f, 58.f), 42.f, 22.f, 7, FLinearColor(1.f, 1.f, 0.f));
		CreateStaticMesh(TEXT("/Game/Meshes/SM_TreePine"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		const FLinearColor Trunk(0.f, 0.35f, 0.f);
		Mesh.AddCylinder(FVector3f(0.f, 0.f, -6.f), 48.f, 8.f, 6.f, 6, Trunk);
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 64.f), FVector3f(36.f, 36.f, 32.f), 1, FLinearColor(1.f, 1.f, 0.f), 0.12f, 1);
		Mesh.AddIcosphere(FVector3f(16.f, 8.f, 48.f), FVector3f(22.f, 22.f, 20.f), 1, FLinearColor(1.f, 0.75f, 0.f), 0.12f, 2);
		Mesh.AddIcosphere(FVector3f(-13.f, -11.f, 52.f), FVector3f(20.f, 20.f, 18.f), 1, FLinearColor(1.f, 0.8f, 0.f), 0.12f, 3);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_TreeRound"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f(0.f, 0.f, 24.f), FVector3f(36.f, 36.f, 28.f), 1, FLinearColor(1.f, 0.95f, 0.f), 0.1f, 4);
		Mesh.AddIcosphere(FVector3f(24.f, 10.f, 16.f), FVector3f(24.f, 24.f, 19.f), 1, FLinearColor(1.f, 0.8f, 0.f), 0.1f, 5);
		Mesh.AddIcosphere(FVector3f(-20.f, -9.f, 14.f), FVector3f(22.f, 22.f, 17.f), 1, FLinearColor(1.f, 0.75f, 0.f), 0.1f, 6);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Bush"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddIcosphere(FVector3f::ZeroVector, FVector3f(50.f), 1, White, 0.08f, 7);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_CloudPuff"), Mesh);
	}
	{
		FEvoMeshData Mesh;
		Mesh.AddRing(84.f, 100.f, 48, 0.f, White);
		CreateStaticMesh(TEXT("/Game/Meshes/SM_Ring"), Mesh);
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
	CreateTexture(TEXT("/Game/UI/Icons/T_Icon_Meteor"), Size, [](float X, float Y)
	{
		const float Rock = Circle(X, Y, 82.f, 46.f, 22.f);
		const float Trail1 = Segment(X, Y, 66.f, 62.f, 18.f, 110.f, 12.f);
		const float Trail2 = Segment(X, Y, 60.f, 40.f, 26.f, 74.f, 7.f);
		const float Trail3 = Segment(X, Y, 88.f, 70.f, 54.f, 104.f, 7.f);
		return FMath::Max(FMath::Max(Rock, Trail1), FMath::Max(Trail2, Trail3));
	});
}
