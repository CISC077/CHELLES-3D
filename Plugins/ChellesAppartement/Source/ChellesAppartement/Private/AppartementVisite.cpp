// CHELLES 3D - Visites entre amis (29/11/2026) : en multijoueur, un joueur rentre chez lui (F1), marche sur la dalle
// orange VISITER UN AMI, choisit un appartement dont la porte est ouverte, et il y est teleporte.
// Le serveur envoie alors cet appartement (murs, meubles, coupes) a ce visiteur seulement.
// Porte SORTIE de l'ami = retour dans son propre appartement ; F1 = retour dans le quartier.
#include "AppartementChelles.h"
#include "AppartementPiece.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

using namespace ChellesAppart;
using namespace ChellesAppartPiece;

// ===================================================================================
//  Qui recoit l'appartement, qui le voit
// ===================================================================================

bool AAppartementJoueur::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
{
	const AActor* Proprio = GetOwner();
	if (Proprio && (RealViewer == Proprio || ViewTarget == Proprio))
	{
		return true;
	}
	const APlayerController* PC = Cast<APlayerController>(RealViewer);
	return PC && PC->PlayerState && Visiteurs.Contains(PC->PlayerState);
}

bool AAppartementJoueur::EstVisiteurLocal() const
{
	if (Visiteurs.Num() == 0 || !GetWorld())
	{
		return false;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (PC && PC->IsLocalController() && PC->PlayerState && Visiteurs.Contains(PC->PlayerState))
		{
			return true;
		}
	}
	return false;
}

AAppartementJoueur* AAppartementJoueur::Hote() const
{
	if (VisiteChez == INDEX_NONE || !GetWorld())
	{
		return nullptr;
	}
	if (HoteCache.IsValid() && HoteCache->Numero == VisiteChez && HoteCache.Get() != this)
	{
		return HoteCache.Get();
	}
	for (TActorIterator<AAppartementJoueur> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->Numero == VisiteChez)
		{
			HoteCache = *It;
			return *It;
		}
	}
	return nullptr;
}

bool AAppartementJoueur::DansPiece(const FVector& Monde, float Marge) const
{
	const FVector L = GetActorTransform().InverseTransformPosition(Monde);
	return FMath::Abs(L.X) < Longueur * 0.5f + Marge && FMath::Abs(L.Y) < Largeur * 0.5f + Marge
		&& L.Z > -Marge && L.Z < HauteurPiece + Marge;
}

bool AAppartementJoueur::TeleporterArrivee(APawn* Pion) const
{
	if (!Pion || !bConstruit)
	{
		return false;
	}
	ACharacter* Perso = Cast<ACharacter>(Pion);
	const float DemiHauteur = Perso && Perso->GetCapsuleComponent() ? Perso->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 100.f;
	const FVector Lieu = GetActorTransform().TransformPosition(FVector(ArriveeX, ArriveeY, DemiHauteur + 10.f));
	const FRotator Regard(0.f, GetActorRotation().Yaw, 0.f);
	if (!Pion->TeleportTo(Lieu, Regard, false, false) && !Pion->TeleportTo(Lieu, Regard, false, true))
	{
		return false;
	}
	if (UCharacterMovementComponent* Marche = Perso ? Perso->GetCharacterMovement() : nullptr)
	{
		Marche->StopMovementImmediately();
		Marche->SetMovementMode(MOVE_Falling); // il se pose sur le parquet
	}
	if (APlayerController* PC = Cast<APlayerController>(Pion->GetController()))
	{
		PC->ClientSetRotation(Regard, true);
	}
	return true;
}

// ===================================================================================
//  Serveur : aller chez un ami, revenir
// ===================================================================================

void AAppartementJoueur::ServeurVisiter_Implementation(int32 NumeroAmi)
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	APawn* Pion = PionDedans.Get();
	if (!ReglagesMeubles().bVisites || !PC || VisiteChez != INDEX_NONE)
	{
		return;
	}
	if (!bDedans || !Pion || Pion != PC->GetPawn())
	{
		ClientMessage(TEXT("Rentre d'abord chez toi (F1) pour aller visiter un ami."));
		return;
	}
	AAppartementJoueur* Ami = nullptr;
	for (TActorIterator<AAppartementJoueur> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->Numero == NumeroAmi)
		{
			Ami = *It;
			break;
		}
	}
	if (!Ami || !Ami->bConstruit)
	{
		ClientMessage(TEXT("Ce joueur n'est plus connecté."));
		return;
	}
	if (!Ami->bPorteOuverte)
	{
		ClientMessage(FString::Printf(TEXT("La porte de %s est fermée."), Ami->NomProprio.IsEmpty() ? TEXT("ce joueur") : *Ami->NomProprio));
		return;
	}
	// D'abord la liste des visiteurs : l'appartement de l'ami part vers ce joueur pendant la teleportation
	if (APlayerState* PS = PC->PlayerState)
	{
		Ami->Visiteurs.AddUnique(PS);
		Ami->ForceNetUpdate();
	}
	if (!Ami->TeleporterArrivee(Pion))
	{
		if (PC->PlayerState)
		{
			Ami->Visiteurs.Remove(PC->PlayerState);
		}
		ClientMessage(TEXT("Impossible d'aller chez ton ami pour le moment."));
		return;
	}
	bDedans = false;
	PionDedans.Reset();
	VisiteChez = NumeroAmi;
	HoteCache = Ami;
	PionVisite = Pion;
	ForceNetUpdate();
	const FString Moi = PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString(TEXT("Un joueur"));
	Ami->ClientMessage(FString::Printf(TEXT("%s visite ton appartement !"), *Moi));
	UE_LOG(LogTemp, Log, TEXT("[Appartement] %s visite l'appartement %d."), *Moi, NumeroAmi);
	if (GetNetMode() != NM_Client)
	{
		QuandDedans();
		QuandVisite();
		Ami->QuandVisiteurs();
	}
}

void AAppartementJoueur::ServeurRentrerChezMoi_Implementation()
{
	if (VisiteChez != INDEX_NONE)
	{
		FinVisiteServeur(FinChezMoi);
	}
}

void AAppartementJoueur::FinVisiteServeur(uint8 Ou)
{
	if (VisiteChez == INDEX_NONE)
	{
		return;
	}
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (AAppartementJoueur* Ami = Hote())
	{
		if (PC && PC->PlayerState)
		{
			Ami->Visiteurs.Remove(PC->PlayerState);
		}
		Ami->Visiteurs.Remove(nullptr);
		Ami->ForceNetUpdate();
		if (GetNetMode() != NM_Client)
		{
			Ami->QuandVisiteurs();
		}
	}
	APawn* Pion = PionVisite.Get();
	VisiteChez = INDEX_NONE;
	HoteCache.Reset();
	PionVisite.Reset();
	const bool bPionOk = Pion && PC && Pion == PC->GetPawn();
	if (Ou == FinChezMoi && bPionOk && TeleporterArrivee(Pion))
	{
		PionDedans = Pion;
		bDedans = true;
	}
	else if (Ou != FinSurPlace && bPionOk)
	{
		// Retour a l'endroit du quartier d'ou il etait rentre chez lui
		if (!Pion->TeleportTo(RetourLieu, RetourRotation, false, false))
		{
			Pion->TeleportTo(RetourLieu, RetourRotation, false, true);
		}
		if (ACharacter* Perso = Cast<ACharacter>(Pion))
		{
			if (UCharacterMovementComponent* Marche = Perso->GetCharacterMovement())
			{
				Marche->StopMovementImmediately();
				Marche->SetMovementMode(RetourMarche == uint8(MOVE_Flying) ? MOVE_Flying : MOVE_Falling);
			}
		}
		PC->ClientSetRotation(RetourRotation, true);
	}
	ForceNetUpdate();
	if (GetNetMode() != NM_Client)
	{
		QuandVisite();
		QuandDedans();
	}
}

void AAppartementJoueur::TickVisiteServeur()
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	AAppartementJoueur* Ami = Hote();
	if (!PC || !Ami)
	{
		FinVisiteServeur(FinDansLaRue); // l'ami a quitte la partie : retour dans le quartier
		return;
	}
	APawn* Pion = PionVisite.Get();
	APawn* Actuel = PC->GetPawn();
	if (Actuel && Actuel != Pion && Ami->DansPiece(Actuel->GetActorLocation(), 800.f))
	{
		PionVisite = Actuel; // nouveau personnage (habillage) apparu chez l'ami
		Pion = Actuel;
	}
	if (!Pion || Actuel != Pion)
	{
		FinVisiteServeur(FinSurPlace); // mort, vehicule, autre personnage
		return;
	}
	if (!Ami->DansPiece(Pion->GetActorLocation(), 800.f))
	{
		Ami->TeleporterArrivee(Pion); // tombe sous le parquet : retour a l'entree
	}
}

// ===================================================================================
//  Machine du visiteur
// ===================================================================================

void AAppartementJoueur::VerifierDallesVisite()
{
	AAppartementJoueur* Ami = Hote();
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	if (!Ami || !Pion)
	{
		return;
	}
	const FVector Local = Ami->GetActorTransform().InverseTransformPosition(Pion->GetActorLocation());
	for (FDalle& D : Ami->Dalles)
	{
		if (D.Type != DalleSortie)
		{
			continue; // chez un ami, seule la porte SORTIE sert (pas sa garde-robe ni son garage)
		}
		const bool bSur = FMath::Abs(Local.X - D.Centre.X) < D.Taille.X * 0.5f && FMath::Abs(Local.Y - D.Centre.Y) < D.Taille.Y * 0.5f
			&& Local.Z < 300.f;
		if (!bSur)
		{
			D.bArmee = true;
		}
		else if (D.bArmee)
		{
			D.bArmee = false;
			ServeurRentrerChezMoi();
		}
	}
}

void AAppartementJoueur::QuandVisite()
{
	if (!EstLocal())
	{
		return;
	}
	MettreAJourVisibilite();
	if (VisiteChez == INDEX_NONE)
	{
		return;
	}
	FermerDeco();
	FString Nom;
	for (TActorIterator<AAppartementAnnuaire> It(GetWorld()); It; ++It)
	{
		for (const FPorteAppartement& P : It->Portes)
		{
			if (P.Numero == VisiteChez)
			{
				Nom = P.Nom;
			}
		}
	}
	const FString Touche = ReglagesAppartement().Touches.Num() > 0 ? ReglagesAppartement().Touches[0].GetDisplayName().ToString() : TEXT("F1");
	Message(FString::Printf(TEXT("Tu es chez %s !  Porte SORTIE = retour chez toi, %s = retour dans le quartier."),
		Nom.IsEmpty() ? TEXT("ton ami") : *Nom, *Touche));
	Son(ReglagesAppartement().SonPorte);
}

void AAppartementJoueur::QuandVisiteurs()
{
	MettreAJourVisibilite();
}

void AAppartementJoueur::QuandMeubles()
{
	if (!EstLocal())
	{
		ConstruireMobilier(MeublesVus); // chez le proprietaire, les meubles viennent de sa sauvegarde
	}
}

void AAppartementJoueur::QuandVitrine()
{
	if (!EstLocal())
	{
		ConstruireVitrineVisiteur();
	}
}

// ===================================================================================
//  Annuaire (liste des portes pour la fenetre VISITER)
// ===================================================================================

AAppartementAnnuaire::AAppartementAnnuaire()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	SetCanBeDamaged(false);
	SetActorHiddenInGame(true);
	NetUpdateFrequency = 1.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

void AAppartementAnnuaire::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAppartementAnnuaire, Portes);
}

void AAppartementGestion::MettreAJourAnnuaire()
{
	UWorld* Monde = GetWorld();
	if (!Monde)
	{
		return;
	}
	if (!Annuaire.IsValid())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Annuaire = Monde->SpawnActor<AAppartementAnnuaire>(AAppartementAnnuaire::StaticClass(), FTransform::Identity, Params);
		if (!Annuaire.IsValid())
		{
			return;
		}
	}
	TArray<FPorteAppartement> Portes;
	for (const auto& Paire : Appartements)
	{
		APlayerController* PC = Paire.Key.Get();
		AAppartementJoueur* A = Paire.Value.Get();
		if (!PC || !A)
		{
			continue;
		}
		A->Visiteurs.Remove(nullptr); // joueurs partis
		FPorteAppartement P;
		P.Nom = PC->PlayerState ? PC->PlayerState->GetPlayerName().Left(24) : FString();
		P.Numero = A->Numero;
		P.bOuverte = A->bPorteOuverte;
		P.Meubles = A->MeublesVus.Num();
		P.Visiteurs = A->Visiteurs.Num();
		P.Joueur = PC->PlayerState;
		if (A->NomProprio != P.Nom)
		{
			A->NomProprio = P.Nom;
			if (GetNetMode() != NM_Client)
			{
				A->QuandVitrine();
			}
		}
		Portes.Add(P);
	}
	Portes.Sort([](const FPorteAppartement& X, const FPorteAppartement& Y) { return X.Numero < Y.Numero; });
	bool bPareil = Portes.Num() == Annuaire->Portes.Num();
	for (int32 i = 0; bPareil && i < Portes.Num(); ++i)
	{
		const FPorteAppartement& X = Portes[i];
		const FPorteAppartement& Y = Annuaire->Portes[i];
		bPareil = X.Nom == Y.Nom && X.Numero == Y.Numero && X.bOuverte == Y.bOuverte && X.Meubles == Y.Meubles
			&& X.Visiteurs == Y.Visiteurs && X.Joueur == Y.Joueur;
	}
	if (!bPareil)
	{
		Annuaire->Portes = Portes;
		Annuaire->ForceNetUpdate();
	}
}
