// CHELLES 3D - Module du plugin Loup-Garou : ajoute le "chef des loups-garous" au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "LoupGarouChelles.h"

namespace
{
	ALoupGarouChef* TrouverChef(UWorld* Monde)
	{
		if (!Monde)
		{
			return nullptr;
		}
		for (TActorIterator<ALoupGarouChef> It(Monde); It; ++It)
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

	/** Console (touche ²) : Chelles.LoupGarou [Poursuite] fait venir un loup-garou a 12-25 m (meme le jour). */
	void CommandeLoup(const TArray<FString>& Args, UWorld* Monde)
	{
		ALoupGarouChef* Chef = TrouverChef(Monde);
		if (!Chef || !Chef->EstServeur())
		{
			UE_LOG(LogTemp, Warning, TEXT("[LoupGarou] Seul le serveur (ou le jeu solo) peut faire venir le loup-garou."));
			return;
		}
		const bool bPoursuite = Args.Num() > 0 && Args[0].StartsWith(TEXT("P"), ESearchCase::IgnoreCase);
		Chef->ForcerApparition(PremierJoueur(Monde), bPoursuite);
	}

	/** Console : Chelles.LoupGarouPleineLune Oui|Non|Auto */
	void CommandeLune(const TArray<FString>& Args, UWorld* Monde)
	{
		ALoupGarouChef* Chef = TrouverChef(Monde);
		if (!Chef || !Chef->EstServeur())
		{
			return;
		}
		int32 Mode = -1;
		if (Args.Num() > 0)
		{
			if (Args[0].Equals(TEXT("Oui"), ESearchCase::IgnoreCase)) Mode = 1;
			else if (Args[0].Equals(TEXT("Non"), ESearchCase::IgnoreCase)) Mode = 0;
		}
		Chef->ForcerPleineLune(Mode);
		UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Pleine lune : %s (pour les prochains loups)."), Mode == 1 ? TEXT("OUI") : Mode == 0 ? TEXT("NON") : TEXT("calendrier"));
	}

	void CommandeInfo(const TArray<FString>& Args, UWorld* Monde)
	{
		if (ALoupGarouChef* Chef = TrouverChef(Monde))
		{
			if (Args.Num() > 0 && Args[0].Equals(TEXT("Relire"), ESearchCase::IgnoreCase) && Chef->EstServeur())
			{
				Chef->RelireReglages();
			}
			Chef->Info();
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeLoup(
		TEXT("Chelles.LoupGarou"),
		TEXT("Fait venir un loup-garou pres de vous (pour tester). Chelles.LoupGarou Poursuite = il vous attaque tout de suite."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeLoup));

	FAutoConsoleCommandWithWorldAndArgs GCommandeLune(
		TEXT("Chelles.LoupGarouPleineLune"),
		TEXT("Oui / Non / Auto : force la pleine lune pour tester."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeLune));

	FAutoConsoleCommandWithWorldAndArgs GCommandeInfo(
		TEXT("Chelles.LoupGarouInfo"),
		TEXT("Heure, lune, repaires et loups-garous en cours (journal). Chelles.LoupGarouInfo Relire = relit LoupGarou.txt."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeInfo));
}

class FChellesLoupGarouModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesLoupGarouModule::AuDemarrage);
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
		Monde->SpawnActor<ALoupGarouChef>(ALoupGarouChef::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesLoupGarouModule, ChellesLoupGarou)
