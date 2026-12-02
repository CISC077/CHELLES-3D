// CHELLES 3D - Module du plugin Tourelles des cites : pose le gestionnaire au lancement du jeu + console.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "TourellesCites.h"

namespace
{
	/**
	 * Console du jeu (touche ²) :
	 *   Chelles.Tourelles Info        -> nombre de tourelles, la plus proche
	 *   Chelles.Tourelles Ici         -> pose une tourelle devant soi ET l'ajoute a Tourelles.txt (Place=...)
	 *   Chelles.Tourelles Retirer     -> enleve pour de bon la tourelle la plus proche (ajoute Interdit=...)
	 *   Chelles.Tourelles Boum        -> fait exploser la plus proche (test)
	 *   Chelles.Tourelles Reparer     -> remet la plus proche a neuf
	 *   Chelles.Tourelles Rechercher  -> refait la recherche des grandes cites
	 *   Chelles.Tourelles Liste       -> liste dans le journal
	 *   Chelles.Tourelles Relire      -> relit Tourelles.txt
	 */
	void CommandeTourellesCites(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<AGestionTourellesCites> It(Monde); It; ++It)
		{
			TArray<FString> Args = Arguments;
			if (Args.Num() == 0)
			{
				Args.Add(TEXT("Info"));
			}
			It->Commande(Args);
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeTourellesCites(
		TEXT("Chelles.Tourelles"),
		TEXT("Tourelles des cites : Info | Ici | Retirer | Boum | Reparer | Rechercher | Liste | Relire"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeTourellesCites));
}

class FChellesTourellesCitesModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesTourellesCitesModule::AuDemarrage);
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
		if (TActorIterator<AGestionTourellesCites>(Monde))
		{
			return; // deja la
		}
		// Un gestionnaire par machine : le serveur (ou le solo) pose les tourelles, chaque joueur signale ses tirs
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<AGestionTourellesCites>(AGestionTourellesCites::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesTourellesCitesModule, ChellesTourellesCites)
