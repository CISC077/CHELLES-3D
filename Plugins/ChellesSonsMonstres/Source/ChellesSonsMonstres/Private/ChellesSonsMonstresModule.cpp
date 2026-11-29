// CHELLES 3D - Module du plugin Sons des monstres : pose l'acteur ASonsMonstres au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "SonsMonstres.h"

namespace
{
	/** Console (touche ²) : Chelles.SonsMonstres [Relire|Journal] */
	void CommandeInfo(const TArray<FString>& Args, UWorld* Monde)
	{
		ASonsMonstres* S = ASonsMonstres::Trouver(Monde);
		if (!S)
		{
			UE_LOG(LogTemp, Warning, TEXT("[SonsMonstres] Pas encore en route (lancez une partie)."));
			return;
		}
		if (Args.Num() > 0 && Args[0].Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
		{
			S->RelireReglages();
		}
		S->Info();
	}

	/** Console : Chelles.SonsMonstresTest Zombie|Boss|LoupGarou|Homme|Femme */
	void CommandeTest(const TArray<FString>& Args, UWorld* Monde)
	{
		if (ASonsMonstres* S = ASonsMonstres::Trouver(Monde))
		{
			S->Tester(Args.Num() > 0 ? Args[0] : FString(TEXT("Zombie")));
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeInfo(
		TEXT("Chelles.SonsMonstres"),
		TEXT("Ce que font les sons des monstres (journal). Chelles.SonsMonstres Relire = relit SonsMonstres.txt."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeInfo));

	FAutoConsoleCommandWithWorldAndArgs GCommandeTest(
		TEXT("Chelles.SonsMonstresTest"),
		TEXT("Ecoute tous les sons d'un monstre devant vous : Zombie, Boss, LoupGarou, Homme ou Femme."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeTest));
}

class FChellesSonsMonstresModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesSonsMonstresModule::AuDemarrage);
	}

	virtual void ShutdownModule() override
	{
		FWorldDelegates::OnWorldInitializedActors.Remove(Abonnement);
	}

private:
	static void AuDemarrage(const UWorld::FActorsInitializedParams& Infos)
	{
		UWorld* Monde = Infos.World;
		if (!Monde || !Monde->IsGameWorld() || Monde->GetNetMode() == NM_Client)
		{
			return; // en multijoueur, seul le serveur le cree : il arrive chez les joueurs par le reseau
		}
		if (ASonsMonstres::Trouver(Monde))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<ASonsMonstres>(ASonsMonstres::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesSonsMonstresModule, ChellesSonsMonstres)
