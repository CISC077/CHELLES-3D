using UnrealBuildTool;

public class ChellesVolHeros : ModuleRules
{
	public ChellesVolHeros(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Aucune dependance vers les autres plugins Chelles ni vers le pack SuperheroFlight :
		// tout est trouve par le nom (chemins des assets + reflexion), comme ChellesSonsPouvoirs.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore"
		});
	}
}
