// CHELLES 3D - Module du plugin Fetes : ajoute les evenements du calendrier au lancement de chaque partie (rien dans la map).
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "FetesChelles.h"
#include "FetesRelais.h"

namespace
{
	/** Console (touche ²) : Chelles.Fetes [Info|Mois|Noel|Halloween|Juillet|Musique|Non|Auto|Feux|PoserScene|RetirerScene|Relire] */
	void CommandeFetes(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<AFetesChelles> It(Monde); It; ++It)
		{
			It->Commande(Arguments);
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeFetes(
		TEXT("Chelles.Fetes"),
		TEXT("Fetes du calendrier : Info, Mois (calendrier), Noel, Halloween, Juillet, Musique, Non, Auto (selon la date), Feux (feu d'artifice maintenant), PoserScene, RetirerScene, Relire"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeFetes));
}

class FChellesFetesModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesFetesModule::AuDemarrage);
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
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// Serveur (ou solo) : un relais par joueur pour les bonus de vie de Noel (buches, chocolat chaud)
		if (Monde->GetNetMode() != NM_Client && !TActorIterator<AFetesServeur>(Monde))
		{
			Monde->SpawnActor<AFetesServeur>(AFetesServeur::StaticClass(), FTransform::Identity, Params);
		}
		// Le decor de fete : pas sur un serveur dedie, chaque joueur voit la fete de son PC (decor sans collision).
		if (Monde->GetNetMode() == NM_DedicatedServer)
		{
			return;
		}
		if (TActorIterator<AFetesChelles>(Monde))
		{
			return; // deja la
		}
		Monde->SpawnActor<AFetesChelles>(AFetesChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesFetesModule, ChellesFetes)
