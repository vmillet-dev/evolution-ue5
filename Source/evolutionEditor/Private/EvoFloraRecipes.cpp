// Evolution — recipes of the procedural flora models.

#include "EvoFloraRecipes.h"
#include "EvoFloraGenerator.h"
#include "EvoMeshData.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"

#define LOCTEXT_NAMESPACE "EvoFloraRecipes"

FString UEvoFloraRecipes::MeshPath(const FEvoFloraRecipe& Recipe, int32 Variant, EEvoFoliageVersion Version) const
{
	const TCHAR* Suffix = Version == EEvoFoliageVersion::Painted ? TEXT("_Painted") : Version == EEvoFoliageVersion::Nanite ? TEXT("_Nanite") : TEXT("");
	return Variant == 0 ? FString::Printf(TEXT("%s/SM_%s%s"), *Folder, *Recipe.Name, Suffix) : FString::Printf(TEXT("%s/SM_%s_%d%s"), *Folder, *Recipe.Name, Variant, Suffix);
}

int32 UEvoFloraRecipes::GeneratePainted(const FEvoFloraRecipe& Recipe, int32 Variant, const FString& ArchiveDir) const
{
	const FString Path = MeshPath(Recipe, Variant), Name = FPackageName::GetShortName(Path);
	const TArray<FEvoMeshData> Levels = EvoFloraGenerator::BuildLevels(Recipe, Recipe.Variants[Variant]);
	// A patch of meadow is made of loose blades: a reduction would make them vanish. A crown is a closed volume.
	const bool bReduce = Recipe.Leaves > 0;
	const float Screens[] = { static_cast<float>(LevelScreens.X), static_cast<float>(LevelScreens.Y), static_cast<float>(LevelScreens.Z) };
	TArray<float> Switches;
	for (int32 Level = 1; Level < Levels.Num(); ++Level) { Switches.Add(Screens[FMath::Min(Level - 1, 2)]); }
	if (bReduce) { Switches.Add(Screens[2]); }
	const TConstArrayView<float> Reduced = MakeArrayView(&PaintedReduction, bReduce ? 1 : 0);
	FEvoMeshData::WriteAsset(Path, Levels, Switches, Reduced);
	FEvoMeshData::WriteAsset(MeshPath(Recipe, Variant, EEvoFoliageVersion::Painted), MakeArrayView(&Levels.Last(), 1), MakeArrayView(&Screens[2], bReduce ? 1 : 0), Reduced);
	FEvoMeshData::WriteAsset(MeshPath(Recipe, Variant, EEvoFoliageVersion::Nanite), MakeArrayView(&Levels[0], 1), {}, {}, true);
	FString Triangles;
	for (const FEvoMeshData& Level : Levels) { Triangles += FString::Printf(TEXT(" %d"), Level.Positions.Num() / 3); }
	UE_LOG(LogTemp, Display, TEXT("Flora recipes: %s, triangles from near to far:%s"), *Path, *Triangles);
	EvoFloraGenerator::WriteObj(Levels[0], Name, ArchiveDir / TEXT("Foliage") / Name + TEXT(".obj"));
	return static_cast<int32>(EEvoFoliageVersion::Count);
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
				Built += GeneratePainted(Recipe, Index, ArchiveDir);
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
