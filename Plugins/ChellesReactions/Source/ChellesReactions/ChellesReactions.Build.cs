using UnrealBuildTool;

public class ChellesReactions : ModuleRules
{
	public ChellesReactions(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Aucune dependance vers les autres plugins Chelles : passants, voitures et armes sont reconnus par le nom
		// de leur classe (reflexion). Le plugin compile et marche meme si un autre plugin est retire.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore"
		});
	}
}
