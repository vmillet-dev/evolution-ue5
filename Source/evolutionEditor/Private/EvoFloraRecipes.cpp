// Evolution — recipes of the procedural flora models.

#include "EvoFloraRecipes.h"
#include "EvoFloraGenerator.h"
#include "EvoContentBuilder.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"

#define LOCTEXT_NAMESPACE "EvoFloraRecipes"

FString UEvoFloraRecipes::MeshPath(const FEvoFloraRecipe& Recipe, int32 Variant)
{
	return Variant == 0 ? FString::Printf(TEXT("/Game/Meshes/SM_%s"), *Recipe.Name) : FString::Printf(TEXT("/Game/Meshes/SM_%s_%d"), *Recipe.Name, Variant);
}

int32 UEvoFloraRecipes::Generate(const TArray<FEvoFloraRecipe>& Recipes, bool bUpdateExisting)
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
	const int32 Built = Generate(Recipes, true);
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

#undef LOCTEXT_NAMESPACE
