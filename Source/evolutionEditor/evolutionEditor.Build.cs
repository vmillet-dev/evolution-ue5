// Evolution — editor module: content builder (meshes, textures, materials, data, Blueprints, widgets, maps).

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
			"evolution"
		});
	}
}
