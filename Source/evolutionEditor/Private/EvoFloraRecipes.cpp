// Evolution — recipes of the procedural flora models.

#include "EvoFloraRecipes.h"
#include "EvoFloraGenerator.h"
#include "EvoContentBuilder.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"

#define LOCTEXT_NAMESPACE "EvoFloraRecipes"

FString UEvoFloraRecipes::MeshPath(const FEvoFloraRecipe& Recipe, int32 Variant, EEvoFoliageVersion Version) const
{
	const TCHAR* Suffix = Version == EEvoFoliageVersion::Painted ? TEXT("_Painted") : Version == EEvoFoliageVersion::Nanite ? TEXT("_Nanite") : TEXT("");
	return Variant == 0 ? FString::Printf(TEXT("%s/SM_%s%s"), *Folder, *Recipe.Name, Suffix) : FString::Printf(TEXT("%s/SM_%s_%d%s"), *Folder, *Recipe.Name, Variant, Suffix);
}

int32 UEvoFloraRecipes::GeneratePainted(const FEvoFloraRecipe& Recipe, int32 Variant, bool bUpdateExisting, const FString& ArchiveDir) const
{
	const FString Path = MeshPath(Recipe, Variant);
	const FString PaintedPath = MeshPath(Recipe, Variant, EEvoFoliageVersion::Painted), NanitePath = MeshPath(Recipe, Variant, EEvoFoliageVersion::Nanite);
	if (!bUpdateExisting && FEvoContentBuilder::AssetExists(Path) && FEvoContentBuilder::AssetExists(PaintedPath) && FEvoContentBuilder::AssetExists(NanitePath))
	{
		return 0;
	}
	const TArray<FEvoMeshData> Levels = EvoFloraGenerator::BuildLevels(Recipe, Recipe.Variants[Variant]);
	// A patch of meadow is made of loose blades: a reduction would make them vanish. A crown is a closed volume.
	const bool bReduce = Recipe.Leaves > 0;
	const float Screens[] = { static_cast<float>(LevelScreens.X), static_cast<float>(LevelScreens.Y), static_cast<float>(LevelScreens.Z) };
	TArray<float> Switches;
	for (int32 Level = 1; Level < Levels.Num(); ++Level) { Switches.Add(Screens[FMath::Min(Level - 1, 2)]); }
	if (bReduce) { Switches.Add(Screens[2]); }
	const TConstArrayView<float> Reduced = MakeArrayView(&PaintedReduction, bReduce ? 1 : 0);
	FEvoContentBuilder::WriteStaticMesh(Path, Levels, Switches, Reduced);
	FEvoContentBuilder::WriteStaticMesh(PaintedPath, MakeArrayView(&Levels.Last(), 1), MakeArrayView(&Screens[2], bReduce ? 1 : 0), Reduced);
	FEvoContentBuilder::WriteStaticMesh(NanitePath, MakeArrayView(&Levels[0], 1), TConstArrayView<float>(), TConstArrayView<float>(), true);
	FString Triangles;
	for (const FEvoMeshData& Level : Levels) { Triangles += FString::Printf(TEXT(" %d"), Level.Positions.Num() / 3); }
	UE_LOG(LogTemp, Display, TEXT("Flora recipes: %s, triangles from near to far:%s"), *Path, *Triangles);
	EvoFloraGenerator::WriteObj(Levels[0], FEvoContentBuilder::AssetName(Path), ArchiveDir / TEXT("Foliage") / FEvoContentBuilder::AssetName(Path) + TEXT(".obj"));
	return 3;
}

int32 UEvoFloraRecipes::Generate(bool bUpdateExisting) const
{
	int32 Total = 0;
	for (const FEvoFloraRecipe& Recipe : Recipes) { Total += Recipe.Variants.Num(); }
	FScopedSlowTask Task(float(Total), LOCTEXT("Generating", "Generating flora meshes"));
	Task.MakeDialog();

	const FString ArchiveDir = FPaths::ProjectSavedDir() / TEXT("FloraModels");
	int32 Built = 0;
	for (const FEvoFloraRecipe& Recipe : Recipes)
	{
		if (Recipe.Name.IsEmpty())
		{
			continue;
		}
		for (int32 Index = 0; Index < Recipe.Variants.Num(); ++Index)
		{
			Task.EnterProgressFrame(1.f, FText::FromString(Recipe.Name));
			if (bPainted)
			{
				Built += GeneratePainted(Recipe, Index, bUpdateExisting, ArchiveDir);
				continue;
			}
			const FString Path = MeshPath(Recipe, Index);
			if (!bUpdateExisting && FEvoContentBuilder::AssetExists(Path))
			{
				continue;
			}
			const FEvoMeshData Mesh = EvoFloraGenerator::Build(Recipe, Recipe.Variants[Index]);
			FEvoContentBuilder::WriteStaticMesh(Path, Mesh, Recipe.bLODs);
			EvoFloraGenerator::WriteObj(Mesh, FEvoContentBuilder::AssetName(Path), ArchiveDir / FEvoContentBuilder::AssetName(Path) + TEXT(".obj"));
			++Built;
		}
	}
	return Built;
}

void UEvoFloraRecipes::GenerateMeshes()
{
	const int32 Built = Generate(true);
	UE_LOG(LogTemp, Display, TEXT("Flora recipes: %d meshes generated (OBJ archive in Saved/FloraModels)"), Built);
}

bool UEvoFloraRecipes::UpgradeDefaults()
{
	if (DefaultsVersion >= CurrentDefaultsVersion)
	{
		return false;
	}
	TArray<FEvoFloraRecipe> Newer;
	FillDefaults(Newer, DefaultsVersion);
	for (const FEvoFloraRecipe& Recipe : Newer)
	{
		if (!Recipes.ContainsByPredicate([&Recipe](const FEvoFloraRecipe& Existing) { return Existing.Name == Recipe.Name; }))
		{
			Recipes.Add(Recipe);
		}
	}
	DefaultsVersion = CurrentDefaultsVersion;
	return true;
}

void UEvoFloraRecipes::FillDefaults(TArray<FEvoFloraRecipe>& Out, int32 SinceVersion)
{
	using G = EEvoFloraGenerator;
	using S = EEvoFloraStyle;
	auto Add = [&Out](const TCHAR* Name, G Generator, std::initializer_list<FEvoFloraVariant> Variants, bool bLODs) -> FEvoFloraRecipe&
	{
		FEvoFloraRecipe& Recipe = Out.AddDefaulted_GetRef();
		Recipe.Name = Name;
		Recipe.Generator = Generator;
		Recipe.Variants = Variants;
		Recipe.bLODs = bLODs;
		return Recipe;
	};
	auto Tuft = [&Add](const TCHAR* Name, std::initializer_list<FEvoFloraVariant> Variants, int32 Blades, float Radius, FVector2D Heights, FVector2D Widths, int32 Heads = 0)
	{
		FEvoFloraRecipe& Recipe = Add(Name, G::GrassTuft, Variants, false);
		Recipe.Blades = Blades;
		Recipe.TuftRadius = Radius;
		Recipe.BladeHeight = Heights;
		Recipe.BladeWidth = Widths;
		Recipe.SeedHeads = Heads;
	};

	// Version 1.
	if (SinceVersion < 1)
	{
		// Trees (solid: reduced LODs; the palm's thin fronds keep full detail).
		Add(TEXT("TreePine"), G::Conifer, { {11}, {18}, {25}, {32} }, true);
		Add(TEXT("TreeFir"), G::Conifer, { {29, S::Slender}, {34, S::Slender}, {39, S::Slender} }, true);
		Add(TEXT("TreeRound"), G::RoundTree, { {23}, {36}, {49}, {62} }, true);
		Add(TEXT("TreeBroad"), G::BroadTree, { {41}, {43, S::Acacia}, {47} }, true);
		Add(TEXT("TreeBirch"), G::Birch, { {61}, {64}, {67} }, true);
		Add(TEXT("PalmTree"), G::Palm, { {17}, {19}, {23, S::Double} }, false);
		Add(TEXT("DeadTree"), G::DeadTree, { {71}, {75} }, true);
		// Understory.
		Add(TEXT("Bush"), G::Bush, { {9}, {10, S::Wide}, {11, S::Tall}, {12, S::Flowering} }, true);
		Add(TEXT("Fern"), G::Fern, { {81}, {82} }, false);
		Add(TEXT("Shrub"), G::Shrub, { {91}, {92} }, true);
		Add(TEXT("Cactus"), G::Cactus, { {101, S::Saguaro}, {102, S::Barrel}, {103, S::PricklyPear} }, true);
		// Ground plants of the cells (thin: no LODs).
		Tuft(TEXT("GrassTuft"), { {111} }, 26, 14.f, FVector2D(55, 100), FVector2D(5, 8));
		Out.Last().Variants.Add({ 112 });
		Out.Last().Variants.Add({ 113 });
		Add(TEXT("Flower"), G::Flowers, { {121, S::Daisy}, {122, S::Cup}, {123, S::Spike} }, false);
		Add(TEXT("Mushroom"), G::Mushrooms, { {131}, {132, S::Cluster} }, false);
		Add(TEXT("Reed"), G::Reeds, { {141} }, false);
		Add(TEXT("Deadwood"), G::Deadwood, { {151}, {152, S::Stump} }, true);
		// Minerals.
		Add(TEXT("Rock"), G::Rock, { {5}, {6, S::Slab}, {7, S::Cluster}, {8, S::Spire} }, true);
		Add(TEXT("Pebbles"), G::Pebbles, { {161}, {162} }, false);
		// Ground cover near the camera: small, dense, many instances (kept light).
		Tuft(TEXT("GrassClump"), { {171}, {172}, {173} }, 44, 48.f, FVector2D(35, 100), FVector2D(5, 9));
		Tuft(TEXT("DryClump"), { {181}, {182} }, 22, 30.f, FVector2D(40, 90), FVector2D(3, 5));
		Add(TEXT("Clover"), G::Clover, { {191} }, false);
		Add(TEXT("TinyFlowers"), G::TinyFlowers, { {201} }, false);
		Add(TEXT("Litter"), G::Litter, { {211} }, false);
		// Sky.
		Add(TEXT("CloudPuff"), G::Cloud, { {1} }, false);
	}
	// Version 2.
	if (SinceVersion < 2)
	{
		// Food plants: they show a food stock (many instances, kept light).
		Add(TEXT("Fruit"), G::Fruit, { {301}, {302, S::Berries}, {303, S::Pod} }, false);
		Add(TEXT("Browse"), G::Browse, { {311}, {312}, {313, S::Tall} }, true);
		Add(TEXT("GrainEar"), G::GrainEar, { {321}, {322, S::Plume}, {323, S::Panicle} }, false);
		Add(TEXT("TuberPlant"), G::TuberPlant, { {331}, {332, S::Broad}, {333, S::Spiky} }, false);
		Add(TEXT("AlgaeMat"), G::AlgaeMat, { {341}, {342} }, false);
		Add(TEXT("Sapling"), G::Sapling, { {351}, {352, S::Needles} }, false);
		Add(TEXT("Kelp"), G::Kelp, { {361}, {362}, {363} }, false);
		Add(TEXT("Coral"), G::Coral, { {371}, {372, S::Brain}, {373, S::Wide} }, true);
		// Shore.
		Add(TEXT("SprayPuff"), G::Spray, { {381}, {382}, {383} }, false);
	}
}

void UEvoFloraRecipes::FillFoliage(TArray<FEvoFloraRecipe>& Out)
{
	// The same trees as in the game (same names, same seeds), so that each one takes the place of the other in the flora sets.
	TArray<FEvoFloraRecipe> Current;
	FillDefaults(Current);
	auto Dress = [&](const TCHAR* Name, int32 Leaves, float Size, float Width, bool bSharp = false)
	{
		const FEvoFloraRecipe* Source = Current.FindByPredicate([Name](const FEvoFloraRecipe& Recipe) { return Recipe.Name == Name; });
		if (!Source) { return; }
		FEvoFloraRecipe& Recipe = Out.Add_GetRef(*Source);
		Recipe.Leaves = Leaves;
		Recipe.LeafSize = Size;
		Recipe.LeafWidth = Width;
		Recipe.bSharpLeaves = bSharp;
	};
	Dress(TEXT("TreePine"), 1000, 9.5f, 0.3f, true);
	Dress(TEXT("TreeFir"), 850, 8.5f, 0.3f, true);
	Dress(TEXT("TreeRound"), 760, 7.f, 0.74f);
	Dress(TEXT("TreeBroad"), 860, 7.f, 0.74f);
	Dress(TEXT("TreeBirch"), 720, 5.6f, 0.72f);
	Dress(TEXT("Bush"), 380, 8.f, 0.72f);
	auto Patch = [&Out](const TCHAR* Name, EEvoFloraGenerator Generator, std::initializer_list<FEvoFloraVariant> Variants)
	{
		FEvoFloraRecipe& Recipe = Out.AddDefaulted_GetRef();
		Recipe.Name = Name;
		Recipe.Generator = Generator;
		Recipe.Variants = Variants;
	};
	Patch(TEXT("MeadowPatch"), EEvoFloraGenerator::MeadowPatch, { {401}, {402}, {403} });
	Patch(TEXT("FlowerPatch"), EEvoFloraGenerator::FlowerPatch, { {411}, {412}, {413} });
}

#undef LOCTEXT_NAMESPACE
