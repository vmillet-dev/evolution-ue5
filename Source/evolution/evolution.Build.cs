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

		// Times of the last frame: the fast speeds give the simulation what the display leaves (EvoSimulationSubsystem). The clipboard: the code of a planet.
		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "RHI", "ApplicationCore" });
	}
}
