// Evolution — editor module: content builder (meshes, textures, materials, data, Blueprints, widgets, maps).

using System.IO;
using UnrealBuildTool;

public class evolutionEditor : ModuleRules
{
	public evolutionEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"UnrealEd",
			"AssetTools",
			"AssetRegistry",
			"MaterialEditor",
			"MeshDescription",
			"StaticMeshDescription",
			// Skin on bones of the creatures (EvoCreatureSkinBuilder.cpp): skeletal mesh made from vertices and bone weights.
			"SkeletalMeshDescription",
			"SkeletalMeshUtilitiesCommon",
			"AnimationCore",
			"UMG",
			"UMGEditor",
			"Slate",
			"SlateCore",
			"Kismet",
			"KismetCompiler",
			"BlueprintGraph",
			"EnhancedInput",
			"DeveloperSettings",
			"ProceduralMeshComponent",
			// Geometry Processing (engine): marching cubes, simplification and ray casts of the flora generator.
			"GeometryCore",
			"DynamicMesh",
			// Manifest and gait curves of the creature art exported from Blender.
			"Json",
			"evolution"
		});

		// Reader of SVG files shipped with the engine (headers only): the pictograms of Tools/Art/Icons.
		PrivateIncludePaths.Add(Path.Combine(EngineDirectory, "Source/ThirdParty/nanosvg/src"));
	}
}
