// CHELLES 3D - Caisse du temps de jeu : relais par joueur
#include "CaisseTempsChelles.h"

#include "Engine/World.h"
#include "EngineUtils.h"

ARelaisCaisseTemps::ARelaisCaisseTemps()
{
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	bAlwaysRelevant = false;
	NetUpdateFrequency = 1.f;
	SetReplicatingMovement(false);
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = false;
}

ACaisseTempsChelles* ARelaisCaisseTemps::Gestionnaire() const
{
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<ACaisseTempsChelles> It(W); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ARelaisCaisseTemps::ServeurDemanderCaisse_Implementation(int32 Numero, bool bTest)
{
	if (ACaisseTempsChelles* G = Gestionnaire())
	{
		G->DemanderCaisseServeur(this, Numero, bTest);
	}
}

void ARelaisCaisseTemps::ClientCaisseArrivee_Implementation(uint8 Rarete, bool bRappel)
{
	if (ACaisseTempsChelles* G = Gestionnaire())
	{
		G->CaisseArriveeLocale(Rarete, bRappel);
	}
}

void ARelaisCaisseTemps::ClientRecompense_Implementation(uint8 Rarete, int32 Pieces, int32 XP, const FString& Texte)
{
	if (ACaisseTempsChelles* G = Gestionnaire())
	{
		G->RecompenseLocale(Rarete, Pieces, XP, Texte);
	}
}
