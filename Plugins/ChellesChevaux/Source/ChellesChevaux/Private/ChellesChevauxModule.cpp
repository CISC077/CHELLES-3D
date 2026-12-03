// CHELLES 3D - Module du plugin Chevaux : ajoute le "chef des chevaux" au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "ChevauxChelles.h"

namespace
{
	AChevauxChef* TrouverChef(UWorld* Monde)
	{
		if (!Monde)
		{
			return nullptr;
		}
		for (TActorIterator<AChevauxChef> It(Monde); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** Console (touche ²) : Chelles.Chevaux = liste des chevaux dans le journal. Chelles.Chevaux Relire = relit Chevaux.txt */
	void CommandeInfo(const TArray<FString>& Args, UWorld* Monde)
	{
		if (AChevauxChef* Chef = TrouverChef(Monde))
		{
			if (Args.Num() > 0 && Args[0].Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
			{
				Chef->Relire();
			}
			Chef->Info();
		}
	}

	/** Console : Chelles.ChevalIci = le cheval libre le plus proche vient devant vous (pour tester). */
	void CommandeIci(const TArray<FString>& Args, UWorld* Monde)
	{
		AChevauxChef* Chef = TrouverChef(Monde);
		APlayerController* PC = Monde ? Monde->GetFirstPlayerController() : nullptr;
		if (!Chef || !Chef->EstServeur() || !PC)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Seul le serveur (ou le jeu solo) peut faire venir un cheval."));
			return;
		}
		Chef->AmenerPres(PC->GetPawn());
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeInfo(
		TEXT("Chelles.Chevaux"),
		TEXT("Liste des chevaux et des zones vertes (journal). Chelles.Chevaux Relire = relit Chevaux.txt."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeInfo));

	FAutoConsoleCommandWithWorldAndArgs GCommandeIci(
		TEXT("Chelles.ChevalIci"),
		TEXT("Le cheval libre le plus proche vient devant vous (pour tester la touche E)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeIci));
}

class FChellesChevauxModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesChevauxModule::AuDemarrage);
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
		if (TrouverChef(Monde))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<AChevauxChef>(AChevauxChef::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesChevauxModule, ChellesChevaux)
