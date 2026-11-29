// CHELLES 3D - Module du plugin Caisse du temps de jeu : ajoute le gestionnaire au lancement du jeu.
#include "CoreMinimal.h"
#include "CaisseTempsChelles.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

namespace
{
	/** Console (touche au-dessus de Tab) : Chelles.CaisseTemps [Info|Relire|Caisse|Temps N] */
	void CommandeCaisseTemps(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<ACaisseTempsChelles> It(Monde); It; ++It)
		{
			It->Commande(Arguments);
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeCaisseTemps(
		TEXT("Chelles.CaisseTemps"),
		TEXT("Caisse du temps de jeu : Info = etat, Relire = relire CaisseTemps.txt, Caisse = caisse tout de suite (test, en solo), Temps N = mettre le compteur a N minutes (test)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeCaisseTemps));
}

class FChellesCaisseTempsModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesCaisseTempsModule::AuDemarrage);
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
		if (TActorIterator<ACaisseTempsChelles>(Monde))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<ACaisseTempsChelles>(ACaisseTempsChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesCaisseTempsModule, ChellesCaisseTemps)
