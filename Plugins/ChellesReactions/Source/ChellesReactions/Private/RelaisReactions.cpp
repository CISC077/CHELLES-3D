// CHELLES 3D - Reactions aux tirs : relais reseau par joueur
#include "ReactionsChelles.h"

#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	AReactionsChelles* ReactionsGestionnaire(UWorld* Monde)
	{
		if (Monde)
		{
			for (TActorIterator<AReactionsChelles> It(Monde); It; ++It)
			{
				return *It;
			}
		}
		return nullptr;
	}
}

ARelaisReactions::ARelaisReactions()
{
	bReplicates = true;
	// Visible de tout le monde : le serveur s'en sert pour redistribuer les coups a chaque joueur.
	bOnlyRelevantToOwner = false;
	bAlwaysRelevant = true;
	NetUpdateFrequency = 2.f;
	SetReplicatingMovement(false);
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = false;
}

void ARelaisReactions::ServeurImpact_Implementation(const FImpactReaction& Impact)
{
	// Anti-abus : 25 coups par seconde au maximum par joueur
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
	if (AReactionsChelles* G = ReactionsGestionnaire(W))
	{
		G->ImpactRecuServeur(this, Impact);
	}
}

void ARelaisReactions::MultiImpact_Implementation(const FImpactReaction& Impact)
{
	// Le serveur a deja applique le coup chez lui avant de l'envoyer
	if (GetNetMode() != NM_Client)
	{
		return;
	}
	AReactionsChelles* G = ReactionsGestionnaire(GetWorld());
	if (!G)
	{
		return;
	}
	// Mon propre tir : deja applique chez moi au moment du coup de feu
	if (Impact.Origine == ChellesReactions::OrigineTir && G->EstMonTireur(Impact.Tireur))
	{
		return;
	}
	G->AppliquerImpact(Impact);
}
