// Evolution — content builder core: orchestration, packages, meshes, textures, Blueprints.

#include "EvoContentBuilder.h"
#include "EvoBuildContentCommandlet.h"
#include "EvoCreatureArt.h"
#include "EvoEvolutionValidator.h"
#include "Core/EvoTypes.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "HAL/FileManager.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshCompiler.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "Engine/World.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelSlot.h"
#include "Components/PanelWidget.h"
#include "Misc/FileHelper.h"

DEFINE_LOG_CATEGORY_STATIC(LogEvoBuilder, Log, All);

// ------------------------------------------------------------------------------------------------
// Inspection

/** Every widget of the designer trees with what differs from its class, as text: two dumps compared tell whether a Widget Blueprint was
 *  edited by hand since it was generated, before a "-Force -Only=Widgets" recreates the folder. */
static void DumpWidgetTrees(const FString& File)
{
	FString Out;
	// Unnamed widgets are numbered by the process that made them.
	auto Named = [](const UObject* Object) { const FString Name = Object->GetName(), Class = Object->GetClass()->GetName(); return Name.StartsWith(Class + TEXT("_")) ? FString(TEXT("-")) : Name; };
	auto Differences = [&Out](const UObject* Object, const FString& Indent)
	{
		const UObject* Defaults = Object->GetClass()->GetDefaultObject();
		for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
		{
			// Links between the objects of the tree are its shape, already written.
			if (It->HasAnyPropertyFlags(CPF_Transient | CPF_InstancedReference | CPF_ContainsInstancedReference) || It->Identical_InContainer(Object, Defaults)) { continue; }
			FString Value;
			It->ExportText_InContainer(0, Value, Object, Defaults, const_cast<UObject*>(Object), PPF_None);
			if (!Value.Contains(TEXT(":WidgetTree"))) { Out += FString::Printf(TEXT("%s  %s=%s\n"), *Indent, *It->GetName(), *Value.Left(2000)); }
		}
	};
	TArray<FAssetData> Assets;
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.SearchAllAssets(true);
	Registry.GetAssetsByPath(TEXT("/Game/UI/Widgets"), Assets, true);
	Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
	for (const FAssetData& Asset : Assets)
	{
		const auto* Class = LoadObject<UWidgetBlueprintGeneratedClass>(nullptr, *(Asset.GetObjectPathString() + TEXT("_C")));
		UWidgetTree* Tree = Class ? Class->GetWidgetTreeArchetype() : nullptr;
		Out += FString::Printf(TEXT("== %s (%s)\n"), *Asset.AssetName.ToString(), Class ? *Class->GetSuperClass()->GetName() : TEXT("no class"));
		if (!Tree) { continue; }
		Differences(Class->GetDefaultObject(), TEXT(""));
		TFunction<void(UWidget*, int32)> Walk = [&](UWidget* Widget, int32 Depth)
		{
			const FString Indent = FString::ChrN(Depth * 2, TEXT(' '));
			Out += FString::Printf(TEXT("%s%s %s%s\n"), *Indent, *Widget->GetClass()->GetName(), *Named(Widget), Widget->Slot ? *(TEXT(" in ") + Widget->Slot->GetClass()->GetName()) : TEXT(""));
			Differences(Widget, Indent);
			if (Widget->Slot) { Differences(Widget->Slot, Indent + TEXT("  slot")); }
			if (auto* Panel = Cast<UPanelWidget>(Widget)) { for (int32 I = 0; I < Panel->GetChildrenCount(); ++I) { Walk(Panel->GetChildAt(I), Depth + 1); } }
		};
		if (Tree->RootWidget) { Walk(Tree->RootWidget, 1); }
	}
	const bool bWritten = FFileHelper::SaveStringToFile(Out, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogEvoBuilder, Display, TEXT("Inspect: %d widget blueprints %s %s"), Assets.Num(), bWritten ? TEXT("written to") : TEXT("NOT written to"), *File);
}

// ------------------------------------------------------------------------------------------------
// Commandlet

UEvoBuildContentCommandlet::UEvoBuildContentCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UEvoBuildContentCommandlet::Main(const FString& Params)
{
	TArray<FString> Tokens, Switches;
	TMap<FString, FString> ParamsMap;
	ParseCommandLine(*Params, Tokens, Switches, ParamsMap);

	const bool bForce = Switches.Contains(TEXT("Force")) || Switches.Contains(TEXT("force"));
	TSet<FString> Only;
	if (const FString* OnlyValue = ParamsMap.Find(TEXT("Only")))
	{
		TArray<FString> Parts;
		OnlyValue->ParseIntoArray(Parts, TEXT(","));
		for (const FString& Part : Parts)
		{
			Only.Add(Part.TrimStartAndEnd());
		}
	}

	if (Switches.Contains(TEXT("Inspect")))
	{
		DumpWidgetTrees(FPaths::ProjectSavedDir() / TEXT("Logs/Tools/widgets.txt"));
		for (const TCHAR* Path : { TEXT("/Game/UI/Widgets/WBP_ToolTray.WBP_ToolTray_C"), TEXT("/Game/UI/Widgets/WBP_Journal.WBP_Journal_C"), TEXT("/Game/Blueprints/BP_EvoPlayerController.BP_EvoPlayerController_C") })
		{
			UClass* Class = LoadObject<UClass>(nullptr, Path);
			UObject* Defaults = Class ? Class->GetDefaultObject() : nullptr;
			for (const TCHAR* Property : { TEXT("TileClass"), TEXT("SettingClass"), TEXT("EntryClass"), TEXT("HUDWidgetClass") })
			{
				if (FObjectPropertyBase* Prop = Defaults ? FindFProperty<FObjectPropertyBase>(Class, Property) : nullptr)
				{
					UObject* Value = Prop->GetObjectPropertyValue_InContainer(Defaults);
					UE_LOG(LogEvoBuilder, Display, TEXT("Inspect %s.%s = %s"), Path, Property, Value ? *Value->GetPathName() : TEXT("null"));
				}
			}
		}
		if (UWidgetBlueprintGeneratedClass* HUDClass = LoadObject<UWidgetBlueprintGeneratedClass>(nullptr, TEXT("/Game/UI/Widgets/WBP_HUD.WBP_HUD_C")))
		{
			if (UWidgetTree* Tree = HUDClass->GetWidgetTreeArchetype())
			{
				if (UWidget* Journal = Tree->FindWidget(TEXT("Journal")))
				{
					FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(Journal->GetClass(), TEXT("EntryClass"));
					UObject* Value = Prop ? Prop->GetObjectPropertyValue_InContainer(Journal) : nullptr;
					UE_LOG(LogEvoBuilder, Display, TEXT("Inspect HUD template Journal (%s, archetype %s).EntryClass = %s"), *Journal->GetClass()->GetPathName(), *Journal->GetArchetype()->GetPathName(), Value ? *Value->GetPathName() : TEXT("null"));
				}
			}
		}
		return 0;
	}

	// Charters, capacities, forms and reference paths against the real assets. Writes nothing.
	if (Switches.Contains(TEXT("ValidateEvolution")))
	{
		return FEvoEvolutionValidator::Run();
	}

	FEvoContentBuilder Builder(bForce, Only);
	return Builder.Run();
}

// ------------------------------------------------------------------------------------------------
// Builder core

FEvoContentBuilder::FEvoContentBuilder(bool bInForce, const TSet<FString>& InOnly)
	: bForce(bInForce)
	, Only(InOnly)
{
}

bool FEvoContentBuilder::ShouldBuild(const TCHAR* Category) const
{
	return Only.Num() == 0 || Only.Contains(Category);
}

void FEvoContentBuilder::DeleteGeneratedFolder(const TCHAR* Category, const TCHAR* Folder) const
{
	if (!bForce || !ShouldBuild(Category))
	{
		return;
	}
	const FString Directory = FPaths::ProjectContentDir() / Folder;
	if (IFileManager::Get().DirectoryExists(*Directory))
	{
		UE_LOG(LogEvoBuilder, Display, TEXT("Force: deleting %s"), *Directory);
		IFileManager::Get().DeleteDirectory(*Directory, false, true);
	}
}

int32 FEvoContentBuilder::Run()
{
	UE_LOG(LogEvoBuilder, Display, TEXT("Evolution content builder (force=%d)"), bForce ? 1 : 0);

	// Delete before anything is loaded, so regenerated assets never collide with loaded ones.
	DeleteGeneratedFolder(TEXT("Meshes"), TEXT("Meshes"));
	DeleteGeneratedFolder(TEXT("Textures"), TEXT("UI/Icons"));
	DeleteGeneratedFolder(TEXT("Materials"), TEXT("Materials"));
	DeleteGeneratedFolder(TEXT("Effects"), TEXT("VFX"));
	DeleteGeneratedFolder(TEXT("Data"), TEXT("Data"));
	DeleteGeneratedFolder(TEXT("Widgets"), TEXT("UI/Widgets"));
	DeleteGeneratedFolder(TEXT("Blueprints"), TEXT("Blueprints"));
	DeleteGeneratedFolder(TEXT("Maps"), TEXT("Maps"));

	if (ShouldBuild(TEXT("Meshes")))		{ BuildMeshes(); }
	if (ShouldBuild(TEXT("Textures")))		{ BuildTextures(); }
	if (ShouldBuild(TEXT("Style")))			{ BuildStyle(); }
	if (ShouldBuild(TEXT("Materials")))		{ BuildMaterials(); }
	if (ShouldBuild(TEXT("Effects")))		{ BuildEffects(); }
	if (ShouldBuild(TEXT("Data")))			{ BuildData(); }
	if (ShouldBuild(TEXT("Charters")))		{ BuildCharters(); }
	if (ShouldBuild(TEXT("Creatures")))		{ BuildCreatureArt(bForce); }
	if (ShouldBuild(TEXT("Widgets")))		{ BuildWidgets(); }
	if (ShouldBuild(TEXT("Blueprints")))	{ BuildBlueprints(); }
	if (ShouldBuild(TEXT("Maps")))			{ BuildMaps(); }
	if (ShouldBuild(TEXT("Settings")))		{ BuildSettings(); }

	UE_LOG(LogEvoBuilder, Display, TEXT("Evolution content builder finished with %d error(s)"), Errors);
	return Errors == 0 ? 0 : 1;
}

void FEvoContentBuilder::BuildCreatureArt(bool bRewriteMeshes)
{
	UEvoCreatureArt* Art = UEvoCreatureArt::Get(true);
	if (!Art)
	{
		++Errors;
		return;
	}
	Art->LastImport.Reset();
	if (!UEvoCreatureArt::Import(Art->Folder, bRewriteMeshes, Art->bAssignToVisualSets, Art->LastImport))
	{
		UE_LOG(LogEvoBuilder, Warning, TEXT("Creature art: no manifest in %s (creature pieces stay procedural)"), *Art->Folder);
	}
	SaveAsset(Art);
}

FString FEvoContentBuilder::AssetName(const FString& PackagePath)
{
	return FPackageName::GetShortName(PackagePath);
}

bool FEvoContentBuilder::AssetExists(const FString& PackagePath)
{
	// Check the disk directly: the package cache may still list files deleted by -Force.
	return FPaths::FileExists(FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension()))
		|| FPaths::FileExists(FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetMapPackageExtension()));
}

UClass* FEvoContentBuilder::LoadBlueprintClass(const FString& PackagePath)
{
	const FString ClassPath = PackagePath + TEXT(".") + AssetName(PackagePath) + TEXT("_C");
	UClass* Class = LoadObject<UClass>(nullptr, *ClassPath);
	if (!Class)
	{
		UE_LOG(LogEvoBuilder, Warning, TEXT("Missing Blueprint class %s"), *ClassPath);
	}
	return Class;
}

void FEvoContentBuilder::SaveAsset(UObject* Asset)
{
	if (!Asset)
	{
		return;
	}
	UPackage* Package = Asset->GetPackage();
	Package->MarkPackageDirty();
	FAssetRegistryModule::AssetCreated(Asset);

	const bool bIsMap = Asset->IsA<UWorld>();
	const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), bIsMap ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension());

	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.SaveFlags = SAVE_NoError;
	const bool bSaved = UPackage::SavePackage(Package, Asset, *Filename, SaveArgs);
	UE_LOG(LogEvoBuilder, Display, TEXT("%s %s"), bSaved ? TEXT("Saved") : TEXT("FAILED to save"), *Package->GetName());
}

// ------------------------------------------------------------------------------------------------
// Static meshes

UStaticMesh* FEvoContentBuilder::CreateStaticMesh(const FString& PackagePath, const FEvoMeshData& Data, bool bLODs)
{
	if (AssetExists(PackagePath))
	{
		return LoadAsset<UStaticMesh>(PackagePath);
	}
	return WriteStaticMesh(PackagePath, Data, bLODs);
}

UStaticMesh* FEvoContentBuilder::WriteStaticMesh(const FString& PackagePath, const FEvoMeshData& Data, bool bLODs)
{
	UStaticMesh* Mesh = AssetExists(PackagePath) ? LoadAsset<UStaticMesh>(PackagePath) : nullptr;
	if (Mesh)
	{
		// Rewritten in place: materials and LODs are set again below, references to the asset stay valid. A mesh just loaded
		// may still be compiling in the background: finish first.
		FStaticMeshCompilingManager::Get().FinishCompilation({ Mesh });
		Mesh->Modify();
		Mesh->SetNumSourceModels(0);
		Mesh->GetStaticMaterials().Reset();
	}
	else
	{
		UPackage* Package = CreatePackage(*PackagePath);
		Mesh = NewObject<UStaticMesh>(Package, *AssetName(PackagePath), RF_Public | RF_Standalone);
	}

	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();

	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	TVertexInstanceAttributesRef<FVector4f> Colors = Attributes.GetVertexInstanceColors();
	TPolygonGroupAttributesRef<FName> SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();

	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	SlotNames[Group] = TEXT("Default");

	const int32 VertexCount = Data.Positions.Num();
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
		if (const FVertexID* Found = Welded.Find(Data.Positions[Index]))
		{
			Vertex = *Found;
		}
		else
		{
			Vertex = Description.CreateVertex();
			Positions[Vertex] = Data.Positions[Index];
			Welded.Add(Data.Positions[Index], Vertex);
		}
		const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
		Normals[Instance] = Data.Normals[Index];
		UVs.Set(Instance, 0, Data.UVs.IsValidIndex(Index) ? Data.UVs[Index] : FVector2f::ZeroVector);
		const FLinearColor& Color = Data.Colors.IsValidIndex(Index) ? Data.Colors[Index] : FLinearColor::White;
		Colors[Instance] = FVector4f(Color.R, Color.G, Color.B, Color.A);
		Instances.Add(Instance);
	}
	for (int32 Index = 0; Index + 2 < VertexCount; Index += 3)
	{
		const FVertexInstanceID Triangle[3] = { Instances[Index], Instances[Index + 1], Instances[Index + 2] };
		Description.CreateTriangle(Group, MakeArrayView(Triangle, 3));
	}

	Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr, TEXT("Default"), TEXT("Default")));
	FStaticMeshSourceModel& SourceModel = Mesh->AddSourceModel();
	SourceModel.BuildSettings.bRecomputeNormals = false;
	SourceModel.BuildSettings.bRecomputeTangents = true;
	SourceModel.BuildSettings.bUseMikkTSpace = true;
	SourceModel.BuildSettings.bGenerateLightmapUVs = false;
	SourceModel.BuildSettings.bRemoveDegenerates = false;
	SourceModel.BuildSettings.bUseFullPrecisionUVs = false;

	const FMeshBuildSettings BuildSettings = SourceModel.BuildSettings;
	FMeshDescription* ModelDescription = Mesh->CreateMeshDescription(0);
	*ModelDescription = MoveTemp(Description);
	Mesh->CommitMeshDescription(0);

	// Detailed models (trees, rocks...) get two lighter LODs, reduced automatically, for the many small instances far away.
	if (bLODs && VertexCount / 3 >= 240)
	{
		const float Percent[] = { 0.45f, 0.2f };
		const float Screen[] = { 0.1f, 0.035f };
		for (int32 Lod = 0; Lod < 2; ++Lod)
		{
			FStaticMeshSourceModel& Model = Mesh->AddSourceModel();
			Model.BuildSettings = BuildSettings;
			Model.ReductionSettings.PercentTriangles = Percent[Lod];
			Model.ReductionSettings.PercentVertices = Percent[Lod];
			Model.ScreenSize.Default = Screen[Lod];
		}
		Mesh->SetAutoComputeLODScreenSize(false);
		Mesh->GetSourceModel(0).ScreenSize.Default = 1.f;
	}
	Mesh->SetLightMapCoordinateIndex(0);
	Mesh->Build(false);
	Mesh->PostEditChange();

	SaveAsset(Mesh);
	return Mesh;
}

// ------------------------------------------------------------------------------------------------
// Textures (icons painted from signed distance functions)

UTexture2D* FEvoContentBuilder::CreateTexture(const FString& PackagePath, int32 Size, TFunctionRef<float(float X, float Y)> Coverage, bool bMips)
{
	if (AssetExists(PackagePath))
	{
		return LoadAsset<UTexture2D>(PackagePath);
	}

	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(Size * Size);
	constexpr int32 Samples = 4;
	for (int32 Y = 0; Y < Size; ++Y)
	{
		for (int32 X = 0; X < Size; ++X)
		{
			// Supersampled coverage in a 128-unit design space.
			float Sum = 0.f;
			for (int32 SY = 0; SY < Samples; ++SY)
			{
				for (int32 SX = 0; SX < Samples; ++SX)
				{
					const float U = (X + (SX + 0.5f) / Samples) * 128.f / Size;
					const float V = (Y + (SY + 0.5f) / Samples) * 128.f / Size;
					Sum += FMath::Clamp(Coverage(U, V), 0.f, 1.f);
				}
			}
			const uint8 Alpha = static_cast<uint8>(FMath::RoundToInt(255.f * Sum / (Samples * Samples)));
			Pixels[Y * Size + X] = FColor(255, 255, 255, Alpha);
		}
	}

	UPackage* Package = CreatePackage(*PackagePath);
	UTexture2D* Texture = NewObject<UTexture2D>(Package, *AssetName(PackagePath), RF_Public | RF_Standalone);
	Texture->Source.Init(Size, Size, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
	Texture->CompressionSettings = TC_EditorIcon;
	Texture->LODGroup = TEXTUREGROUP_UI;
	Texture->MipGenSettings = bMips ? TMGS_SimpleAverage : TMGS_NoMipmaps;
	Texture->Filter = bMips ? TF_Trilinear : TF_Default;
	Texture->SRGB = true;
	Texture->PostEditChange();
	SaveAsset(Texture);
	return Texture;
}

// ------------------------------------------------------------------------------------------------
// Blueprints

UBlueprint* FEvoContentBuilder::CreateBlueprint(const FString& PackagePath, UClass* ParentClass, bool& bOutCreated)
{
	bOutCreated = false;
	if (AssetExists(PackagePath))
	{
		return LoadAsset<UBlueprint>(PackagePath);
	}
	if (!ParentClass)
	{
		++Errors;
		UE_LOG(LogEvoBuilder, Error, TEXT("No parent class for %s"), *PackagePath);
		return nullptr;
	}
	UPackage* Package = CreatePackage(*PackagePath);
	UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(ParentClass, Package, *AssetName(PackagePath), BPTYPE_Normal,
		UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass(), NAME_None);
	if (Blueprint)
	{
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		bOutCreated = true;
	}
	return Blueprint;
}
