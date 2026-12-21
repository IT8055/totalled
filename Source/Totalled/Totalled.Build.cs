using UnrealBuildTool;

public class Totalled : ModuleRules
{
	public Totalled(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Every source file is compiled on its own. With unity builds the build tool regroups the files
		// depending on which ones git reports as changed, and file-local helpers of the same name then clash.
		bUseUnity = false;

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
			"RHI",
			// Only for -TotalledOptionsTest, which records the game's output to check the volume settings.
			"AudioMixer",
			// Only for -TotalledOptionsTest, which presses buttons as the player's controller would.
			"ApplicationCore"
		});
	}
}
