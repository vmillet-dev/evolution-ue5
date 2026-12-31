// Evolution — recipes of the procedural flora models.

#include "EvoFloraRecipes.h"
#include "EvoFloraGenerator.h"
#include "EvoMeshData.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"

#define LOCTEXT_NAMESPACE "EvoFloraRecipes"

FString UEvoFloraRecipes::MeshPath(const FEvoFloraRecipe& Recipe, int32 Variant) const
{
	return Variant == 0 ? FString::Printf(TEXT("%s/SM_%s"), *Folder, *Recipe.Name) : FString::Printf(TEXT("%s/SM_%s_%d"), *Folder, *Recipe.Name, Variant);
}

void UEvoFloraRecipes::GeneratePainted(const FEvoFloraRecipe& Recipe, int32 Variant, const FString& ArchiveDir) const
{
	const FString Path = MeshPath(Recipe, Variant), Name = FPackageName::GetShortName(Path);
	const TArray<FEvoMeshData> Levels = EvoFloraGenerator::BuildLevels(Recipe, Recipe.Variants[Variant], PaintedReduction);
	const float Screens[] = { static_cast<float>(LevelScreens.X), static_cast<float>(LevelScreens.Y), static_cast<float>(LevelScreens.Z) };
	TArray<UMaterialInterface*> Worn;
	for (int32 Level = 0; Level < Levels.Num(); ++Level) { Worn.Add(Level < 2 ? Material : StillMaterial); }
	FEvoMeshData::WriteAsset(Path, Levels, MakeArrayView(Screens, Levels.Num() - 1), {}, Worn);
	if (Recipe.Leaves > 0) { FEvoMeshData::WriteAsset(Path + TEXT("_Nanite"), MakeArrayView(&Levels[0], 1), {}, {}, MakeArrayView(&Worn[0], 1), true); }
	FString Triangles;
	for (const FEvoMeshData& Level : Levels) { Triangles += FString::Printf(TEXT(" %d"), Level.Positions.Num() / 3); }
	UE_LOG(LogTemp, Display, TEXT("Flora recipes: %s, triangles from near to far:%s"), *Path, *Triangles);
	EvoFloraGenerator::WriteObj(Levels[0], Name, ArchiveDir / TEXT("Foliage") / Name + TEXT(".obj"));
}

void UEvoFloraRecipes::GenerateMeshes()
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
				GeneratePainted(Recipe, Index, ArchiveDir);
				Built += Recipe.Leaves > 0 ? 2 : 1;
				continue;
			}
			const FString Path = MeshPath(Recipe, Index);
			const FEvoMeshData Mesh = EvoFloraGenerator::Build(Recipe, Recipe.Variants[Index]);
			Mesh.WriteAsset(Path, Recipe.bLODs);
			const FString Name = FPackageName::GetShortName(Path);
			EvoFloraGenerator::WriteObj(Mesh, Name, ArchiveDir / Name + TEXT(".obj"));
			++Built;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Flora recipes: %d meshes generated (OBJ archive in Saved/FloraModels)"), Built);
}

#undef LOCTEXT_NAMESPACE
