using UnrealBuildTool;

public class CarGame : ModuleRules
{
	public CarGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "AudioMixer", "ProceduralMeshComponent", "ImageCore"
		});
	}
}
