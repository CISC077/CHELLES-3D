using UnrealBuildTool;

public class ChellesTourellesCites : ModuleRules
{
	public ChellesTourellesCites(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;

		// Aucune dependance vers les autres plugins Chelles : joueurs et armes sont lus par le nom de leurs variables.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"NavigationSystem"
		});
	}
}
