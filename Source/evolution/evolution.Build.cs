// Evolution — runtime module: simulation, planet rendering, powers, objectives, UI logic.

using UnrealBuildTool;

public class evolution : ModuleRules
{
	public evolution(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Headers are included from the folder of their subject: "Simulation/EvoSimulation.h".
		PublicIncludePaths.Add(ModuleDirectory);

		// What the headers of this module need, for whoever includes them.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"DeveloperSettings",
			"Engine",
			"EnhancedInput",
			"InputCore",
			"ProceduralMeshComponent",
			"SlateCore",
			"UMG"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// The clipboard: the code of a planet.
			"ApplicationCore",
			// Why the engine refuses a key.
			"GameplayTags",
			"ImageCore",
			// Times of the last frame: the fast speeds give the simulation what the display leaves (EvoSimulationSubsystem).
			"RenderCore",
			"RHI",
			"Slate"
		});
	}
}
