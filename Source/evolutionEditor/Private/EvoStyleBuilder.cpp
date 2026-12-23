// Evolution — pictograms (one SVG file per sign, Tools/Art/Icons), font (Tools/Art/Fonts) and style asset of the interface.

#include "EvoContentBuilder.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/PackageName.h"
#include "Planet/EvoLensSet.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoEndTell.h"
#include "UI/EvoObserveWidget.h"
#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoPlanetsPageWidget.h"
#include "UI/EvoUIStyle.h"

#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"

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

DEFINE_LOG_CATEGORY_STATIC(LogEvoStyle, Log, All);

void FEvoContentBuilder::BuildTextures()
{
	// Texture of a sign, and the finer drawing it is averaged from (CreateTexture reads 4 x 4 samples per texel).
	constexpr int32 Size = 128, Fine = Size * 4;
	const FString Folder = FPaths::ProjectDir() / TEXT("Tools/Art/Icons");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*.svg")), true, false);
	Files.Sort();
	NSVGrasterizer* Rasterizer = nsvgCreateRasterizer();
	for (const FString& File : Files)
	{
		const FString Path = TEXT("/Game/UI/Icons/T_Icon_") + FPaths::GetBaseFilename(File);
		if (AssetExists(Path)) { continue; }
		// The parser writes in its text, which must end with a zero.
		TArray<uint8> Text;
		FFileHelper::LoadFileToArray(Text, *(Folder / File));
		Text.Add(0);
		NSVGimage* Image = nsvgParse(reinterpret_cast<char*>(Text.GetData()), "px", 96.f);
		if (!Image || !Image->shapes || Image->width <= 0.f)
		{
			UE_LOG(LogEvoStyle, Error, TEXT("%s: nothing to draw"), *File);
			++Errors;
			if (Image) { nsvgDelete(Image); }
			continue;
		}
		TArray<uint8> Pixels;
		Pixels.SetNumZeroed(Fine * Fine * 4);
		nsvgRasterize(Rasterizer, Image, 0.f, 0.f, Fine / FMath::Max(Image->width, Image->height), Pixels.GetData(), Fine, Fine, Fine * 4);
		nsvgDelete(Image);
		CreateTexture(Path, Size, [&Pixels](float X, float Y)
		{
			const int32 PX = FMath::Clamp(FMath::FloorToInt(X * Fine / 128.f), 0, Fine - 1), PY = FMath::Clamp(FMath::FloorToInt(Y * Fine / 128.f), 0, Fine - 1);
			return Pixels[(PY * Fine + PX) * 4 + 3] / 255.f;
		}, true);
	}
	nsvgDeleteRasterizer(Rasterizer);

	// Posters of the challenges: pictures of the game itself, one per level (Tools/Art/Posters/<Name>.jpg for DA_Challenge_<Name>). Replace the texture, or the picture the
	// level points to, to change one.
	const FString Pictures = FPaths::ProjectDir() / TEXT("Tools/Art/Posters");
	TArray<FString> Posters;
	IFileManager::Get().FindFiles(Posters, *(Pictures / TEXT("*.jpg")), true, false);
	for (const FString& File : Posters)
	{
		const FString Path = TEXT("/Game/UI/Posters/T_Poster_") + FPaths::GetBaseFilename(File);
		if (AssetExists(Path)) { continue; }
		FImage Picture;
		if (!FImageUtils::LoadImage(*(Pictures / File), Picture)) { UE_LOG(LogEvoStyle, Error, TEXT("%s: cannot be read"), *File); ++Errors; continue; }
		Picture.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		UTexture2D* Texture = NewObject<UTexture2D>(CreatePackage(*Path), *FPackageName::GetLongPackageAssetName(Path), RF_Public | RF_Standalone);
		Texture->Source.Init(Picture.SizeX, Picture.SizeY, 1, 1, TSF_BGRA8, Picture.RawData.GetData());
		Texture->CompressionSettings = TC_BC7;
		Texture->LODGroup = TEXTUREGROUP_UI;
		Texture->MipGenSettings = TMGS_NoMipmaps;
		Texture->NeverStream = true;
		Texture->SRGB = true;
		Texture->PostEditChange();
		SaveAsset(Texture);
	}
	UE_LOG(LogEvoStyle, Display, TEXT("Pictograms: %d files in %s"), Files.Num(), *Folder);

	// Soft shadow around a panel, stretched as nine pieces (one texel per pixel at 1080p). The panel itself is left out (50 pixels from the
	// left and right, 32 from the top, 68 from the bottom), so that the glass is not darkened from behind.
	CreateTexture(TEXT("/Game/UI/Icons/T_Shadow"), 192, [](float X, float Y)
	{
		const FVector2f P(X * 1.5f, Y * 1.5f);
		if (P.X > 51.f && P.X < 141.f && P.Y > 33.f && P.Y < 123.f) { return 0.f; }
		// Gaussian blur of a box: a product of two error functions, here a close smooth curve (deviation 25, box from 50 to 142).
		auto Edge = [](float D) { const float T = 1.f / (1.f + 0.3275911f * FMath::Abs(D)); const float E = 1.f - (((((1.061405429f * T - 1.453152027f) * T) + 1.421413741f) * T - 0.284496736f) * T + 0.254829592f) * T * FMath::Exp(-D * D); return D < 0.f ? -E : E; };
		auto Side = [&Edge](float V) { return 0.5f * (Edge((V - 50.f) / 35.36f) - Edge((V - 142.f) / 35.36f)); };
		return Side(P.X) * Side(P.Y);
	});

	// Veil under the words at the top of the screen: from 0.78 at the edge to 0.5 a little before the middle, then nothing.
	CreateTexture(TEXT("/Game/UI/Icons/T_TopVeil"), 64, [](float, float Y)
	{
		const float Down = Y / 128.f;
		return Down < 0.45f ? FMath::Lerp(0.78f, 0.5f, Down / 0.45f) : FMath::Lerp(0.5f, 0.f, (Down - 0.45f) / 0.55f);
	});
}

void FEvoContentBuilder::BuildStyle()
{
	const FString FontPath = TEXT("/Game/UI/Fonts/F_Jost");
	if (!AssetExists(FontPath))
	{
		struct FFace { const TCHAR* Name; const TCHAR* File; };
		const FFace Faces[] = { { TEXT("Regular"), TEXT("Jost-400-Book") }, { TEXT("Medium"), TEXT("Jost-500-Medium") }, { TEXT("SemiBold"), TEXT("Jost-600-Semi") } };
		UFont* Font = NewObject<UFont>(CreatePackage(*FontPath), *AssetName(FontPath), RF_Public | RF_Standalone);
		Font->FontCacheType = EFontCacheType::Runtime;
		FCompositeFont& Composite = Font->GetMutableInternalCompositeFont();
		for (const FFace& Face : Faces)
		{
			const FString Source = FPaths::ProjectDir() / TEXT("Tools/Art/Fonts/Jost") / Face.File + TEXT(".ttf");
			const FString FacePath = FString(TEXT("/Game/UI/Fonts/")) + FString(Face.File).Replace(TEXT("-"), TEXT("_"));
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *Source))
			{
				UE_LOG(LogEvoStyle, Error, TEXT("Missing font file %s"), *Source);
				++Errors;
				return;
			}
			UFontFace* Asset = NewObject<UFontFace>(CreatePackage(*FacePath), *AssetName(FacePath), RF_Public | RF_Standalone);
			Asset->SourceFilename = TEXT("Tools/Art/Fonts/Jost/") + FString(Face.File) + TEXT(".ttf");
			Asset->FontFaceData->SetData(MoveTemp(Bytes));
			Asset->CacheSubFaces();
			SaveAsset(Asset);
			FTypefaceEntry& Entry = Composite.DefaultTypeface.Fonts.Emplace_GetRef(Face.Name);
			Entry.Font = FFontData(Asset);
			// Jost has no arrows, Roboto neither: the fallback font of the engine has them.
			FTypefaceEntry& Other = Composite.FallbackTypeface.Typeface.Fonts.Emplace_GetRef(Face.Name);
			Other.Font = FFontData(LoadObject<UFontFace>(nullptr, TEXT("/Engine/EngineFonts/Faces/DroidSansFallback.DroidSansFallback")));
		}
		SaveAsset(Font);
	}

	// The owner's asset: created once, never rewritten.
	const FString StylePath = TEXT("/Game/UI/DA_UIStyle");
	UEvoUIStyle* Style = AssetExists(StylePath) ? LoadAsset<UEvoUIStyle>(StylePath) : NewObject<UEvoUIStyle>(CreatePackage(*StylePath), *AssetName(StylePath), RF_Public | RF_Standalone);
	if (Style && !Style->Font)
	{
		Style->Font = LoadAsset<UFont>(FontPath);
		SaveAsset(Style);
	}

	// The lenses: same rule. Words, sentences and colours come from the code until the owner changes them; pictograms are added when they are missing.
	auto Sign = [](const FString& Name) { return LoadAsset<UTexture2D>(TEXT("/Game/UI/Icons/T_Icon_") + Name); };
	if (Style)
	{
		bool bSigned = false;
		TArray<FName> Named = UEvoNewsSubsystem::GetSigns();
		for (const FName Name : UEvoPlanetsPageWidget::GetSigns()) { Named.AddUnique(Name); }
		for (const FName Name : UEvoOptionsPageWidget::GetSigns()) { Named.AddUnique(Name); }
		for (const FName Name : EvoEndTell::GetSigns()) { Named.AddUnique(Name); }
		for (const FName Name : UEvoObserveWidget::GetSigns()) { Named.AddUnique(Name); }
		for (const TCHAR* Name : { TEXT("Leaves"), TEXT("Mushroom"), TEXT("Grains"), TEXT("Cactus"), TEXT("Lichen"), TEXT("Insect"), TEXT("Thicket"), TEXT("Horns"), TEXT("Shell"), TEXT("Herbs"), TEXT("Willow"), TEXT("Antennae"),
			TEXT("Forest"), TEXT("Wings"), TEXT("Hand"), TEXT("Fish"), TEXT("Burrow"), TEXT("LongBody"), TEXT("LongNeck"), TEXT("Legs"), TEXT("LimbBud"), TEXT("Oasis"), TEXT("Spring"), TEXT("Reef"), TEXT("Wind"), TEXT("Weather"),
			TEXT("Ground"), TEXT("Sky"), TEXT("Noise"), TEXT("HeatSource"), TEXT("Plenty"), TEXT("Manna"), TEXT("Fruit"), TEXT("Kelp"), TEXT("Tuber"), TEXT("Dunes"), TEXT("Snow"), TEXT("Relief"), TEXT("Predator"), TEXT("Epidemic"),
			TEXT("Night"), TEXT("Sea"), TEXT("Crawl"), TEXT("Flight"), TEXT("Steps"), TEXT("Upright"), TEXT("Trio"), TEXT("Route"), TEXT("Dark"), TEXT("Meteor"),
			TEXT("Grass"), TEXT("Drop"), TEXT("Soil"), TEXT("FamilyLand"), TEXT("FamilyAnimals"), TEXT("Lock"), TEXT("Hungry"), TEXT("Crowd"), TEXT("Heart"), TEXT("Down"), TEXT("Up") }) { Named.AddUnique(Name); }
		for (const FName Name : Named)
		{
			TObjectPtr<UTexture2D>& Picture = Style->Signs.FindOrAdd(Name);
			if (!Picture) { Picture = Sign(Name.ToString()); bSigned = true; }
		}
		// Shapes with facets in the world, smooth in a picture.
		for (const TPair<const TCHAR*, const TCHAR*>& Fine : { TPair<const TCHAR*, const TCHAR*>(TEXT("SM_LowPolySphere"), TEXT("SM_FineSphere")), TPair<const TCHAR*, const TCHAR*>(TEXT("SM_Cone"), TEXT("SM_FineCone")) })
		{
			UStaticMesh* From = LoadAsset<UStaticMesh>(FString(TEXT("/Game/Meshes/")) + Fine.Key);
			UStaticMesh* To = LoadAsset<UStaticMesh>(FString(TEXT("/Game/Meshes/")) + Fine.Value);
			if (From && To && !Style->Portrait.FineMeshes.Contains(From)) { Style->Portrait.FineMeshes.Add(From, To); bSigned = true; }
		}
		if (bSigned) { SaveAsset(Style); }
	}

	const FString LensPath = TEXT("/Game/UI/DA_Lenses");
	UEvoLensSet* Lenses = AssetExists(LensPath) ? LoadAsset<UEvoLensSet>(LensPath) : NewObject<UEvoLensSet>(CreatePackage(*LensPath), *AssetName(LensPath), RF_Public | RF_Standalone);
	const TPair<const TCHAR*, const TCHAR*> Signs[] = {
		{ TEXT("Biomes"), TEXT("FamilyLand") }, { TEXT("Temperature"), TEXT("Thermometer") }, { TEXT("FeltTemperature"), TEXT("Felt") }, { TEXT("Humidity"), TEXT("Drop") }, { TEXT("Altitude"), TEXT("Altitude") },
		{ TEXT("Substrate"), TEXT("Ground") }, { TEXT("Trees"), TEXT("Forest") },
		{ TEXT("Food"), TEXT("Grass") }, { TEXT("Grass"), TEXT("Grass") }, { TEXT("Leaves"), TEXT("Leaves") }, { TEXT("Seeds"), TEXT("Grains") }, { TEXT("Insects"), TEXT("Insect") }, { TEXT("Swarm"), TEXT("Insect") }, { TEXT("Fruit"), TEXT("Fruit") },
		{ TEXT("Tubers"), TEXT("Tuber") }, { TEXT("Mushrooms"), TEXT("Mushroom") }, { TEXT("Lichen"), TEXT("Lichen") }, { TEXT("Cacti"), TEXT("Cactus") }, { TEXT("Algae"), TEXT("Algae") }, { TEXT("Kelp"), TEXT("Kelp") },
		{ TEXT("Density"), TEXT("Crowd") }, { TEXT("Predators"), TEXT("Predator") }, { TEXT("Famine"), TEXT("Hungry") }, { TEXT("Refuges"), TEXT("Sanctuary") }, { TEXT("Potential"), TEXT("Room") }, { TEXT("Carcass"), TEXT("Carcass") },
		{ TEXT("Health"), TEXT("Epidemic") }, { TEXT("Migration"), TEXT("Route") }, { TEXT("Mutation"), TEXT("Genes") }, { TEXT("BodyHeat"), TEXT("Heat") },
		{ TEXT("Wind"), TEXT("Wind") }, { TEXT("Weather"), TEXT("Weather") }, { TEXT("Daylight"), TEXT("Sun") }, { TEXT("Photoperiod"), TEXT("DayLength") }, { TEXT("NoiseEmitted"), TEXT("Noise") }, { TEXT("NoiseAmbient"), TEXT("Loud") },
		{ TEXT("Scent.Prey"), TEXT("Prey") }, { TEXT("Scent.Carcass"), TEXT("Scent") }, { TEXT("Scent.Mate"), TEXT("Heart") }, { TEXT("Scent.Territory"), TEXT("Territory") } };
	bool bAdded = !Lenses->OtherPicture;
	if (bAdded) { Lenses->OtherPicture = Sign(TEXT("Lens")); }
	for (const auto& Pair : Signs)
	{
		TObjectPtr<UTexture2D>& Picture = Lenses->Pictures.FindOrAdd(Pair.Key);
		if (!Picture) { Picture = Sign(Pair.Value); bAdded = true; }
	}
	if (bAdded) { SaveAsset(Lenses); }
}
