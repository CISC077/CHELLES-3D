// CHELLES 3D - Module du plugin CONSTRUCTION : commande console "Chelles.Construction" (appelee par le bouton CONSTRUCTION du menu)
#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "ConstructionChelles.h"

namespace
{
	void CommandeConstruction(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (Monde)
		{
			AConstructionChelles::Commande(Monde, Arguments);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeConstruction(
		TEXT("Chelles.Construction"),
		TEXT("Mode CONSTRUCTION : 1 = activer, 0 = arreter, Effacer = tout effacer, Stock N = mettre N de chaque materiau, Relire = relire Construction.txt, Info = etat."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeConstruction));
}

IMPLEMENT_MODULE(FDefaultModuleImpl, ChellesConstruction)
