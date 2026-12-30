// Evolution — a pictogram dropped in the Content Browser as an SVG file becomes the texture of a sign.

#include "EvoPictogramFactory.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/Texture2D.h"
#include "Misc/FeedbackContext.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Reader and rasterizer shipped with the engine (headers only).
THIRD_PARTY_INCLUDES_START
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"
THIRD_PARTY_INCLUDES_END

#define LOCTEXT_NAMESPACE "EvoPictogram"

UEvoPictogramFactory::UEvoPictogramFactory()
{
	SupportedClass = UTexture2D::StaticClass();
	Formats.Add(TEXT("svg;Pictogram of Evolution"));
	bCreateNew = false;
	bEditorImport = true;
	bText = false;
}

bool UEvoPictogramFactory::Draw(const FString& Filename, UTexture2D& Into)
{
	// Drawn four times larger than the texture, then averaged.
	constexpr int32 Size = 128, Finer = 4, Fine = Size * Finer;
	TArray<uint8> Text;
	if (!FFileHelper::LoadFileToArray(Text, *Filename)) { return false; }
	// The parser writes in its text, which must end with a zero.
	Text.Add(0);
	NSVGimage* Image = nsvgParse(reinterpret_cast<char*>(Text.GetData()), "px", 96.f);
	const bool bDrawn = Image && Image->shapes && Image->width > 0.f;
	TArray<FColor> Pixels;
	if (bDrawn)
	{
		TArray<uint8> Large;
		Large.SetNumZeroed(Fine * Fine * 4);
		NSVGrasterizer* Rasterizer = nsvgCreateRasterizer();
		nsvgRasterize(Rasterizer, Image, 0.f, 0.f, Fine / FMath::Max(Image->width, Image->height), Large.GetData(), Fine, Fine, Fine * 4);
		nsvgDeleteRasterizer(Rasterizer);
		Pixels.SetNumUninitialized(Size * Size);
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				int32 Sum = 0;
				for (int32 SY = 0; SY < Finer; ++SY) { for (int32 SX = 0; SX < Finer; ++SX) { Sum += Large[((Y * Finer + SY) * Fine + X * Finer + SX) * 4 + 3]; } }
				Pixels[Y * Size + X] = FColor(255, 255, 255, static_cast<uint8>(FMath::RoundToInt(float(Sum) / (Finer * Finer))));
			}
		}
	}
	if (Image) { nsvgDelete(Image); }
	if (!bDrawn) { return false; }
	Into.PreEditChange(nullptr);
	Into.Source.Init(Size, Size, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
	Into.CompressionSettings = TC_EditorIcon;
	Into.LODGroup = TEXTUREGROUP_UI;
	Into.MipGenSettings = TMGS_SimpleAverage;
	Into.Filter = TF_Trilinear;
	Into.SRGB = true;
	Into.AssetImportData->Update(Filename);
	Into.PostEditChange();
	Into.MarkPackageDirty();
	return true;
}

UObject* UEvoPictogramFactory::FactoryCreateFile(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, const FString& Filename, const TCHAR* Parms, FFeedbackContext* Warn, bool& bOutOperationCanceled)
{
	bOutOperationCanceled = false;
	UTexture2D* Texture = NewObject<UTexture2D>(InParent, InClass, InName, Flags);
	if (Draw(Filename, *Texture)) { return Texture; }
	Warn->Logf(ELogVerbosity::Error, TEXT("%s: nothing to draw"), *Filename);
	return nullptr;
}

bool UEvoPictogramFactory::CanReimport(UObject* Obj, TArray<FString>& OutFilenames)
{
	const UTexture2D* Texture = Cast<UTexture2D>(Obj);
	if (!Texture || !Texture->AssetImportData || FPaths::GetExtension(Texture->AssetImportData->GetFirstFilename()) != TEXT("svg")) { return false; }
	Texture->AssetImportData->ExtractFilenames(OutFilenames);
	return true;
}

void UEvoPictogramFactory::SetReimportPaths(UObject* Obj, const TArray<FString>& NewReimportPaths)
{
	UTexture2D* Texture = Cast<UTexture2D>(Obj);
	if (Texture && NewReimportPaths.Num() == 1) { Texture->AssetImportData->UpdateFilenameOnly(NewReimportPaths[0]); }
}

EReimportResult::Type UEvoPictogramFactory::Reimport(UObject* Obj)
{
	UTexture2D* Texture = Cast<UTexture2D>(Obj);
	return Texture && Draw(Texture->AssetImportData->GetFirstFilename(), *Texture) ? EReimportResult::Succeeded : EReimportResult::Failed;
}

#undef LOCTEXT_NAMESPACE
