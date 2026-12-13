// CHELLES 3D - Module du plugin Scientifiques infectes : ajoute le "chef des infectes" au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "InfectesChelles.h"

namespace
{
	AInfectesChef* TrouverChef(UWorld* Monde)
	{
		if (!Monde)
		{
			return nullptr;
		}
		for (TActorIterator<AInfectesChef> It(Monde); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	APawn* PremierJoueur(UWorld* Monde)
	{
		APlayerController* PC = Monde ? Monde->GetFirstPlayerController() : nullptr;
		return PC ? PC->GetPawn() : nullptr;
	}

	/** Console (touche sous Echap) : Chelles.Infecte [Poursuite] fait venir un scientifique infecte a 12-25 m. */
	void CommandeInfecte(const TArray<FString>& Args, UWorld* Monde)
	{
		AInfectesChef* Chef = TrouverChef(Monde);
		if (!Chef || !Chef->EstServeur())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Infectes] Seul le serveur (ou le jeu solo) peut faire venir un infecte."));
			return;
		}
		const bool bPoursuite = Args.Num() > 0 && Args[0].StartsWith(TEXT("P"), ESearchCase::IgnoreCase);
		Chef->ForcerApparition(PremierJoueur(Monde), bPoursuite);
	}

	void CommandeInfo(const TArray<FString>& Args, UWorld* Monde)
	{
		if (AInfectesChef* Chef = TrouverChef(Monde))
		{
			if (Args.Num() > 0 && Args[0].Equals(TEXT("Relire"), ESearchCase::IgnoreCase) && Chef->EstServeur())
			{
				Chef->RelireReglages();
			}
			Chef->Info();
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeInfecte(
		TEXT("Chelles.Infecte"),
		TEXT("Fait venir un scientifique infecte pres de vous (pour tester). Chelles.Infecte Poursuite = il vous attaque tout de suite."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeInfecte));

	FAutoConsoleCommandWithWorldAndArgs GCommandeInfo(
		TEXT("Chelles.InfectesInfo"),
		TEXT("Entrees, forets et infectes en cours (journal). Chelles.InfectesInfo Relire = relit Infectes.txt."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeInfo));
}

class FChellesInfectesModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesInfectesModule::AuDemarrage);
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
			return; // en multijoueur, seul le serveur le cree : les infectes arrivent chez les joueurs par le reseau
		}
		if (TrouverChef(Monde))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<AInfectesChef>(AInfectesChef::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesInfectesModule, ChellesInfectes)
