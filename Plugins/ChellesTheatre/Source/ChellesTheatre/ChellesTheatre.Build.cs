using UnrealBuildTool;

public class ChellesTheatre : ModuleRules
{
	public ChellesTheatre(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Projects"
		});
	}
}
