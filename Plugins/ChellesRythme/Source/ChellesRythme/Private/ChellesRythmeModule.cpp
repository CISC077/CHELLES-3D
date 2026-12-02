// CHELLES 3D - Module du plugin Rythme : ajoute le gestionnaire au lancement du jeu.
#include "CoreMinimal.h"
#include "RythmeChelles.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

namespace
{
	/** Console (touche au-dessus de Tab) : Chelles.Rythme [Info|Relire|Bilan|Largage|Brouillard|Adrenaline] */
	void CommandeRythme(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<ARythmeChelles> It(Monde); It; ++It)
		{
			It->Commande(Arguments);
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeRythme(
		TEXT("Chelles.Rythme"),
		TEXT("Rythme : Info, Relire = relire Rythme.txt, Bilan = afficher le bilan, Largage / Brouillard / Adrenaline = lancer un evenement (test, serveur)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeRythme));
}

class FChellesRythmeModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesRythmeModule::AuDemarrage);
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
		if (TActorIterator<ARythmeChelles>(Monde))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<ARythmeChelles>(ARythmeChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesRythmeModule, ChellesRythme)
