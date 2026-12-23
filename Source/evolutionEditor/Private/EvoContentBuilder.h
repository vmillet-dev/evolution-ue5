// Evolution — editor content builder: generates every asset of the prototype from code.

#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UTexture2D;
class UMaterial;
class UMaterialInterface;
class UMaterialParameterCollection;
class UBlueprint;
class UWidgetBlueprint;

/** Triangle soup with per-vertex attributes (flat shaded low poly meshes). */
struct FEvoMeshData
{
	TArray<FVector3f> Positions;
	TArray<FVector3f> Normals;
	TArray<FVector2f> UVs;
	TArray<FLinearColor> Colors;

	/** Adds a flat triangle whose front face looks along OutwardHint. */
	void AddTriangle(const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& OutwardHint, const FLinearColor& Color, bool bSmooth = false,
		const FVector3f& NormalA = FVector3f::ZeroVector, const FVector3f& NormalB = FVector3f::ZeroVector, const FVector3f& NormalC = FVector3f::ZeroVector);

	void AddIcosphere(const FVector3f& Center, const FVector3f& Radii, int32 Subdivisions, const FLinearColor& Color, float Jitter = 0.f, int32 Seed = 0, bool bInvert = false);
	void AddCylinder(const FVector3f& Base, float Height, float RadiusBottom, float RadiusTop, int32 Sides, const FLinearColor& Color, bool bCaps = true);
	void AddCone(const FVector3f& Base, float Height, float Radius, int32 Sides, const FLinearColor& Color);
	void AddRing(float InnerRadius, float OuterRadius, int32 Segments, float Z, const FLinearColor& Color);

};

/**
 * Builds the prototype's content. By default an existing asset is kept (your edits are safe);
 * -Force deletes and regenerates the selected categories.
 *
 *   UnrealEditor-Cmd.exe evolution.uproject -run=EvoBuildContent [-Force] [-Only=Meshes,Materials,...]
 *
 * Categories: Meshes, Textures, Style, Materials, Effects, Data, Charters, Creatures, Widgets, Blueprints, Maps, Settings.
 */
class FEvoContentBuilder
{
public:
	FEvoContentBuilder(bool bInForce, const TSet<FString>& InOnly);

	int32 Run();

	// Shared helpers (also used by the flora recipes' Generate Meshes button)
	static FString AssetName(const FString& PackagePath);
	static bool AssetExists(const FString& PackagePath);
	static void SaveAsset(UObject* Asset);
	template <typename T>
	static T* LoadAsset(const FString& PackagePath)
	{
		const FString ObjectPath = PackagePath + TEXT(".") + AssetName(PackagePath);
		T* Asset = LoadObject<T>(nullptr, *ObjectPath);
		if (!Asset)
		{
			UE_LOG(LogTemp, Warning, TEXT("Evolution builder: missing asset %s"), *ObjectPath);
		}
		return Asset;
	}
	static UClass* LoadBlueprintClass(const FString& PackagePath);

	/** Creates the mesh asset if it does not exist yet (an existing asset is kept). bLODs: adds two automatically reduced
	 *  LODs (solid models only: thin leaves would vanish). */
	static UStaticMesh* CreateStaticMesh(const FString& PackagePath, const FEvoMeshData& Data, bool bLODs = false);
	/** Creates the mesh asset or rewrites the existing one in place (its references stay valid). */
	static UStaticMesh* WriteStaticMesh(const FString& PackagePath, const FEvoMeshData& Data, bool bLODs = false);
	/** The same from a model for each distance, nearest first, then the last one reduced to each of these shares of its triangles. Screens: size on screen
	 *  under which each of them but the first one shows. bNanite: Nanite thins out the first model by itself. */
	static UStaticMesh* WriteStaticMesh(const FString& PackagePath, TConstArrayView<FEvoMeshData> Levels, TConstArrayView<float> Screens, TConstArrayView<float> Reduced, bool bNanite = false);

private:
	bool ShouldBuild(const TCHAR* Category) const;
	void DeleteGeneratedFolder(const TCHAR* Category, const TCHAR* Folder) const;

	// Steps
	void BuildMeshes();
	void BuildTextures();
	/** Font and style asset of the interface (/Game/UI, never deleted by force). Also run before the widgets, which read them. */
	void BuildStyle();
	void BuildMaterials();
	void BuildEffects();
	void BuildData();
	void BuildGameplayData();
	/** Sheets of the parts, fields and senses, forms and reference paths (/Game/Charters): missing entries only, never by force. */
	void BuildCharters();
	/** Creature pieces and gaits made in Blender (DA_CreatureArt): meshes, then their place in the visual sets. */
	void BuildCreatureArt(bool bRewriteMeshes);
	void BuildWidgets();
	/** Widgets of the refreshed interface (EvoGlassBuilder.cpp): the pieces, first part of BuildWidgets, then the HUD made of them. */
	void BuildGlass();
	/** Around a game: planets kept, loading, menus (EvoOutsideBuilder.cpp). */
	void BuildOutside();
	/** Main menu, once everything it holds is there. */
	void BuildMenus();
	/** Full pages (EvoPagesBuilder.cpp). */
	void BuildPages();
	/** The book of the planet (EvoBookBuilder.cpp). */
	void BuildBook();
	/** Pieces that widget classes ask for and their trees do not have: the commandlet fails. */
	static inline int32 Missing = 0;

	/** The great moments (EvoMomentsBuilder.cpp). */
	void BuildMoments();
	void BuildHud();
	void BuildBlueprints();
	void BuildMaps();
	void BuildSettings();
	/** Trial of the 3D overhaul (EvoFoliageBuilder.cpp, only with -Only=Foliage): trees with leaves, painted volumes, meadows of mid altitude, in flora sets
	 *  of their own that evo.FloraSet shows. The game does not read them. */
	void BuildFoliage();
	void BuildFoliageMaterial(const FString& PackagePath, UTexture2D* Paint);

	/** White texture whose alpha is the coverage of a drawing in a 128-unit space. bMips: also read well when drawn small. */
	UTexture2D* CreateTexture(const FString& PackagePath, int32 Size, TFunctionRef<float(float X, float Y)> Coverage, bool bMips = false);
	UBlueprint* CreateBlueprint(const FString& PackagePath, UClass* ParentClass, bool& bOutCreated);

	bool bForce = false;
	TSet<FString> Only;
	int32 Errors = 0;

	friend class FEvoWidgetFactory;
	friend class FEvoMaterialFactory;
};
