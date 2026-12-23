// Evolution — the skin on bones of the creatures (prototype, evo.BodySkin): its skeletal mesh and skeleton from EvoSkin, its place in the visual sets.

#include "EvoContentBuilder.h"
#include "Creatures/EvoCreatureSkin.h"
#include "Creatures/EvoCreatureVisualSet.h"

#include "Animation/Skeleton.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "BoneWeights.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "ReferenceSkeleton.h"
#include "SkeletalMeshAttributes.h"
#include "StaticToSkeletalMeshConverter.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogEvoSkinBuilder, Log, All);

USkeletalMesh* FEvoContentBuilder::CreateCreatureSkin(const FString& PackagePath, const FString& SkeletonPath, UMaterialInterface* Material)
{
	if (AssetExists(PackagePath))
	{
		return LoadAsset<USkeletalMesh>(PackagePath);
	}

	EvoSkin::FMesh Skin;
	EvoSkin::BuildMesh(Skin);

	// A root that never moves, then every bone straight under it: the game gives each one its place in the body, not its angle from a neighbour.
	FReferenceSkeleton Bones;
	{
		FReferenceSkeletonModifier Modifier(Bones, nullptr);
		Modifier.Add(FMeshBoneInfo(FName(TEXT("root")), FString(TEXT("root")), INDEX_NONE), FTransform::Identity, false);
		for (int32 Bone = 0; Bone < EvoSkin::NumBones; ++Bone)
		{
			const FName Name = EvoSkin::GetBoneName(Bone);
			Modifier.Add(FMeshBoneInfo(Name, Name.ToString(), 0), EvoSkin::GetBindPose(Bone), false);
		}
	}

	FMeshDescription Description;
	FSkeletalMeshAttributes Attributes(Description);
	Attributes.Register(false);
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	FSkinWeightsVertexAttributesRef Weights = Attributes.GetVertexSkinWeights(NAME_None);
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	TVertexInstanceAttributesRef<FVector4f> Colors = Attributes.GetVertexInstanceColors();
	TPolygonGroupAttributesRef<FName> SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();

	const FName Slot(TEXT("Skin"));
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	SlotNames[Group] = Slot;
	Description.ReserveNewVertices(Skin.Vertices.Num());
	Description.ReserveNewVertexInstances(Skin.Vertices.Num());
	Description.ReserveNewTriangles(Skin.Triangles.Num() / 3);

	// Corners at the same place (the seam, the tips) share one vertex and its bones; a corner no triangle uses is left out.
	TMap<FVector3f, FVertexID> Welded;
	TArray<FVertexInstanceID> Corners;
	Corners.Init(FVertexInstanceID(INDEX_NONE), Skin.Vertices.Num());
	auto CornerOf = [&](int32 Index)
	{
		if (Corners[Index].GetValue() == INDEX_NONE)
		{
			const EvoSkin::FVertex& Source = Skin.Vertices[Index];
			FVertexID Vertex;
			if (const FVertexID* Found = Welded.Find(Source.Position))
			{
				Vertex = *Found;
			}
			else
			{
				Vertex = Description.CreateVertex();
				Positions[Vertex] = Source.Position;
				Welded.Add(Source.Position, Vertex);
				const UE::AnimationCore::FBoneWeight Follows[2] =
				{
					UE::AnimationCore::FBoneWeight(static_cast<FBoneIndexType>(Source.Bones[0] + 1), 1.f - Source.SecondWeight),
					UE::AnimationCore::FBoneWeight(static_cast<FBoneIndexType>(Source.Bones[1] + 1), Source.SecondWeight)
				};
				Weights.Set(Vertex, MakeArrayView(Follows, Source.SecondWeight > 0.f ? 2 : 1), UE::AnimationCore::FBoneWeightsSettings());
			}
			Corners[Index] = Description.CreateVertexInstance(Vertex);
			Normals[Corners[Index]] = Source.Normal;
			UVs.Set(Corners[Index], 0, Source.UV);
			Colors[Corners[Index]] = FVector4f(1.f, 1.f, 1.f, 1.f);
		}
		return Corners[Index];
	};
	for (int32 Index = 0; Index + 2 < Skin.Triangles.Num(); Index += 3)
	{
		const FVertexInstanceID Triangle[3] = { CornerOf(Skin.Triangles[Index]), CornerOf(Skin.Triangles[Index + 1]), CornerOf(Skin.Triangles[Index + 2]) };
		Description.CreateTriangle(Group, MakeArrayView(Triangle, 3));
	}

	UPackage* Package = CreatePackage(*PackagePath);
	USkeletalMesh* Mesh = NewObject<USkeletalMesh>(Package, *AssetName(PackagePath), RF_Public | RF_Standalone);
	TArray<const FMeshDescription*> Levels;
	Levels.Add(&Description);
	TArray<FSkeletalMaterial> Materials;
	Materials.Add(FSkeletalMaterial(Material, Slot, Slot, nullptr));
	if (!FStaticToSkeletalMeshConverter::InitializeSkeletalMeshFromMeshDescriptions(Mesh, Levels, Materials, Bones, false, true, true))
	{
		UE_LOG(LogEvoSkinBuilder, Error, TEXT("%s: the engine refused the mesh"), *PackagePath);
		return nullptr;
	}
	UPackage* SkeletonPackage = CreatePackage(*SkeletonPath);
	USkeleton* Skeleton = NewObject<USkeleton>(SkeletonPackage, *AssetName(SkeletonPath), RF_Public | RF_Standalone);
	Mesh->SetSkeleton(Skeleton);
	Skeleton->MergeAllBonesToBoneTree(Mesh, false);
	Skeleton->SetPreviewMesh(Mesh, false);
	// The engine builds it in the background: saved once whole.
	FAssetCompilingManager::Get().FinishAllCompilation();
	SaveAsset(Skeleton);
	SaveAsset(Mesh);
	UE_LOG(LogEvoSkinBuilder, Display, TEXT("%s: %d triangles on %d bones"), *PackagePath, Skin.Triangles.Num() / 3, EvoSkin::NumBones);
	return Mesh;
}

void FEvoContentBuilder::BuildCreatureSkin()
{
	const FString MaterialPath = TEXT("/Game/Materials/M_CreatureSkinOnBones");
	BuildSkinMaterial(MaterialPath);
	UMaterialInterface* Material = LoadAsset<UMaterialInterface>(MaterialPath);
	USkeletalMesh* Mesh = CreateCreatureSkin(TEXT("/Game/Meshes/Creatures/SK_CreatureSkin"), TEXT("/Game/Meshes/Creatures/SKEL_CreatureSkin"), Material);
	if (!Mesh || !Material)
	{
		++Errors;
		return;
	}

	// Every look whose body is assembled by the skeleton; a skin the owner chose for one of them is kept.
	TArray<FAssetData> Assets;
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.SearchAllAssets(true);
	Registry.GetAssetsByPath(TEXT("/Game/Data/Creatures"), Assets, true);
	for (const FAssetData& Asset : Assets)
	{
		UEvoCreatureVisualSet* Set = Cast<UEvoCreatureVisualSet>(Asset.GetAsset());
		if (!Set || !Set->Skeleton.bEnabled || (Set->Skeleton.SkinMesh && Set->Skeleton.SkinMaterial)) { continue; }
		Set->Modify();
		if (!Set->Skeleton.SkinMesh) { Set->Skeleton.SkinMesh = Mesh; }
		if (!Set->Skeleton.SkinMaterial) { Set->Skeleton.SkinMaterial = Material; }
		Set->PostEditChange();
		SaveAsset(Set);
		UE_LOG(LogEvoSkinBuilder, Display, TEXT("%s: skin on bones, seen with evo.BodySkin 1"), *Set->GetName());
	}
}
