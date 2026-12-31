// Evolution — a mesh made by code, and the Static Mesh asset written from it.

#include "EvoMeshData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "Misc/PackageName.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshCompiler.h"
#include "UObject/Package.h"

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

/** Triangles one after the other to the engine's editable mesh, all in one material slot. */
static void DescribeMesh(const FEvoMeshData& Data, FMeshDescription& Description)
{
	const auto& [Positions, Normals, UVs, Colors] = Data;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();

	TVertexAttributesRef<FVector3f> OutPositions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> OutNormals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector2f> OutUVs = Attributes.GetVertexInstanceUVs();
	TVertexInstanceAttributesRef<FVector4f> OutColors = Attributes.GetVertexInstanceColors();
	TPolygonGroupAttributesRef<FName> SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();

	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	SlotNames[Group] = TEXT("Default");

	const int32 VertexCount = Positions.Num();
	Description.ReserveNewVertices(VertexCount);
	Description.ReserveNewVertexInstances(VertexCount);
	Description.ReserveNewTriangles(VertexCount / 3);

	TArray<FVertexInstanceID> Instances;
	Instances.Reserve(VertexCount);
	// Corners at the same position share one vertex (normals and colours stay per corner): LODs can then be reduced.
	TMap<FVector3f, FVertexID> Welded;
	for (int32 Index = 0; Index < VertexCount; ++Index)
	{
		FVertexID Vertex;
		if (const FVertexID* Found = Welded.Find(Positions[Index]))
		{
			Vertex = *Found;
		}
		else
		{
			Vertex = Description.CreateVertex();
			OutPositions[Vertex] = Positions[Index];
			Welded.Add(Positions[Index], Vertex);
		}
		const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
		OutNormals[Instance] = Normals[Index];
		OutUVs.Set(Instance, 0, UVs.IsValidIndex(Index) ? UVs[Index] : FVector2f::ZeroVector);
		const FLinearColor& Color = Colors.IsValidIndex(Index) ? Colors[Index] : FLinearColor::White;
		OutColors[Instance] = FVector4f(Color.R, Color.G, Color.B, Color.A);
		Instances.Add(Instance);
	}
	for (int32 Index = 0; Index + 2 < VertexCount; Index += 3)
	{
		const FVertexInstanceID Triangle[3] = { Instances[Index], Instances[Index + 1], Instances[Index + 2] };
		Description.CreateTriangle(Group, MakeArrayView(Triangle, 3));
	}
}

UStaticMesh* FEvoMeshData::WriteAsset(const FString& PackagePath, bool bLODs) const
{
	// Detailed models (trees, rocks...) get two lighter LODs, reduced automatically, for the many small instances far away.
	const float Screens[] = { 0.1f, 0.035f }, Reduced[] = { 0.45f, 0.2f };
	const int32 Lighter = bLODs && Positions.Num() / 3 >= 240 ? 2 : 0;
	return WriteAsset(PackagePath, MakeArrayView(this, 1), MakeArrayView(Screens, Lighter), MakeArrayView(Reduced, Lighter));
}

UStaticMesh* FEvoMeshData::WriteAsset(const FString& PackagePath, TConstArrayView<FEvoMeshData> Levels, TConstArrayView<float> Screens, TConstArrayView<float> Reduced,
	TConstArrayView<UMaterialInterface*> Materials, bool bNanite)
{
	const FString Name = FPackageName::GetShortName(PackagePath);
	UStaticMesh* Mesh = FPackageName::DoesPackageExist(PackagePath) ? LoadObject<UStaticMesh>(nullptr, *(PackagePath + TEXT(".") + Name)) : nullptr;
	if (Mesh)
	{
		// A mesh just loaded may still be compiling in the background: that is finished first.
		FStaticMeshCompilingManager::Get().FinishCompilation({ Mesh });
		Mesh->Modify();
		Mesh->SetNumSourceModels(0);
		Mesh->GetStaticMaterials().Reset();
	}
	else
	{
		Mesh = NewObject<UStaticMesh>(CreatePackage(*PackagePath), *Name, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Mesh);
	}

	TArray<UMaterialInterface*, TInlineAllocator<2>> Slots;
	for (UMaterialInterface* Material : Materials) { Slots.AddUnique(Material); }
	if (Slots.IsEmpty()) { Slots.Add(nullptr); }
	for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
	{
		const FName Label = Slot == 0 ? FName(TEXT("Default")) : FName(*FString::Printf(TEXT("Default_%d"), Slot));
		Mesh->GetStaticMaterials().Add(FStaticMaterial(Slots[Slot], Label, Label));
	}
	Mesh->GetSectionInfoMap().Clear();
	for (int32 Level = 0; Level < Materials.Num(); ++Level) { Mesh->GetSectionInfoMap().Set(Level, 0, FMeshSectionInfo(Slots.Find(Materials[Level]))); }
	Mesh->GetOriginalSectionInfoMap().CopyFrom(Mesh->GetSectionInfoMap());
	FMeshBuildSettings BuildSettings;
	for (int32 Level = 0; Level < Levels.Num(); ++Level)
	{
		FStaticMeshSourceModel& SourceModel = Mesh->AddSourceModel();
		SourceModel.BuildSettings.bRecomputeNormals = false;
		SourceModel.BuildSettings.bRecomputeTangents = true;
		SourceModel.BuildSettings.bUseMikkTSpace = true;
		SourceModel.BuildSettings.bGenerateLightmapUVs = false;
		SourceModel.BuildSettings.bRemoveDegenerates = false;
		SourceModel.BuildSettings.bUseFullPrecisionUVs = false;
		BuildSettings = SourceModel.BuildSettings;
		FMeshDescription Description;
		DescribeMesh(Levels[Level], Description);
		FMeshDescription* ModelDescription = Mesh->CreateMeshDescription(Level);
		*ModelDescription = MoveTemp(Description);
		Mesh->CommitMeshDescription(Level);
	}
	for (const float Share : Reduced)
	{
		FStaticMeshSourceModel& Model = Mesh->AddSourceModel();
		Model.BuildSettings = BuildSettings;
		Model.ReductionSettings.PercentTriangles = Share;
		Model.ReductionSettings.PercentVertices = Share;
		Model.ReductionSettings.BaseLODModel = Levels.Num() - 1;
	}
	if (Mesh->GetNumSourceModels() > 1)
	{
		Mesh->SetAutoComputeLODScreenSize(false);
		Mesh->GetSourceModel(0).ScreenSize.Default = 1.f;
		for (int32 Lod = 1; Lod < Mesh->GetNumSourceModels(); ++Lod) { Mesh->GetSourceModel(Lod).ScreenSize.Default = Screens[Lod - 1]; }
	}
	if (bNanite)
	{
		// Leaves keep covering as much of the crown when Nanite removes some of them.
		Mesh->GetNaniteSettings().bEnabled = true;
		Mesh->GetNaniteSettings().ShapePreservation = ENaniteShapePreservation::PreserveArea;
	}
	Mesh->SetLightMapCoordinateIndex(0);
	Mesh->Build(false);
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	return Mesh;
}
