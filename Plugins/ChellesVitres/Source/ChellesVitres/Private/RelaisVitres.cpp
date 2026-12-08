// CHELLES 3D - Vitres cassables : relais reseau par joueur
#include "VitresChelles.h"

#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	AVitresChelles* VitresGestionnaire(UWorld* Monde)
	{
		if (Monde)
		{
			for (TActorIterator<AVitresChelles> It(Monde); It; ++It)
			{
				return *It;
			}
		}
		return nullptr;
	}
}

ARelaisVitres::ARelaisVitres()
{
	bReplicates = true;
	bOnlyRelevantToOwner = false;
	bAlwaysRelevant = true;
	NetUpdateFrequency = 2.f;
	SetReplicatingMovement(false);
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = false;
}

void ARelaisVitres::ServeurTir_Implementation(FVector_NetQuantize Debut, FVector_NetQuantize Fin)
{
	// Anti-abus : 25 tirs par seconde au maximum par joueur
	UWorld* W = GetWorld();
	const float Maintenant = W ? W->GetTimeSeconds() : 0.f;
	if (Maintenant - DebutSeconde > 1.f)
	{
		DebutSeconde = Maintenant;
		CoupsSeconde = 0;
	}
	if (++CoupsSeconde > 25)
	{
		return;
	}
	if (AVitresChelles* G = VitresGestionnaire(W))
	{
		G->TirRecuServeur(this, Debut, Fin);
	}
}

void ARelaisVitres::MultiTir_Implementation(FVector_NetQuantize Debut, FVector_NetQuantize Fin, APlayerState* Tireur)
{
	// Le serveur a deja casse la vitre chez lui avant d'envoyer
	if (GetNetMode() != NM_Client)
	{
		return;
	}
	AVitresChelles* G = VitresGestionnaire(GetWorld());
	if (!G || G->EstMonTireur(Tireur))
	{
		return; // mon propre tir : deja fait chez moi
	}
	G->TraiterTir(Debut, Fin, Tireur);
}
