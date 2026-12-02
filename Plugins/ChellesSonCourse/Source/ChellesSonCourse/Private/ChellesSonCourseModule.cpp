// CHELLES 3D - Module du plugin Son de course : ajoute le gestionnaire au lancement du jeu.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "SonCourse.h"

namespace
{
	/** Console (touche ²) : Chelles.SonCourse [0|1|Info|Relire] */
	void CommandeSonCourse(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<ASonCourseChelles> It(Monde); It; ++It)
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

	FAutoConsoleCommandWithWorldAndArgs GCommandeSonCourse(
		TEXT("Chelles.SonCourse"),
		TEXT("Son de course des voitures conduites : Info = etat, 0 = couper, 1 = remettre, Relire = relire SonCourse.txt"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeSonCourse));
}

class FChellesSonCourseModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Abonnement = FWorldDelegates::OnWorldInitializedActors.AddStatic(&FChellesSonCourseModule::AuDemarrage);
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
		if (TActorIterator<ASonCourseChelles>(Monde))
		{
			return; // deja la
		}
		// Un gestionnaire par machine 
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Monde->SpawnActor<ASonCourseChelles>(ASonCourseChelles::StaticClass(), FTransform::Identity, Params);
	}

	FDelegateHandle Abonnement;
};

IMPLEMENT_MODULE(FChellesSonCourseModule, ChellesSonCourse)
