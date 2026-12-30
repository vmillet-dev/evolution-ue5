// Evolution — recipes of the procedural flora models.

#include "EvoFloraRecipes.h"
#include "EvoFloraGenerator.h"
#include "EvoMeshData.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"

#define LOCTEXT_NAMESPACE "EvoFloraRecipes"

FString UEvoFloraRecipes::MeshPath(const FEvoFloraRecipe& Recipe, int32 Variant)
{
	return Variant == 0 ? FString::Printf(TEXT("/Game/Meshes/SM_%s"), *Recipe.Name) : FString::Printf(TEXT("/Game/Meshes/SM_%s_%d"), *Recipe.Name, Variant);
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
