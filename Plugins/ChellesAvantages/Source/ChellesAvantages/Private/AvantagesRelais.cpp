// CHELLES 3D - Avantages : relais par joueur
#include "AvantagesChelles.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

ARelaisAvantages::ARelaisAvantages()
{
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	bAlwaysRelevant = false;
	NetUpdateFrequency = 2.f;
	SetReplicatingMovement(false);
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = false;
}

void ARelaisAvantages::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARelaisAvantages, Carte);
	DOREPLIFETIME(ARelaisAvantages, bPuissante);
	DOREPLIFETIME(ARelaisAvantages, Points);
}

AAvantagesChelles* ARelaisAvantages::Gestionnaire() const
{
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AAvantagesChelles> It(W); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ARelaisAvantages::ClientProposer_Implementation(const TArray<uint8>& Cartes, uint8 Puissantes, float Delai)
{
	if (AAvantagesChelles* G = Gestionnaire())
	{
		G->ProposerLocal(Cartes, Puissantes, Delai);
	}
}

void ARelaisAvantages::ClientMouvement_Implementation(float MultVitesse, float MultSaut)
{
	if (AAvantagesChelles* G = Gestionnaire())
	{
		G->MouvementLocal(MultVitesse, MultSaut);
	}
}

void ARelaisAvantages::ClientCarte_Implementation(uint8 LaCarte, bool bEstPuissante, const FString& Annonce)
{
	if (AAvantagesChelles* G = Gestionnaire())
	{
		G->CarteLocale(LaCarte, bEstPuissante, Annonce);
	}
}

void ARelaisAvantages::ServeurChoisir_Implementation(uint8 Index)
{
	if (AAvantagesChelles* G = Gestionnaire())
	{
		G->ChoisirServeur(this, Index);
	}
}
