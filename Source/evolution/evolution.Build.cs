// Evolution — runtime module: simulation, planet rendering, powers, objectives, UI logic.

using UnrealBuildTool;

public class evolution : ModuleRules
{
	public evolution(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"DeveloperSettings",
			"ProceduralMeshComponent",
			"UMG",
			"Slate",
			"SlateCore"
		});
	}
}
