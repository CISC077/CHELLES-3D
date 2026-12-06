// CHELLES 3D - Module du plugin Vol des heros : ajoute le gestionnaire au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "VolHeros.h"

namespace
{
	/** Console (touche ²) : Chelles.VolHeros [Info|0|1|Relire|Fonctions] */
	void CommandeVolHeros(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (AVolHeros* Gestion = AVolHeros::Trouver(Monde))
		{
			Gestion->Commande(Arguments);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeVolHeros(
		TEXT("Chelles.VolHeros"),
		TEXT("Vol des heros (pack SuperheroFlight pour tous) : Info = etat, 0 = couper, 1 = remettre, Relire = relire VolHeros.txt, Fonctions = liste des fonctions du pack dans le journal"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeVolHeros));
}

class FChellesVolHerosModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesVolHerosModule::AuDemarrage);
	}

	virtual void ShutdownModule() override
	{
		FWorldDelegates::OnWorldInitializedActors.Remove(Abonnement);
	}

private:
	static void AuDemarrage(const UWorld::FActorsInitializedParams& Infos)
	{
		UWorld* Monde = Infos.World;
		if (!Monde || !Monde->IsGameWorld() || AVolHeros::Trouver(Monde))
		{
			return;
		}
		// Un gestionnaire par machine (serveur et joueurs) : non replique, chacun gere ce qu'il voit
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<AVolHeros>(AVolHeros::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesVolHerosModule, ChellesVolHeros)
