// CHELLES 3D - Module du plugin Soutien : ajoute le gestionnaire au lancement du jeu.
#include "CoreMinimal.h"
#include "SoutienChelles.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

namespace
{
	/** Console (touche au-dessus de Tab) : Chelles.Soutien [Info|Relire|Test] */
	void CommandeSoutien(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<ASoutienChelles> It(Monde); It; ++It)
		{
			It->Commande(Arguments);
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeSoutien(
		TEXT("Chelles.Soutien"),
		TEXT("Soutien (RUBIX d'equipe) : Info = compteurs de chaque joueur, Relire = relire Soutien.txt, Test = faire comme si tu avais soigne un ami"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeSoutien));
}

class FChellesSoutienModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesSoutienModule::AuDemarrage);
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
		if (TActorIterator<ASoutienChelles>(Monde))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<ASoutienChelles>(ASoutienChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesSoutienModule, ChellesSoutien)
