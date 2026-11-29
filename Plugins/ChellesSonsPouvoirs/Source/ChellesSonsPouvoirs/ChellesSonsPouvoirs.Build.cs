using UnrealBuildTool;

public class ChellesSonsPouvoirs : ModuleRules
{
	public ChellesSonsPouvoirs(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Aucune dependance vers les autres plugins Chelles : tout est lu par le nom (reflexion),
		// le plugin compile et marche meme si ChellesArmes / ChellesPouvoirs / ChellesJetPack sont retires.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine"
		});
	}
}
