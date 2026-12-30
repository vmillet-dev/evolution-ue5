// Evolution — the models made in Blender: checks them, makes them ready and imports those that changed.

#include "EvoBlenderModels.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Editor.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/StaticMesh.h"
#include "FileHelpers.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "InterchangeManager.h"
#include "InterchangePipelineBase.h"
#include "InterchangeSourceData.h"
#include "Materials/Material.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Subsystems/AssetEditorSubsystem.h"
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
		/** How far from the skin its locks reach, in centimetres: they are folded in the asset, which does not know. */
		double Reach = 0.;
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
		TArray<FEvoModelReport::FRefused> Refused;

		FProcHandle Process;
		void* Read = nullptr;
		void* Write = nullptr;
		FString Said;
	};

	static FString Full(const FString& Path) { return FPaths::ConvertRelativePathToFull(FPaths::IsRelative(Path) ? FPaths::ProjectDir() / Path : Path); }
	static FString ScriptFolder() { return Full(TEXT("Tools/Art/Blender/passage")); }

	static TSharedRef<FJsonObject> Level(const FEvoPieceLevel& L)
	{
		const TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
		Out->SetNumberField(TEXT("skin"), L.Skin);
		Out->SetNumberField(TEXT("locks"), L.Locks);
		Out->SetNumberField(TEXT("wide"), L.LockWidth);
		Out->SetNumberField(TEXT("long"), L.LockLength);
		Out->SetBoolField(TEXT("outline"), L.bOutlineOnly);
		Out->SetBoolField(TEXT("simple"), L.bSimpleLocks);
		return Out;
	}

	static TSharedRef<FJsonObject> Level(const FEvoTreeLevel& L)
	{
		const TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
		Out->SetNumberField(TEXT("leaves"), L.Leaves);
		Out->SetNumberField(TEXT("size"), L.LeafSize);
		Out->SetBoolField(TEXT("simple"), L.bSimpleLeaves);
		Out->SetNumberField(TEXT("wood"), L.Wood);
		Out->SetNumberField(TEXT("volume"), L.Volume);
		Out->SetBoolField(TEXT("painted"), L.bPainted);
		return Out;
	}

	template <typename FLevel>
	static TArray<TSharedPtr<FJsonValue>> LevelValues(const TArray<FLevel>& Levels)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FLevel& L : Levels) { Out.Add(MakeShared<FJsonValueObject>(Level(L))); }
		return Out;
	}

	/** What passage.py reads. */
	static FString MakeRequest(const UEvoBlenderModels& Settings, const FJob& Job)
	{
		const bool bPieces = Job.Source->Kind == EEvoModelKind::Pieces;
		const bool bGuide = bPieces && FPaths::GetCleanFilename(Job.File) == Guide;
		const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
		Root->SetStringField(TEXT("kind"), bGuide ? TEXT("guide") : bPieces ? TEXT("pieces") : TEXT("trees"));
		Root->SetStringField(TEXT("guide"), bPieces ? FPaths::GetPath(Job.File) / Guide : FString());
		Root->SetArrayField(TEXT("levels"), bPieces ? LevelValues(Settings.PieceLevels) : LevelValues(Settings.TreeLevels));
		Root->SetStringField(TEXT("material"), Job.Source->Material.GetAssetName());
		Root->SetStringField(TEXT("prefix"), bPieces ? TEXT("SK_") : TEXT("SM_"));
		Root->SetStringField(TEXT("out"), Job.Folder);
		// What only Unreal reads is written in the models: other settings make other files, and so they are imported again.
		FString Pipeline;
		FPackageName::DoesPackageExist(Job.Source->Pipeline.GetLongPackageName(), &Pipeline);
		FString Mark = LexToString(FMD5Hash::HashFile(*Pipeline));
		if (!bPieces) { for (const FEvoTreeLevel& L : Settings.TreeLevels) { Mark += FString::Printf(TEXT(" %g"), L.Screen); } }
		Root->SetStringField(TEXT("settings"), Mark);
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
		Job.Refused.Reset();
		for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("models")))
		{
			const TSharedPtr<FJsonObject> Entry = Value->AsObject();
			FModel& Model = Job.Models.AddDefaulted_GetRef();
			Model.Name = Entry->GetStringField(TEXT("name"));
			Model.File = Entry->GetStringField(TEXT("file"));
			Model.Md5 = Entry->GetStringField(TEXT("md5"));
			Model.Reach = Entry->GetNumberField(TEXT("reach"));
			for (const TSharedPtr<FJsonValue>& L : Entry->GetArrayField(TEXT("levels"))) { Model.Triangles.Add(static_cast<int32>(L->AsObject()->GetNumberField(TEXT("triangles")))); }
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
		return !Job.Models.ContainsByPredicate([&Job](const FModel& Model) { return !IsCurrent(PackageOf(Job, Model), Model.Md5) && !FPaths::FileExists(Model.File); });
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
		if (ReadReport(Job, Error))
		{
			FFileHelper::SaveStringToFile(Job.Stamp, *(Job.Folder / TEXT("stamp.txt")));
			return;
		}
		UE_LOG(LogEvoModels, Display, TEXT("%s"), *Job.Said);
		Report.Errors.Add(FString::Printf(TEXT("%s : %s"), *FPaths::GetCleanFilename(Job.File), Error.IsEmpty() ? *FString::Printf(TEXT("Blender s'est arrêté (code %d)"), Code) : *Error));
		// What was made before it stopped is not to be trusted.
		Job.Models.Reset();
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

	/** Brings one model in with the importer of Unreal, over the one that is there, and saves it. */
	static bool Import(const UEvoBlenderModels& Settings, const FJob& Job, const FModel& Model, FString& OutError)
	{
		const UInterchangePipelineBase* Pipeline = Job.Source->Pipeline.LoadSynchronous();
		UMaterialInterface* Material = Job.Source->Material.LoadSynchronous();
		if (!Pipeline || !Material)
		{
			OutError = FString::Printf(TEXT("%s : ses réglages d'import ou sa matière sont introuvables (DA_BlenderModels)"), *Job.Source->Files);
			return false;
		}
		const FString Package = PackageOf(Job, Model);
		const UObject* Before = FPackageName::DoesPackageExist(Package) ? LoadObject<UObject>(nullptr, *(Package + TEXT(".") + Model.Name)) : nullptr;
		const int32 BonesBefore = CountBones(Before);

		FImportAssetParameters Parameters;
		Parameters.bIsAutomated = true;
		Parameters.bReplaceExisting = true;
		Parameters.OverridePipelines.Add(FSoftObjectPath(Pipeline));
		TArray<UObject*> Made;
		UInterchangeManager::GetInterchangeManager().ImportAsset(Job.Source->Content, UInterchangeManager::CreateSourceData(Model.File), Parameters, Made);

		UObject* const* Found = Made.FindByPredicate([&Model](const UObject* Object) { return Object && Object->GetName() == Model.Name && (Object->IsA<USkeletalMesh>() || Object->IsA<UStaticMesh>()); });
		UObject* Mesh = Found ? *Found : nullptr;
		USkeletalMesh* Skinned = Cast<USkeletalMesh>(Mesh);
		const int32 Levels = Skinned ? Skinned->GetLODNum() : Mesh ? CastChecked<UStaticMesh>(Mesh)->GetNumSourceModels() : 0;
		if (Levels != Model.Triangles.Num())
		{
			OutError = FString::Printf(TEXT("%s : Unreal n'a pas importé ses %d niveaux de détail (%d reçus)"), *Model.Name, Model.Triangles.Num(), Levels);
			return false;
		}
		TArray<UPackage*> Packages = { Mesh->GetPackage() };
		auto Dress = [Material](auto& Slots)
		{
			for (auto& Slot : Slots) { if (!Slot.MaterialInterface || Slot.MaterialInterface == UMaterial::GetDefaultMaterial(MD_Surface)) { Slot.MaterialInterface = Material; } }
		};
		if (UStaticMesh* Still = Cast<UStaticMesh>(Mesh))
		{
			Dress(Still->GetStaticMaterials());
			// The importer only gives them to a new model.
			Still->SetAutoComputeLODScreenSize(false);
			for (int32 Index = 0; Index < Levels; ++Index) { Still->GetSourceModel(Index).ScreenSize = Settings.TreeLevels[Index].Screen; }
			Still->PostEditChange();
		}
		if (Skinned)
		{
			TArray<FSkeletalMaterial> Slots = Skinned->GetMaterials();
			Dress(Slots);
			Skinned->SetMaterials(Slots);
			Skinned->SetPositiveBoundsExtension(FVector(Model.Reach));
			Skinned->SetNegativeBoundsExtension(FVector(Model.Reach));
			// The skeleton shared by all the pieces only changes when one of them brings a new bone.
			UPackage* Skeleton = Skinned->GetSkeleton() ? Skinned->GetSkeleton()->GetPackage() : nullptr;
			if (Skeleton && Skeleton->IsDirty() && CountBones(Skinned) != BonesBefore) { Packages.Add(Skeleton); }
		}
		Mesh->MarkPackageDirty();
		if (!UEditorLoadingAndSavingUtils::SavePackages(Packages, false))
		{
			OutError = FString::Printf(TEXT("%s n'a pas pu être enregistré. Un autre Unreal l'a-t-il ouvert ?"), *Model.Name);
			return false;
		}
		return true;
	}
}

UEvoBlenderModels::UEvoBlenderModels()
{
	auto Add = [this](EEvoModelKind Kind, const TCHAR* Files, const TCHAR* Content, const TCHAR* Pipeline, const TCHAR* Material)
	{
		FEvoModelSource& Source = Sources.AddDefaulted_GetRef();
		Source.Kind = Kind;
		Source.Files = Files;
		Source.Content = Content;
		Source.Pipeline = TSoftObjectPtr<UInterchangePipelineBase>(FSoftObjectPath(Pipeline));
		Source.Material = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(Material));
	};
	Add(EEvoModelKind::Pieces, TEXT("Tools/Art/Blender/animaux"), TEXT("/Game/Meshes/Animals"), TEXT("/Game/Art/IP_AnimalPiece.IP_AnimalPiece"), TEXT("/Game/Materials/M_CreatureHide.M_CreatureHide"));
	Add(EEvoModelKind::Trees, TEXT("Tools/Art/Blender/arbres"), TEXT("/Game/Meshes/Trees"), TEXT("/Game/Art/IP_Tree.IP_Tree"), TEXT("/Game/Foliage/M_Foliage.M_Foliage"));

	// The piece itself; fewer locks; those of the outline alone; none.
	PieceLevels.SetNum(4);
	PieceLevels[1] = { .Skin = 0.45f, .Locks = 0.45f, .LockWidth = 1.45f, .LockLength = 1.15f };
	PieceLevels[2] = { .Skin = 0.2f, .Locks = 0.5f, .LockWidth = 1.9f, .LockLength = 1.3f, .bOutlineOnly = true, .bSimpleLocks = true };
	PieceLevels[3] = { .Skin = 0.08f, .Locks = 0.f };
	// The tree itself; fewer leaves, larger; fewer still; the painted volume.
	TreeLevels.SetNum(4);
	TreeLevels[1] = { .Leaves = 0.42f, .LeafSize = 1.45f, .bSimpleLeaves = true, .Wood = 0.4f, .Screen = 0.24f };
	TreeLevels[2] = { .Leaves = 0.17f, .LeafSize = 2.25f, .bSimpleLeaves = true, .Wood = 0.15f, .Screen = 0.095f };
	TreeLevels[3] = { .Leaves = 0.f, .Wood = 0.06f, .Volume = 200, .bPainted = true, .Screen = 0.036f };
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
	for (const FJob& Job : Jobs) { Total += Job.Models.Num(); }
	FScopedSlowTask Task(static_cast<float>(Total), LOCTEXT("Importing", "Importing the models that changed"));
	Task.MakeDialogDelayed(0.5f);
	for (const FJob& Job : Jobs)
	{
		Report.Refused.Append(Job.Refused);
		for (const FModel& Model : Job.Models)
		{
			Task.EnterProgressFrame(1.f, FText::FromString(Model.Name));
			if (Owners[PackageOf(Job, Model)].Num() > 1) { continue; }
			if (IsCurrent(PackageOf(Job, Model), Model.Md5)) { ++Report.Same; continue; }
			FString Error;
			if (Import(*this, Job, Model, Error))
			{
				Report.Changed.Add(FString::Printf(TEXT("%s : %s triangles"), *Model.Name, *FString::JoinBy(Model.Triangles, TEXT(", "), [](int32 Count) { return FString::FromInt(Count); })));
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
	for (const FString& Model : Changed) { Out.Add(TEXT("À JOUR   ") + Model); }
	auto Count = [](int32 Number, const TCHAR* Word) { return FString::Printf(TEXT("%d %s%s"), Number, Word, Number > 1 ? TEXT("s") : TEXT("")); };
	Out.Add(FString::Printf(TEXT("%s mis à jour, %s, %s, %s."), *Count(Changed.Num(), TEXT("modèle")), *Count(Same, TEXT("inchangé")), *Count(Refused.Num(), TEXT("refusé")), *Count(Errors.Num(), TEXT("erreur"))));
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
