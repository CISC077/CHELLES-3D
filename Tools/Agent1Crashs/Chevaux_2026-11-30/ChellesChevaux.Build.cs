// 30/11/2026 (agent 1) : ajout de Slate / SlateCore. Sans eux, FInputChord (BindKey de ChevalRelais.cpp)
// ne se liait pas (LNK2019) et Unreal refusait de demarrer : "Incompatible or missing module: ChellesChevaux".
using UnrealBuildTool;

public class ChellesChevaux : ModuleRules
{
	public ChellesChevaux(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"Slate",
			"SlateCore"
		});
	}
}
