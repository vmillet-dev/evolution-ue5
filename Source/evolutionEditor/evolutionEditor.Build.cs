// Evolution — editor module: models of the flora, pieces of the creatures made in Blender, pictograms, validation of the charters, tests of the screens.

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
			// The names a property offers in the editor (meta GetOptions), to check that an asset uses one of them.
			"PropertyEditor",
			// Geometry Processing (engine): marching cubes, simplification and ray casts of the flora generator.
			"GeometryCore",
			"DynamicMesh",
			// Manifest and gait curves of the creature art exported from Blender, and what its scripts say of the models they check.
			"Json",
			// The importer of the engine: the models made in Blender.
			"InterchangeCore",
			"InterchangeEngine",
			"SkeletalMeshUtilitiesCommon",
			// Tools > Update From Blender.
			"ToolMenus",
			// The game played by a test in the editor: its widgets, its mouse and its keys (Tests/EvoScreen.h), and the picture of an animal.
			"RenderCore",
			"ImageCore",
			"ApplicationCore",
			"AutomationDriver",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",
			"evolution"
		});

		// Reader of SVG files shipped with the engine (headers only): the pictograms of Tools/Art/Icons.
		PrivateIncludePaths.Add(Path.Combine(EngineDirectory, "Source/ThirdParty/nanosvg/src"));
	}
}
