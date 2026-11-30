// CHELLES 3D - Module du plugin Sons du vol et des pouvoirs : ajoute le gestionnaire au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "SonsPouvoirs.h"

namespace
{
	/** Console (touche ²) : Chelles.SonsPouvoirs [Info|0|1|Relire|Test <cle>] */
	void CommandeSonsPouvoirs(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<ASonsPouvoirs> It(Monde); It; ++It)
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

	FAutoConsoleCommandWithWorldAndArgs GCommandeSonsPouvoirs(
		TEXT("Chelles.SonsPouvoirs"),
		TEXT("Sons du vol et des pouvoirs : Info = etat, 0 = couper, 1 = remettre, Relire = relire SonsPouvoirs.txt, Test Vol.Decollage = ecouter un son"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeSonsPouvoirs));
}

class FChellesSonsPouvoirsModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesSonsPouvoirsModule::AuDemarrage);
	}

	virtual void ShutdownModule() override
	{
		FWorldDelegates::OnWorldInitializedActors.Remove(Abonnement);
	}

private:
	static void AuDemarrage(const UWorld::FActorsInitializedParams& Infos)
	{
		UWorld* Monde = Infos.World;
		if (!Monde || !Monde->IsGameWorld() || Monde->GetNetMode() == NM_DedicatedServer)
		{
			return; // un serveur sans ecran n'entend rien : inutile
		}
		if (TActorIterator<ASonsPouvoirs>(Monde))
		{
			return; // deja la
		}
		// Un gestionnaire par machine : il regarde ce que tout le monde fait (vol, tirs, pouvoirs) et joue les sons chez soi
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<ASonsPouvoirs>(ASonsPouvoirs::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesSonsPouvoirsModule, ChellesSonsPouvoirs)
