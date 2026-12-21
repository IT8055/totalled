using UnrealBuildTool;

public class Totalled : ModuleRules
{
	public Totalled(ReadOnlyTargetRules Target) : base(Target)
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
			"PhysicsCore",
			"Chaos",
			"GeometryCore",
			"GeometryFramework",
			"Json",
			"JsonUtilities",
			"Slate",
			"SlateCore",
			"UMG",
			"RenderCore",
			"RHI"
		});
	}
}
