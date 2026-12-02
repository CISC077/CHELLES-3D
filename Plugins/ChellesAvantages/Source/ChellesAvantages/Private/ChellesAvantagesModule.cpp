// CHELLES 3D - Module du plugin Avantages : ajoute le gestionnaire au lancement du jeu.
#include "CoreMinimal.h"
#include "AvantagesChelles.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

namespace
{
	/** Console (touche au-dessus de Tab) : Chelles.Avantages [Info|Relire|Tirage|Points N] */
	void CommandeAvantages(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<AAvantagesChelles> It(Monde); It; ++It)
		{
			It->Commande(Arguments);
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeAvantages(
		TEXT("Chelles.Avantages"),
		TEXT("Cartes d avantages : Info = carte en cours, Relire = relire Avantages.txt, Tirage = nouvelles cartes (test), Points N = points de compensation (test)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeAvantages));
}

class FChellesAvantagesModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesAvantagesModule::AuDemarrage);
	}

	virtual void ShutdownModule() override
	{
		FWorldDelegates::OnWorldInitializedActors.Remove(Abonnement);
	}

private:
	static void AuDemarrage(const UWorld::FActorsInitializedParams& Infos)
	{
		UWorld* Monde = Infos.World;
		if (!Monde || !Monde->IsGameWorld())
		{
			return;
		}
		if (TActorIterator<AAvantagesChelles>(Monde))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<AAvantagesChelles>(AAvantagesChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesAvantagesModule, ChellesAvantages)
