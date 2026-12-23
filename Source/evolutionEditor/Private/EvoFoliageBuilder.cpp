// Evolution — trial of the 3D overhaul (Docs/Art/UNIVERS.md): trees with leaves close up and painted volumes far away, meadows seen from mid altitude.
// Everything goes to /Game/Foliage, as copies of the flora of the game: DA_Flora and its models are not touched. In the game: evo.FloraSet.

#include "EvoContentBuilder.h"
#include "EvoFloraGenerator.h"
#include "EvoFloraRecipes.h"
#include "Planet/EvoFloraSet.h"

#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogEvoFoliage, Log, All);

/** The trees take half the room in number and half as much again in size: as much forest for as many leaves. */
static constexpr float FoliageTreeSize = 1.5f;
static constexpr int32 FoliageTreeSlots = 10;

/** The painted texture, four plain channels. */
static UTexture2D* WritePaint(const FString& PackagePath)
{
	constexpr int32 Size = 512;
	TArray<FColor> Pixels;
	EvoFloraGenerator::PaintTexture(Size, Pixels);
	UTexture2D* Texture = NewObject<UTexture2D>(CreatePackage(*PackagePath), *FEvoContentBuilder::AssetName(PackagePath), RF_Public | RF_Standalone);
	Texture->Source.Init(Size, Size, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
	Texture->CompressionSettings = TC_BC7;
	Texture->LODGroup = TEXTUREGROUP_World;
	Texture->MipGenSettings = TMGS_SimpleAverage;
	Texture->SRGB = false;
	Texture->PostEditChange();
	FEvoContentBuilder::SaveAsset(Texture);
	return Texture;
}

void FEvoContentBuilder::BuildFoliage()
{
	const FString Folder = TEXT("/Game/Foliage");
	// The recipes stay when the rest is made again by force: a change made by hand is kept.
	const FString RecipesPath = TEXT("/Game/Art/DA_FoliageRecipes");
	UEvoFloraRecipes* Recipes = AssetExists(RecipesPath) ? LoadAsset<UEvoFloraRecipes>(RecipesPath) : nullptr;
	if (!Recipes)
	{
		Recipes = NewObject<UEvoFloraRecipes>(CreatePackage(*RecipesPath), *AssetName(RecipesPath), RF_Public | RF_Standalone);
		Recipes->Folder = Folder;
		Recipes->bPainted = true;
		Recipes->DefaultsVersion = UEvoFloraRecipes::CurrentDefaultsVersion;
		UEvoFloraRecipes::FillFoliage(Recipes->Recipes);
		SaveAsset(Recipes);
	}
	Recipes->Generate(false);

	const FString PaintPath = Folder / TEXT("T_FoliagePaint"), MaterialPath = Folder / TEXT("M_Foliage");
	UTexture2D* Paint = AssetExists(PaintPath) ? LoadAsset<UTexture2D>(PaintPath) : WritePaint(PaintPath);
	BuildFoliageMaterial(MaterialPath, Paint);
	UMaterialInterface* Material = LoadAsset<UMaterialInterface>(MaterialPath);
	const UEvoFloraSet* Current = LoadAsset<UEvoFloraSet>(TEXT("/Game/Data/DA_Flora"));
	if (!Paint || !Material || !Current)
	{
		UE_LOG(LogEvoFoliage, Error, TEXT("The trial needs /Game/Data/DA_Flora, its texture and its material"));
		++Errors;
		return;
	}

	const TCHAR* Names[] = { TEXT("Leafy"), TEXT("Painted"), TEXT("Nanite") };
	constexpr int32 NumVersions = static_cast<int32>(EEvoFoliageVersion::Count);
	static_assert(UE_ARRAY_COUNT(Names) == NumVersions);
	for (int32 V = 0; V < NumVersions; ++V)
	{
		const FString Path = Folder / FString::Printf(TEXT("DA_Flora%s"), Names[V]);
		if (AssetExists(Path)) { continue; }
		const EEvoFoliageVersion Version = static_cast<EEvoFoliageVersion>(V);
		UEvoFloraSet* Flora = DuplicateObject<UEvoFloraSet>(Current, CreatePackage(*Path), *AssetName(Path));
		Flora->SetFlags(RF_Public | RF_Standalone);

		// Gives a type the models of a recipe, in this version.
		auto SetModels = [&](FEvoFloraType& Type, const FEvoFloraRecipe& Recipe)
		{
			Type.Mesh = LoadAsset<UStaticMesh>(Recipes->MeshPath(Recipe, 0, Version));
			Type.Variants.Reset();
			for (int32 K = 1; K < Recipe.Variants.Num(); ++K) { Type.Variants.Add(LoadAsset<UStaticMesh>(Recipes->MeshPath(Recipe, K, Version))); }
			Type.Material = Material;
			Type.WindDistance = 4500.f;
		};
		int32 Dressed = 0;
		for (FEvoFloraType& Type : Flora->Types)
		{
			// A model of the trial takes the place of the one of the same name.
			const FString MeshName = Type.Mesh ? Type.Mesh->GetName() : FString();
			const FEvoFloraRecipe* Recipe = Recipes->Recipes.FindByPredicate([&MeshName](const FEvoFloraRecipe& R) { return TEXT("SM_") + R.Name == MeshName; });
			if (Recipe)
			{
				SetModels(Type, *Recipe);
				++Dressed;
			}
			if (Type.Layer == EEvoFloraLayer::Canopy) { Type.Size *= FoliageTreeSize; }
			if (Type.Anchor == EEvoFloraAnchor::TreeCrown) { Type.AnchorSpread *= FoliageTreeSize; }
		}
		Flora->SlotsPerLayer[static_cast<int32>(EEvoFloraLayer::Canopy)] = FoliageTreeSlots;

		// Mid altitude: patches of meadow and drifts of flowers, on slots of their own, that lie on the slope.
		enum : int32 { Ocean, Coast, Plain, Forest, Desert, Tundra, Ice, Mountain };
		auto Patch = [&](const TCHAR* Name, std::initializer_list<int32> Biomes, FVector2D Temperatures, float Size, int32 Slots, float Density, EEvoFloraTint Tint)
		{
			const FEvoFloraRecipe* Recipe = Recipes->Recipes.FindByPredicate([Name](const FEvoFloraRecipe& R) { return R.Name == Name; });
			if (!Recipe) { return; }
			FEvoFloraType& Type = Flora->Types.AddDefaulted_GetRef();
			Type.Name = Name;
			SetModels(Type, *Recipe);
			for (const int32 Biome : Biomes) { Type.BiomeWeights[Biome] = 1.f; }
			Type.TemperatureRange = Temperatures;
			Type.Size = Size;	// radius of the patch: its model spans 100 units around its centre
			Type.SizeJitter = FVector2D(0.7f, 1.25f);
			Type.WidthJitter = FVector2D(0.9f, 1.3f);
			Type.SizeFromGrowth = 0.4f;
			Type.OwnSlots = Slots;
			Type.Density = Density;
			Type.Tint = Tint;
			Type.TiltDegrees = 0.f;
			Type.Sink = 0.f;
			Type.AlignToGround = 1.f;
			Type.bCastShadow = false;
			// Up to an altitude of about one radius; from orbit the colour of the ground is enough.
			Type.CullDistance = 9000.f;
		};
		Patch(TEXT("MeadowPatch"), { Plain, Coast, Forest, Tundra, Mountain }, FVector2D(-20.f, 44.f), 0.26f, 8, 1.2f, EEvoFloraTint::Leaves);
		Patch(TEXT("FlowerPatch"), { Plain, Coast, Tundra }, FVector2D(2.f, 33.f), 0.2f, 2, 0.9f, EEvoFloraTint::Flowers);
		SaveAsset(Flora);
		UE_LOG(LogEvoFoliage, Display, TEXT("%s: %d types with the models of the trial out of %d"), *Path, Dressed, Flora->Types.Num());
	}
}
