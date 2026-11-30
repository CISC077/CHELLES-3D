// CHELLES 3D - Module du plugin Ambiance : ajoute le gestionnaire des sons d'ambiance au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "AmbianceChelles.h"

namespace
{
	/** Console (touche ²) : Chelles.Ambiance [0|1|Info|Jour|Nuit|Neige|Zombie|Auto|Relire|Rafale] */
	void CommandeAmbiance(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<AAmbianceChelles> It(Monde); It; ++It)
		{
			It->Commande(Arguments);
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeAmbiance(
		TEXT("Chelles.Ambiance"),
		TEXT("Sons d'ambiance : 0 = couper, 1 = remettre, Info = etat, Jour/Nuit/Neige/Zombie = ecouter ce cas, Auto = normal, Relire = relire Ambiance.txt, Rafale = coup de vent tout de suite"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeAmbiance));
}

class FChellesAmbianceModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesAmbianceModule::AuDemarrage);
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
		// Un serveur sans ecran n'entend rien ; chaque joueur a sa propre ambiance (pas de reseau)
		if (Monde->GetNetMode() == NM_DedicatedServer)
		{
			return;
		}
		if (TActorIterator<AAmbianceChelles>(Monde))
		{
			return; // deja la
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<AAmbianceChelles>(AAmbianceChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesAmbianceModule, ChellesAmbiance)
