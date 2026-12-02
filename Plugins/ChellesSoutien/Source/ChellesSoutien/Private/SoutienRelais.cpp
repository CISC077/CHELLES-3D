// CHELLES 3D - Soutien : relais par joueur et repere d'ennemi marque
#include "SoutienChelles.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

// =====================================================================================================
// Relais
// =====================================================================================================

ARelaisSoutien::ARelaisSoutien()
{
	bReplicates = true;
	bAlwaysRelevant = true;       // les compteurs de chacun serviront a l'ecran de fin de manche
	bOnlyRelevantToOwner = false;
	NetUpdateFrequency = 1.f;
	SetReplicatingMovement(false);
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = false;
	Compteurs.Init(0, EGesteSoutien::Autre + 1);
}

void ARelaisSoutien::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARelaisSoutien, Nom);
	DOREPLIFETIME(ARelaisSoutien, Compteurs);
	DOREPLIFETIME(ARelaisSoutien, RubixSoutien);
	DOREPLIFETIME(ARelaisSoutien, bSurObjectif);
}

ASoutienChelles* ARelaisSoutien::Gestionnaire() const
{
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<ASoutienChelles> It(W); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ARelaisSoutien::ServeurMarquer_Implementation(AActor* Cible)
{
	if (ASoutienChelles* G = Gestionnaire())
	{
		G->MarquerServeur(this, Cible);
	}
}

void ARelaisSoutien::ClientSoutien_Implementation(uint8 Geste, int32 Rubix, const FString& Detail)
{
	if (ASoutienChelles* G = Gestionnaire())
	{
		G->SoutienLocal(Geste, Rubix, Detail);
	}
}

// =====================================================================================================
// Repere
// =====================================================================================================

AMarqueSoutien::AMarqueSoutien()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	NetUpdateFrequency = 2.f;
	SetReplicatingMovement(false);
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = false;
}

void AMarqueSoutien::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMarqueSoutien, Cible);
	DOREPLIFETIME(AMarqueSoutien, NomMarqueur);
}

void AMarqueSoutien::Ecouter(AActor* Ennemi)
{
	Cible = Ennemi;
	if (IsValid(Ennemi))
	{
		Ennemi->OnTakeAnyDamage.AddUniqueDynamic(this, &AMarqueSoutien::QuandTouche);
	}
}

void AMarqueSoutien::EndPlay(const EEndPlayReason::Type Raison)
{
	if (IsValid(Cible))
	{
		Cible->OnTakeAnyDamage.RemoveDynamic(this, &AMarqueSoutien::QuandTouche);
	}
	Super::EndPlay(Raison);
}

void AMarqueSoutien::QuandTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur)
{
	if (Degats <= 0.f)
	{
		return;
	}
	// l'auteur du coup : le controleur, sinon celui qui a lance le projectile / porte l'arme
	AController* Tireur = Auteur;
	if (!Tireur && Causeur)
	{
		Tireur = Causeur->GetInstigatorController();
		if (!Tireur)
		{
			if (const APawn* Porteur = Cast<APawn>(Causeur->GetOwner()))
			{
				Tireur = Porteur->GetController();
			}
		}
	}
	if (Tireur && Tireur->IsPlayerController())
	{
		DernierTireur = Tireur;
		if (UWorld* W = GetWorld())
		{
			HeureCoup = W->GetTimeSeconds();
		}
	}
}
