// CHELLES 3D - Module du plugin Vitres cassables : ajoute le gestionnaire au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "VitresChelles.h"

namespace
{
	/** Console (touche ²) : Chelles.Vitres Info | Quoi | Tester | Reparer | Relire | 0 | 1 */
	void CommandeVitres(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<AVitresChelles> It(Monde); It; ++It)
		{
			It->Commande(Arguments);
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeVitres(
		TEXT("Chelles.Vitres"),
		TEXT("Vitres cassables : Info = etat, Quoi = ce que je vise est-il du verre ?, Tester = casser ce que je vise, Reparer = tout reparer, Relire = relire Vitres.txt, 0 = couper, 1 = remettre"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeVitres));
}

class FChellesVitresModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesVitresModule::AuDemarrage);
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
		if (TActorIterator<AVitresChelles>(Monde))
		{
			return; // deja la
		}
		// Un gestionnaire par machine (aussi sur le serveur : il redistribue les tirs aux joueurs)
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<AVitresChelles>(AVitresChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesVitresModule, ChellesVitres)
