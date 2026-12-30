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
			"GameplayTags",
			"DeveloperSettings", "ImageCore",
			"ProceduralMeshComponent",
			"UMG",
			"Slate",
			"SlateCore"
		});

		// Frame costs of the development tools (evo.FrameCost): game and render thread times, GPU time.
		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "RHI", "ApplicationCore" });
	}
}
