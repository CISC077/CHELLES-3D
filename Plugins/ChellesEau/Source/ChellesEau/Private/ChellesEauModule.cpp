// CHELLES 3D - Module Eau vivante : pose le gestionnaire au lancement de chaque map de jeu + commande console.
#include "CoreMinimal.h"
#include "EauChelles.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

namespace
{
	/** Console (touche ²) : Chelles.Eau [Info|Objet sorte|Aller|Lac|Relire|Vitesse N|Vider] */
	void CommandeEau(const TArray<FString>& Arguments, UWorld* Monde, FOutputDevice& Sortie)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<AEauChelles> It(Monde); It; ++It)
		{
			It->Commande(Arguments, Sortie);
			return;
		}
		Sortie.Log(TEXT("[Eau] pas de gestionnaire d'eau dans cette map (lancez la partie d'abord)."));
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice GCommandeEau(
		TEXT("Chelles.Eau"),
		TEXT("Eau vivante : Info, Objet [caisse|ballon|rondin|bouee], Aller (bord de la riviere), Lac, Relire (Eau.txt), Vitesse N (cm/s), Vider"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&CommandeEau));
}

class FChellesEauModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesEauModule::AuDemarrage);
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
		if (TActorIterator<AEauChelles>(Monde))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<AEauChelles>(AEauChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesEauModule, ChellesEau)
