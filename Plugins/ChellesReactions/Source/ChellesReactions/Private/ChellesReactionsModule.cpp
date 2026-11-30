// CHELLES 3D - Module du plugin Reactions aux tirs : ajoute le gestionnaire au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "ReactionsChelles.h"

namespace
{
	/** Console (touche ²) : Chelles.Reactions Info | Relire | 0 | 1 | Passant | Voiture */
	void CommandeReactions(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<AReactionsChelles> It(Monde); It; ++It)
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

	FAutoConsoleCommandWithWorldAndArgs GCommandeReactions(
		TEXT("Chelles.Reactions"),
		TEXT("Reactions aux tirs : Info = etat, 0 = couper, 1 = remettre, Relire = relire Reactions.txt, Passant = faire tomber le passant le plus proche, Voiture = toucher la voiture la plus proche"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeReactions));
}

class FChellesReactionsModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesReactionsModule::AuDemarrage);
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
		if (TActorIterator<AReactionsChelles>(Monde))
		{
			return; // deja la
		}
		// Un gestionnaire par machine (aussi sur le serveur : il redistribue les coups aux joueurs)
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<AReactionsChelles>(AReactionsChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesReactionsModule, ChellesReactions)
