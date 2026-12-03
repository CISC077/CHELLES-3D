// CHELLES 3D - Module du plugin Theatre : ajoute l'ambiance de theatre au lancement de la partie.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "TheatreChelles.h"

namespace
{
	/** Console (touche ²) : Chelles.Theatre [Info|0|1|Relire|Suivant|Applaudir|Coups|Entracte|Ici] */
	void CommandeTheatre(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<ATheatreChelles> It(Monde); It; ++It)
		{
			It->Commande(Arguments);
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeTheatre(
		TEXT("Chelles.Theatre"),
		TEXT("Theatre : Info = etat, 0 = couper, 1 = remettre, Relire = relire Theatre.txt, Suivant = musique suivante, Applaudir, Coups = les trois coups, Entracte, Ici = deplacer le theatre a ma position"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeTheatre));
}

class FChellesTheatreModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesTheatreModule::AuDemarrage);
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
		// Un serveur sans ecran n'entend rien ; chaque joueur a son propre theatre (pas de reseau)
		if (Monde->GetNetMode() == NM_DedicatedServer)
		{
			return;
		}
		if (TActorIterator<ATheatreChelles>(Monde))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<ATheatreChelles>(ATheatreChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesTheatreModule, ChellesTheatre)
