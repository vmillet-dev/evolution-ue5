// Evolution — editor module: models of the flora, pieces of the creatures made in Blender, pictograms, validation of the charters.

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
			"UnrealEd",
			"AssetRegistry",
			"MeshDescription",
			"StaticMeshDescription",
			"DataValidation",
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
