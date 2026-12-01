// CHELLES 3D - Module du plugin Bus : ajoute au lancement du jeu les 2 navettes (une par sens),
// ou l'acteur "Bus pendant l'invasion" si Navette=Non dans Bus.txt.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"
#include "BusChelles.h"

namespace
{
	ABusChelles* TrouverBus(UWorld* Monde)
	{
		if (!Monde)
		{
			return nullptr;
		}
		for (TActorIterator<ABusChelles> It(Monde); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** Console du jeu : Chelles.Bus = route vide + bus tout de suite, sans attendre l'invasion (pour tester). */
	void CommandeBus(UWorld* Monde)
	{
		ABusChelles* Bus = TrouverBus(Monde);
		if (!Bus || !Bus->EstServeur())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Bus] Seul le serveur (ou le jeu solo) peut lancer le bus."));
			return;
		}
		for (TActorIterator<ABusChelles> It(Monde); It; ++It)
		{
			It->ForcerService(true);
		}
	}

	/** Console : Chelles.BusFin arrete le test (le bus reste si une invasion est en cours). */
	void CommandeBusFin(UWorld* Monde)
	{
		for (TActorIterator<ABusChelles> It(Monde); It; ++It)
		{
			if (It->EstServeur())
			{
				It->ForcerService(false);
			}
		}
	}

	FAutoConsoleCommandWithWorld GCommandeBus(
		TEXT("Chelles.Bus"),
		TEXT("Vide la route et fait rouler le bus tout de suite (test, sans invasion)."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&CommandeBus));

	FAutoConsoleCommandWithWorld GCommandeBusFin(
		TEXT("Chelles.BusFin"),
		TEXT("Arrete le test du bus."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&CommandeBusFin));
}

class FChellesBusModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesBusModule::AuDemarrage);
	}

	virtual void ShutdownModule() override
	{
		FWorldDelegates::OnWorldInitializedActors.Remove(Abonnement);
	}

private:
	static void AuDemarrage(const UWorld::FActorsInitializedParams& Infos)
	{
		UWorld* MondeDuJeu = Infos.World;
		if (!MondeDuJeu || !MondeDuJeu->IsGameWorld())
		{
			return;
		}
		// En multijoueur, seul le serveur cree l'acteur : il arrive ensuite chez les joueurs par le reseau
		if (MondeDuJeu->GetNetMode() == NM_Client)
		{
			return;
		}
		if (TrouverBus(MondeDuJeu))
		{
			return;
		}
		const FReglagesBus& R = ABusChelles::Reglages();
		const int32 Nombre = (R.bNavette && R.bDeuxSens) ? 2 : 1;
		for (int32 Sens = 0; Sens < Nombre; ++Sens)
		{
			ABusChelles* Nouveau = MondeDuJeu->SpawnActorDeferred<ABusChelles>(ABusChelles::StaticClass(), FTransform::Identity,
				nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (Nouveau)
			{
				Nouveau->Sens = (uint8)Sens; // 0 = sens des aiguilles d'une montre, 1 = sens inverse
				UGameplayStatics::FinishSpawningActor(Nouveau, FTransform::Identity);
			}
		}
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesBusModule, ChellesBus)
