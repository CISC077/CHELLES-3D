using UnrealBuildTool;

public class ChellesAmbiance : ModuleRules
{
	public ChellesAmbiance(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Landscape"
		});
	}
}
