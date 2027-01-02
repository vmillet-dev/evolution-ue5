// Evolution — the models made in Blender reach Unreal as they are: what the command brings in, what it refuses, and an animal made of its pieces. Every test works on
// copies of the files of the project, and its assets are never saved in the project. Blender must be installed.

#include "EvoBlenderModels.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimRuntimeTransformProviderData.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedSkinnedMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/EvoSkinPose.h"
#include "Distance/DistPoint3Triangle3.h"
#include "Dom/JsonObject.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAABBTree3.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "ImageUtils.h"
#include "InterchangePipelineBase.h"
#include "Internationalization/Regex.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "PreviewScene.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "ShaderCompiler.h"
#include "SkinnedAssetCompiler.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"
#include "ToolMenus.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace EvoModelTests
{
	static FString Project(const TCHAR* Path) { return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / Path); }

	/** Runs a Blender without a window. Its words are in the message when it fails. */
	static bool RunBlender(FAutomationTestBase& Test, const FString& Arguments)
	{
		int32 Code = -1;
		FString Said, Wrong;
		FPlatformProcess::ExecProcess(*UEvoBlenderModels::FindBlender(), *(TEXT("--background --factory-startup ") + Arguments), &Code, &Said, &Wrong);
		if (Code != 0) { Test.AddError(FString::Printf(TEXT("Blender s'est arrêté (code %d) :\n%s\n%s"), Code, *Said.Right(1500), *Wrong.Right(1500))); }
		return Code == 0;
	}

	/** Runs some Python on a file, as somebody would work on it by hand, and saves it. */
	static bool Edit(FAutomationTestBase& Test, const FString& File, const FString& Python)
	{
		const FString Script = FPaths::ChangeExtension(File, TEXT("py"));
		FFileHelper::SaveStringToFile(TEXT("import bpy\n") + Python + TEXT("\nbpy.ops.wm.save_mainfile(compress=True)\n"), *Script, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		return RunBlender(Test, FString::Printf(TEXT("\"%s\" --python-exit-code 1 --python \"%s\""), *File, *Script));
	}

	/** A picture whose colours say where one is: red to the right, green upwards, blue where asked. */
	static bool SavePicture(const FString& Path, uint8 Blue)
	{
		FImage Image(16, 16, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		for (int32 Y = 0; Y < 16; ++Y) { for (int32 X = 0; X < 16; ++X) { Image.AsBGRA8()[Y * 16 + X] = FColor(X * 17, (15 - Y) * 17, Blue); } }
		return FImageUtils::SaveImageByExtension(*Path, Image);
	}

	/** The folder of the trees, among those of the settings. */
	static FEvoModelSource* FindTrees(UEvoBlenderModels& Models)
	{
		return Models.Sources.FindByPredicate([](const FEvoModelSource& Source) { return Source.Files.EndsWith(TEXT("arbres")); });
	}

	/** Four objects of families that nothing in the command knows, all of them away from the origin. The colour of each point of the first two is known from its place. */
	static const TCHAR* DecorScript = TEXT(R"(import bpy, math, sys
bpy.ops.wm.read_factory_settings(use_empty=True)
D = bpy.data; root = D.collections.new('Décor'); bpy.context.scene.collection.children.link(root); family = D.collections.new('Inconnue'); root.children.link(family)
def box(name, size=(2, 1, 0.5)):
    'Two metres along X, one wide, half of one high, on its origin.'
    bpy.ops.mesh.primitive_cube_add(size=1); o = bpy.context.object; o.name = name
    for v in o.data.vertices: v.co = (v.co.x + 0.5) * size[0], v.co.y * size[1], (v.co.z + 0.5) * size[2]
    for c in o.users_collection: c.objects.unlink(o)
    family.objects.link(o); return o
def material(name):
    m = D.materials.new(name); return m, m.node_tree, next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
def flat(name, rgb):
    i = D.images.new(name, 8, 8, is_data=True); i.pixels.foreach_set([*rgb, 1] * 64); i.pack(); return i
def plug(t, image, to):
    n = t.nodes.new('ShaderNodeTexImage'); n.image = image; t.links.new(n.outputs['Color'], to)

# Pictures plugged as they are. One of them is a file beside this one.
o = box('Borne peinte.001'); o.location = 5, 3, 1; o.rotation_euler = 0, 0, math.radians(90); o.scale = 1, 1, 2
for l in o.data.loops: p = o.data.vertices[l.vertex_index].co; o.data.uv_layers.active.data[l.index].uv = p.x / 2, p.y + 0.5
m, t, p = material('Émail'); o.data.materials.append(m)
plug(t, D.images.load(sys.argv[-1]), p.inputs['Base Color']); plug(t, flat('usure', (0.25, 0.25, 0.25)), p.inputs['Roughness']); p.inputs['Metallic'].default_value = 0.75
n = t.nodes.new('ShaderNodeNormalMap'); plug(t, flat('creux', (0.6, 0.8, 0.9)), n.inputs['Color']); t.links.new(n.outputs[0], p.inputs['Normal'])

# Colours that Blender works out from the place of each point, on a shape without any UV that a modifier doubles; and it shines in the dark.
o = box('Galet'); o.data.uv_layers.remove(o.data.uv_layers[0]); o.location = -4, 0, 0; a = o.modifiers.new('double', 'ARRAY'); a.relative_offset_displace = 1.5, 0, 0
m, t, p = material('Calcul'); o.data.materials.append(m); where, scale = t.nodes.new('ShaderNodeTexCoord'), t.nodes.new('ShaderNodeVectorMath')
scale.operation = 'MULTIPLY_ADD'; scale.inputs[1].default_value = 0.2, 1, 2; scale.inputs[2].default_value = 0, 0.5, 0
t.links.new(where.outputs['Object'], scale.inputs[0]); t.links.new(scale.outputs[0], p.inputs['Base Color']); p.inputs['Roughness'].default_value = 0.375
p.inputs['Emission Color'].default_value = 0, 1, 0.5, 1; p.inputs['Emission Strength'].default_value = 2

# Several shapes held together by an empty, with copies that Geometry Nodes scatter: one at each of the eight corners of a box. One is locked, another hidden.
o = D.objects.new('Lampe', None); family.objects.link(o); o.location = 0, -6, 0; b = box('Pied'); b.parent = o; b.hide_select = True
c = box('Verre', (0.5, 0.5, 0.5)); c.parent = o; c.location = 0, 0, 0.5; c.hide_viewport = True
for x, name, rgb in ((b, 'Bois', (0.5, 0.25, 0.1)), (c, 'Vitre', (0.1, 0.4, 0.8))): m, t, p = material(name); p.inputs['Base Color'].default_value = *rgb, 1; x.data.materials.append(m)
s = box('Semis'); s.parent = o; s.location = 0, 0, 1; g = D.node_groups.new('semis', 'GeometryNodeTree')
for way in ('INPUT', 'OUTPUT'): g.interface.new_socket('Geometry', in_out=way, socket_type='NodeSocketGeometry')
i, u, k, q = (g.nodes.new(x) for x in ('NodeGroupInput', 'NodeGroupOutput', 'GeometryNodeInstanceOnPoints', 'GeometryNodeMeshCube')); q.inputs['Size'].default_value = 0.1, 0.1, 0.1
g.links.new(i.outputs[0], k.inputs['Points']); g.links.new(q.outputs[0], k.inputs['Instance']); g.links.new(k.outputs[0], u.inputs[0]); s.modifiers.new('semis', 'NODES').node_group = g

# An open sheet that stands upright, seen from both sides, with a picture that has holes on its left half.
bpy.ops.mesh.primitive_plane_add(size=1, rotation=(math.radians(90), 0, 0)); o = bpy.context.object; o.name = 'Feuille'
for c in o.users_collection: c.objects.unlink(o)
family.objects.link(o); m, t, p = material('Ajour'); o.data.materials.append(m); i = D.images.new('trous', 8, 8, alpha=True)
i.pixels.foreach_set([x for k in range(64) for x in (0.2, 0.6, 0.4, float(k % 8 > 3))]); i.pack(); n = t.nodes.new('ShaderNodeTexImage'); n.image = i
t.links.new(n.outputs['Color'], p.inputs['Base Color']); t.links.new(n.outputs['Alpha'], p.inputs['Alpha'])
# Settings that somebody left for pictures of their own.
r = bpy.context.scene; r.render.bake.use_selected_to_active = True; r.render.bake.normal_space = 'OBJECT'; r.cycles.film_exposure = 3
bpy.ops.wm.save_as_mainfile(filepath=sys.argv[-2], compress=True)
)");

	/** One piece of each family, a tree and some decor, in a folder of their own, with the settings of the project. */
	class FWorkshop
	{
	public:
		/** The first test that needs it makes it, the next ones find it as they left it. */
		static FWorkshop* Get(FAutomationTestBase& Test)
		{
			static FWorkshop Instance;
			if (!Instance.bReady && !Instance.bTried) { Instance.bTried = true; Instance.bReady = Instance.Make(Test); }
			if (!Instance.bReady) { Test.AddError(TEXT("L'atelier des tests n'a pas pu être préparé")); }
			return Instance.bReady ? &Instance : nullptr;
		}

		const UEvoBlenderModels& Models() const { return *Settings; }
		FString File(const TCHAR* Name) const { return Root / TEXT("animaux") / Name; }
		FString Tree() const { return Root / TEXT("arbres/chene.blend"); }
		FString Decor() const { return Root / TEXT("decors/decor d'essai.blend"); }
		/** A picture that the decor uses, kept beside its file. */
		FString Picture() const { return Root / TEXT("decors/couleurs.png"); }

		template <typename TMesh>
		TMesh* Find(const FString& Name) const
		{
			const FString Path = (std::is_same_v<TMesh, USkeletalMesh> ? Mount + TEXT("Animals/") : Mount + TEXT("Trees/")) + Name;
			TMesh* Mesh = LoadObject<TMesh>(nullptr, *(Path + TEXT(".") + Name));
			if (USkeletalMesh* Skinned = Cast<USkeletalMesh>(static_cast<UObject*>(Mesh))) { FSkinnedAssetCompilingManager::Get().FinishCompilation({ Skinned }); }
			return Mesh;
		}

		/** Something of the decor: a model, or in the folder of its file, a picture or a material. */
		template <typename TAsset>
		TAsset* FindDecor(const FString& Name) const
		{
			const FString Path = Mount + (std::is_same_v<TAsset, UStaticMesh> ? TEXT("Decor/") : TEXT("Decor/decor_d_essai/")) + Name;
			return LoadObject<TAsset>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}

		/** Throws away what Blender made ready. */
		void Forget() const { IFileManager::Get().DeleteDirectory(*(UEvoBlenderModels::WorkFolder() / Mount), false, true); }

		/** Every file it holds, sources and assets, with its MD5 and the moment it was written. */
		TMap<FString, FString> State() const
		{
			TArray<FString> Files;
			IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.*"), true, false);
			TMap<FString, FString> Out;
			for (const FString& Path : Files)
			{
				const FString Kind = FPaths::GetExtension(Path);
				if (Kind == TEXT("blend") || Kind == TEXT("png") || Kind == TEXT("uasset")) { Out.Add(Path, LexToString(FMD5Hash::HashFile(*Path)) + IFileManager::Get().GetTimeStamp(*Path).ToString()); }
			}
			return Out;
		}

		FString Root;
		const FString Mount = TEXT("/EvoModelTest/");
		/** The still body, three trunks and the same with their empty places closed, a tail, a head and the same open for a pair of ears or at all its places, both sides of an ear,
		 *  of a limb, of a foot and of three caps, a tree, and four objects of the decor. */
		static constexpr int32 Num = 24 + 4;

	private:
		bool Make(FAutomationTestBase& Test)
		{
			if (UEvoBlenderModels::FindBlender().IsEmpty()) { Test.AddError(TEXT("Blender est introuvable : l'installer, ou donner son chemin dans la variable BLENDER")); return false; }
			// Unreal checks what it saves a moment later, whichever test is running then, and knows no assets outside of the project: these are not for it.
			UObject* Checks = FindObjectChecked<UClass>(nullptr, TEXT("/Script/DataValidation.DataValidationSettings"))->GetDefaultObject();
			FindFProperty<FBoolProperty>(Checks->GetClass(), TEXT("bValidateOnSave"))->SetPropertyValue_InContainer(Checks, false);
			Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/Modeles"));
			IFileManager::Get().DeleteDirectory(*Root, false, true);
			Forget();
			FPackageName::RegisterMountPoint(Mount, Root / TEXT("Content/"));
			const TCHAR* Kept[][2] = { { TEXT("troncs"), TEXT("Trunk_Plain") }, { TEXT("queues"), TEXT("Tail_Plain") }, { TEXT("tetes"), TEXT("Head_Grazer") }, { TEXT("membres"), TEXT("Limb_Plain") },
				{ TEXT("pieds"), TEXT("End_Paw") }, { TEXT("bouchons"), TEXT("Cap_Plain") }, { TEXT("sens"), TEXT("Sense_Lance") }, { TEXT("gabarit"), nullptr } };
			for (const auto& [Name, Piece] : Kept)
			{
				const FString Copy = File(Name) + TEXT(".blend");
				IFileManager::Get().Copy(*Copy, *(Project(TEXT("Tools/Art/Blender/animaux")) / Name + TEXT(".blend")));
				// One piece of each is enough, and ten times faster.
				if (Piece && !Edit(Test, Copy, FString::Printf(TEXT("for o in list(bpy.data.objects):\n    if o.type == 'MESH' and o.name != '%s': bpy.data.objects.remove(o)"), Piece))) { return false; }
			}
			IFileManager::Get().Copy(*Tree(), *Project(TEXT("Tools/Art/Blender/arbres/chene.blend")));
			const FString Script = Root / TEXT("decor.py");
			FFileHelper::SaveStringToFile(DecorScript, *Script, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(Decor()), true);
			if (!SavePicture(Picture(), 51) || !RunBlender(Test, FString::Printf(TEXT("--python-exit-code 1 --python \"%s\" -- \"%s\" \"%s\""), *Script, *Decor(), *Picture()))) { return false; }

			const UEvoBlenderModels* Real = LoadObject<UEvoBlenderModels>(nullptr, TEXT("/Game/Art/DA_BlenderModels.DA_BlenderModels"));
			if (!Test.TestNotNull(TEXT("DA_BlenderModels"), Real)) { return false; }
			UEvoBlenderModels* Copy = DuplicateObject<UEvoBlenderModels>(Real, GetTransientPackage());
			for (FEvoModelSource& Source : Copy->Sources)
			{
				const bool bPieces = Source.Kind == EEvoModelKind::Pieces, bTrees = &Source == FindTrees(*Copy), bDecor = !bPieces && !bTrees;
				Source.Files = FPaths::GetPath(bTrees ? Tree() : bDecor ? Decor() : File(TEXT("x")));
				Source.Content = Mount + (bTrees ? TEXT("Trees") : bDecor ? TEXT("Decor") : TEXT("Animals"));
			}
			Copy->OpenHeads = { TEXT("0"), TEXT("01234567") };
			Settings.Reset(Copy);
			const FEvoModelReport Report = Copy->Update();
			Test.TestEqual(TEXT("Refus et erreurs du premier passage"), Report.Succeeded() ? FString() : FString::Join(Report.Lines(), TEXT("\n")), FString());
			Test.TestEqual(TEXT("Modèles du premier passage"), Report.Changed.Num(), Num);
			return Report.Succeeded();
		}

		TStrongObjectPtr<UEvoBlenderModels> Settings;
		bool bReady = false, bTried = false;
	};

	static TSharedPtr<FJsonObject> ReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (FFileHelper::LoadFileToString(Text, *Path)) { FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root); }
		return Root;
	}

	static TArray<FVector3f> ReadVectors(const FString& Path)
	{
		TArray<uint8> Bytes;
		FFileHelper::LoadFileToArray(Bytes, *Path);
		TArray<FVector3f> Out;
		Out.SetNumUninitialized(Bytes.Num() / sizeof(FVector3f));
		FMemory::Memcpy(Out.GetData(), Bytes.GetData(), Out.Num() * sizeof(FVector3f));
		return Out;
	}

	static FVector Vector(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		const TArray<TSharedPtr<FJsonValue>>& V = Object->GetArrayField(Field);
		return FVector(V[0]->AsNumber(), V[1]->AsNumber(), V[2]->AsNumber());
	}

	/** A vertex as the graphics card gets it, on the bones of a body. */
	struct FSkinned
	{
		/** Which vertex of the file it comes from. */
		int32 Source = 0;
		FVector3f Position, Normal, Tangent;
		const FSoftSkinVertex* Vertex = nullptr;

		/** What it is made of (evo_piece.py, put). */
		bool IsSkin() const { return FMath::RoundToInt32(Vertex->UVs[1].X * 5.f) == 0; }
		bool IsLock() const { return FMath::RoundToInt32(Vertex->UVs[1].X * 5.f) == 1; }
	};

	/** The vertices of a mesh, moved by its bones (component space; none: at rest), with the same arithmetic as the graphics card. */
	static TArray<FSkinned> Skin(USkeletalMesh& Mesh, TFunctionRef<FTransform(FName, const FTransform&)> Pose)
	{
		const FReferenceSkeleton& Bones = Mesh.GetRefSkeleton();
		TArray<FMatrix44f> Matrices;
		for (int32 Bone = 0; Bone < Bones.GetNum(); ++Bone)
		{
			const FTransform Rest = Bones.GetRefBonePose()[Bone];
			Matrices.Add(Mesh.GetRefBasesInvMatrix()[Bone] * FMatrix44f((Bone == 0 ? Rest : Pose(Bones.GetBoneName(Bone), Rest)).ToMatrixWithScale()));
		}
		const FSkeletalMeshLODModel& Model = Mesh.GetImportedModel()->LODModels[0];
		TArray<FSkinned> Out;
		for (const FSkelMeshSection& Section : Model.Sections)
		{
			for (const FSoftSkinVertex& Vertex : Section.SoftVertices)
			{
				FMatrix44f Sum(ForceInitToZero);
				for (int32 K = 0; K < MAX_TOTAL_INFLUENCES; ++K)
				{
					if (Vertex.InfluenceWeights[K]) { Sum += Matrices[Section.BoneMap[Vertex.InfluenceBones[K]]] * (Vertex.InfluenceWeights[K] / static_cast<float>(MAX_uint16)); }
				}
				Sum.M[3][3] = 1.f;
				FSkinned& Point = Out.AddDefaulted_GetRef();
				Point.Source = Model.MeshToImportVertexMap[Out.Num() - 1];
				Point.Position = Sum.TransformPosition(Vertex.Position);
				Point.Normal = FVector3f(Sum.TransformVector(FVector3f(Vertex.TangentZ))).GetSafeNormal();
				Point.Tangent = Sum.TransformVector(Vertex.TangentX).GetSafeNormal();
				Point.Vertex = &Vertex;
			}
		}
		return Out;
	}

	/** Unreal counts Y to the right, in centimetres. */
	static FVector3f FromBlender(const FVector& P) { return FVector3f(P.X, -P.Y, P.Z); }
	static FIntVector Cell(const FVector3f& P, float Size) { return FIntVector(FMath::RoundToInt32(P.X / Size), FMath::RoundToInt32(P.Y / Size), FMath::RoundToInt32(P.Z / Size)); }

	/** The skin of a piece: its triangles, the edges of its collars, and what goes on from there under its neighbour. Vertices at the same place are one. */
	struct FHide
	{
		TArray<FSkinned> Points;
		TArray<FIntVector> Triangles;
		/** First point at the place of each point. */
		TArray<int32> Same;
		/** The edges of the skin at its collars, by the points at their ends. */
		TArray<FIntPoint> Rim;
		/** Where its margins end. */
		TSet<int32> Ends;

		FHide(USkeletalMesh& Mesh, TFunctionRef<FTransform(FName, const FTransform&)> Pose) : Points(Skin(Mesh, Pose))
		{
			const TArray<FSkinned> Rest = Skin(Mesh, [](FName, const FTransform& Still) { return Still; });
			const FSkeletalMeshLODModel& Model = Mesh.GetImportedModel()->LODModels[0];
			TMap<FIntVector, int32> At;
			for (int32 Index = 0; Index < Points.Num(); ++Index)
			{
				Same.Add(Points[Index].IsSkin() ? At.FindOrAdd(Cell(Rest[Index].Position, 0.002f), Index) : Index);
			}
			for (int32 Index = 0; Index + 2 < Model.IndexBuffer.Num(); Index += 3)
			{
				const FIntVector T(Same[Model.IndexBuffer[Index]], Same[Model.IndexBuffer[Index + 1]], Same[Model.IndexBuffer[Index + 2]]);
				if (Points[T.X].IsSkin()) { Triangles.Add(T); }
			}
			// A margin hangs from a collar: its triangles are the only ones that touch an open edge. Without them, the skin stops at its collars.
			for (const FIntPoint& Edge : FindOpenEdges()) { Ends.Append({ Edge.X, Edge.Y }); }
			Triangles.RemoveAll([this](const FIntVector& T) { return Ends.Contains(T.X) || Ends.Contains(T.Y) || Ends.Contains(T.Z); });
			Rim = FindOpenEdges();
		}

		TArray<FIntPoint> FindOpenEdges() const
		{
			TMap<FIntPoint, int32> Edges;
			for (const FIntVector& T : Triangles)
			{
				for (int32 K = 0; K < 3; ++K) { ++Edges.FindOrAdd(FIntPoint(FMath::Min(T[K], T[(K + 1) % 3]), FMath::Max(T[K], T[(K + 1) % 3]))); }
			}
			TArray<FIntPoint> Out;
			for (const auto& [Edge, Count] : Edges) { if (Count == 1) { Out.Add(Edge); } }
			return Out;
		}
	};

	/** How a piece meets its neighbour: the edges of its collars, those that the neighbour does not have at the same place, and those where their normals differ. */
	struct FSeam
	{
		int32 Shared = 0, Open = 0, Creased = 0;

		/** Skip: the points of a collar that another neighbour is for. */
		FSeam(const FHide& Mine, const FHide& Other, TFunctionRef<bool(int32)> Skip)
		{
			TMap<FIntVector, int32> Beside;
			TSet<FIntPoint> Edges;
			for (const FIntPoint& Edge : Other.Rim)
			{
				for (const int32 Point : { Edge.X, Edge.Y })
				{
					for (int32 K = 0; K < 8; ++K) { Beside.Add(Cell(Other.Points[Point].Position + FVector3f(K & 1 ? 0.01f : -0.01f, K & 2 ? 0.01f : -0.01f, K & 4 ? 0.01f : -0.01f), 0.05f), Point); }
				}
				Edges.Append({ Edge, FIntPoint(Edge.Y, Edge.X) });
			}
			for (const FIntPoint& Edge : Mine.Rim)
			{
				if (Skip(Edge.X)) { continue; }
				const int32* A = Beside.Find(Cell(Mine.Points[Edge.X].Position, 0.05f));
				const int32* B = Beside.Find(Cell(Mine.Points[Edge.Y].Position, 0.05f));
				++Shared;
				if (!A || !B || !Edges.Contains(FIntPoint(*A, *B))) { ++Open; continue; }
				Creased += (Mine.Points[Edge.X].Normal | Other.Points[*A].Normal) < 0.9999f;
			}
		}
	};

	/** What carries an ear to a place of a head, as in the game. */
	static FTransform FindSeat(const USkeletalMesh& Head, const USkeletalMesh& Ear, int32 Place, bool bLeft)
	{
		FMatrix3x4 Seat;
		FMatrix Out = FMatrix::Identity;
		if (!FEvoSkinBinding::FindSeat(Head, Ear, Place, bLeft, Seat)) { return FTransform(FVector(0., 0., -1.e6)); }
		for (int32 Row = 0; Row < 3; ++Row) { for (int32 Column = 0; Column < 4; ++Column) { Out.M[Column][Row] = Seat.M[Row][Column]; } }
		return FTransform(Out);
	}

	/** Distances from points to a skin. */
	class FNearSkin
	{
	public:
		explicit FNearSkin(const FHide& Hide)
		{
			for (const FSkinned& Point : Hide.Points) { Mesh.AppendVertex(FVector3d(Point.Position)); Normals.Add(Point.Normal); }
			for (const FIntVector& T : Hide.Triangles) { Mesh.AppendTriangle(T.X, T.Y, T.Z); }
			Tree.SetMesh(&Mesh);
		}
		float To(const FVector3f& Point)
		{
			double Squared = 0.;
			Tree.FindNearestTriangle(FVector3d(Point), Squared);
			return static_cast<float>(FMath::Sqrt(Squared));
		}
		/** How high a point is above the skin; under 0, it is inside. */
		float Above(const FVector3f& Point)
		{
			double Squared = 0.;
			const UE::Geometry::FIndex3i T = Mesh.GetTriangle(Tree.FindNearestTriangle(FVector3d(Point), Squared));
			UE::Geometry::FDistPoint3Triangle3d Near(FVector3d(Point), UE::Geometry::FTriangle3d(Mesh.GetVertex(T.A), Mesh.GetVertex(T.B), Mesh.GetVertex(T.C)));
			Near.ComputeResult();
			// The way out of the skin there, that of a triangle alone is wrong along an edge.
			const FVector3d& Share = Near.TriangleBaryCoords;
			const FVector3d Out = Share.X * FVector3d(Normals[T.A]) + Share.Y * FVector3d(Normals[T.B]) + Share.Z * FVector3d(Normals[T.C]);
			return static_cast<float>((FVector3d(Point) - Near.ClosestTrianglePoint) | Out.GetSafeNormal());
		}

	private:
		UE::Geometry::FDynamicMesh3 Mesh;
		UE::Geometry::FDynamicMeshAABBTree3 Tree;
		TArray<FVector3f> Normals;
	};

	/** One piece worn by the animal that animal.py put together. */
	struct FWorn
	{
		USkeletalMesh* Mesh = nullptr;
		TMap<FName, FTransform> Bones;
		/** Where Blender has its vertices, and where those of its locks would be in the shape they were modelled in. */
		TArray<FVector3f> Skin, Modelled;

		FTransform operator()(FName Bone, const FTransform& Rest) const { const FTransform* Found = Bones.Find(Bone); return Found ? *Found : Rest; }
	};

	struct FAnimal
	{
		TArray<FWorn> Pieces;
		TSharedPtr<FJsonObject> View;
	};

	/** Has Blender put an animal together from the files of the workshop. */
	static bool MakeAnimal(FAutomationTestBase& Test, const FWorkshop& Workshop, const FString& Folder, bool bDraw, FAnimal& Out)
	{
		if (!RunBlender(Test, FString::Printf(TEXT("--python-exit-code 1 --python \"%s\" -- OUT=\"%s\" FILES_FROM=\"%s\" IMAGE=%d"), *Project(TEXT("Tools/Art/Blender/passage/animal.py")), *Folder,
			*FPaths::GetPath(Workshop.File(TEXT("x"))), bDraw ? 1 : 0))) { return false; }
		const TSharedPtr<FJsonObject> Root = ReadJson(Folder / TEXT("animal.json"));
		if (!Test.TestTrue(TEXT("animal.json se lit"), Root.IsValid())) { return false; }
		Out.View = Root->GetObjectField(TEXT("view"));
		for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("parts")))
		{
			const TSharedPtr<FJsonObject> Entry = Value->AsObject();
			FWorn& Piece = Out.Pieces.AddDefaulted_GetRef();
			Piece.Mesh = Workshop.Find<USkeletalMesh>(Entry->GetStringField(TEXT("mesh")));
			if (!Test.TestNotNull(*Entry->GetStringField(TEXT("mesh")), Piece.Mesh)) { return false; }
			for (const TSharedPtr<FJsonValue>& Bone : Entry->GetArrayField(TEXT("bones")))
			{
				const TSharedPtr<FJsonObject> B = Bone->AsObject();
				const FMatrix Axes(Vector(B, TEXT("x")), Vector(B, TEXT("y")), Vector(B, TEXT("z")), FVector::ZeroVector);
				Piece.Bones.Add(*B->GetStringField(TEXT("name")), FTransform(FQuat(Axes), Vector(B, TEXT("at")), Vector(B, TEXT("scale"))));
			}
			TArray<FVector3f> Points = ReadVectors(Folder / FString::Printf(TEXT("%d.bin"), Out.Pieces.Num() - 1));
			Piece.Skin = TArray<FVector3f>(Points.GetData(), Points.Num() / 2);
			Piece.Modelled = TArray<FVector3f>(Points.GetData() + Points.Num() / 2, Points.Num() / 2);
		}
		return true;
	}

	/** Draws the animal seen as Blender saw it. */
	static bool Draw(const FAnimal& Animal, const FString& Path)
	{
		const FVector Eye = Vector(Animal.View, TEXT("eye")), Aim = Vector(Animal.View, TEXT("aim"));
		const int32 Width = static_cast<int32>(Animal.View->GetNumberField(TEXT("width"))), Height = static_cast<int32>(Animal.View->GetNumberField(TEXT("height")));
		FPreviewScene Scene(FPreviewScene::ConstructionValues().SetLightRotation((-Vector(Animal.View, TEXT("sun"))).Rotation()).SetLightBrightness(3.2f).SetSkyBrightness(1.f).SetCreatePhysicsScene(false));
		// The light of the picture of Blender: a sun, and a sky of one colour that is also the background.
		const FLinearColor Sky(0.62f, 0.74f, 0.86f);
		Scene.SetSkyCubemap(LoadObject<UTextureCube>(nullptr, TEXT("/Engine/EngineResources/GrayLightTextureCube.GrayLightTextureCube")));
		Scene.SkyLight->SetLightColor(Sky);
		Scene.SetSkyBrightness(0.45f);
		Scene.SetLightColor(FColor::White);
		UExponentialHeightFogComponent* Air = NewObject<UExponentialHeightFogComponent>(GetTransientPackage());
		Air->SetFogInscatteringColor(Sky);
		Air->SetFogDensity(1.f);
		Air->SetFogHeightFalloff(0.0001f);
		Air->SetStartDistance(9000.f);
		Scene.AddComponent(Air, FTransform::Identity);
		for (const FWorn& Piece : Animal.Pieces)
		{
			UPoseableMeshComponent* Component = NewObject<UPoseableMeshComponent>(GetTransientPackage());
			Component->SetSkinnedAssetAndUpdate(Piece.Mesh);
			Scene.AddComponent(Component, FTransform::Identity);
			for (const auto& [Bone, Transform] : Piece.Bones) { Component->SetBoneTransformByName(Bone, Transform, EBoneSpaces::ComponentSpace); }
			Component->RefreshBoneTransforms();
			Component->MarkRenderDynamicDataDirty();
		}
		UStaticMeshComponent* Floor = NewObject<UStaticMeshComponent>(GetTransientPackage());
		Floor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		UMaterialInstanceDynamic* Ground = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")), Floor);
		Ground->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.42f, 0.45f, 0.42f));
		Floor->SetMaterial(0, Ground);
		Scene.AddComponent(Floor, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(120., 120., 1.)));

		UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
		// Twice as fine as asked, then brought down: the edges of the locks are smooth.
		Target->InitCustomFormat(Width * 2, Height * 2, PF_FloatRGBA, true);
		USceneCaptureComponent2D* Camera = NewObject<USceneCaptureComponent2D>(GetTransientPackage());
		Camera->TextureTarget = Target;
		Camera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Camera->FOVAngle = FMath::RadiansToDegrees(2.f * FMath::Atan(36.f / (2.f * static_cast<float>(Animal.View->GetNumberField(TEXT("lens"))))));
		Camera->bCaptureEveryFrame = Camera->bCaptureOnMovement = false;
		Camera->bAlwaysPersistRenderingState = true;
		Camera->ShowFlags.SetEyeAdaptation(false);
		Camera->ShowFlags.SetBloom(false);
		Camera->ShowFlags.SetVignette(false);
		Camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
		Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
		Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
		// Colours as they are, without the curve of a film nor light that bounces.
		Camera->PostProcessSettings.bOverride_ToneCurveAmount = Camera->PostProcessSettings.bOverride_ExpandGamut = Camera->PostProcessSettings.bOverride_BlueCorrection = true;
		Camera->PostProcessSettings.ToneCurveAmount = Camera->PostProcessSettings.ExpandGamut = Camera->PostProcessSettings.BlueCorrection = 0.f;
		Camera->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = Camera->PostProcessSettings.bOverride_ReflectionMethod = true;
		Camera->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
		Camera->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;
		Scene.AddComponent(Camera, FTransform((Aim - Eye).Rotation(), Eye));

		// Nothing half made in the picture: a shader is only compiled once something asks for it, and the light builds up over a few frames.
		for (int32 Frame = 0; Frame < 32; ++Frame)
		{
			Scene.GetWorld()->SendAllEndOfFrameUpdates();
			Camera->CaptureScene();
			FlushRenderingCommands();
			if (GShaderCompilingManager && Frame < 8) { GShaderCompilingManager->FinishAllCompilation(); }
			// The light of the sky is only worked out when it is asked for.
			if (Frame == 0) { Scene.UpdateCaptureContents(); }
		}
		FImage Drawn, Image;
		if (!FImageUtils::GetRenderTargetImage(Target, Drawn)) { return false; }
		Drawn.ResizeTo(Image, Width, Height, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		return FImageUtils::SaveImageByExtension(*Path, Image);
	}
}

BEGIN_DEFINE_SPEC(FEvoModelSpec, "Evolution.Modeles", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	EvoModelTests::FWorkshop* Workshop = nullptr;
END_DEFINE_SPEC(FEvoModelSpec)

void FEvoModelSpec::Define()
{
	using namespace EvoModelTests;

	BeforeEach([this]() { Workshop = FWorkshop::Get(*this); });

	It(TEXT("Unreal garde les os, les poids, les normales et les tangentes de Blender"), [this]()
	{
		if (!Workshop) { return; }
		for (const auto& [File, Piece] : { TPair<const TCHAR*, const TCHAR*>(TEXT("queues"), TEXT("Tail_Plain")), { TEXT("tetes"), TEXT("Head_Grazer") }, { TEXT("membres"), TEXT("Limb_Plain") } })
		{
			// What anybody sees in the file: nothing here goes through the scripts of the command.
			const FString Said = Workshop->Root / Piece + FString(TEXT(".json")), Script = Workshop->Root / TEXT("read.py");
			FFileHelper::SaveStringToFile(FString::Printf(TEXT(
				"import bpy, json\n"
				"o = bpy.data.objects['%s']; m = o.data; rig = o.modifiers[0].object.data\n"
				"kind = [0] * len(m.vertices)\n"
				"for p in m.polygons:\n"
				"    for i in p.vertices: kind[i] = p.material_index\n"
				"n = m.vertex_normals\n"
				"v = [dict(at=[100 * x for x in w.co], normal=list(n[i].vector), kind=kind[i], bones={o.vertex_groups[g.group].name: g.weight for g in w.groups}) for i, w in enumerate(m.vertices)]\n"
				"b = [dict(name=b.name, at=[100 * x for x in b.head_local], along=list(b.y_axis)) for b in rig.bones]\n"
				"json.dump(dict(vertices=v, bones=b), open(r'%s', 'w'))\n"), Piece, *Said), *Script);
			if (!RunBlender(*this, FString::Printf(TEXT("\"%s\" --python-exit-code 1 --python \"%s\""), *(Workshop->File(File) + TEXT(".blend")), *Script))) { return; }
			const TSharedPtr<FJsonObject> Source = ReadJson(Said);
			const FString Name = FString(TEXT("SK_")) + Piece + (FCString::Strstr(Piece, TEXT("Limb")) ? TEXT("_L") : TEXT(""));
			USkeletalMesh* Mesh = Workshop->Find<USkeletalMesh>(Name);
			if (!TestTrue(TEXT("Le fichier se lit"), Source.IsValid()) || !TestNotNull(*Name, Mesh)) { return; }

			const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
			const TArray<TSharedPtr<FJsonValue>>& Given = Source->GetArrayField(TEXT("bones"));
			int32 Places = 0;
			for (const TSharedPtr<FJsonValue>& Value : Given)
			{
				const FString Bone = Value->AsObject()->GetStringField(TEXT("name"));
				// A place for a sense is no bone of a head but a socket, as deep as its collar needs to lie on the skin.
				if (Bone.StartsWith(TEXT("sense_")))
				{
					const USkeletalMeshSocket* Socket = Mesh->FindSocket(*Bone);
					if (!TestNotNull(Name + TEXT(" a la place ") + Bone, Socket)) { continue; }
					++Places;
					const FVector Out(FromBlender(Vector(Value->AsObject(), TEXT("along")))), Off = Socket->RelativeLocation - FVector(FromBlender(Vector(Value->AsObject(), TEXT("at"))));
					TestTrue(FString::Printf(TEXT("%s est où on l'a mise, sur %.1f cm de creux"), *Bone, Off | Out), FVector::CrossProduct(Off, Out).Size() < 0.01 && FMath::Abs(Off | Out) < 4.);
					TestTrue(Bone + TEXT(" pointe où il faut"), Socket->RelativeRotation.Vector().Equals(Out, 0.001));
					continue;
				}
				const int32 Index = Bones.FindBoneIndex(*Bone);
				if (!TestTrue(Name + TEXT(" a l'os ") + Bone, Index != INDEX_NONE)) { continue; }
				const FTransform& Rest = Bones.GetRefBonePose()[Index];
				TestEqual(Bone + TEXT(" est accroché à la racine"), Bones.GetParentIndex(Index), 0);
				TestTrue(Bone + TEXT(" est à sa place"), FVector::Dist(Rest.GetLocation(), FVector(FromBlender(Vector(Value->AsObject(), TEXT("at"))))) < 0.001);
				TestTrue(Bone + TEXT(" pointe où il faut"), FVector::Dist(Rest.GetUnitAxis(EAxis::X), FVector(FromBlender(Vector(Value->AsObject(), TEXT("along"))))) < 0.0001);
				TestTrue(Bone + TEXT(" n'a pas d'échelle"), Rest.GetScale3D().Equals(FVector::OneVector, 1.e-5));
			}
			TestEqual(Name + TEXT(" : ses os, et leur racine immobile"), Bones.GetNum(), Given.Num() - Places + 1);
			TestEqual(Name + TEXT(" : ses places pour un sens"), Places, FCString::Strstr(Piece, TEXT("Head")) ? 8 : 0);

			const TArray<FSkinned> Points = Skin(*Mesh, [](FName, const FTransform& Rest) { return Rest; });
			TMultiMap<FIntVector, int32> At;
			for (int32 Index = 0; Index < Points.Num(); ++Index)
			{
				for (int32 K = 0; K < 8; ++K) { At.AddUnique(Cell(Points[Index].Position + FVector3f(K & 1 ? 0.02f : -0.02f, K & 2 ? 0.02f : -0.02f, K & 4 ? 0.02f : -0.02f), 0.1f), Index); }
			}
			const FSkeletalMeshLODModel& Model = Mesh->GetImportedModel()->LODModels[0];
			int32 Lost = 0, Turned = 0, Twisted = 0, Heavy = 0, SkinPoints = 0;
			for (const TSharedPtr<FJsonValue>& Value : Source->GetArrayField(TEXT("vertices")))
			{
				const TSharedPtr<FJsonObject> Entry = Value->AsObject();
				const int32 Kind = static_cast<int32>(Entry->GetNumberField(TEXT("kind")));
				// The locks are drawn again for the bones of an animal: see the next test.
				if (Kind == 1) { continue; }
				const FVector3f Place = FromBlender(Vector(Entry, TEXT("at")));
				const FSkinned* Found = nullptr;
				TArray<int32> Near;
				At.MultiFind(Cell(Place, 0.1f), Near);
				for (const int32 Index : Near)
				{
					const FSkinned& Point = Points[Index];
					if (!Point.IsLock() && FVector3f::Dist(Point.Position, Place) < 0.02f) { Found = &Point; break; }
				}
				if (!Found) { ++Lost; continue; }
				if (Kind != 0) { continue; }
				++SkinPoints;
				const FVector3f Normal = FromBlender(Vector(Entry, TEXT("normal")));
				// Around a collar both pieces take the normal of the guide: a few degrees at most from that of a piece alone.
				Turned += FVector3f::DotProduct(Found->Normal, Normal) < 0.999f;
				const FVector3f Along = (FVector3f::XAxisVector - Found->Normal * Found->Normal.X).GetSafeNormal();
				Twisted += FMath::Abs(Found->Normal.X) < 0.99f && FVector3f::DotProduct(Found->Tangent, Along) < 0.9999f;
				const FSkelMeshSection* Section = nullptr;
				int32 Unused = 0;
				Model.GetSectionFromVertexIndex(static_cast<int32>(Found - Points.GetData()), Unused, Unused);
				Section = &Model.Sections[0];
				for (const auto& [Bone, Weight] : Entry->GetObjectField(TEXT("bones"))->Values)
				{
					float Kept = 0.f;
					for (int32 K = 0; K < MAX_TOTAL_INFLUENCES; ++K)
					{
						if (Found->Vertex->InfluenceWeights[K] && Bones.GetBoneName(Section->BoneMap[Found->Vertex->InfluenceBones[K]]).ToString() == FString(*Bone)) { Kept += Found->Vertex->InfluenceWeights[K] / static_cast<float>(MAX_uint16); }
					}
					Heavy += FMath::Abs(Kept - static_cast<float>(Weight->AsNumber())) > 0.004f;
				}
			}
			TestTrue(Name + TEXT(" a une peau à comparer"), SkinPoints > 500);
			TestEqual(Name + TEXT(" : sommets de Blender que l'on ne retrouve pas dans Unreal"), Lost, 0);
			TestTrue(FString::Printf(TEXT("%s : %d normales sur %d ont tourné, hors des raccords"), *Name, Turned, SkinPoints), Turned <= 110);
			TestEqual(Name + TEXT(" : tangentes qui ne vont pas vers le museau"), Twisted, 0);
			TestTrue(FString::Printf(TEXT("%s : %d poids ont changé, hors des raccords"), *Name, Heavy), Heavy <= 110);
		}
	});

	It(TEXT("Un animal fait de ses pièces côte à côte est le même que dans Blender, et ses mèches ont la forme qu'on leur a donnée"), [this]()
	{
		if (!Workshop) { return; }
		const FString Folder = Workshop->Root / TEXT("animal");
		const bool bDraw = FApp::CanEverRender();
		FAnimal Animal;
		if (!MakeAnimal(*this, *Workshop, Folder, bDraw, Animal)) { return; }
		// Half the thickness of its trunk.
		const float Girth = 0.5f * static_cast<float>(FBox3f(Animal.Pieces[0].Skin).GetSize().Y);
		for (const FWorn& Piece : Animal.Pieces)
		{
			const FString Name = Piece.Mesh->GetName();
			float Worst = 0.f;
			TArray<float> Bent;
			for (const FSkinned& Point : Skin(*Piece.Mesh, Piece))
			{
				if (!TestTrue(Name + TEXT(" : ses sommets sont ceux de Blender"), Piece.Skin.IsValidIndex(Point.Source))) { return; }
				Worst = FMath::Max(Worst, FVector3f::Dist(Point.Position, Piece.Skin[Point.Source]));
				if (Point.IsLock()) { Bent.Add(FVector3f::Dist(Point.Position, Piece.Modelled[Point.Source]) / Girth); }
			}
			TestTrue(FString::Printf(TEXT("%s : ses sommets sont où Blender les a mis, à un dixième de millimètre près (%.4f cm)"), *Name, Worst), Worst < 0.01f);
			if (Bent.IsEmpty()) { continue; }
			Bent.Sort();
			const float Middle = Bent[Bent.Num() / 2], Most = Bent[Bent.Num() * 95 / 100];
			AddInfo(FString::Printf(TEXT("%s : mèches écartées de leur forme de %.3f épaisseur du corps pour la moitié, %.3f pour 95 %%, %.3f au pire"), *Name, Middle, Most, Bent.Last()));
			TestTrue(FString::Printf(TEXT("%s : ses mèches ont gardé la forme de Blender (%.3f épaisseur du corps d'écart pour la moitié, %.3f pour 95 %%)"), *Name, Middle, Most), Middle < 0.03f && Most < 0.1f);
		}
		if (bDraw) { TestTrue(TEXT("Son image est enregistrée"), Draw(Animal, Folder / TEXT("unreal.png"))); }
	});

	It(TEXT("Une pièce n'a qu'un modèle, que Nanite allège, et prend les limites de l'animal qui la porte"), [this]()
	{
		if (!Workshop) { return; }
		const FBox Limits = EvoMannequin::GetLimits();
		for (const TCHAR* Piece : { TEXT("SK_Trunk_Plain"), TEXT("SK_Trunk_Plain_Quarter_At16"), TEXT("SK_Tail_Plain"), TEXT("SK_Head_Grazer"), TEXT("SK_Head_Grazer_At0"), TEXT("SK_Limb_Plain_L"), TEXT("SK_End_Paw_R"), TEXT("SK_Cap_Plain_Half_L"), TEXT("SK_Sense_Lance_R") })
		{
			USkeletalMesh* Mesh = Workshop->Find<USkeletalMesh>(Piece);
			if (!TestNotNull(Piece, Mesh)) { return; }
			TestEqual(FString(Piece) + TEXT(" : ses niveaux de détail"), Mesh->GetLODNum(), 1);
			TestTrue(FString(Piece) + TEXT(" : Nanite l'allège, sans éclaircir son pelage"), Mesh->GetResourceForRendering()->HasValidNaniteData() && Mesh->NaniteSettings.ShapePreservation == ENaniteShapePreservation::PreserveArea);
			// Unreal stops drawing a piece whose limits leave the picture: those of a head at rest are eleven metres ahead of the animal that wears it.
			EvoMannequin::SetLimits(*Mesh);
			const FBox Mine = Mesh->GetBounds().GetBox();
			TestTrue(FString::Printf(TEXT("%s : portée, ses limites sont celles d'un animal (%s)"), Piece, *Mine.ToString()), Mine.Min.Equals(Limits.Min, 1.) && Mine.Max.Equals(Limits.Max, 1.));
		}
	});

	It(TEXT("Les raccords restent fermés à toutes les places et dans toutes les poses, et chaque bord continue sous la pièce voisine"), [this]()
	{
		if (!Workshop) { return; }
		USkeletalMesh* Trunk = Workshop->Find<USkeletalMesh>(TEXT("SK_Trunk_Plain"));
		USkeletalMesh* Closed = Workshop->Find<USkeletalMesh>(TEXT("SK_Trunk_Plain_At16"));
		USkeletalMesh* Limb = Workshop->Find<USkeletalMesh>(TEXT("SK_Limb_Plain_L"));
		USkeletalMesh* Head = Workshop->Find<USkeletalMesh>(TEXT("SK_Head_Grazer_At01234567"));
		if (!TestNotNull(TEXT("SK_Trunk_Plain"), Trunk) || !TestNotNull(TEXT("SK_Trunk_Plain_At16"), Closed) || !TestNotNull(TEXT("SK_Limb_Plain_L"), Limb) || !TestNotNull(TEXT("SK_Head_Grazer_At01234567"), Head)) { return; }
		// From one place for a limb to the next: two bones of the trunk.
		const FReferenceSkeleton& Spine = Trunk->GetRefSkeleton();
		auto Still = [&Spine](const FString& Bone) { return Spine.GetRefBonePose()[Spine.FindBoneIndex(*Bone)]; };
		const FVector Step = Still(TEXT("spine_15")).GetLocation() - Still(TEXT("spine_13")).GetLocation();

		struct FCase { const TCHAR* Piece; USkeletalMesh* Neighbour; int32 Place; };
		TArray<FCase> Cases = { { TEXT("SK_Tail_Plain"), Trunk, 0 }, { TEXT("SK_Head_Grazer"), Trunk, 0 }, { TEXT("SK_Limb_Plain_L"), Trunk, 0 }, { TEXT("SK_Limb_Plain_R"), Trunk, 3 }, { TEXT("SK_Limb_Plain_L"), Trunk, 7 },
			{ TEXT("SK_Cap_Plain_L"), Trunk, 5 }, { TEXT("SK_Cap_Plain_R"), Trunk, 1 }, { TEXT("SK_End_Paw_L"), Limb, 0 }, { TEXT("SK_Limb_Plain_L"), Closed, 1 }, { TEXT("SK_Limb_Plain_R"), Closed, 6 }, { TEXT("SK_Tail_Plain"), Closed, 0 } };
		for (int32 Place = 0; Place < 8; ++Place) { Cases.Append({ { TEXT("SK_Sense_Lance_L"), Head, Place }, { TEXT("SK_Sense_Lance_R"), Head, Place } }); }
		for (const FCase& Case : Cases)
		{
			USkeletalMesh* Mesh = Workshop->Find<USkeletalMesh>(Case.Piece);
			if (!TestNotNull(Case.Piece, Mesh)) { return; }
			for (int32 Try = 0; Try < 3; ++Try)
			{
				// Every bone anywhere, turned and stretched as no animal is.
				auto Random = [Try](FName Bone, const FTransform& Rest)
				{
					FRandomStream R(GetTypeHash(Bone.ToString()) + Try * 7919);
					const FVector Axis = R.VRand(), Move = R.VRand() * 20., Scale(R.FRandRange(0.3f, 2.f), R.FRandRange(0.3f, 2.f), R.FRandRange(0.3f, 2.f));
					return Try == 0 ? Rest : FTransform(FQuat(Axis, R.FRandRange(-0.7f, 0.7f)) * Rest.GetRotation(), Rest.GetLocation() + Move, Scale);
				};
				// A limb set at another place follows the bones of that place.
				auto Placed = [&](FName Bone, const FTransform& Rest)
				{
					FString Name = Bone.ToString();
					// An ear follows the bone that the head has at its place.
					if (Case.Neighbour == Head)
					{
						const bool bLeft = FString(Case.Piece).EndsWith(TEXT("_L"));
						Name = FString::Printf(TEXT("sense_%d_%d"), bLeft ? 1 : -1, Case.Place);
						const int32 Index = Head->GetRefSkeleton().FindBoneIndex(*Name);
						if (Index == INDEX_NONE) { return Rest; }
						const FTransform There = Head->GetRefSkeleton().GetRefBonePose()[Index];
						return Rest * FindSeat(*Head, *Mesh, Case.Place, bLeft) * There.Inverse() * Random(*Name, There);
					}
					if (Case.Place == 0) { return Random(Bone, Rest); }
					if (!Name.StartsWith(TEXT("spine_"))) { return FTransform(Rest.GetRotation(), Rest.GetLocation() + Step * Case.Place); }
					Name = FString::Printf(TEXT("spine_%d"), FCString::Atoi(*Name.RightChop(6)) + 2 * Case.Place);
					if (Spine.FindBoneIndex(*Name) == INDEX_NONE) { return Rest; }
					const FTransform There = Still(Name);
					return Rest * FTransform(Step * Case.Place) * There.Inverse() * Random(*Name, There);
				};
				const FHide Mine(*Mesh, Placed), Other(*Case.Neighbour, Random);
				const TArray<FSkinned> AtRest = Skin(*Mesh, [](FName, const FTransform& Rest) { return Rest; });
				// The edges of a piece that end on its neighbour: all of them, except the ankle of a limb set on a trunk.
				auto IsAnkle = [&](int32 Point) { return Case.Neighbour != Limb && FCString::Strstr(Case.Piece, TEXT("Limb")) && AtRest[Point].Position.Z < -80.f; };
				const FSeam Seam(Mine, Other, IsAnkle);
				const FString What = FString::Printf(TEXT("%s à la place %d de %s, pose %d"), Case.Piece, Case.Place + 1, *Case.Neighbour->GetName(), Try);
				TestTrue(What + TEXT(" : elle a un raccord"), Seam.Shared >= (Case.Neighbour == Head ? 18 : 20));
				TestEqual(What + TEXT(" : bords restés ouverts"), Seam.Open, 0);
				TestEqual(What + TEXT(" : normales différentes de part et d'autre"), Seam.Creased, 0);
				if (Try > 0) { continue; }
				// At rest, where both have the shape of the still body: a margin leaves its own skin, and stays against that of its neighbour.
				FNearSkin Own(Mine), Beyond(Other);
				float Short = UE_BIG_NUMBER, Total = 0.f, Away = 0.f, High = -UE_BIG_NUMBER;
				int32 Num = 0;
				for (const int32 Point : Mine.Ends)
				{
					if (IsAnkle(Point)) { continue; }
					const float Far = Own.To(Mine.Points[Point].Position);
					Short = FMath::Min(Short, Far);
					Total += Far;
					++Num;
					Away = FMath::Max(Away, Beyond.To(Mine.Points[Point].Position));
					High = FMath::Max(High, Beyond.Above(Mine.Points[Point].Position));
				}
				// Around a collar as small as that of an ear, in proportion to it.
				FVector3f Middle = FVector3f::ZeroVector;
				float Wide = 0.f;
				for (const FIntPoint& Edge : Mine.Rim) { Middle += Mine.Points[Edge.X].Position / Mine.Rim.Num(); }
				for (const FIntPoint& Edge : Mine.Rim) { Wide += FVector3f::Dist(Mine.Points[Edge.X].Position, Middle) / Mine.Rim.Num(); }
				AddInfo(FString::Printf(TEXT("%s : son bord continue de %.2f cm, %.2f au moins, à %.2f cm de la voisine au plus"), *What, Total / Num, Short, Away));
				TestTrue(FString::Printf(TEXT("%s : son bord continue de %.1f cm, et nulle part de moins de %.1f"), *What, Total / Num, Short), Total / Num > FMath::Min(2.f, 0.2f * Wide) && Short > FMath::Min(0.5f, 0.05f * Wide));
				// An ear knows nothing of the head it stands on: its edge goes down like a root, so that it comes out of the skin of none.
				TestTrue(FString::Printf(TEXT("%s : ce bord reste contre la voisine, à %.1f cm au plus, et monte à %.1f cm de sa peau"), *What, Away, High), Case.Neighbour == Head ? High < 0.1f && Away < 0.5f * Wide : Away < 1.f);
			}
		}
	});

	It(TEXT("Une tête dit où sont ses places pour un sens : on en déplace une, sa peau s'ouvre là. Hors de sa peau, ou l'une sur l'autre, elle est refusée"), [this]()
	{
		if (!Workshop) { return; }
		const FString File = Workshop->File(TEXT("places.blend"));
		IFileManager::Get().Copy(*File, *Workshop->File(TEXT("tetes.blend")));
		// move: one of its places, by that much out of the skin, across and towards the nose, and that much wider.
		if (!Edit(*this, File, FString::Printf(TEXT("with bpy.data.libraries.load(r'%s') as (have, want): want.objects = ['Sense_Lance']\n"
			"old, ear = bpy.data.objects['Head_Grazer'], want.objects[0]; rooms = old.users_collection[0], old.parent.users_collection[0]\n"
			"def move(name, bone, by, wide=1.0, to=None):\n"
			"    o, r = old.copy(), old.parent.copy(); o.data, r.data = old.data.copy(), old.parent.data.copy(); o.name = name; o.parent = r; o.modifiers[0].object = r\n"
			"    rooms[0].objects.link(o); rooms[1].objects.link(r); bpy.context.view_layer.update(); r.hide_set(False); bpy.context.view_layer.objects.active = r; bpy.ops.object.mode_set(mode='EDIT')\n"
			"    b = r.data.edit_bones[bone]\n"
			"    if to: a = r.data.edit_bones[to]; b.head, b.tail, b.roll = a.head.copy(), a.tail.copy(), a.roll\n"
			"    out = b.tail - b.head; x, y, z = (b.matrix.to_3x3().col[k].copy() for k in range(3))\n"
			"    b.head = b.head + y * by[0] + x * by[1] + z * by[2]; b.tail = b.head + out * wide; bpy.ops.object.mode_set(mode='OBJECT')\n"
			"move('Head_Moved', 'sense_1_0', (0, 0, 0.05), 0.7); move('Head_Adrift', 'sense_1_2', (0.15, 0, 0)); move('Head_Crowded', 'sense_1_1', (0, 0, 0.01), to='sense_1_0')\n"
			"rooms[0].objects.link(ear); rooms[1].objects.link(ear.parent); ear.name = 'Sense_Bent'; bpy.data.objects.remove(old)\n"
			"near = {}\nfor p in ear.data.polygons:\n    if p.material_index == 0:\n        for e in p.edge_keys: near[e] = near.get(e, 0) + 1\n"
			"ear.data.vertices[next(e[0] for e, n in near.items() if n == 1)].co.x += 0.002"), *Workshop->File(TEXT("sens.blend"))))) { return; }
		const FEvoModelReport Report = Workshop->Models().Update();
		TestEqual(TEXT("Erreurs"), FString::Join(Report.Errors, TEXT("\n")), FString());
		const TPair<const TCHAR*, const TCHAR*> Spoilt[] = { { TEXT("Head_Adrift"), TEXT("la place « sense_1_2 » est à ") }, { TEXT("Head_Crowded"), TEXT("ouverte aux places « 01234567 » : deux places s'y touchent") },
			{ TEXT("Sense_Bent"), TEXT("raccord « sens » : 1 sommet sur 18 n’est pas à sa place") } };
		for (const auto& [Name, Reason] : Spoilt)
		{
			const FEvoModelReport::FRefused* Found = Report.Refused.FindByPredicate([Name](const FEvoModelReport::FRefused& R) { return R.Name == Name; });
			const FString Reasons = Found ? FString::Join(Found->Reasons, TEXT(" / ")) : TEXT("acceptée");
			TestTrue(FString::Printf(TEXT("%s, attendu \"%s\" : %s"), Name, Reason, *Reasons), Found && Found->Reasons.Num() == 1 && Reasons.Contains(Reason));
		}
		TestTrue(TEXT("La tête dont la place a bougé passe, ouverte ou non : ") + FString::Join(Report.Lines(), TEXT("\n")), Report.Changed.Num() == 3 && Report.Refused.Num() == UE_ARRAY_COUNT(Spoilt));

		auto Rest = [](FName, const FTransform& Still) { return Still; };
		FVector Places[2];
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const TCHAR* Name = Index ? TEXT("SK_Head_Moved_At0") : TEXT("SK_Head_Grazer_At0");
			const USkeletalMesh* Whole = Workshop->Find<USkeletalMesh>(Index ? TEXT("SK_Head_Moved") : TEXT("SK_Head_Grazer"));
			USkeletalMesh* Open = Workshop->Find<USkeletalMesh>(Name);
			if (!TestNotNull(Name, Open) || !TestNotNull(Name, Whole)) { return; }
			TestEqual(FString(Name) + TEXT(" : ses places, à gauche, à droite et au milieu"), Whole->GetActiveSocketList().Num(), 24);
			const FHide Skull(*Open, Rest);
			for (const bool bLeft : { true, false })
			{
				USkeletalMesh* Ear = Workshop->Find<USkeletalMesh>(bLeft ? TEXT("SK_Sense_Lance_L") : TEXT("SK_Sense_Lance_R"));
				if (!TestNotNull(TEXT("SK_Sense_Lance"), Ear)) { return; }
				const FTransform Seat = FindSeat(*Whole, *Ear, 0, bLeft);
				const FSeam Seam(FHide(*Ear, [&Seat](FName, const FTransform& Still) { return Still * Seat; }), Skull, [](int32) { return false; });
				TestTrue(FString::Printf(TEXT("%s : une oreille s'y pose, et ferme son raccord (%d bords, %d ouverts)"), Name, Seam.Shared, Seam.Open), Seam.Shared == 18 && Seam.Open == 0);
			}
			const USkeletalMeshSocket* Place = Whole->FindSocket(TEXT("sense_1_0"));
			if (!TestNotNull(FString(Name) + TEXT(" : sa première place"), Place)) { return; }
			Places[Index] = Place->RelativeLocation;
		}
		TestTrue(FString::Printf(TEXT("La place a bien bougé, de %.1f cm"), FVector::Dist(Places[0], Places[1])), FMath::IsNearlyEqual(FVector::Dist(Places[0], Places[1]), 5., 1.));
		IFileManager::Get().Delete(*File);
	});

	It(TEXT("Un tronc fermé d'avance est le tronc ouvert et ses bouchons, moins leurs raccords"), [this]()
	{
		if (!Workshop) { return; }
		TMap<FString, USkeletalMesh*> Pieces;
		for (const TCHAR* Piece : { TEXT("SK_Trunk_Plain"), TEXT("SK_Trunk_Plain_At16"), TEXT("SK_Cap_Plain_L"), TEXT("SK_Cap_Plain_R") })
		{
			if (!TestNotNull(Piece, Pieces.Add(Piece, Workshop->Find<USkeletalMesh>(Piece)))) { return; }
		}
		auto Rest = [](FName, const FTransform& Still) { return Still; };
		auto CountLocks = [](const FHide& Hide) { int32 Num = 0; for (const FSkinned& Point : Hide.Points) { Num += Point.IsLock(); } return Num; };
		const FHide Open(*Pieces[TEXT("SK_Trunk_Plain")], Rest), Closed(*Pieces[TEXT("SK_Trunk_Plain_At16")], Rest), Left(*Pieces[TEXT("SK_Cap_Plain_L")], Rest), Right(*Pieces[TEXT("SK_Cap_Plain_R")], Rest);
		// Six places on each side.
		TestEqual(TEXT("Triangles de sa peau"), Closed.Triangles.Num(), Open.Triangles.Num() + 6 * (Left.Triangles.Num() + Right.Triangles.Num()));
		TestEqual(TEXT("Sommets de ses mèches"), CountLocks(Closed), CountLocks(Open) + 6 * (CountLocks(Left) + CountLocks(Right)));
		TestEqual(TEXT("Bords laissés à la croupe, à la nuque et à quatre membres"), Closed.Rim.Num(), Open.Rim.Num() - 6 * (Left.Rim.Num() + Right.Rim.Num()));
		FNearSkin Near(Closed);
		for (const int32 Place : { 0, 2, 3, 4, 5, 7 })
		{
			float Away = 0.f;
			for (const FHide* Cap : { &Left, &Right })
			{
				for (const FIntVector& T : Cap->Triangles) { Away = FMath::Max(Away, Near.To(Cap->Points[T.X].Position + FVector3f(EvoMannequin::BonesPerPlace * EvoMannequin::Gap * Place, 0.f, 0.f))); }
			}
			TestTrue(FString::Printf(TEXT("Place %d : ses bouchons sont à leur place (%.3f cm)"), Place + 1, Away), Away < 0.05f);
		}
	});

	It(TEXT("Dans une foule, chaque animal garde la couleur de son pelage"), [this]()
	{
		if (!Workshop || !FApp::CanEverRender()) { return; }
		USkeletalMesh* Mesh = Workshop->Find<USkeletalMesh>(TEXT("SK_Trunk_Plain_Half"));
		if (!TestNotNull(TEXT("SK_Trunk_Plain_Half"), Mesh)) { return; }
		FPreviewScene Scene(FPreviewScene::ConstructionValues().SetLightRotation(FRotator(-50., -120., 0.)).SetLightBrightness(3.f).SetSkyBrightness(1.f).SetCreatePhysicsScene(false));
		UInstancedSkinnedMeshComponent* Crowd = NewObject<UInstancedSkinnedMeshComponent>(GetTransientPackage());
		Crowd->SetSkinnedAssetAndUpdate(Mesh);
		Crowd->SetNumCustomDataFloats(3);
		Crowd->SetAnimationMinScreenSize(-1.f);
		UAnimRuntimeTransformProviderData* Bones = UAnimRuntimeTransformProviderData::CreateAnimRuntimeTransformProviderData(Crowd);
		Crowd->SetTransformProvider(Bones);
		// A red one above, a blue one below, both on the bones of the still body.
		const FLinearColor Coats[] = { FLinearColor(0.8f, 0.03f, 0.03f), FLinearColor(0.03f, 0.08f, 0.8f) };
		for (int32 Animal = 0; Animal < 2; ++Animal)
		{
			const FAnimRuntimeTrackAllocation Track = Bones->AllocateTrack(EPreviousBoneTransformUpdateMode::DuplicateCurrentToPrevious);
			for (FCompressedBoneTransform& Bone : Track.Current->GetTransforms()) { SetCompressedBoneTransformIdentity(Bone); }
			Crowd->SetCustomData(Crowd->AddInstance(FTransform(FVector(0., 0., Animal ? -160. : 160.)), Track.Index), MakeArrayView(&Coats[Animal].R, 3));
		}
		Scene.AddComponent(Crowd, FTransform::Identity);

		constexpr int32 Width = 900, Height = 640;
		UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
		Target->InitCustomFormat(Width, Height, PF_FloatRGBA, true);
		USceneCaptureComponent2D* Camera = NewObject<USceneCaptureComponent2D>(GetTransientPackage());
		Camera->TextureTarget = Target;
		Camera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Camera->FOVAngle = 60.f;
		Camera->bCaptureEveryFrame = Camera->bCaptureOnMovement = false;
		Camera->bAlwaysPersistRenderingState = true;
		Camera->ShowFlags.SetEyeAdaptation(false);
		Camera->PostProcessSettings.bOverride_AutoExposureMethod = Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
		Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
		const FVector Aim(460., 0., 0.), Eye(460., 900., 100.);
		Scene.AddComponent(Camera, FTransform((Aim - Eye).Rotation(), Eye));
		// Nanite brings its triangles in over a few frames.
		for (int32 Frame = 0; Frame < 24; ++Frame)
		{
			Scene.GetWorld()->SendAllEndOfFrameUpdates();
			Camera->CaptureScene();
			FlushRenderingCommands();
			if (GShaderCompilingManager && Frame < 8) { GShaderCompilingManager->FinishAllCompilation(); }
			if (Frame == 0) { Scene.UpdateCaptureContents(); }
		}
		FImage Drawn, Image;
		if (!TestTrue(TEXT("L'image se lit"), FImageUtils::GetRenderTargetImage(Target, Drawn))) { return; }
		Drawn.CopyTo(Image, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		FImageUtils::SaveImageByExtension(*(Workshop->Root / TEXT("foule.png")), Image);
		for (int32 Animal = 0; Animal < 2; ++Animal)
		{
			// What is clearly red, and clearly blue, in its half of the picture.
			int32 Red = 0, Blue = 0;
			for (const FColor& C : Image.AsBGRA8().Slice(Animal * Width * Height / 2, Width * Height / 2))
			{
				Red += C.R > C.B + 40;
				Blue += C.B > C.R + 40;
			}
			TestTrue(FString::Printf(TEXT("Celui du %s est %s, et lui seul (%d points rouges, %d bleus)"), Animal ? TEXT("bas") : TEXT("haut"), Animal ? TEXT("bleu") : TEXT("rouge"), Red, Blue), (Animal ? Blue : Red) > 5000 && 20 * (Animal ? Red : Blue) < (Animal ? Blue : Red));
		}
		Scene.RemoveComponent(Crowd);
		Scene.RemoveComponent(Camera);
	});

	It(TEXT("Le côté droit est le miroir du gauche"), [this]()
	{
		if (!Workshop) { return; }
		for (const TCHAR* Piece : { TEXT("SK_Limb_Plain"), TEXT("SK_End_Paw"), TEXT("SK_Cap_Plain_Half"), TEXT("SK_Sense_Lance") })
		{
			USkeletalMesh* Left = Workshop->Find<USkeletalMesh>(Piece + FString(TEXT("_L")));
			USkeletalMesh* Right = Workshop->Find<USkeletalMesh>(Piece + FString(TEXT("_R")));
			if (!TestNotNull(Piece, Left) || !TestNotNull(Piece, Right)) { return; }
			auto Rest = [](FName, const FTransform& Still) { return Still; };
			TMap<int32, FVector3f> Places;
			for (const FSkinned& Point : Skin(*Left, Rest)) { Places.Add(Point.Source, Point.Position); }
			float Worst = 0.f;
			for (const FSkinned& Point : Skin(*Right, Rest))
			{
				const FVector3f* Other = Places.Find(Point.Source);
				if (!TestNotNull(Piece, Other)) { return; }
				Worst = FMath::Max(Worst, FVector3f::Dist(Point.Position, *Other * FVector3f(1.f, -1.f, 1.f)));
			}
			TestTrue(FString::Printf(TEXT("%s : les deux côtés se répondent, à un dixième de millimètre près (%.4f cm)"), Piece, Worst), Worst < 0.01f);
			// A model turned inside out would be lit backwards.
			const FHide Hide(*Right, Rest);
			int32 Inside = 0;
			for (const FIntVector& T : Hide.Triangles)
			{
				const FVector3f Face = FVector3f::CrossProduct(Hide.Points[T.Z].Position - Hide.Points[T.X].Position, Hide.Points[T.Y].Position - Hide.Points[T.X].Position);
				Inside += (Face | Hide.Points[T.X].Normal) < 0.f && (Face | Hide.Points[T.Y].Normal) < 0.f;
			}
			TestTrue(FString::Printf(TEXT("%s_R : %d faces à l'envers sur %d"), Piece, Inside, Hide.Triangles.Num()), Inside * 50 < Hide.Triangles.Num());
		}
	});

	It(TEXT("Relancer sans rien changer ne touche à aucun fichier"), [this]()
	{
		if (!Workshop) { return; }
		const TMap<FString, FString> Before = Workshop->State();
		TestTrue(TEXT("L'atelier a ses fichiers et ses assets"), Before.Num() >= 9 + FWorkshop::Num);
		// Once as it is, and once with nothing left of what Blender made ready: it makes everything again, and gets the very same models.
		for (const TCHAR* When : { TEXT("une deuxième fois"), TEXT("sans les fichiers intermédiaires") })
		{
			const FEvoModelReport Report = Workshop->Models().Update();
			TestEqual(FString(TEXT("Refus et erreurs, ")) + When, Report.Refused.Num() + Report.Errors.Num(), 0);
			TestEqual(FString(TEXT("Modèles réécrits, ")) + When, FString::Join(Report.Changed, TEXT(", ")), FString());
			TestEqual(FString(TEXT("Images et matières réécrites, ")) + When, FString::Join(Report.Dressed, TEXT(", ")), FString());
			TestEqual(FString(TEXT("Modèles laissés tels quels, ")) + When, Report.Same, FWorkshop::Num);
			TestTrue(FString(TEXT("Aucun fichier n'a changé, pas même de date, ")) + When, Before.OrderIndependentCompareEqual(Workshop->State()));
			Workshop->Forget();
		}
	});

	It(TEXT("La mousse d'un arbre reste à son pied : aucune branche n'en porte"), [this]()
	{
		if (!Workshop) { return; }
		// M_Foliage reads V, upside down, as a height: moss below 0.42, give or take the paint (0.175).
		const UStaticMesh* Oak = Workshop->Find<UStaticMesh>(TEXT("SM_Oak"));
		const FMeshDescription& Shape = *Oak->GetMeshDescription(0);
		const FStaticMeshConstAttributes Attributes(Shape);
		const float Above = 0.3f * Oak->GetBoundingBox().Max.Z;
		int32 Bare = 0, Mossy = 0;
		for (const FVertexInstanceID Corner : Shape.VertexInstances().GetElementIDs())
		{
			const bool bWood = Attributes.GetVertexInstanceColors()[Corner].X < 0.5f;
			if (!bWood || Attributes.GetVertexPositions()[Shape.GetVertexInstanceVertex(Corner)].Z < Above) { continue; }
			++(-Attributes.GetVertexInstanceUVs().Get(Corner, 0).Y < 0.595f ? Mossy : Bare);
		}
		TestTrue(TEXT("Des branches sont regardées"), Bare + Mossy > 100);
		TestEqual(TEXT("Coins de branches couverts de mousse"), Mossy, 0);
	});

	It(TEXT("Chaque arbre dit où pendent ses fruits, au bout de ses feuilles, et où se perche un animal, dans sa couronne"), [this]()
	{
		TArray<FAssetData> Assets;
		IAssetRegistry::GetChecked().GetAssetsByPath(TEXT("/Game/Meshes/Trees"), Assets);
		int32 Trees = 0, Bearing = 0;
		for (const FAssetData& Asset : Assets)
		{
			const UStaticMesh* Tree = Cast<UStaticMesh>(Asset.GetAsset());
			const FMeshDescription* Shape = Tree ? Tree->GetMeshDescription(0) : nullptr;
			if (!TestNotNull(Asset.AssetName.ToString(), Shape)) { continue; }
			++Trees;
			const FStaticMeshConstAttributes Attributes(*Shape);
			const double High = Tree->GetBoundingBox().Max.Z;
			// How far a place is from the nearest corner of a leaf, or of the wood of a dead tree.
			auto FindGap = [&](const FVector& Place, bool bLeaves)
			{
				double Out = UE_BIG_NUMBER;
				for (const FVertexInstanceID Corner : Shape->VertexInstances().GetElementIDs())
				{
					const FVector4f Color = Attributes.GetVertexInstanceColors()[Corner];
					if (!bLeaves || (Color.X > 0.5f && Color.Z > 0.001f)) { Out = FMath::Min(Out, FVector::DistSquared(Place, FVector(Attributes.GetVertexPositions()[Shape->GetVertexInstanceVertex(Corner)]))); }
				}
				return FMath::Sqrt(Out) / High;
			};
			int32 Fruit = 0;
			const UStaticMeshSocket* Perch = nullptr;
			for (const UStaticMeshSocket* Socket : Tree->Sockets)
			{
				const FString Use = Socket->SocketName.GetPlainNameString();
				if (Use == TEXT("Perch")) { Perch = Socket; }
				if (Use != TEXT("Fruit")) { continue; }
				++Fruit;
				const double Gap = FindGap(Socket->RelativeLocation, true);
				TestTrue(FString::Printf(TEXT("%s : %s est à %.0f %% de sa hauteur de la feuille la plus proche"), *Tree->GetName(), *Socket->SocketName.ToString(), 100. * Gap), Gap < 0.05);
			}
			Bearing += Fruit > 0;
			TestTrue(FString::Printf(TEXT("%s : %d places pour ses fruits"), *Tree->GetName(), Fruit), Fruit == (Tree->GetName().StartsWith(TEXT("SM_DeadTree")) ? 0 : 8));
			if (!TestNotNull(Tree->GetName() + TEXT(" : son perchoir"), Perch)) { continue; }
			const double Gap = FindGap(Perch->RelativeLocation, false);
			TestTrue(FString::Printf(TEXT("%s : on s'y perche à %.0f %% de sa hauteur, à %.0f %% de l'arbre"), *Tree->GetName(), 100. * Perch->RelativeLocation.Z / High, 100. * Gap),
				Perch->RelativeLocation.Z > 0.75 * High && Perch->RelativeLocation.Z < High && Gap < 0.12);
		}
		TestTrue(FString::Printf(TEXT("%d arbres regardés, %d portent des fruits"), Trees, Bearing), Trees > 30 && Bearing > 25);
	});

	It(TEXT("Rien ne ferme la vue entre les feuilles libres d'un arbre : ni le rideau d'un saule, ni les palmes d'un palmier"), [this]()
	{
		if (!Workshop) { return; }
		const FString Kept = FPaths::ChangeExtension(Workshop->Tree(), TEXT("kept"));
		IFileManager::Get().Copy(*Kept, *Workshop->Tree());
		// Corners of the hidden volume and of leaves, from there on along X. Only the volume takes the colour of the plant without a tone of its own (evo_model.py).
		auto Look = [this](float From, int32& Volume, int32& Leaves)
		{
			const FMeshDescription& Shape = *Workshop->Find<UStaticMesh>(TEXT("SM_Oak"))->GetMeshDescription(0);
			const FStaticMeshConstAttributes Attributes(Shape);
			Volume = Leaves = 0;
			for (const FVertexInstanceID Corner : Shape.VertexInstances().GetElementIDs())
			{
				const FVector4f Color = Attributes.GetVertexInstanceColors()[Corner];
				if (Color.X < 0.5f || Attributes.GetVertexPositions()[Shape.GetVertexInstanceVertex(Corner)].X < From) { continue; }
				++(Color.Z < 0.001f ? Volume : Leaves);
			}
		};
		int32 Volume = 0, Leaves = 0, FarVolume = 0, FarLeaves = 0;
		Look(-1e6f, Volume, Leaves);
		TestTrue(TEXT("Un volume caché ferme la couronne du chêne"), Volume > 100 && Leaves > 1000);

		// The same leaves once more, ten metres away and free.
		if (!Edit(*this, Workshop->Tree(), TEXT("o = bpy.data.objects['Oak (feuilles)']; p = o.copy(); p.name = 'Oak (feuilles libres)'; bpy.data.collections['Arbres'].objects.link(p); p.location.x = 10"))) { return; }
		const FEvoModelReport Report = Workshop->Models().Update();
		TestTrue(TEXT("Le chêne passe avec ses feuilles libres"), Report.Succeeded());
		FRegexMatcher Said(FRegexPattern(TEXT("(\\d+) feuilles dont (\\d+) libres$")), FString::Join(Report.Changed, TEXT(" / ")));
		TestTrue(TEXT("La commande dit que la moitié de ses feuilles sont libres : ") + FString::Join(Report.Changed, TEXT(" / ")),
			Said.FindNext() && FCString::Atoi(*Said.GetCaptureGroup(2)) > 0 && FCString::Atoi(*Said.GetCaptureGroup(1)) == 2 * FCString::Atoi(*Said.GetCaptureGroup(2)));
		Look(500.f, FarVolume, FarLeaves);
		TestEqual(TEXT("Feuilles libres arrivées dans Unreal, coin par coin"), FarLeaves, Leaves);
		TestEqual(TEXT("Coins du volume caché entre les feuilles libres"), FarVolume, 0);
		Look(-1e6f, FarVolume, FarLeaves);
		TestTrue(TEXT("La couronne garde le sien"), FarVolume > 100);

		// All of them free.
		if (!Edit(*this, Workshop->Tree(), TEXT("bpy.data.objects['Oak (feuilles)'].name = 'Oak (feuilles libres).001'"))) { return; }
		TestTrue(TEXT("Un arbre qui n'a que des feuilles libres passe aussi"), Workshop->Models().Update().Succeeded());
		Look(-1e6f, FarVolume, FarLeaves);
		TestEqual(TEXT("Ses feuilles, coin par coin"), FarLeaves, 2 * Leaves);
		TestEqual(TEXT("Il n'a aucun volume caché"), FarVolume, 0);

		IFileManager::Get().Move(*Workshop->Tree(), *Kept);
		TestTrue(TEXT("L'arbre de l'atelier est remis comme il était"), Workshop->Models().Update().Succeeded());
	});

	It(TEXT("Un arbre étroit comme un cyprès garde un volume caché, plus mince, au lieu d'arrêter la commande"), [this]()
	{
		if (!Workshop) { return; }
		const FString Kept = FPaths::ChangeExtension(Workshop->Tree(), TEXT("kept"));
		IFileManager::Get().Copy(*Kept, *Workshop->Tree());
		// All the leaves against the trunk, closer to it than the volume is pushed in under them (SINK, evo_model.py).
		if (!Edit(*this, Workshop->Tree(), TEXT("for v in bpy.data.objects['Oak (feuilles)'].data.vertices: v.co.x = v.co.y = 0"))) { return; }
		TestTrue(TEXT("L'arbre étroit passe"), Workshop->Models().Update().Succeeded());
		const FMeshDescription& Shape = *Workshop->Find<UStaticMesh>(TEXT("SM_Oak"))->GetMeshDescription(0);
		const FStaticMeshConstAttributes Attributes(Shape);
		int32 Volume = 0;
		for (const FVertexInstanceID Corner : Shape.VertexInstances().GetElementIDs())
		{
			const FVector4f Color = Attributes.GetVertexInstanceColors()[Corner];
			Volume += Color.X > 0.5f && Color.Z < 0.001f;
		}
		TestTrue(TEXT("Il a un volume caché"), Volume > 0);
		IFileManager::Get().Move(*Workshop->Tree(), *Kept);
		TestTrue(TEXT("L'arbre de l'atelier est remis comme il était"), Workshop->Models().Update().Succeeded());
	});

	It(TEXT("Une retouche à la main arrive dans Unreal par la même commande, et rien d'autre ne bouge"), [this]()
	{
		if (!Workshop) { return; }
		// Thickness of the tail a metre and a half behind the rump.
		auto Thickness = [this]()
		{
			float Out = 0.f;
			for (const FSkinned& Point : Skin(*Workshop->Find<USkeletalMesh>(TEXT("SK_Tail_Plain")), [](FName, const FTransform& Rest) { return Rest; }))
			{
				if (!Point.IsLock() && FMath::Abs(Point.Position.X + 150.f) < 12.f) { Out = FMath::Max(Out, FMath::Abs(Point.Position.Y)); }
			}
			return Out;
		};
		const float Before = Thickness();
		UStaticMesh* Oak = Workshop->Find<UStaticMesh>(TEXT("SM_Oak"));
		const double Crown = Oak->GetBounds().BoxExtent.X;
		TestEqual(TEXT("L'arbre n'a qu'un modèle"), Oak->GetNumSourceModels(), 1);
		TestTrue(TEXT("Nanite l'allège, sans éclaircir sa couronne"), Oak->GetNaniteSettings().bEnabled && Oak->GetNaniteSettings().ShapePreservation == ENaniteShapePreservation::PreserveArea);
		// Chosen in Unreal, for a tree that weighs too much.
		Oak->GetNaniteSettings().KeepPercentTriangles = 0.5f;
		const TMap<FString, FString> Files = Workshop->State();
		// A tail that swells, and a leaf twice as long. The files are saved as people leave them: still in Edit mode, and what was in the way hidden (H).
		if (!Edit(*this, Workshop->File(TEXT("queues.blend")), TEXT("import bmesh\no = bpy.data.objects['Tail_Plain']\nbpy.context.view_layer.objects.active = o\nbpy.ops.object.mode_set(mode='EDIT')\n"
				"for v in bmesh.from_edit_mesh(o.data).verts:\n    if -1.7 < v.co.x < -1.3: v.co.y *= 1.5; v.co.z *= 1.5\nbmesh.update_edit_mesh(o.data)"))
			|| !Edit(*this, Workshop->Tree(), TEXT("for v in bpy.data.objects['Feuille de chêne'].data.vertices: v.co.x *= 2\nbpy.data.objects['Oak (feuilles)'].hide_set(True)"))) { return; }
		const TMap<FString, FString> Edited = Workshop->State();

		const FEvoModelReport Report = Workshop->Models().Update();
		TestEqual(TEXT("Refus et erreurs"), Report.Succeeded() ? FString() : FString::Join(Report.Lines(), TEXT("\n")), FString());
		TestEqual(TEXT("Modèles réécrits"), Report.Changed.Num(), 2);
		TestTrue(TEXT("La queue et l'arbre, eux seuls"), Report.Changed.Num() == 2 && Report.Changed[0].StartsWith(TEXT("SK_Tail_Plain :")) && Report.Changed[1].StartsWith(TEXT("SM_Oak :")));
		TestTrue(FString::Printf(TEXT("La queue est une fois et demie plus épaisse dans Unreal (%.1f puis %.1f cm)"), Before, Thickness()), FMath::IsNearlyEqual(Thickness(), Before * 1.5f, 0.1f));
		TestTrue(TEXT("Le feuillage s'est élargi"), Oak->GetBounds().BoxExtent.X > Crown + 3.);
		TestEqual(TEXT("L'allègement choisi dans Unreal est resté"), Oak->GetNaniteSettings().KeepPercentTriangles, 0.5f);
		for (const auto& [Path, State] : Workshop->State())
		{
			const FString Name = FPaths::GetBaseFilename(Path);
			const bool bSource = Path.EndsWith(TEXT(".blend"));
			if (bSource) { TestEqual(TEXT("La commande n'écrit pas dans ") + FPaths::GetCleanFilename(Path), State, Edited.FindRef(Path)); }
			else if (Name != TEXT("SK_Tail_Plain") && Name != TEXT("SM_Oak")) { TestEqual(Name + TEXT(" n'a pas bougé"), State, Files.FindRef(Path)); }
		}
	});

	It(TEXT("Un réglage changé dans Unreal refait les modèles qu'il concerne, et eux seuls"), [this]()
	{
		if (!Workshop) { return; }
		// A setting that Blender has no use for: Nanite, in the import settings of the trees.
		UEvoBlenderModels* Other = DuplicateObject<UEvoBlenderModels>(&Workshop->Models(), GetTransientPackage());
		FEvoModelSource* Trees = FindTrees(*Other);
		const FString Path = Workshop->Mount + TEXT("IP_Tree");
		UPackage* Package = CreatePackage(*Path);
		UInterchangePipelineBase* Pipeline = DuplicateObject<UInterchangePipelineBase>(Trees->Pipeline.LoadSynchronous(), Package, TEXT("IP_Tree"));
		Pipeline->SetFlags(RF_Public | RF_Standalone);
		UObject* Meshes = FindFProperty<FObjectProperty>(Pipeline->GetClass(), TEXT("MeshPipeline"))->GetObjectPropertyValue_InContainer(Pipeline);
		FindFProperty<FBoolProperty>(Meshes->GetClass(), TEXT("bBuildNanite"))->SetPropertyValue_InContainer(Meshes, false);
		if (!TestTrue(TEXT("Les autres réglages d'import sont enregistrés"), UPackage::SavePackage(Package, Pipeline, *FPackageName::LongPackageNameToFilename(Path, TEXT(".uasset")), {}))) { return; }

		auto Try = [this](const UEvoBlenderModels& Settings, const TCHAR* What, bool bNanite)
		{
			const FEvoModelReport Report = Settings.Update();
			TestTrue(FString::Printf(TEXT("%s : l'arbre est refait, lui seul (%s)"), What, *FString::Join(Report.Lines(), TEXT(" / "))),
				Report.Succeeded() && Report.Changed.Num() == 1 && Report.Changed[0].StartsWith(TEXT("SM_Oak :")) && Report.Same == FWorkshop::Num - 1);
			TestEqual(What + FString(TEXT(" : Nanite")), static_cast<bool>(Workshop->Find<UStaticMesh>(TEXT("SM_Oak"))->GetNaniteSettings().bEnabled), bNanite);
		};
		Trees->Pipeline = Pipeline;
		Try(*Other, TEXT("D'autres réglages d'import"), false);
		Try(Workshop->Models(), TEXT("Ceux du projet de nouveau"), true);
	});

	It(TEXT("Un décor d'une famille inconnue est le même que dans Blender : forme, couleurs au bon endroit, relief, éclat et lumière"), [this]()
	{
		if (!Workshop) { return; }
		struct FCase { const TCHAR* Name; FVector Size; int32 Triangles; TArray<const TCHAR*> Slots; };
		// In centimetres, Y to the right: turned, stretched or doubled as they are seen in Blender, but on their own origin.
		const FCase Cases[] = { { TEXT("SM_Borne_peinte_001"), FVector(100., 200., 100.), 12, { TEXT("M_Email") } }, { TEXT("SM_Galet"), FVector(500., 100., 50.), 24, { TEXT("M_Galet") } },
			{ TEXT("SM_Lampe"), FVector(210., 110., 155.), 12 + 12 + 8 * 12, { TEXT("M_Bois"), TEXT("M_Vitre"), TEXT("M_Semis") } }, { TEXT("SM_Feuille"), FVector(100., 0., 100.), 2, { TEXT("M_Ajour") } } };
		for (const FCase& Case : Cases)
		{
			UStaticMesh* Mesh = Workshop->FindDecor<UStaticMesh>(Case.Name);
			if (!TestNotNull(Case.Name, Mesh)) { continue; }
			TestTrue(FString::Printf(TEXT("%s : sa taille, %s"), Case.Name, *Mesh->GetBoundingBox().GetSize().ToString()), Mesh->GetBoundingBox().GetSize().Equals(Case.Size, 0.1));
			TestEqual(Case.Name + FString(TEXT(" : ses triangles")), Mesh->GetMeshDescription(0)->Triangles().Num(), Case.Triangles);
			TArray<FString> Worn, Expected;
			for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials()) { Worn.Add(GetNameSafe(Slot.MaterialInterface)); }
			for (const TCHAR* Slot : Case.Slots) { Expected.Add(Slot); }
			Worn.Sort();
			Expected.Sort();
			TestEqual(Case.Name + FString(TEXT(" : ses matières")), FString::Join(Worn, TEXT(", ")), FString::Join(Expected, TEXT(", ")));
		}
		const UStaticMesh* Post = Workshop->FindDecor<UStaticMesh>(TEXT("SM_Borne_peinte_001"));
		TestTrue(TEXT("La borne est tournée comme dans Blender, et posée sur son origine"), Post && Post->GetBoundingBox().Min.Equals(FVector(-50., -200., 0.), 0.1));

		// The colour that a model shows in the middle of each of its triangles, against the one that Blender shows there.
		auto Compare = [this](const TCHAR* Name, const TCHAR* Picture, TFunctionRef<FLinearColor(const FVector3f&)> Expected, float Tolerance)
		{
			UStaticMesh* Mesh = Workshop->FindDecor<UStaticMesh>(Name);
			UTexture2D* Texture = Workshop->FindDecor<UTexture2D>(Picture);
			FImage Image;
			if (!TestNotNull(Picture, Texture) || !Mesh || !TestTrue(TEXT("L'image se lit"), Texture->Source.GetMipImage(Image, 0))) { return; }
			TestTrue(FString(Picture) + TEXT(" est une image de couleurs"), Texture->SRGB);
			const FMeshDescription& Shape = *Mesh->GetMeshDescription(0);
			const FStaticMeshConstAttributes Attributes(Shape);
			float Worst = 0.f;
			for (const FTriangleID Triangle : Shape.Triangles().GetElementIDs())
			{
				FVector3f Place(0.f);
				FVector2f UV(0.f);
				for (const FVertexInstanceID Corner : Shape.GetTriangleVertexInstances(Triangle))
				{
					Place += Attributes.GetVertexPositions()[Shape.GetVertexInstanceVertex(Corner)] / 3.f;
					UV += Attributes.GetVertexInstanceUVs().Get(Corner, 0) / 3.f;
				}
				const FIntPoint Pixel(FMath::Clamp(FMath::FloorToInt32(UV.X * Image.SizeX), 0, Image.SizeX - 1), FMath::Clamp(FMath::FloorToInt32(UV.Y * Image.SizeY), 0, Image.SizeY - 1));
				const FLinearColor Shown = Image.GetOnePixelLinear(Pixel.X, Pixel.Y), Wanted = Expected(Place);
				Worst = FMath::Max3(Worst, FMath::Abs(Shown.R - Wanted.R), FMath::Max(FMath::Abs(Shown.G - Wanted.G), FMath::Abs(Shown.B - Wanted.B)));
			}
			TestTrue(FString::Printf(TEXT("%s montre les couleurs de Blender au bon endroit (écart %.3f au plus)"), Name, Worst), Worst < Tolerance);
		};
		// Along its length, which is now to the left, then across it.
		Compare(TEXT("SM_Borne_peinte_001"), TEXT("T_couleurs"), [](const FVector3f& P)
		{
			auto Step = [](float Along) { return static_cast<uint8>(FMath::Clamp(FMath::FloorToInt32(Along * 16.f), 0, 15) * 17); };
			return FLinearColor(FColor(Step(-P.Y / 200.f), Step(-P.X / 100.f + 0.5f), 51));
		}, 0.01f);
		Compare(TEXT("SM_Galet"), TEXT("T_Galet_BaseColor"), [](const FVector3f& P) { return FLinearColor(P.X * 0.002f, -P.Y * 0.01f + 0.5f, P.Z * 0.02f); }, 0.02f);

		// What the rest of a material says. Unreal counts the green of a relief the other way.
		auto Pixel = [this](const TCHAR* Picture)
		{
			UTexture2D* Texture = Workshop->FindDecor<UTexture2D>(Picture);
			FImage Image;
			if (!TestNotNull(Picture, Texture) || !Texture->Source.GetMipImage(Image, 0)) { return FColor::Black; }
			TestFalse(FString(Picture) + TEXT(" n'est pas une image de couleurs"), Texture->SRGB);
			Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::Linear);
			return Image.AsBGRA8()[0];
		};
		auto Near = [](const FColor& A, const FColor& B) { return FMath::Abs(A.R - B.R) <= 1 && FMath::Abs(A.G - B.G) <= 1 && FMath::Abs(A.B - B.B) <= 1; };
		TestTrue(TEXT("Éclat, rugosité et métal de la borne : ") + Pixel(TEXT("T_Email_Surface")).ToString(), Near(Pixel(TEXT("T_Email_Surface")), FColor(128, 64, 191)));
		TestTrue(TEXT("Relief de la borne : ") + Pixel(TEXT("T_creux")).ToString(), Near(Pixel(TEXT("T_creux")), FColor(153, 51, 230)));
		const UTexture2D* Relief = Workshop->FindDecor<UTexture2D>(TEXT("T_creux"));
		TestTrue(TEXT("Unreal sait que c'est un relief"), Relief && Relief->CompressionSettings == TC_Normalmap);
		auto Says = [this](const TCHAR* Name, const TCHAR* Slot, const TCHAR* Picture)
		{
			const UMaterialInstanceConstant* Material = Workshop->FindDecor<UMaterialInstanceConstant>(Name);
			UTexture* Found = nullptr;
			TestTrue(FString::Printf(TEXT("%s montre %s"), Name, Picture), Material && Material->GetTextureParameterValue(FName(Slot), Found) && GetNameSafe(Found) == Picture);
		};
		Says(TEXT("M_Email"), TEXT("BaseColorTexture"), TEXT("T_couleurs"));
		Says(TEXT("M_Email"), TEXT("SurfaceTexture"), TEXT("T_Email_Surface"));
		Says(TEXT("M_Email"), TEXT("NormalTexture"), TEXT("T_creux"));
		Says(TEXT("M_Galet"), TEXT("BaseColorTexture"), TEXT("T_Galet_BaseColor"));
		const UMaterialInstanceConstant* Pebble = Workshop->FindDecor<UMaterialInstanceConstant>(TEXT("M_Galet"));
		const UMaterialInstanceConstant* Sheet = Workshop->FindDecor<UMaterialInstanceConstant>(TEXT("M_Ajour"));
		const UMaterialInstanceConstant* Wood = Workshop->FindDecor<UMaterialInstanceConstant>(TEXT("M_Bois"));
		if (!TestNotNull(TEXT("M_Galet"), Pebble) || !TestNotNull(TEXT("M_Ajour"), Sheet) || !TestNotNull(TEXT("M_Bois"), Wood)) { return; }
		TestTrue(TEXT("Ces matières dérivent de celle des réglages"), Workshop->Models().Sources.ContainsByPredicate([Pebble](const FEvoModelSource& Source) { return Source.Material.Get() == Pebble->Parent; }));
		FLinearColor Light, Color;
		float Rough = 0.f;
		TestTrue(TEXT("Le galet éclaire, deux fois plus fort que sa couleur"), Pebble->GetVectorParameterValue(FName(TEXT("Emissive")), Light) && Light.Equals(FLinearColor(0.f, 2.f, 1.f), 0.001f));
		TestTrue(TEXT("Sa rugosité est la sienne"), Pebble->GetScalarParameterValue(FName(TEXT("Roughness")), Rough) && FMath::IsNearlyEqual(Rough, 0.375f, 0.001f));
		TestTrue(TEXT("La couleur du bois est la sienne"), Wood->GetVectorParameterValue(FName(TEXT("BaseColor")), Color) && Color.Equals(FLinearColor(0.5f, 0.25f, 0.1f), 0.001f));
		TestFalse(TEXT("Le galet est fermé : personne n'en voit l'intérieur"), Pebble->IsTwoSided());
		TestTrue(TEXT("La feuille se voit des deux côtés"), Sheet->IsTwoSided());
		FImage Holes;
		UTexture2D* Lace = Workshop->FindDecor<UTexture2D>(TEXT("T_trous"));
		TestTrue(TEXT("Et à travers ses trous"), Sheet->GetBlendMode() == BLEND_Masked && Lace && Lace->Source.GetMipImage(Holes, 0) && Holes.GetOnePixelLinear(1, 4).A == 0.f && Holes.GetOnePixelLinear(6, 4).A == 1.f);
		TestTrue(TEXT("Le galet, lui, est plein"), Pebble->GetBlendMode() == BLEND_Opaque);
	});

	It(TEXT("Une forme fermée ne bouge pas au vent ; une feuille cède, du sol vers le haut"), [this]()
	{
		if (!Workshop) { return; }
		// The most that the wind moves the corners of a model below the ground, and high above it (evo_model.py).
		auto Look = [this](const TCHAR* Name)
		{
			FVector2f Out(0.f);
			const UStaticMesh* Mesh = Workshop->FindDecor<UStaticMesh>(Name);
			if (!TestNotNull(Name, Mesh)) { return Out; }
			const FMeshDescription& Shape = *Mesh->GetMeshDescription(0);
			const FStaticMeshConstAttributes Attributes(Shape);
			for (const FVertexInstanceID Corner : Shape.VertexInstances().GetElementIDs())
			{
				const float Height = Attributes.GetVertexPositions()[Shape.GetVertexInstanceVertex(Corner)].Z, Sway = Attributes.GetVertexInstanceColors()[Corner].W;
				if (Height < 0.1f) { Out.X = FMath::Max(Out.X, Sway); }
				if (Height > 40.f) { Out.Y = FMath::Max(Out.Y, Sway); }
			}
			return Out;
		};
		const FVector2f Post = Look(TEXT("SM_Borne_peinte_001")), Sheet = Look(TEXT("SM_Feuille"));
		TestTrue(FString::Printf(TEXT("La borne, pleine, reste droite (%s)"), *Post.ToString()), Post.IsZero());
		TestTrue(FString::Printf(TEXT("La feuille tient par le pied et cède en haut (%s)"), *Sheet.ToString()), Sheet.X == 0.f && Sheet.Y > 0.99f);
	});

	It(TEXT("Ce qui est vert prend la couleur du lieu ; le reste garde celle de Blender"), [this]()
	{
		if (!Workshop || !FApp::CanEverRender()) { return; }
		// A green sheet on the left, a lamp of wood and blue glass on the right: above on a lush land, below in a drought.
		const UEvoFloraSet* Flora = GetDefault<UEvoFloraSet>();
		FPreviewScene Scene(FPreviewScene::ConstructionValues().SetCreatePhysicsScene(false));
		for (const TCHAR* Name : { TEXT("SM_Feuille"), TEXT("SM_Lampe") })
		{
			UStaticMesh* Mesh = Workshop->FindDecor<UStaticMesh>(Name);
			if (!TestNotNull(Name, Mesh)) { return; }
			UInstancedStaticMeshComponent* Shown = NewObject<UInstancedStaticMeshComponent>(GetTransientPackage());
			Shown->SetStaticMesh(Mesh);
			Shown->SetNumCustomDataFloats(4);
			for (const FLinearColor& Land : { Flora->LushLeafColor, Flora->DryLeafColor })
			{
				const FVector Place(FCString::Strcmp(Name, TEXT("SM_Feuille")) ? 150. : -150., 0., Shown->GetInstanceCount() ? -150. : 150.);
				Shown->SetCustomData(Shown->AddInstance(FTransform(Place - Mesh->GetBoundingBox().GetCenter())), { Land.R, Land.G, Land.B, -0.001f });
			}
			Scene.AddComponent(Shown, FTransform::Identity);
		}
		constexpr int32 Side = 512;
		UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
		Target->InitCustomFormat(Side, Side, PF_FloatRGBA, true);
		USceneCaptureComponent2D* Camera = NewObject<USceneCaptureComponent2D>(GetTransientPackage());
		Camera->TextureTarget = Target;
		// What the material says, before any light falls on it.
		Camera->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
		Camera->ProjectionType = ECameraProjectionMode::Orthographic;
		Camera->OrthoWidth = 600.f;
		Camera->bCaptureEveryFrame = Camera->bCaptureOnMovement = false;
		Camera->bAlwaysPersistRenderingState = true;
		Scene.AddComponent(Camera, FTransform(FRotator(0., -90., 0.), FVector(0., 1000., 0.)));
		// Nanite brings its triangles in over a few frames.
		for (int32 Frame = 0; Frame < 24; ++Frame)
		{
			Scene.GetWorld()->SendAllEndOfFrameUpdates();
			Camera->CaptureScene();
			FlushRenderingCommands();
			if (GShaderCompilingManager && Frame < 8) { GShaderCompilingManager->FinishAllCompilation(); }
		}
		FImage Drawn;
		if (!TestTrue(TEXT("L'image se lit"), FImageUtils::GetRenderTargetImage(Target, Drawn))) { return; }
		// The mean colour of what stands in a quarter of the picture.
		auto Look = [this, &Drawn](int32 Right, int32 Below)
		{
			FLinearColor Sum(ForceInit);
			int32 Count = 0;
			for (int32 Pixel = 0; Pixel < Side * Side / 4; ++Pixel)
			{
				const FLinearColor Color = Drawn.GetOnePixelLinear(Pixel % (Side / 2) + Right * Side / 2, Pixel / (Side / 2) + Below * Side / 2);
				if (Color.R + Color.G + Color.B > 0.01f) { Sum += Color; ++Count; }
			}
			TestTrue(FString::Printf(TEXT("Quart %d, %d : on y voit quelque chose (%d points)"), Right, Below, Count), Count > 2000);
			return Sum / FMath::Max(Count, 1);
		};
		const FLinearColor Lush = Look(0, 0), Dry = Look(0, 1), Lamp = Look(1, 0), DryLamp = Look(1, 1);
		TestTrue(FString::Printf(TEXT("Sur une terre fertile, la feuille a son vert de Blender (%s)"), *Lush.ToString()), FMath::IsNearlyEqual(Lush.R / Lush.G, 0.033f / 0.319f, 0.03f) && FMath::IsNearlyEqual(Lush.B / Lush.G, 0.133f / 0.319f, 0.03f));
		TestTrue(FString::Printf(TEXT("Au sec, elle jaunit comme la flore (%s)"), *Dry.ToString()), FMath::IsNearlyEqual(Dry.R / Dry.G, Flora->DryLeafColor.R / Flora->DryLeafColor.G, 0.05f));
		TestTrue(FString::Printf(TEXT("La lampe ne change pas (%s, puis %s)"), *Lamp.ToString(), *DryLamp.ToString()), Lamp.Equals(DryLamp, 0.003f));
	});

	It(TEXT("Un arbre garde les images de ses feuilles, avec le vent et la couronne des autres"), [this]()
	{
		if (!Workshop) { return; }
		const FString Kept = FPaths::ChangeExtension(Workshop->Tree(), TEXT("kept"));
		IFileManager::Get().Copy(*Kept, *Workshop->Tree());
		// A picture laid along the leaf, from its foot to its tip, as anybody would do.
		if (!Edit(*this, Workshop->Tree(), TEXT("o = bpy.data.objects['Feuille de chêne'].data; u = o.uv_layers.new(name='UVMap'); far = max(v.co.x for v in o.vertices)\n"
				"for l in o.loops: p = o.vertices[l.vertex_index].co; u.data[l.index].uv = p.y + 0.5, p.x / far\n"
				"i = bpy.data.images.new('nervures', 16, 16); i.pixels.foreach_set([0.8, 0.5, 0.1, 1] * 256); i.pack()\n"
				"t = o.materials[0].node_tree; n = t.nodes.new('ShaderNodeTexImage'); n.image = i; t.links.new(n.outputs['Color'], next(x for x in t.nodes if x.type == 'BSDF_PRINCIPLED').inputs['Base Color'])"))) { return; }
		const FEvoModelReport Report = Workshop->Models().Update();
		TestEqual(TEXT("L'arbre, son image et sa matière"), FString::Join(Report.Lines(), TEXT(" / ")).Contains(TEXT("1 modèle mis à jour (et 2 images ou matières)")), true);
		const UStaticMesh* Oak = Workshop->Find<UStaticMesh>(TEXT("SM_Oak"));
		const UMaterialInterface* Game = Workshop->Models().Sources.Last().Material.LoadSynchronous();
		FName Leaves;
		for (const FStaticMaterial& Slot : Oak->GetStaticMaterials())
		{
			const UMaterialInstanceConstant* Own = Cast<UMaterialInstanceConstant>(Slot.MaterialInterface);
			UTexture* Picture = nullptr;
			if (Own && Own->Parent == Game && Own->GetTextureParameterValue(FName(TEXT("BaseColorTexture")), Picture) && GetNameSafe(Picture) == TEXT("T_nervures")) { Leaves = Slot.ImportedMaterialSlotName; }
			else { TestTrue(TEXT("Le bois garde les couleurs du jeu : ") + GetNameSafe(Slot.MaterialInterface), Slot.MaterialInterface == Game); }
		}
		TestFalse(TEXT("Les feuilles portent leur image, dans la matière du jeu"), Leaves.IsNone());
		const FMeshDescription& Shape = *Oak->GetMeshDescription(0);
		const FStaticMeshConstAttributes Attributes(Shape);
		int32 Seen = 0, Wrong = 0, Volume = 0;
		for (const FTriangleID Triangle : Shape.Triangles().GetElementIDs())
		{
			if (Attributes.GetPolygonGroupMaterialSlotNames()[Shape.GetTrianglePolygonGroup(Triangle)] != Leaves) { continue; }
			for (const FVertexInstanceID Corner : Shape.GetTriangleVertexInstances(Triangle))
			{
				// The picture is laid as in Blender, V upside down; how far along its leaf a corner is, which the wind reads, is beside it.
				const FVector2f Picture = Attributes.GetVertexInstanceUVs().Get(Corner, 0), Along = Attributes.GetVertexInstanceUVs().Get(Corner, 1);
				const FVector4f Color = Attributes.GetVertexInstanceColors()[Corner];
				// The hidden volume has no tone of its own: one place for all of it, in the middle of the picture.
				if (Color.Z < 0.001f) { Volume += Picture.X > 0.2f && Picture.X < 0.8f && Picture.Y > 0.2f && Picture.Y < 0.8f; continue; }
				++Seen;
				Wrong += !FMath::IsNearlyEqual(Picture.Y, 1.f - Along.Y, 0.001f) || Color.X < 0.99f || Color.Z < 0.001f || Color.W < 0.5f;
			}
		}
		TestTrue(TEXT("Des feuilles sont regardées"), Seen > 1000);
		TestEqual(TEXT("Coins de feuille sans leur place dans l'image, leur ton ou leur souplesse"), Wrong, 0);
		TestTrue(TEXT("Entre elles, le volume caché a la couleur d'une feuille, et non le vert de la flore"), Volume > 100);
		IFileManager::Get().Move(*Workshop->Tree(), *Kept);
		TestTrue(TEXT("L'arbre de l'atelier est remis comme il était"), Workshop->Models().Update().Succeeded());
	});

	It(TEXT("Une texture retouchée suit toute seule ; ce que l'on a choisi dans Unreal reste"), [this]()
	{
		if (!Workshop) { return; }
		// Somebody works on the picture alone, in another program: the Blender file does not even change. Nothing else is waiting, whatever the test before did.
		Workshop->Models().Update();
		TMap<FString, FString> Before = Workshop->State();
		TestTrue(TEXT("L'image retouchée est enregistrée"), SavePicture(Workshop->Picture(), 204));
		FEvoModelReport Report = Workshop->Models().Update();
		TestEqual(TEXT("L'image seule est refaite"), FString::Join(Report.Lines(), TEXT(" / ")).Replace(TEXT("À JOUR   "), TEXT("")),
			FString::Printf(TEXT("T_couleurs : image / 0 modèle mis à jour (et 1 image ou matière), %d inchangés, 0 refusé, 0 erreur."), FWorkshop::Num));
		TestEqual(TEXT("La scène d'essai s'ouvre sur le modèle qui la porte"), FPackageName::GetShortName(Report.Latest), FString(TEXT("SM_Borne_peinte_001")));
		FImage Image;
		UTexture2D* Texture = Workshop->FindDecor<UTexture2D>(TEXT("T_couleurs"));
		TestTrue(TEXT("Unreal montre la nouvelle"), Texture && Texture->Source.GetMipImage(Image, 0) && FMath::IsNearlyEqual(Image.GetOnePixelLinear(3, 3).B, FLinearColor(FColor(204, 204, 204)).B, 0.01f));
		for (const auto& [Path, State] : Workshop->State())
		{
			if (Path != Workshop->Picture() && FPaths::GetBaseFilename(Path) != TEXT("T_couleurs")) { TestEqual(FPaths::GetCleanFilename(Path) + TEXT(" n'a pas bougé"), State, Before.FindRef(Path)); }
		}

		// In Unreal: another material on one model, and fewer triangles. In Blender: the shape of this model, and a colour of another.
		UStaticMesh* Post = Workshop->FindDecor<UStaticMesh>(TEXT("SM_Borne_peinte_001"));
		UMaterialInterface* Chosen = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!TestNotNull(TEXT("SM_Borne_peinte_001"), Post) || !TestNotNull(TEXT("Une matière d'Unreal"), Chosen)) { return; }
		Post->SetMaterial(0, Chosen);
		FMeshNaniteSettings Nanite = Post->GetNaniteSettings();
		Nanite.KeepPercentTriangles = 0.5f;
		Post->SetNaniteSettings(Nanite);
		Before = Workshop->State();
		if (!Edit(*this, Workshop->Decor(), TEXT("for v in bpy.data.objects['Borne peinte.001'].data.vertices: v.co.x *= 1.5\nm = bpy.data.materials['Bois'].node_tree\nnext(n for n in m.nodes if n.type == 'BSDF_PRINCIPLED').inputs['Base Color'].default_value = (0.1, 0.2, 0.9, 1)"))) { return; }
		Report = Workshop->Models().Update();
		TestEqual(TEXT("Ce modèle et cette matière, eux seuls"), FString::Join(Report.Changed, TEXT(" / ")) + TEXT(" / ") + FString::Join(Report.Dressed, TEXT(" / ")), FString(TEXT("SM_Borne_peinte_001 : 12 triangles / M_Bois : matière")));
		TestTrue(TEXT("La borne s'est allongée"), FMath::IsNearlyEqual(Post->GetBoundingBox().GetSize().Y, 300., 0.1));
		TestTrue(TEXT("Elle garde la matière choisie dans Unreal"), Post->GetMaterial(0) == Chosen);
		TestEqual(TEXT("Et l'allègement choisi"), Post->GetNaniteSettings().KeepPercentTriangles, 0.5f);
		FLinearColor Color;
		const UMaterialInstanceConstant* Wood = Workshop->FindDecor<UMaterialInstanceConstant>(TEXT("M_Bois"));
		TestTrue(TEXT("Le bois a sa nouvelle couleur"), Wood && Wood->GetVectorParameterValue(FName(TEXT("BaseColor")), Color) && Color.Equals(FLinearColor(0.1f, 0.2f, 0.9f), 0.001f));
		for (const auto& [Path, State] : Workshop->State())
		{
			const FString Name = FPaths::GetBaseFilename(Path);
			if (Path.EndsWith(TEXT(".uasset")) && Name != TEXT("SM_Borne_peinte_001") && Name != TEXT("M_Bois")) { TestEqual(Name + TEXT(" n'a pas bougé"), State, Before.FindRef(Path)); }
		}
	});

	It(TEXT("Un décor que l'on ne verrait pas bien est refusé ou signalé, et les autres passent"), [this]()
	{
		if (!Workshop) { return; }
		const TMap<FString, FString> Before = Workshop->State();
		const FString Hidden = Workshop->Picture() + TEXT(".absente"), Whole = Workshop->Decor() + TEXT(".entier");
		IFileManager::Get().Copy(*Whole, *Workshop->Decor());
		if (!Edit(*this, Workshop->Decor(), TEXT("m = bpy.data.materials['Vitre'].node_tree\nnext(n for n in m.nodes if n.type == 'BSDF_PRINCIPLED').inputs['Transmission Weight'].default_value = 1\nbpy.data.objects['Feuille'].data.clear_geometry()"))) { return; }
		IFileManager::Get().Move(*Hidden, *Workshop->Picture());
		const FEvoModelReport Report = Workshop->Models().Update();
		IFileManager::Get().Move(*Workshop->Picture(), *Hidden);
		IFileManager::Get().Move(*Workshop->Decor(), *Whole);
		auto Reason = [&Report](const TCHAR* Name)
		{
			const FEvoModelReport::FRefused* Found = Report.Refused.FindByPredicate([Name](const FEvoModelReport::FRefused& R) { return R.Name == Name; });
			return Found ? FString::Join(Found->Reasons, TEXT(" / ")) : FString(TEXT("accepté"));
		};
		TestEqual(TEXT("Refusés"), Report.Refused.Num(), 2);
		TestTrue(TEXT("Une image perdue est nommée : ") + Reason(TEXT("Borne peinte.001")), Reason(TEXT("Borne peinte.001")).StartsWith(TEXT("l'image « couleurs.png » de la matière « Émail » est introuvable, ou ne se lit pas : ")));
		TestEqual(TEXT("Un objet vide"), Reason(TEXT("Feuille")), FString(TEXT("il n'a aucune face")));
		TestEqual(TEXT("Ce qu'Unreal ne montrera pas est dit"), FString::Join(Report.Remarks, TEXT(" / ")), FString(TEXT("Lampe : Unreal ne montre pas le verre de la matière « Vitre »")));
		TestEqual(TEXT("Erreurs"), FString::Join(Report.Errors, TEXT(" / ")), FString());
		for (const auto& [Path, State] : Workshop->State())
		{
			if (Path.EndsWith(TEXT(".uasset"))) { TestEqual(FPaths::GetBaseFilename(Path) + TEXT(" est resté tel quel"), State, Before.FindRef(Path)); }
		}
	});

	It(TEXT("Une copie de fichier laissée dans le dossier n'écrase pas les modèles"), [this]()
	{
		if (!Workshop) { return; }
		const TMap<FString, FString> Before = Workshop->State();
		const FString Copy = Workshop->File(TEXT("queues - Copie.blend"));
		IFileManager::Get().Copy(*Copy, *Workshop->File(TEXT("queues.blend")));
		if (!Edit(*this, Copy, TEXT("for v in bpy.data.objects['Tail_Plain'].data.vertices:\n    if v.co.x < -1.3: v.co.z *= 1.2"))) { return; }
		const FEvoModelReport Report = Workshop->Models().Update();
		IFileManager::Get().Delete(*Copy);
		TestTrue(TEXT("Les deux fichiers sont nommés, avec la pièce : ") + FString::Join(Report.Lines(), TEXT("\n")),
			Report.Errors.Num() == 1 && Report.Errors[0].StartsWith(TEXT("queues - Copie.blend et queues.blend donnent le même modèle : SK_Tail_Plain.")));
		TestEqual(TEXT("Modèles réécrits"), FString::Join(Report.Changed, TEXT(", ")), FString());
		TestTrue(TEXT("Aucun fichier n'a changé"), Before.OrderIndependentCompareEqual(Workshop->State()));
	});

	It(TEXT("Une pièce abîmée est refusée avec sa raison, et l'ancienne reste dans Unreal"), [this]()
	{
		if (!Workshop) { return; }
		struct FCase { const TCHAR* Name; const TCHAR* Break; const TCHAR* Reason; };
		// o is the piece, m its mesh, rim the vertices of its collar, all around.
		const FCase Cases[] = {
			{ TEXT("Tail_Moved"), TEXT("m.vertices[rim[3]].co.y += 0.002"), TEXT("raccord « croupe » : 1 sommet sur 44 n’est pas à sa place, le plus loin de 0.20 cm") },
			{ TEXT("Tail_Short"), TEXT("for i in rim: m.vertices[i].co.x -= 0.05"), TEXT("raccord « croupe » : 44 sommets sur 44 ne sont pas à leur place, le plus loin de 5.00 cm") },
			{ TEXT("Tail_Hole"), TEXT("b = bmesh.new(); b.from_mesh(m); b.faces.ensure_lookup_table(); bmesh.ops.delete(b, geom=[next(f for f in b.faces if f.material_index == 0 and all(v.co.x < -1 for v in f.verts))], context='FACES_ONLY'); b.to_mesh(m)"), TEXT("la peau est ouverte ailleurs qu'à ses raccords : 1 trou, 3 sommets") },
			{ TEXT("Tail_Extra"), TEXT("b = bmesh.new(); b.from_mesh(m); e = next(e for e in b.edges if e.is_boundary and all(v.index in rim for v in e.verts)); bmesh.ops.subdivide_edges(b, edges=[e], cuts=1); b.to_mesh(m)"), TEXT("raccord « croupe » : des sommets de trop sur son bord, 1 sommet") },
			{ TEXT("Tail_Bubble"), TEXT("b = bmesh.new(); b.from_mesh(m); bmesh.ops.create_icosphere(b, subdivisions=1, radius=0.1, matrix=__import__('mathutils').Matrix.Translation((-2, 1, 0))); b.to_mesh(m)"), TEXT("sa peau est en 2 morceaux séparés") },
			{ TEXT("Tail_NineBones"), TEXT("i = next(p.vertices[0] for p in m.polygons if p.material_index == 0 and m.vertices[p.vertices[0]].co.x < -1)\nfor g in list(o.vertex_groups)[:9]: g.add([i], 0.1, 'REPLACE')"), TEXT("1 sommet suit plus de huit os") },
			{ TEXT("Tail_NoBone"), TEXT("i = next(p.vertices[0] for p in m.polygons if p.material_index == 0 and m.vertices[p.vertices[0]].co.x < -1)\nfor g in o.vertex_groups: g.remove([i])"), TEXT("1 sommet ne suit aucun os") },
			{ TEXT("Tail_Bone"), TEXT("r = o.parent; bpy.context.view_layer.objects.active = r; r.hide_set(False); bpy.ops.object.mode_set(mode='EDIT'); r.data.edit_bones['spine_10'].head.z += 0.05; bpy.ops.object.mode_set(mode='OBJECT')"), TEXT("raccord « croupe » : l'os spine_10 a bougé") },
			{ TEXT("Tail_Lock"), TEXT("near = {}\nfor p in m.polygons:\n    if p.material_index == 1:\n        for a in p.vertices: near.setdefault(a, set()).update(p.vertices)\nlock = {min(near)}\nwhile True:\n    more = set().union(*(near[a] for a in lock))\n    if more == lock: break\n    lock = more\nfor a in lock: m.vertices[a].co.z += 2"), TEXT("1 mèche ne touche pas la peau") },
			{ TEXT("Tail_Matter"), TEXT("m.materials.append(bpy.data.materials.new('Laine')); m.polygons[0].material_index = len(m.materials) - 1"), TEXT("matière inconnue : « Laine »") },
			{ TEXT("Tail_Inside"), TEXT("m.flip_normals()"), TEXT("ses faces sont à l'envers") },
			{ TEXT("Tail_Turned"), TEXT("o.scale = (1.1, 1.1, 1.1)"), TEXT("L'objet est tourné ou agrandi dans Blender") },
			{ TEXT("Queue_Longue"), TEXT("pass"), TEXT("famille « Queue » inconnue") } };

		// Good pieces first, one a case, that Unreal takes.
		const FString File = Workshop->File(TEXT("abimees.blend"));
		IFileManager::Get().Copy(*File, *Workshop->File(TEXT("queues.blend")));
		FString Names, Breaks;
		for (const FCase& Case : Cases)
		{
			Names += FString::Printf(TEXT("'%s', "), Case.Name);
			Breaks += FString::Printf(TEXT("o = bpy.data.objects['%s']; m = o.data; bpy.context.view_layer.update(); rim = ring(m)\n%s\n"), Case.Name, Case.Break);
		}
		const FString Copy = FString::Printf(TEXT("old = bpy.data.objects['Tail_Plain']\nfor name in ('Tail_Kept', %s):\n    o, r = old.copy(), old.parent.copy(); o.data, r.data = old.data.copy(), old.parent.data.copy()\n    o.name = name if name != 'Queue_Longue' else 'Tail_Renamed'; o.parent = r; o.modifiers[0].object = r\n"
			"    old.users_collection[0].objects.link(o); old.parent.users_collection[0].objects.link(r)\nbpy.data.objects.remove(old)"), *Names);
		if (!Edit(*this, File, Copy)) { return; }
		const FEvoModelReport Good = Workshop->Models().Update();
		TestTrue(TEXT("Les pièces saines passent : ") + FString::Join(Good.Lines(), TEXT("\n")), Good.Succeeded() && Good.Changed.Num() == UE_ARRAY_COUNT(Cases) + 1);
		const TMap<FString, FString> Before = Workshop->State();

		// Then each one is spoilt in its own way, but for one that is only made thicker.
		const FString Spoil = TEXT("import bmesh\ndef ring(m):\n    n = {}\n    for p in m.polygons:\n        if p.material_index == 0:\n            for e in p.edge_keys: n[e] = n.get(e, 0) + 1\n    return sorted({i for e, k in n.items() if k == 1 for i in e})\n"
			"bpy.data.objects['Tail_Renamed'].name = 'Queue_Longue'\nfor v in bpy.data.objects['Tail_Kept'].data.vertices:\n    if v.co.x < -1.3: v.co.z *= 1.2\n") + Breaks;
		if (!Edit(*this, File, Spoil)) { return; }
		const FEvoModelReport Report = Workshop->Models().Update();
		TestEqual(TEXT("Erreurs"), FString::Join(Report.Errors, TEXT("\n")), FString());
		TestEqual(TEXT("Pièces refusées"), Report.Refused.Num(), static_cast<int32>(UE_ARRAY_COUNT(Cases)));
		TestTrue(TEXT("La pièce saine du même fichier passe quand même"), Report.Changed.Num() == 1 && Report.Changed[0].StartsWith(TEXT("SK_Tail_Kept :")));
		for (const FCase& Case : Cases)
		{
			const FEvoModelReport::FRefused* Found = Report.Refused.FindByPredicate([&Case](const FEvoModelReport::FRefused& R) { return R.Name == Case.Name; });
			const FString Reasons = Found ? FString::Join(Found->Reasons, TEXT(" / ")) : TEXT("acceptée");
			TestTrue(FString::Printf(TEXT("%s, attendu \"%s\" : %s"), Case.Name, Case.Reason, *Reasons), Reasons.Contains(Case.Reason) && Found->Reasons.Num() == 1);
		}
		for (const auto& [Path, State] : Workshop->State())
		{
			if (Path.EndsWith(TEXT(".uasset")) && !Path.EndsWith(TEXT("SK_Tail_Kept.uasset"))) { TestEqual(FPaths::GetBaseFilename(Path) + TEXT(" est resté tel quel"), State, Before.FindRef(Path)); }
		}
		IFileManager::Get().Delete(*File);
	});
}

/** The map where a model is looked at as the game will show it, opened as Tools > Update From Blender does. */
BEGIN_DEFINE_SPEC(FEvoModelStageSpec, "Evolution.Modeles.Scene", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Opens it on that model. Nothing: it is not there, or does not show it. */
	AActor* Open(UObject* Model);
	template <typename T>
	static T* Read(const AActor& Stage, const TCHAR* Choice) { return Cast<T>(CastFieldChecked<FObjectProperty>(Stage.GetClass()->FindPropertyByName(Choice))->GetObjectPropertyValue_InContainer(&Stage)); }
	/** Makes one of its choices in a list, as somebody does in the Details panel. */
	static void Choose(AActor& Stage, const TCHAR* Choice, uint8 Entry)
	{
		CastFieldChecked<FByteProperty>(Stage.GetClass()->FindPropertyByName(Choice))->SetPropertyValue_InContainer(&Stage, Entry);
		Stage.RerunConstructionScripts();
	}
END_DEFINE_SPEC(FEvoModelStageSpec)

AActor* FEvoModelStageSpec::Open(UObject* Model)
{
	const UEvoBlenderModels* Models = UEvoBlenderModels::OfProject();
	if (!TestNotNull(TEXT("DA_BlenderModels"), Models) || !TestNotNull(TEXT("Le modèle à montrer"), Model)) { return nullptr; }
	Models->Show(*Model);
	UWorld* World = GEditor->GetEditorWorldContext().World();
	TestEqual(TEXT("La carte ouverte"), World->GetPackage()->GetName(), Models->Stage.GetLongPackageName());
	for (AActor* Actor : TActorRange<AActor>(World))
	{
		if (Actor->GetClass()->FindPropertyByName(TEXT("Model")) && (Read<UObject>(*Actor, TEXT("Model")) == Model || Read<UObject>(*Actor, TEXT("Piece")) == Model)) { return Actor; }
	}
	AddError(FString::Printf(TEXT("Rien n'y montre %s"), *Model->GetName()));
	return nullptr;
}

void FEvoModelStageSpec::Define()
{
	AfterEach([]() { GEditor->CreateNewMapForEditing(false); });

	It(TEXT("Une plante ou une pierre y a la taille, la couleur et la matière que lui donne la flore"), [this]()
	{
		const AActor* Stage = Open(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Trees/SM_Oak.SM_Oak")));
		const UEvoFloraSet* Flora = Stage ? Read<UEvoFloraSet>(*Stage, TEXT("Flora")) : nullptr;
		if (!TestNotNull(TEXT("La flore que suit la scène"), Flora)) { return; }
		int32 Trees = 0;
		TSet<const UStaticMesh*> Met;
		for (const FEvoFloraType& Type : Flora->Types)
		{
			UStaticMesh* Tree = Type.Variants.IsEmpty() ? Type.Mesh : Type.Variants.Last();
			// Several types may share a model: the stage shows it as the first of them does.
			bool bMet = !Tree || Met.Contains(Tree);
			Met.Add(Type.Mesh);
			Met.Append(Type.Variants);
			if (bMet) { continue; }
			Stage = Open(Tree);
			const UInstancedStaticMeshComponent* Shown = Stage ? Stage->FindComponentByClass<UInstancedStaticMeshComponent>() : nullptr;
			const AEvoPlanet* Planet = AEvoPlanet::Find(Stage);
			FTransform Place;
			if (!TestTrue(Tree->GetName() + TEXT(" est sur la planète"), Planet && Shown && Shown->GetInstanceTransform(0, Place) && Shown->PerInstanceSMCustomData.Num() == 4)) { return; }
			TestNearlyEqual(Tree->GetName() + TEXT(" : sa taille"), Place.GetScale3D().Z, double(Type.Size * Planet->GetCellSpacing() / Type.MeshHeight), 0.001);
			const FLinearColor Color = Type.Tint == EEvoFloraTint::Leaves ? Flora->LushLeafColor : Type.FixedColor;
			TestTrue(Tree->GetName() + TEXT(" : sa couleur"), Color.Equals(FLinearColor(Shown->PerInstanceSMCustomData[0], Shown->PerInstanceSMCustomData[1], Shown->PerInstanceSMCustomData[2]), 0.001f));
			TestTrue(Tree->GetName() + TEXT(" : sa matière"), Shown->GetMaterial(0) == (Type.Material ? Type.Material.Get() : Tree->GetMaterial(0)));
			++Trees;
		}
		TestTrue(TEXT("Il y a des plantes dans cette flore"), Trees > 20);
	});

	It(TEXT("Une plante que la flore dit immobile au vent l'est aussi dans la scène"), [this]()
	{
		UStaticMesh* Tree = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Trees/SM_Oak.SM_Oak"));
		AActor* Stage = Open(Tree);
		const UEvoFloraSet* Flora = Stage ? Read<UEvoFloraSet>(*Stage, TEXT("Flora")) : nullptr;
		if (!TestNotNull(TEXT("La flore que suit la scène"), Flora)) { return; }
		UEvoFloraSet* Other = DuplicateObject<UEvoFloraSet>(Flora, GetTransientPackage());
		FEvoFloraType* Type = Other->Types.FindByPredicate([Tree](const FEvoFloraType& One) { return One.Mesh == Tree; });
		if (!TestNotNull(TEXT("Le chêne de cette flore"), Type)) { return; }
		Type->WindDistance = 1.f;
		CastFieldChecked<FObjectProperty>(Stage->GetClass()->FindPropertyByName(TEXT("Flora")))->SetObjectPropertyValue_InContainer(Stage, Other);
		Stage->RerunConstructionScripts();
		const UInstancedStaticMeshComponent* Shown = Stage->FindComponentByClass<UInstancedStaticMeshComponent>();
		if (!TestNotNull(TEXT("Le chêne est dans la scène"), Shown)) { return; }
		TestEqual(TEXT("Distance où le vent ne le bouge plus"), Shown->GetWorldPositionOffsetDisableDistance(), 1);
	});

	It(TEXT("Un modèle y a les couleurs de Blender : le vert que la matière tient pour celui d'une terre fertile est celui de la flore"), [this]()
	{
		const AActor* Stage = Open(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Trees/SM_Oak.SM_Oak")));
		const UEvoFloraSet* Flora = Stage ? Read<UEvoFloraSet>(*Stage, TEXT("Flora")) : nullptr;
		FLinearColor Lush;
		if (!TestNotNull(TEXT("La flore que suit la scène"), Flora)) { return; }
		for (const FEvoModelSource& Source : UEvoBlenderModels::OfProject()->Sources)
		{
			if (Source.Kind != EEvoModelKind::Models) { continue; }
			TestTrue(Source.Files + TEXT(" : LushColor est LushLeafColor"), Source.Material.LoadSynchronous()->GetVectorParameterValue(FName(TEXT("LushColor")), Lush) && Lush.Equals(Flora->LushLeafColor, 0.0001f));
		}
	});

	It(TEXT("Un modèle y est cadré à sa vraie taille"), [this]()
	{
		UStaticMesh* Tree = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Trees/SM_Oak.SM_Oak"));
		const AActor* Stage = Open(Tree);
		const UStaticMeshComponent* Shown = Stage ? Stage->FindComponentByClass<UStaticMeshComponent>() : nullptr;
		const double Radius = Shown ? Shown->Bounds.SphereRadius : 0.;
		TestTrue(FString::Printf(TEXT("La vue s'est réglée sur un rayon de %.0f cm"), Radius), Radius > 0.4 * Tree->GetBounds().SphereRadius);
	});

	It(TEXT("Le soleil du jeu y est haut, bas ou couché, et le vent nul, ordinaire ou fort"), [this]()
	{
		AActor* Stage = Open(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Trees/SM_Oak.SM_Oak")));
		const TActorIterator<AEvoSkyEnvironment> Sky(GEditor->GetEditorWorldContext().World());
		if (!Stage || !TestTrue(TEXT("Le ciel du jeu est dans la scène"), static_cast<bool>(Sky))) { return; }
		// The highest and the lowest that the sun may stand above the ground there, in degrees, then the force of the wind: 0.27 on an ordinary day, 1 at most.
		const double Suns[3][2] = { { 50., 90. }, { 3., 20. }, { -90., -20. } }, Winds[3][2] = { { 0., 0.01 }, { 0.2, 0.35 }, { 0.6, 1. } };
		for (uint8 Entry = 0; Entry < 3; ++Entry)
		{
			Choose(*Stage, TEXT("Light"), Entry);
			const double Height = FMath::RadiansToDegrees(FMath::Asin(Sky->GetSunDirection().Z));
			TestTrue(FString::Printf(TEXT("Lumière %d : le soleil est à %.0f degrés"), Entry, Height), Height > Suns[Entry][0] && Height < Suns[Entry][1]);
			Choose(*Stage, TEXT("Wind"), Entry);
			const UInstancedStaticMeshComponent* Shown = Stage->FindComponentByClass<UInstancedStaticMeshComponent>();
			// Below zero: the force of the wind itself, and not the number of a cell (MF_PlantWind).
			const double Force = Shown && Shown->PerInstanceSMCustomData.Num() == 4 ? -Shown->PerInstanceSMCustomData[3] : -1.;
			TestTrue(FString::Printf(TEXT("Vent %d : sa force est %.2f"), Entry, Force), Force > Winds[Entry][0] && Force < Winds[Entry][1]);
		}
	});

	It(TEXT("Une pièce d'animal y est ramenée au milieu, sur le sol"), [this]()
	{
		const AActor* Stage = Open(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Meshes/Animals/SK_Mannequin.SK_Mannequin")));
		const USkeletalMeshComponent* Shown = Stage ? Stage->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
		if (!TestNotNull(TEXT("Le corps de repos"), Shown)) { return; }
		const FVector Foot = Shown->Bounds.Origin - FVector(0., 0., Shown->Bounds.BoxExtent.Z);
		TestTrue(FString::Printf(TEXT("Son pied est à %.1f cm du milieu"), FVector::Dist(Foot, Stage->GetActorLocation())), FVector::Dist(Foot, Stage->GetActorLocation()) < 1.);
		TestNull(TEXT("L'arbre d'avant n'y est plus"), Read<UStaticMesh>(*Stage, TEXT("Model")));
	});
}

BEGIN_DEFINE_SPEC(FEvoModelMenuSpec, "Evolution.Modeles.Menu", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FEvoModelMenuSpec)

void FEvoModelMenuSpec::Define()
{
	It(TEXT("Le menu Tools d'Unreal a la commande"), [this]()
	{
		// As the editor builds it when it is opened: an entry added to a menu that does not exist would be lost without a word.
		const UToolMenu* Tools = UToolMenus::Get()->GenerateMenu("LevelEditor.MainMenu.Tools", FToolMenuContext());
		TestTrue(TEXT("Tools > Update From Blender y est"), Tools && Tools->ContainsEntry("UpdateFromBlender"));
		TestNotNull(TEXT("Les réglages qu'elle suit, DA_BlenderModels"), UEvoBlenderModels::OfProject());
	});
}

#endif
