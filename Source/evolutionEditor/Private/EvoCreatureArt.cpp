// Evolution — import of the creature pieces and gaits made in Blender.

#include "EvoCreatureArt.h"
#include "EvoContentBuilder.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Engine/StaticMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogEvoCreatureArt, Log, All);

namespace EvoCreatureArtPrivate
{
	/**
	 * OBJ written by creature_export.py: "v x y z [r g b]" (Unreal space, linear colour), "vn", "f a//n ..." (polygons are
	 * fanned). Faces are wound from their normals, so the file's winding does not matter.
	 */
	static bool ReadObj(const FString& Path, FEvoMeshData& Out)
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *Path))
		{
			return false;
		}
		TArray<FVector3f> Positions;
		TArray<FLinearColor> Colors;
		TArray<FVector3f> Normals;
		TArray<FString> Tokens;
		struct FCorner { int32 V; int32 N; };
		for (const FString& Line : Lines)
		{
			Tokens.Reset();
			Line.ParseIntoArrayWS(Tokens);
			if (Tokens.Num() < 2) { continue; }
			if (Tokens[0] == TEXT("v") && Tokens.Num() >= 4)
			{
				Positions.Add(FVector3f(FCString::Atof(*Tokens[1]), FCString::Atof(*Tokens[2]), FCString::Atof(*Tokens[3])));
				Colors.Add(Tokens.Num() >= 7 ? FLinearColor(FCString::Atof(*Tokens[4]), FCString::Atof(*Tokens[5]), FCString::Atof(*Tokens[6])) : FLinearColor::White);
			}
			else if (Tokens[0] == TEXT("vn") && Tokens.Num() >= 4)
			{
				Normals.Add(FVector3f(FCString::Atof(*Tokens[1]), FCString::Atof(*Tokens[2]), FCString::Atof(*Tokens[3])));
			}
			else if (Tokens[0] == TEXT("f") && Tokens.Num() >= 4)
			{
				TArray<FCorner, TInlineAllocator<8>> Corners;
				for (int32 I = 1; I < Tokens.Num(); ++I)
				{
					TArray<FString> Parts;
					Tokens[I].ParseIntoArray(Parts, TEXT("/"), false);
					const int32 V = FCString::Atoi(*Parts[0]);
					const int32 N = Parts.Num() >= 3 && !Parts[2].IsEmpty() ? FCString::Atoi(*Parts[2]) : 0;
					Corners.Add({ V < 0 ? Positions.Num() + V : V - 1, N < 0 ? Normals.Num() + N : N - 1 });
				}
				for (int32 I = 1; I + 1 < Corners.Num(); ++I)
				{
					const FCorner Tri[3] = { Corners[0], Corners[I], Corners[I + 1] };
					FVector3f P[3], Nrm[3];
					bool bValid = true;
					for (int32 K = 0; K < 3; ++K)
					{
						bValid &= Positions.IsValidIndex(Tri[K].V);
						if (!bValid) { break; }
						P[K] = Positions[Tri[K].V];
						Nrm[K] = Normals.IsValidIndex(Tri[K].N) ? Normals[Tri[K].N] : FVector3f::ZeroVector;
					}
					if (!bValid) { continue; }
					const FVector3f Face = FVector3f::CrossProduct(P[1] - P[0], P[2] - P[0]);
					FVector3f Outward = Nrm[0] + Nrm[1] + Nrm[2];
					if (Outward.IsNearlyZero()) { Outward = Face; }
					for (int32 K = 0; K < 3; ++K)
					{
						if (Nrm[K].IsNearlyZero()) { Nrm[K] = Outward; }
					}
					const int32 First = Out.Positions.Num();
					Out.AddTriangle(P[0], P[1], P[2], Outward, FLinearColor::White, true, Nrm[0], Nrm[1], Nrm[2]);
					// AddTriangle may swap corners 1 and 2 to face outward: match the colours to the stored positions.
					for (int32 K = 0; K < 3; ++K)
					{
						for (int32 J = 0; J < 3; ++J)
						{
							if (Out.Positions[First + K] == P[J]) { Out.Colors[First + K] = Colors[Tri[J].V]; break; }
						}
					}
				}
			}
		}
		return Out.Positions.Num() > 0;
	}

	static FString VisualSetPath(const FString& Name)
	{
		return FString::Printf(TEXT("/Game/Data/Creatures/DA_Visuals_%s"), *Name);
	}

	static void SetCurve(FRuntimeFloatCurve& Curve, const TArray<TSharedPtr<FJsonValue>>* Keys)
	{
		FRichCurve* Rich = Curve.GetRichCurve();
		Rich->Reset();
		if (!Keys) { return; }
		for (const TSharedPtr<FJsonValue>& Key : *Keys)
		{
			const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
			if (Key.IsValid() && Key->TryGetArray(Pair) && Pair->Num() >= 2)
			{
				const FKeyHandle Handle = Rich->AddKey(static_cast<float>((*Pair)[0]->AsNumber()), static_cast<float>((*Pair)[1]->AsNumber()));
				Rich->SetKeyInterpMode(Handle, RCIM_Linear);
			}
		}
	}

	static TSharedPtr<FJsonObject> ReadJson(const FString& Path)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			return nullptr;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, Root) ? Root : nullptr;
	}

	static TArray<FString> Strings(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		TArray<FString> Out;
		Object->TryGetStringArrayField(Field, Out);
		return Out;
	}
}

UEvoCreatureArt* UEvoCreatureArt::Get(bool bCreate)
{
	if (FEvoContentBuilder::AssetExists(AssetPath))
	{
		return FEvoContentBuilder::LoadAsset<UEvoCreatureArt>(AssetPath);
	}
	if (!bCreate)
	{
		return nullptr;
	}
	UPackage* Package = CreatePackage(AssetPath);
	UEvoCreatureArt* Art = NewObject<UEvoCreatureArt>(Package, TEXT("DA_CreatureArt"), RF_Public | RF_Standalone);
	FEvoContentBuilder::SaveAsset(Art);
	return Art;
}

void UEvoCreatureArt::ImportFromBlender()
{
	LastImport.Reset();
	if (!Import(Folder, true, bAssignToVisualSets, LastImport))
	{
		LastImport.Add(FString::Printf(TEXT("No manifest.json in %s: run Tools/Art/Blender/creature_export.py first."), *Folder));
	}
	Modify();
	FEvoContentBuilder::SaveAsset(this);
}

bool UEvoCreatureArt::Import(const FString& Folder, bool bRewriteMeshes, bool bAssign, TArray<FString>& OutLog)
{
	using namespace EvoCreatureArtPrivate;
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / Folder);
	const TSharedPtr<FJsonObject> Manifest = ReadJson(Root / TEXT("manifest.json"));
	if (!Manifest.IsValid())
	{
		return false;
	}
	auto Log = [&OutLog](const FString& Line)
	{
		UE_LOG(LogEvoCreatureArt, Display, TEXT("%s"), *Line);
		OutLog.Add(Line);
	};

	TMap<FString, UEvoCreatureVisualSet*> Sets;
	auto FindSet = [&](const FString& Name) -> UEvoCreatureVisualSet*
	{
		if (UEvoCreatureVisualSet** Found = Sets.Find(Name)) { return *Found; }
		const FString Path = VisualSetPath(Name);
		UEvoCreatureVisualSet* Set = FEvoContentBuilder::AssetExists(Path) ? FEvoContentBuilder::LoadAsset<UEvoCreatureVisualSet>(Path) : nullptr;
		if (!Set) { Log(FString::Printf(TEXT("  no visual set %s"), *Path)); }
		Sets.Add(Name, Set);
		return Set;
	};
	TSet<UEvoCreatureVisualSet*> Changed;

	const TArray<TSharedPtr<FJsonValue>>* Meshes = nullptr;
	if (Manifest->TryGetArrayField(TEXT("meshes"), Meshes))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Meshes)
		{
			const TSharedPtr<FJsonObject> Entry = Value->AsObject();
			if (!Entry.IsValid()) { continue; }
			const FString Name = Entry->GetStringField(TEXT("name"));
			const FString MeshPath = TEXT("/Game/Meshes/Creatures/SM_") + Name;
			UStaticMesh* Mesh = nullptr;
			if (!bRewriteMeshes && FEvoContentBuilder::AssetExists(MeshPath))
			{
				Mesh = FEvoContentBuilder::LoadAsset<UStaticMesh>(MeshPath);
			}
			else
			{
				FEvoMeshData Data;
				const FString File = Root / Entry->GetStringField(TEXT("file"));
				if (!ReadObj(File, Data))
				{
					Log(FString::Printf(TEXT("%s: cannot read %s"), *Name, *File));
					continue;
				}
				// Small pieces drawn by the thousand stay whole: automatic LODs facet them while the animal is still large on screen.
				bool bLODs = true;
				Entry->TryGetBoolField(TEXT("lods"), bLODs);
				Mesh = FEvoContentBuilder::WriteStaticMesh(MeshPath, Data, bLODs);
				Log(FString::Printf(TEXT("%s: %d triangles -> %s"), *Name, Data.Positions.Num() / 3, *MeshPath));
			}
			if (!Mesh || !bAssign) { continue; }

			const FString Slot = Entry->GetStringField(TEXT("slot"));
			FVector Extent(50.f);
			const TArray<TSharedPtr<FJsonValue>>* ExtentValues = nullptr;
			if (Entry->TryGetArrayField(TEXT("extent"), ExtentValues) && ExtentValues->Num() == 3)
			{
				Extent = FVector((*ExtentValues)[0]->AsNumber(), (*ExtentValues)[1]->AsNumber(), (*ExtentValues)[2]->AsNumber());
			}
			for (const FString& SetName : Strings(Entry, TEXT("visuals")))
			{
				UEvoCreatureVisualSet* Set = FindSet(SetName);
				if (!Set) { continue; }
				FEvoSkeletonLook& Look = Set->Skeleton;
				TObjectPtr<UStaticMesh>* Target = Slot == TEXT("Segment") ? &Look.BeadMesh : Slot == TEXT("Limb") ? &Look.LimbMesh
					: Slot == TEXT("Head") ? &Look.HeadMesh : Slot == TEXT("Foot") ? &Look.FootMesh : nullptr;
				if (Target)
				{
					*Target = Mesh;
				}
				else if (Slot.StartsWith(TEXT("Part:")))
				{
					const int32 PartIndex = Set->FindPart(FName(*Slot.RightChop(5)));
					if (PartIndex == INDEX_NONE)
					{
						Log(FString::Printf(TEXT("  %s has no part %s"), *Set->GetName(), *Slot.RightChop(5)));
						continue;
					}
					Set->Parts[PartIndex].Mesh = Mesh;
					Set->Parts[PartIndex].MeshExtent = Extent;
				}
				else
				{
					Log(FString::Printf(TEXT("  %s: unknown slot %s"), *Name, *Slot));
					continue;
				}
				Changed.Add(Set);
				Log(FString::Printf(TEXT("  %s.%s = %s"), *Set->GetName(), *Slot, *Name));
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* Gaits = nullptr;
	if (bAssign && Manifest->TryGetArrayField(TEXT("gaits"), Gaits))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Gaits)
		{
			const TSharedPtr<FJsonObject> Entry = Value->AsObject();
			if (!Entry.IsValid()) { continue; }
			const FString File = Entry->GetStringField(TEXT("file"));
			const TSharedPtr<FJsonObject> Gait = ReadJson(Root / File);
			const TSharedPtr<FJsonObject>* Curves = nullptr;
			if (!Gait.IsValid() || !Gait->TryGetObjectField(TEXT("curves"), Curves))
			{
				Log(FString::Printf(TEXT("gait %s: cannot read"), *File));
				continue;
			}
			auto Keys = [&](const TCHAR* Name) -> const TArray<TSharedPtr<FJsonValue>>*
			{
				const TArray<TSharedPtr<FJsonValue>>* Out = nullptr;
				return (*Curves)->TryGetArrayField(Name, Out) ? Out : nullptr;
			};
			double Stance = 0.;
			const bool bStance = Gait->TryGetNumberField(TEXT("stance"), Stance);
			for (const FString& SetName : Strings(Entry, TEXT("visuals")))
			{
				UEvoCreatureVisualSet* Set = FindSet(SetName);
				if (!Set) { continue; }
				FEvoGaitCurves& Target = Set->Skeleton.Gait;
				Target.Source = File;
				SetCurve(Target.FootForward, Keys(TEXT("FootForward")));
				SetCurve(Target.FootLift, Keys(TEXT("FootLift")));
				SetCurve(Target.BodyBob, Keys(TEXT("BodyBob")));
				SetCurve(Target.BodyRoll, Keys(TEXT("BodyRoll")));
				SetCurve(Target.HeadPitch, Keys(TEXT("HeadPitch")));
				SetCurve(Target.TailYaw, Keys(TEXT("TailYaw")));
				if (bStance && Stance > 0.1)
				{
					// The feet stay planted only if the body moves one stride while a foot is down.
					Set->Skeleton.StanceRatio = FMath::Clamp(static_cast<float>(Stance), 0.2f, 0.9f);
				}
				Changed.Add(Set);
				Log(FString::Printf(TEXT("gait %s -> %s (stance %.3f)"), *File, *Set->GetName(), Set->Skeleton.StanceRatio));
			}
		}
	}

	for (UEvoCreatureVisualSet* Set : Changed)
	{
		Set->Modify();
		Set->PostEditChange();
		FEvoContentBuilder::SaveAsset(Set);
	}
	return true;
}
