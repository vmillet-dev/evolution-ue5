// Evolution — the models made in Blender: checks them, makes them ready and imports those that changed.

#include "EvoBlenderModels.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Editor.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "InterchangeManager.h"
#include "InterchangePipelineBase.h"
#include "InterchangeSourceData.h"
#include "LODUtilities.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/MetaData.h"
#include "UObject/Package.h"
#include "Widgets/Notifications/SNotificationList.h"

DEFINE_LOG_CATEGORY_STATIC(LogEvoModels, Log, All);

#define LOCTEXT_NAMESPACE "EvoBlenderModels"

namespace EvoBlenderModelsPrivate
{
	/** Name of the file all the pieces are made around. Its own model gives Unreal the skeleton they share: it goes first. */
	static const TCHAR* Guide = TEXT("gabarit.blend");
	/** Blenders at work at the same time: each one takes half a gigabyte. */
	static constexpr int32 Together = 4;

	/** A model that Blender made ready. */
	struct FModel
	{
		FString Name, File, Md5;
		TArray<int32> Triangles;
		/** Leaves of a plant, and those of them that hang free (evo_model.py). */
		int32 Leaves = 0, Free = 0;
		/** Names of the materials of Blender that it wears. */
		TArray<FString> Materials;
	};

	/** A picture, plugged into a material or painted by Blender. */
	struct FPicture
	{
		FString Name, File, Md5, Kind;
	};

	/** What Blender says of a material (evo_wear.py, look). */
	struct FLook
	{
		FString Name, Md5;
		TSharedPtr<FJsonObject> Said;
	};

	/** One Blender file. */
	struct FJob
	{
		const FEvoModelSource* Source = nullptr;
		FString File;
		/** Where Blender leaves its models, and what it says of them. */
		FString Folder;
		/** All that they depend on: the file, the guide, the scripts, the settings. */
		FString Stamp;
		FString Request;

		TArray<FModel> Models;
		TArray<FPicture> Pictures;
		TArray<FLook> Looks;
		/** Where its pictures and materials go: two files may give the same name to different ones. */
		FString Wardrobe;
		/** Files it depends on, pictures most of the time, with the MD5 they had. */
		TMap<FString, FString> Others;
		TArray<FEvoModelReport::FRefused> Refused;
		TArray<FString> Remarks;
		/** Blender has just read it. */
		bool bFresh = false;

		FProcHandle Process;
		void* Read = nullptr;
		void* Write = nullptr;
		FString Said;
	};

	static FString Full(const FString& Path) { return FPaths::ConvertRelativePathToFull(FPaths::IsRelative(Path) ? FPaths::ProjectDir() / Path : Path); }
	static FString ScriptFolder() { return Full(TEXT("Tools/Art/Blender/passage")); }

	/** What passage.py reads. */
	static FString MakeRequest(const UEvoBlenderModels& Settings, const FJob& Job)
	{
		const bool bPieces = Job.Source->Kind == EEvoModelKind::Pieces;
		const bool bGuide = bPieces && FPaths::GetCleanFilename(Job.File) == Guide;
		const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
		Root->SetStringField(TEXT("kind"), bGuide ? TEXT("guide") : bPieces ? TEXT("pieces") : TEXT("models"));
		if (bPieces)
		{
			Root->SetStringField(TEXT("guide"), FPaths::GetPath(Job.File) / Guide);
			auto SetPlaces = [&Root](const TCHAR* Field, const TArray<FString>& All)
			{
				TArray<TSharedPtr<FJsonValue>> Values;
				for (const FString& Places : All) { Values.Add(MakeShared<FJsonValueString>(Places)); }
				Root->SetArrayField(Field, Values);
			};
			SetPlaces(TEXT("closed"), Settings.ClosedTrunks);
			SetPlaces(TEXT("opened"), Settings.OpenHeads);
		}
		else
		{
			Root->SetNumberField(TEXT("detail"), Settings.PictureDetail);
			Root->SetNumberField(TEXT("largest"), Settings.LargestPicture);
		}
		Root->SetStringField(TEXT("material"), Job.Source->Material.GetAssetName());
		Root->SetStringField(TEXT("prefix"), bPieces ? TEXT("SK_") : TEXT("SM_"));
		Root->SetStringField(TEXT("out"), Job.Folder);
		// What only Unreal reads is written in the models: other settings make other files, and so they are imported again.
		FString Pipeline;
		FPackageName::DoesPackageExist(Job.Source->Pipeline.GetLongPackageName(), &Pipeline);
		Root->SetStringField(TEXT("settings"), LexToString(FMD5Hash::HashFile(*Pipeline)));
		FString Text;
		FJsonSerializer::Serialize(Root, TJsonWriterFactory<>::Create(&Text));
		return Text;
	}

	static FString MakeStamp(const FJob& Job)
	{
		TArray<FString> Files = { Job.File };
		if (Job.Source->Kind == EEvoModelKind::Pieces) { Files.Add(FPaths::GetPath(Job.File) / Guide); }
		TArray<FString> Scripts;
		IFileManager::Get().FindFiles(Scripts, *(ScriptFolder() / TEXT("*.py")), true, false);
		Scripts.Sort();
		for (const FString& Script : Scripts) { Files.Add(ScriptFolder() / Script); }
		FString All = Job.Request;
		for (const FString& File : Files) { All += LexToString(FMD5Hash::HashFile(*File)); }
		return FMD5::HashAnsiString(*All);
	}

	/** Reads what Blender said. False: nothing readable, or it stopped on an error. */
	static bool ReadReport(FJob& Job, FString& OutError)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *(Job.Folder / TEXT("report.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			return false;
		}
		Job.Models.Reset();
		Job.Pictures.Reset();
		Job.Looks.Reset();
		Job.Others.Reset();
		Job.Refused.Reset();
		Job.Remarks.Reset();
		Job.Wardrobe = Job.Source->Content / Root->GetStringField(TEXT("folder"));
		Root->TryGetStringArrayField(TEXT("remarks"), Job.Remarks);
		for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("pictures")))
		{
			const TSharedPtr<FJsonObject> Entry = Value->AsObject();
			Job.Pictures.Add({ Entry->GetStringField(TEXT("name")), Entry->GetStringField(TEXT("file")), Entry->GetStringField(TEXT("md5")), Entry->GetStringField(TEXT("kind")) });
		}
		for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("materials")))
		{
			const TSharedPtr<FJsonObject> Entry = Value->AsObject();
			Job.Looks.Add({ Entry->GetStringField(TEXT("name")), Entry->GetStringField(TEXT("md5")), Entry });
		}
		for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("files")))
		{
			Job.Others.Add(Value->AsObject()->GetStringField(TEXT("file")), Value->AsObject()->GetStringField(TEXT("md5")));
		}
		for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("models")))
		{
			const TSharedPtr<FJsonObject> Entry = Value->AsObject();
			FModel& Model = Job.Models.AddDefaulted_GetRef();
			Model.Name = Entry->GetStringField(TEXT("name"));
			Model.File = Entry->GetStringField(TEXT("file"));
			Model.Md5 = Entry->GetStringField(TEXT("md5"));
			Entry->TryGetStringArrayField(TEXT("materials"), Model.Materials);
			for (const TSharedPtr<FJsonValue>& L : Entry->GetArrayField(TEXT("levels")))
			{
				Model.Triangles.Add(static_cast<int32>(L->AsObject()->GetNumberField(TEXT("triangles"))));
				const TArray<TSharedPtr<FJsonValue>>* Leaves = nullptr;
				if (L->AsObject()->TryGetArrayField(TEXT("leaves"), Leaves)) { Model.Leaves = static_cast<int32>((*Leaves)[0]->AsNumber()); Model.Free = static_cast<int32>((*Leaves)[1]->AsNumber()); }
			}
		}
		for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("refused")))
		{
			const TSharedPtr<FJsonObject> Entry = Value->AsObject();
			FEvoModelReport::FRefused& Refused = Job.Refused.AddDefaulted_GetRef();
			Refused.Name = Entry->GetStringField(TEXT("name"));
			Refused.File = FPaths::GetCleanFilename(Job.File);
			Entry->TryGetStringArrayField(TEXT("reasons"), Refused.Reasons);
		}
		OutError = Root->GetStringField(TEXT("error"));
		return OutError.IsEmpty();
	}

	static FString PackageOf(const FJob& Job, const FModel& Model) { return Job.Source->Content / Model.Name; }

	/** The asset was made from this very model. */
	static bool IsCurrent(const FString& Package, const FString& Md5)
	{
		const FAssetData Asset = IAssetRegistry::GetChecked().GetAssetByObjectPath(FSoftObjectPath(Package + TEXT(".") + FPackageName::GetShortName(Package)));
		FString Json;
		if (!Asset.IsValid() || !Asset.GetTagValue(UObject::SourceFileTagName(), Json)) { return false; }
		const TOptional<FAssetImportInfo> Info = FAssetImportInfo::FromJson(Json);
		return Info.IsSet() && Info->SourceFiles.Num() == 1 && LexToString(Info->SourceFiles[0].FileHash).Equals(Md5, ESearchCase::IgnoreCase);
	}

	/** Blender has nothing to do: it read these same files last time, and what the project still lacks is there. */
	static bool IsReady(FJob& Job)
	{
		FString Stamp, Error;
		if (!FFileHelper::LoadFileToString(Stamp, *(Job.Folder / TEXT("stamp.txt"))) || Stamp != Job.Stamp || !ReadReport(Job, Error)) { return false; }
		for (const auto& [File, Md5] : Job.Others) { if (LexToString(FMD5Hash::HashFile(*File)) != Md5) { return false; } }
		return !Job.Models.ContainsByPredicate([&Job](const FModel& Model) { return !IsCurrent(PackageOf(Job, Model), Model.Md5) && !FPaths::FileExists(Model.File); })
			&& !Job.Pictures.ContainsByPredicate([&Job](const FPicture& Picture) { return !IsCurrent(Job.Wardrobe / Picture.Name, Picture.Md5) && !FPaths::FileExists(Picture.File); });
	}

	static void Start(const FString& Blender, FJob& Job)
	{
		IFileManager::Get().DeleteDirectory(*Job.Folder, false, true);
		FFileHelper::SaveStringToFile(Job.Request, *(Job.Folder / TEXT("request.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		const FString Arguments = FString::Printf(TEXT("--background --factory-startup \"%s\" --python-exit-code 1 --python \"%s\" -- \"%s\""),
			*Job.File, *(ScriptFolder() / TEXT("passage.py")), *(Job.Folder / TEXT("request.json")));
		FPlatformProcess::CreatePipe(Job.Read, Job.Write);
		// Without a window, and after everything else the computer is asked to do.
		Job.Process = FPlatformProcess::CreateProc(*Blender, *Arguments, false, true, true, nullptr, -1, nullptr, Job.Write);
	}

	static void Finish(FJob& Job, FEvoModelReport& Report)
	{
		int32 Code = -1;
		FPlatformProcess::GetProcReturnCode(Job.Process, &Code);
		Job.Said += FPlatformProcess::ReadPipe(Job.Read);
		FPlatformProcess::ClosePipe(Job.Read, Job.Write);
		FPlatformProcess::CloseProc(Job.Process);
		FString Error;
		Job.bFresh = true;
		if (ReadReport(Job, Error))
		{
			FFileHelper::SaveStringToFile(Job.Stamp, *(Job.Folder / TEXT("stamp.txt")));
			return;
		}
		UE_LOG(LogEvoModels, Display, TEXT("%s"), *Job.Said);
		Report.Errors.Add(FString::Printf(TEXT("%s : %s"), *FPaths::GetCleanFilename(Job.File), Error.IsEmpty() ? *FString::Printf(TEXT("Blender s'est arrêté (code %d)"), Code) : *Error));
		// What was made before it stopped is not to be trusted.
		Job.Models.Reset();
		Job.Pictures.Reset();
		Job.Looks.Reset();
	}

	static void RunAll(const FString& Blender, TArray<FJob*> Waiting, FEvoModelReport& Report, FScopedSlowTask& Task)
	{
		TArray<FJob*> Working;
		while (!Waiting.IsEmpty() || !Working.IsEmpty())
		{
			while (!Waiting.IsEmpty() && Working.Num() < Together)
			{
				FJob* Job = Waiting[0];
				Waiting.RemoveAt(0);
				Start(Blender, *Job);
				if (Job->Process.IsValid()) { Working.Add(Job); }
				else { Report.Errors.Add(FString::Printf(TEXT("%s ne se lance pas"), *Blender)); return; }
			}
			for (int32 Index = Working.Num() - 1; Index >= 0; --Index)
			{
				FJob* Job = Working[Index];
				// Its words are read as they come: a full pipe would stop it.
				Job->Said += FPlatformProcess::ReadPipe(Job->Read);
				if (FPlatformProcess::IsProcRunning(Job->Process)) { continue; }
				Finish(*Job, Report);
				Task.EnterProgressFrame(1.f, FText::FromString(FPaths::GetCleanFilename(Job->File)));
				Working.RemoveAt(Index);
			}
			FPlatformProcess::Sleep(0.02f);
		}
	}

	static int32 CountBones(const UObject* Mesh)
	{
		const USkeletalMesh* Skinned = Cast<USkeletalMesh>(Mesh);
		return Skinned && Skinned->GetSkeleton() ? Skinned->GetSkeleton()->GetReferenceSkeleton().GetNum() : 0;
	}

	static UObject* LoadAsset(const FString& Package)
	{
		return FPackageName::DoesPackageExist(Package) ? LoadObject<UObject>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package))) : nullptr;
	}

	static bool Save(const TArray<UPackage*>& Packages, const FString& Name, FString& OutError)
	{
		for (UPackage* Package : Packages) { Package->MarkPackageDirty(); }
		if (UEditorLoadingAndSavingUtils::SavePackages(Packages, false)) { return true; }
		OutError = FString::Printf(TEXT("%s n'a pas pu être enregistré. Un autre Unreal l'a-t-il ouvert ?"), *Name);
		return false;
	}

	/** Reads a file with the importer of Unreal, over the asset of that name if there is one. Pipeline: its settings; none, those that Unreal has for such a file. */
	template <typename... TKinds>
	static UObject* Bring(const FString& File, const FString& Package, const FSoftObjectPath& Pipeline = FSoftObjectPath())
	{
		FImportAssetParameters Parameters;
		Parameters.bIsAutomated = true;
		Parameters.bReplaceExisting = true;
		if (Pipeline.IsValid()) { Parameters.OverridePipelines.Add(Pipeline); }
		TArray<UObject*> Made;
		UInterchangeManager::GetInterchangeManager().ImportAsset(FPaths::GetPath(Package), UInterchangeManager::CreateSourceData(File), Parameters, Made);
		const FString Name = FPackageName::GetShortName(Package);
		UObject* const* Found = Made.FindByPredicate([&Name](const UObject* Object) { return Object && Object->GetName() == Name && (Object->IsA<TKinds>() || ...); });
		return Found ? *Found : nullptr;
	}

	/** Brings a picture in, with the settings of what it shows. */
	static bool ImportPicture(const FJob& Job, const FPicture& Picture, FString& OutError)
	{
		UTexture2D* Texture = Cast<UTexture2D>(Bring<UTexture2D>(Picture.File, Job.Wardrobe / Picture.Name));
		if (!Texture)
		{
			OutError = FString::Printf(TEXT("%s : Unreal n'a pas importé cette image"), *Picture.Name);
			return false;
		}
		Texture->SRGB = Picture.Kind == TEXT("Color") || Picture.Kind == TEXT("Light");
		Texture->CompressionSettings = Picture.Kind == TEXT("Relief") ? TC_Normalmap : TC_Default;
		Texture->PostEditChange();
		return Save({ Texture->GetPackage() }, Picture.Name, OutError);
	}

	/** Makes or updates a material of Blender: an instance of the one of the settings, with the values and the pictures that it gives. False: it already was so.
	 *  bAnew: somebody deleted one of its pictures, and it lost it. */
	static bool Wear(const FJob& Job, const FLook& Look, UMaterialInterface& Parent, bool bAnew, FString& OutError)
	{
		static const TCHAR* Mark = TEXT("BlenderLook");
		const FString Package = Job.Wardrobe / Look.Name;
		UMaterialInstanceConstant* Instance = Cast<UMaterialInstanceConstant>(LoadAsset(Package));
		if (Instance && !bAnew && Instance->Parent == &Parent && Instance->GetPackage()->GetMetaData().GetValue(Instance, Mark) == Look.Md5) { return false; }
		if (!Instance)
		{
			Instance = NewObject<UMaterialInstanceConstant>(CreatePackage(*Package), *Look.Name, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Instance);
		}
		Instance->ClearParameterValuesEditorOnly();
		Instance->SetParentEditorOnly(&Parent);
		auto Numbers = [&Look](const TCHAR* Field)
		{
			const TArray<TSharedPtr<FJsonValue>>& V = Look.Said->GetArrayField(Field);
			return FLinearColor(V[0]->AsNumber(), V[1]->AsNumber(), V[2]->AsNumber());
		};
		const FLinearColor Light = Numbers(TEXT("light")), Surface = Numbers(TEXT("surface"));
		const bool bSheet = Look.Said->GetBoolField(TEXT("sides"));
		Instance->SetStaticSwitchParameterValueEditorOnly(FName(TEXT("FromBlender")), true);
		Instance->SetVectorParameterValueEditorOnly(FName(TEXT("BaseColor")), Numbers(TEXT("color")));
		Instance->SetScalarParameterValueEditorOnly(FName(TEXT("Specular")), Surface.R);
		Instance->SetScalarParameterValueEditorOnly(FName(TEXT("Roughness")), Surface.G);
		Instance->SetScalarParameterValueEditorOnly(FName(TEXT("Metallic")), Surface.B);
		if (!Light.IsAlmostBlack())
		{
			Instance->SetVectorParameterValueEditorOnly(FName(TEXT("Emissive")), Light);
			Instance->SetStaticSwitchParameterValueEditorOnly(FName(TEXT("Glows")), true);
		}
		for (const auto& [Slot, Picture] : Look.Said->GetObjectField(TEXT("pictures"))->Values)
		{
			Instance->SetTextureParameterValueEditorOnly(FName(*Slot), Cast<UTexture>(LoadAsset(Job.Wardrobe / Picture->AsString())));
			if (Slot == TEXT("SurfaceTexture")) { Instance->SetStaticSwitchParameterValueEditorOnly(FName(TEXT("SurfacePicture")), true); }
		}
		// The sun only comes through what is thin.
		if (!bSheet) { for (const TCHAR* Through : { TEXT("LeafTranslucency"), TEXT("LeafAgainstTheSun") }) { Instance->SetScalarParameterValueEditorOnly(FName(Through), 0.f); } }
		Instance->BasePropertyOverrides.bOverride_TwoSided = true;
		Instance->BasePropertyOverrides.TwoSided = bSheet;
		Instance->BasePropertyOverrides.bOverride_BlendMode = Look.Said->GetBoolField(TEXT("cut"));
		Instance->BasePropertyOverrides.BlendMode = Instance->BasePropertyOverrides.bOverride_BlendMode ? BLEND_Masked : BLEND_Opaque;
		Instance->PostEditChange();
		Instance->GetPackage()->GetMetaData().SetValue(Instance, Mark, *Look.Md5);
		return Save({ Instance->GetPackage() }, Look.Name, OutError);
	}

	/** Nanite thins out a piece of animal: the importer only knows how to ask it for models without bones. */
	static void Settle(USkeletalMesh& Piece)
	{
		// One that was made before still has its old levels of detail.
		TArray<int32> Old;
		for (int32 Level = 1; Level < Piece.GetLODNum(); ++Level) { Old.Add(Level); }
		if (!Old.IsEmpty())
		{
			FSkeletalMeshUpdateContext Context;
			Context.SkeletalMesh = &Piece;
			FLODUtilities::RemoveLODs(Context, Old);
		}
		Piece.NaniteSettings.bEnabled = true;
		// Its locks keep covering as much of the skin when some of them go. Another choice made in the asset stays.
		ENaniteShapePreservation& Kept = Piece.NaniteSettings.ShapePreservation;
		if (Kept == ENaniteShapePreservation::None) { Kept = ENaniteShapePreservation::PreserveArea; }
		Piece.SetPositiveBoundsExtension(FVector::ZeroVector);
		Piece.SetNegativeBoundsExtension(FVector::ZeroVector);
		Piece.PostEditChange();
	}

	/** Brings one model in with the importer of Unreal, over the one that is there, and saves it. */
	static bool Import(const FJob& Job, const FModel& Model, UMaterialInterface& Material, FString& OutError)
	{
		const FString Package = PackageOf(Job, Model);
		const int32 BonesBefore = CountBones(LoadAsset(Package));
		UObject* Mesh = Bring<USkeletalMesh, UStaticMesh>(Model.File, Package, Job.Source->Pipeline.ToSoftObjectPath());
		if (!Mesh)
		{
			OutError = FString::Printf(TEXT("%s : Unreal n'a pas importé ce modèle"), *Model.Name);
			return false;
		}
		TArray<UPackage*> Packages = { Mesh->GetPackage() };
		auto Dress = [&Job, &Material](auto& Slots)
		{
			for (auto& Slot : Slots)
			{
				// One that somebody chose stays. One that came from Blender for this very slot follows its file, even under another name.
				const FString Name = Slot.ImportedMaterialSlotName.ToString();
				const UMaterialInterface* Worn = Slot.MaterialInterface;
				if (Worn && Worn != UMaterial::GetDefaultMaterial(MD_Surface) && !(Worn->GetName() == Name && Worn->GetPathName().StartsWith(Job.Source->Content + TEXT("/")))) { continue; }
				const bool bOwn = Job.Looks.ContainsByPredicate([&Name](const FLook& Look) { return Look.Name == Name; });
				UMaterialInterface* Own = bOwn ? Cast<UMaterialInterface>(LoadAsset(Job.Wardrobe / Name)) : nullptr;
				Slot.MaterialInterface = Own ? Own : &Material;
			}
		};
		if (UStaticMesh* Still = Cast<UStaticMesh>(Mesh))
		{
			Dress(Still->GetStaticMaterials());
			// Leaves and petals keep covering as much when Nanite removes some of them. Another choice made in the asset stays.
			ENaniteShapePreservation& Kept = Still->GetNaniteSettings().ShapePreservation;
			if (Kept == ENaniteShapePreservation::None) { Kept = ENaniteShapePreservation::PreserveArea; }
			Still->PostEditChange();
		}
		if (USkeletalMesh* Skinned = Cast<USkeletalMesh>(Mesh))
		{
			TArray<FSkeletalMaterial> Slots = Skinned->GetMaterials();
			Dress(Slots);
			Skinned->SetMaterials(Slots);
			Settle(*Skinned);
			// The skeleton shared by all the pieces only changes when one of them brings a new bone.
			UPackage* Skeleton = Skinned->GetSkeleton() ? Skinned->GetSkeleton()->GetPackage() : nullptr;
			if (Skeleton && Skeleton->IsDirty() && CountBones(Skinned) != BonesBefore) { Packages.Add(Skeleton); }
		}
		return Save(Packages, Model.Name, OutError);
	}
}

UEvoBlenderModels::UEvoBlenderModels()
{
	auto Add = [this](const TCHAR* Files, const TCHAR* Content, EEvoModelKind Kind = EEvoModelKind::Models, const TCHAR* Pipeline = TEXT("/Game/Art/IP_Tree.IP_Tree"),
		const TCHAR* Material = TEXT("/Game/Foliage/M_Foliage.M_Foliage"))
	{
		FEvoModelSource& Source = Sources.AddDefaulted_GetRef();
		Source.Kind = Kind;
		Source.Files = Files;
		Source.Content = Content;
		Source.Pipeline = TSoftObjectPtr<UInterchangePipelineBase>(FSoftObjectPath(Pipeline));
		Source.Material = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(Material));
	};
	Add(TEXT("Tools/Art/Blender/animaux"), TEXT("/Game/Meshes/Animals"), EEvoModelKind::Pieces, TEXT("/Game/Art/IP_AnimalPiece.IP_AnimalPiece"), TEXT("/Game/Materials/M_CreatureHide.M_CreatureHide"));
	// Two folders only to sort the files: a model is treated in the same way in both.
	Add(TEXT("Tools/Art/Blender/arbres"), TEXT("/Game/Meshes/Trees"));
	Add(TEXT("Tools/Art/Blender/decors"), TEXT("/Game/Meshes/Decor"));
}

FString UEvoBlenderModels::WorkFolder()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectIntermediateDir() / TEXT("Models"));
}

FString UEvoBlenderModels::FindBlender()
{
	const FString Chosen = FPlatformMisc::GetEnvironmentVariable(TEXT("BLENDER"));
	if (!Chosen.IsEmpty()) { return FPaths::FileExists(Chosen) ? Chosen : FString(); }
	const FString Root = FPlatformMisc::GetEnvironmentVariable(TEXT("ProgramFiles")) / TEXT("Blender Foundation");
	TArray<FString> Versions;
	IFileManager::Get().FindFiles(Versions, *(Root / TEXT("Blender *")), false, true);
	Versions.Sort([](const FString& A, const FString& B) { return FCString::Atof(*A.RightChop(8)) > FCString::Atof(*B.RightChop(8)); });
	for (const FString& Version : Versions)
	{
		const FString Program = Root / Version / TEXT("blender.exe");
		if (FPaths::FileExists(Program)) { return Program; }
	}
	return FString();
}

FEvoModelReport UEvoBlenderModels::Update() const
{
	using namespace EvoBlenderModelsPrivate;
	FEvoModelReport Report;
	const FString Blender = FindBlender();
	if (Blender.IsEmpty())
	{
		Report.Errors.Add(TEXT("Blender est introuvable. L'installer, ou donner son chemin dans la variable d'environnement BLENDER."));
		return Report;
	}

	TArray<FJob> Jobs;
	for (const FEvoModelSource& Source : Sources)
	{
		const FString Folder = Full(Source.Files);
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*.blend")), true, false);
		if (Files.IsEmpty()) { Report.Errors.Add(FString::Printf(TEXT("aucun fichier .blend dans %s"), *Source.Files)); }
		Files.Sort([](const FString& A, const FString& B) { return (A == Guide) != (B == Guide) ? A == Guide : A < B; });
		// Assets that this session has not met yet.
		IAssetRegistry::GetChecked().ScanPathsSynchronous({ Source.Content });
		for (const FString& File : Files)
		{
			FJob& Job = Jobs.AddDefaulted_GetRef();
			Job.Source = &Source;
			Job.File = Folder / File;
			Job.Folder = WorkFolder() / Source.Content / FPaths::GetBaseFilename(File);
			Job.Request = MakeRequest(*this, Job);
			Job.Stamp = MakeStamp(Job);
		}
	}

	TArray<FJob*> Waiting;
	for (FJob& Job : Jobs) { if (!IsReady(Job)) { Waiting.Add(&Job); } }
	{
		FScopedSlowTask Task(static_cast<float>(Waiting.Num()), LOCTEXT("Checking", "Blender checks the models and makes them ready"));
		Task.MakeDialogDelayed(0.5f);
		RunAll(Blender, Waiting, Report, Task);
	}

	// Two files that give the same model would overwrite each other's at every run: most often, a copy that was kept in the folder.
	TMap<FString, TArray<FString>> Owners, Twice;
	for (const FJob& Job : Jobs) { for (const FModel& Model : Job.Models) { Owners.FindOrAdd(PackageOf(Job, Model)).Add(FPaths::GetCleanFilename(Job.File)); } }
	for (const auto& [Package, Files] : Owners) { if (Files.Num() > 1) { Twice.FindOrAdd(FString::Join(Files, TEXT(" et "))).Add(FPackageName::GetShortName(Package)); } }
	for (const auto& [Files, Names] : Twice)
	{
		Report.Errors.Add(FString::Printf(TEXT("%s donnent le même modèle : %s. Unreal garde celui qu'il a. Ranger ailleurs l'un des fichiers, ou y renommer l'objet."), *Files, *FString::Join(Names, TEXT(", "))));
	}

	int32 Total = 0;
	for (const FJob& Job : Jobs) { Total += Job.Pictures.Num() + Job.Models.Num(); }
	FScopedSlowTask Task(static_cast<float>(Total), LOCTEXT("Importing", "Importing the models that changed"));
	Task.MakeDialogDelayed(0.5f);
	for (const FJob& Job : Jobs)
	{
		Report.Refused.Append(Job.Refused);
		Report.Remarks.Append(Job.Remarks);
		UMaterialInterface* Material = Job.Source->Material.LoadSynchronous();
		if (!Material || !Job.Source->Pipeline.LoadSynchronous())
		{
			Report.Errors.AddUnique(FString::Printf(TEXT("%s : ses réglages d'import ou sa matière sont introuvables (DA_BlenderModels)"), *Job.Source->Files));
			continue;
		}
		// What the models wear is there before them. What was not (a new object, or somebody deleted it) is given again to all that wear it.
		TSet<FString> Missing;
		for (const FPicture& Picture : Job.Pictures) { if (!FPackageName::DoesPackageExist(Job.Wardrobe / Picture.Name)) { Missing.Add(Picture.Name); } }
		for (const FLook& Look : Job.Looks) { if (!FPackageName::DoesPackageExist(Job.Wardrobe / Look.Name)) { Missing.Add(Look.Name); } }
		// What they wear that is no longer the same.
		TSet<FString> Renewed;
		for (const FPicture& Picture : Job.Pictures)
		{
			Task.EnterProgressFrame(1.f, FText::FromString(Picture.Name));
			FString Error;
			if (IsCurrent(Job.Wardrobe / Picture.Name, Picture.Md5)) { continue; }
			if (ImportPicture(Job, Picture, Error)) { Report.Dressed.Add(Picture.Name + TEXT(" : image")); Renewed.Add(Picture.Name); }
			else { Report.Errors.Add(Error); }
		}
		for (const FLook& Look : Job.Looks)
		{
			bool bAnew = false;
			for (const auto& [Slot, Picture] : Look.Said->GetObjectField(TEXT("pictures"))->Values)
			{
				bAnew |= Missing.Contains(Picture->AsString());
				if (Renewed.Contains(Picture->AsString())) { Renewed.Add(Look.Name); }
			}
			FString Error;
			if (!Job.bFresh && !bAnew && !Missing.Contains(Look.Name)) { continue; }
			if (Wear(Job, Look, *Material, bAnew, Error)) { Report.Dressed.Add(Look.Name + TEXT(" : matière")); Renewed.Add(Look.Name); }
			else if (!Error.IsEmpty()) { Report.Errors.Add(Error); }
		}
		for (const FModel& Model : Job.Models)
		{
			Task.EnterProgressFrame(1.f, FText::FromString(Model.Name));
			if (Owners[PackageOf(Job, Model)].Num() > 1) { continue; }
			auto Wears = [&Model](const TSet<FString>& Names) { return Model.Materials.ContainsByPredicate([&Names](const FString& Name) { return Names.Contains(Name); }); };
			if (Report.Latest.IsEmpty() && Wears(Renewed)) { Report.Latest = PackageOf(Job, Model); }
			if (!Wears(Missing) && IsCurrent(PackageOf(Job, Model), Model.Md5)) { ++Report.Same; continue; }
			FString Error;
			if (Import(Job, Model, *Material, Error))
			{
				if (Report.Latest.IsEmpty()) { Report.Latest = PackageOf(Job, Model); }
				const FString Leaves = Model.Leaves ? FString::Printf(TEXT(", %d feuilles dont %d libres"), Model.Leaves, Model.Free) : FString();
				Report.Changed.Add(FString::Printf(TEXT("%s : %s triangles%s"), *Model.Name, *FString::JoinBy(Model.Triangles, TEXT(", "), [](int32 Count) { return FString::FromInt(Count); }), *Leaves));
			}
			else { Report.Errors.Add(Error); }
		}
	}
	return Report;
}

TArray<FString> FEvoModelReport::Lines() const
{
	TArray<FString> Out;
	for (const FRefused& Model : Refused)
	{
		Out.Add(FString::Printf(TEXT("REFUSÉ   %s (%s)"), *Model.Name, *Model.File));
		for (const FString& Reason : Model.Reasons) { Out.Add(TEXT("         - ") + Reason); }
		Out.Add(TEXT("         Unreal garde l'ancien modèle."));
	}
	for (const FString& Error : Errors) { Out.Add(TEXT("ERREUR   ") + Error); }
	for (const FString& Remark : Remarks) { Out.Add(TEXT("À SAVOIR ") + Remark); }
	for (const FString& Model : Changed) { Out.Add(TEXT("À JOUR   ") + Model); }
	for (const FString& Name : Dressed) { Out.Add(TEXT("À JOUR   ") + Name); }
	auto Count = [](int32 Number, const TCHAR* Word) { return FString::Printf(TEXT("%d %s%s"), Number, Word, Number > 1 ? TEXT("s") : TEXT("")); };
	const FString Worn = Dressed.IsEmpty() ? FString() : FString::Printf(TEXT(" (et %d %s)"), Dressed.Num(), Dressed.Num() > 1 ? TEXT("images ou matières") : TEXT("image ou matière"));
	Out.Add(FString::Printf(TEXT("%s mis à jour%s, %s, %s, %s."), *Count(Changed.Num(), TEXT("modèle")), *Worn, *Count(Same, TEXT("inchangé")), *Count(Refused.Num(), TEXT("refusé")), *Count(Errors.Num(), TEXT("erreur"))));
	return Out;
}

void UEvoBlenderModels::UpdateFromBlender()
{
	const FEvoModelReport Report = Update();
	LastUpdate = Report.Lines();
	for (const FString& Line : LastUpdate) { UE_LOG(LogEvoModels, Display, TEXT("%s"), *Line); }

	// The count, and under it what was refused and why, or what changed: as much as can be read at a glance. This asset keeps the whole list.
	constexpr int32 Shown = 12;
	TArray<FString> Details = LastUpdate;
	FNotificationInfo Info(FText::FromString(Details.Pop()));
	if (Details.Num() > Shown)
	{
		Details.SetNum(Shown);
		Details.Add(TEXT("..."));
	}
	Info.SubText = FText::FromString(FString::Join(Details, TEXT("\n")));
	Info.WidthOverride = 560.f;
	Info.ExpireDuration = Report.Succeeded() ? 8.f : 40.f;
	Info.Hyperlink = FSimpleDelegate::CreateWeakLambda(this, [this]() { GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(this); });
	Info.HyperlinkText = LOCTEXT("WholeList", "Show the whole list");
	if (const TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
	{
		Item->SetCompletionState(Report.Succeeded() ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}
	if (UObject* Model = Report.Latest.IsEmpty() ? nullptr : EvoBlenderModelsPrivate::LoadAsset(Report.Latest)) { Show(*Model); }
}

void UEvoBlenderModels::Show(UObject& Model) const
{
	const FString Map = Stage.GetLongPackageName();
	auto IsOpen = [&Map]() { return GEditor->GetEditorWorldContext().World()->GetPackage()->GetName() == Map; };
	// As a double click on the map: Unreal first asks whether to save the one that is open, and that may be refused.
	if (!Map.IsEmpty() && !IsOpen()) { GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Map); }
	if (!IsOpen()) { return; }
	for (AActor* Actor : TActorRange<AActor>(GEditor->GetEditorWorldContext().World()))
	{
		const FObjectProperty* Still = FindFProperty<FObjectProperty>(Actor->GetClass(), TEXT("Model"));
		const FObjectProperty* Boned = FindFProperty<FObjectProperty>(Actor->GetClass(), TEXT("Piece"));
		if (!Still || !Boned) { continue; }
		const bool bBoned = Model.IsA(Boned->PropertyClass);
		Still->SetObjectPropertyValue_InContainer(Actor, bBoned ? nullptr : &Model);
		Boned->SetObjectPropertyValue_InContainer(Actor, bBoned ? &Model : nullptr);
		Actor->RerunConstructionScripts();
		// Its choices are at hand in the Details panel, and the model fills the view.
		GEditor->SelectNone(false, true);
		GEditor->SelectActor(Actor, true, true);
		UMeshComponent* Shown = bBoned ? static_cast<UMeshComponent*>(Actor->FindComponentByClass<USkeletalMeshComponent>()) : Actor->FindComponentByClass<UStaticMeshComponent>();
		if (!Shown) { continue; }
		// Its size is not known before the end of the frame, unless it is asked for.
		Shown->UpdateBounds();
		GEditor->MoveViewportCamerasToComponent(Shown, false);
	}
}

UEvoBlenderModels* UEvoBlenderModels::OfProject()
{
	return LoadObject<UEvoBlenderModels>(nullptr, TEXT("/Game/Art/DA_BlenderModels.DA_BlenderModels"));
}

bool UEvoBlenderModels::Run()
{
	const FString Path = WorkFolder() / TEXT("report.txt"), Draft = Path + TEXT(".part");
	IFileManager::Get().Delete(*Path);
	FEvoModelReport Report;
	if (const UEvoBlenderModels* Models = OfProject()) { Report = Models->Update(); }
	else { Report.Errors.Add(TEXT("/Game/Art/DA_BlenderModels est introuvable")); }
	// The command waits for this file: it appears whole.
	FFileHelper::SaveStringArrayToFile(Report.Lines(), *Draft, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	IFileManager::Get().Move(*Path, *Draft);
	return Report.Succeeded();
}

bool UEvoBlenderModels::Answer(float Seconds)
{
	const FString Asked = WorkFolder() / TEXT("asked.txt");
	// Not in the middle of a game played in the editor.
	if (FPaths::FileExists(Asked) && GEditor && !GEditor->IsPlaySessionInProgress())
	{
		IFileManager::Get().Delete(*Asked);
		Run();
	}
	return true;
}

int32 UEvoModelsCommandlet::Main(const FString& Params)
{
	return UEvoBlenderModels::Run() ? 0 : 1;
}

#undef LOCTEXT_NAMESPACE
