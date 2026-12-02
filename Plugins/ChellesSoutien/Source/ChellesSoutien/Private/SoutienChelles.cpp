// CHELLES 3D - Soutien (2026-12-02) : RUBIX pour les gestes d'equipe. Voir SoutienChelles.h.
#include "SoutienChelles.h"

#include "CollisionQueryParams.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/OutputDeviceNull.h"
#include "Sound/SoundBase.h"
#include "UObject/EnumProperty.h"
#include "UObject/UnrealType.h"

namespace
{
	const FName TagObjectif(TEXT("ChellesObjectif"));

	bool SoutienLireEntier(const UObject* Objet, const TCHAR* Nom, int32& Valeur)
	{
		if (Objet)
		{
			if (FIntProperty* P = FindFProperty<FIntProperty>(Objet->GetClass(), Nom))
			{
				Valeur = P->GetPropertyValue_InContainer(Objet);
				return true;
			}
		}
		return false;
	}

	/** uint8 ou enum class (UENUM) lu par son nom. */
	bool SoutienLireOctet(const UObject* Objet, const TCHAR* Nom, int32& Valeur)
	{
		if (!Objet)
		{
			return false;
		}
		FProperty* P = FindFProperty<FProperty>(Objet->GetClass(), Nom);
		if (FByteProperty* B = CastField<FByteProperty>(P))
		{
			Valeur = B->GetPropertyValue_InContainer(Objet);
			return true;
		}
		if (FEnumProperty* E = CastField<FEnumProperty>(P))
		{
			Valeur = (int32)E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(Objet));
			return true;
		}
		return false;
	}

	bool SoutienLireBooleen(const UObject* Objet, const TCHAR* Nom, bool& Valeur)
	{
		if (Objet)
		{
			if (FBoolProperty* P = FindFProperty<FBoolProperty>(Objet->GetClass(), Nom))
			{
				Valeur = P->GetPropertyValue_InContainer(Objet);
				return true;
			}
		}
		return false;
	}

	bool SoutienLireVecteur(const UObject* Objet, const TCHAR* Nom, FVector& Valeur)
	{
		if (Objet)
		{
			if (FStructProperty* P = FindFProperty<FStructProperty>(Objet->GetClass(), Nom))
			{
				if (P->Struct && (P->Struct->IsChildOf(TBaseStructure<FVector>::Get()) || P->Struct->GetName().StartsWith(TEXT("Vector"))))
				{
					Valeur = *P->ContainerPtrToValuePtr<FVector>(Objet);
					return true;
				}
			}
		}
		return false;
	}

	/** Le pion est vivant (ou on ne sait pas lire sa vie). */
	bool SoutienPionVivant(const APawn* Pion)
	{
		if (!IsValid(Pion))
		{
			return false;
		}
		bool bMort = false;
		for (const TCHAR* Nom : { TEXT("isDead"), TEXT("IsDead"), TEXT("bIsDead"), TEXT("Dead") })
		{
			if (SoutienLireBooleen(Pion, Nom, bMort) && bMort)
			{
				return false;
			}
		}
		for (const TCHAR* Nom : { TEXT("HealthCurrent"), TEXT("Health"), TEXT("CurrentHealth"), TEXT("Vie") })
		{
			if (FNumericProperty* P = FindFProperty<FNumericProperty>(Pion->GetClass(), Nom))
			{
				const void* Ptr = P->ContainerPtrToValuePtr<void>(Pion);
				const double Vie = P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(Ptr) : (double)P->GetSignedIntPropertyValue(Ptr);
				return Vie > 0.0;
			}
		}
		return true;
	}

	FString SoutienNomJoueur(const APlayerController* PC)
	{
		return (PC && PC->PlayerState) ? PC->PlayerState->GetPlayerName() : FString(TEXT("Joueur"));
	}

	/** Raison affichee a cote du gain par le compteur de RUBIX (ChellesCommerces). */
	const TCHAR* SoutienRaison(uint8 Geste)
	{
		switch (Geste)
		{
		case EGesteSoutien::Reanimation: return TEXT("soutien : r\u00E9animation");
		case EGesteSoutien::Soin: return TEXT("soutien : soin");
		case EGesteSoutien::Munitions: return TEXT("soutien : munitions");
		case EGesteSoutien::Objectif: return TEXT("soutien : objectif");
		case EGesteSoutien::Marquage: return TEXT("soutien : marquage");
		default: return TEXT("soutien");
		}
	}
}

// =====================================================================================================
// Base
// =====================================================================================================

ASoutienChelles::ASoutienChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	SetActorHiddenInGame(true);
}

void ASoutienChelles::BeginPlay()
{
	Super::BeginPlay();
	Reglages.Lire();
	TrouverClasses();
	if (GetNetMode() != NM_DedicatedServer)
	{
		CreerEcran();
	}
	UE_LOG(LogTemp, Log, TEXT("[Soutien] Pret (%s) : reanimation %d, soin %d, munitions %d, objectif %d x%g, marquage %d RUBIX. Plugins vus : Survie %s, PvP %s, Caisses %s, Missions %s."),
		Reglages.bActif ? TEXT("actif") : TEXT("DESACTIVE"), Reglages.GainReanimation, Reglages.GainSoin, Reglages.GainMunitions,
		Reglages.GainObjectif, Reglages.ObjectifMultiplicateur, Reglages.GainMarquage,
		ClasseSurvieRelais ? TEXT("oui") : TEXT("non"), ClassePvPRelais ? TEXT("oui") : TEXT("non"),
		ClasseCaisseMunitions ? TEXT("oui") : TEXT("non"), ClasseMissions ? TEXT("oui") : TEXT("non"));
}

void ASoutienChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	RetirerEcran();
	Super::EndPlay(Raison);
}

void ASoutienChelles::TrouverClasses()
{
	ClasseSurvieRelais = FindObject<UClass>(ANY_PACKAGE, TEXT("SurvieRelais"));
	ClassePvPRelais = FindObject<UClass>(ANY_PACKAGE, TEXT("PvPRelais"));
	ClasseCaisseMunitions = FindObject<UClass>(ANY_PACKAGE, TEXT("CaisseMunitions"));
	ClasseArsenalRelais = FindObject<UClass>(ANY_PACKAGE, TEXT("ArsenalRelais"));
	ClasseMissions = FindObject<UClass>(ANY_PACKAGE, TEXT("MissionsChelles"));
	ClasseSurvie = FindObject<UClass>(ANY_PACKAGE, TEXT("SurvieChelles"));
	ClasseStandRefuge = FindObject<UClass>(ANY_PACKAGE, TEXT("StandRefuge"));
}

void ASoutienChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W || !Reglages.bActif)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 1.f);
	const float Maintenant = W->GetTimeSeconds();
	if (GetNetMode() != NM_Client)
	{
		if (Maintenant >= ProchainRelais)
		{
			ProchainRelais = Maintenant + 2.f;
			GererRelais();
		}
		if (Maintenant >= ProchainSuivi)
		{
			ProchainSuivi = Maintenant + 0.5f;
			SuivreReanimations();
			SuivreCaisses();
			SuivreObjectifs(0.5f);
			SuivreMarques();
		}
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		JoueurLocal(Dt);
	}
}

// =====================================================================================================
// Reseau
// =====================================================================================================

APlayerController* ASoutienChelles::PCLocal() const
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->IsLocalController())
		{
			return PC;
		}
	}
	return nullptr;
}

ARelaisSoutien* ASoutienChelles::RelaisDe(APlayerController* PC) const
{
	UWorld* W = GetWorld();
	if (!PC || !W)
	{
		return nullptr;
	}
	for (TActorIterator<ARelaisSoutien> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

void ASoutienChelles::GererRelais()
{
	UWorld* W = GetWorld();
	TArray<APlayerController*> Servis;
	TArray<ARelaisSoutien*> Liste;
	for (TActorIterator<ARelaisSoutien> It(W); It; ++It)
	{
		Liste.Add(*It);
	}
	for (ARelaisSoutien* R : Liste)
	{
		APlayerController* PC = Cast<APlayerController>(R->GetOwner());
		if (!PC)
		{
			R->Destroy(); // joueur parti
			continue;
		}
		Servis.Add(PC);
		const FString Nom = SoutienNomJoueur(PC);
		if (R->Nom != Nom)
		{
			R->Nom = Nom;
		}
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || Servis.Contains(PC))
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.Owner = PC;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ARelaisSoutien* R = W->SpawnActor<ARelaisSoutien>(ARelaisSoutien::StaticClass(), FTransform::Identity, Params))
		{
			R->Nom = SoutienNomJoueur(PC);
		}
	}
	// zones d'objectif posees dans la carte (tag ChellesObjectif) : relues toutes les 30 s
	if (Reglages.bObjectifZones && W->GetTimeSeconds() >= ProchainesZones)
	{
		ProchainesZones = W->GetTimeSeconds() + 30.f;
		Zones.Reset();
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (It->Tags.Contains(TagObjectif))
			{
				Zones.Add(*It);
			}
		}
	}
}

// =====================================================================================================
// Serveur : recompenses
// =====================================================================================================

FString ASoutienChelles::NomGeste(uint8 Geste)
{
	switch (Geste)
	{
	case EGesteSoutien::Reanimation: return TEXT("AMI R\u00C9ANIM\u00C9");
	case EGesteSoutien::Soin: return TEXT("AMI SOIGN\u00C9");
	case EGesteSoutien::Munitions: return TEXT("MUNITIONS PARTAG\u00C9ES");
	case EGesteSoutien::Objectif: return TEXT("SUR L'OBJECTIF");
	case EGesteSoutien::Marquage: return TEXT("ENNEMI MARQU\u00C9 \u00C9LIMIN\u00C9");
	default: return TEXT("SOUTIEN");
	}
}

void ASoutienChelles::Recompenser(APlayerController* PC, uint8 Geste, int32 Fois, const FString& Detail)
{
	ARelaisSoutien* R = RelaisDe(PC);
	if (!R || Fois <= 0)
	{
		return;
	}
	int32 Rubix = 0;
	switch (Geste)
	{
	case EGesteSoutien::Reanimation: Rubix = Reglages.GainReanimation * Fois; break;
	case EGesteSoutien::Soin: Rubix = Reglages.GainSoin * Fois; break;
	case EGesteSoutien::Munitions: Rubix = Reglages.GainMunitions * Fois; break;
	case EGesteSoutien::Objectif: Rubix = FMath::RoundToInt(Reglages.GainObjectif * Reglages.ObjectifMultiplicateur); break; // Fois = secondes
	case EGesteSoutien::Marquage: Rubix = Reglages.GainMarquage * Fois; break;
	default: break;
	}
	if (R->Compteurs.Num() <= EGesteSoutien::Autre)
	{
		R->Compteurs.SetNumZeroed(EGesteSoutien::Autre + 1);
	}
	R->Compteurs[Geste] += Fois;
	R->RubixSoutien += Rubix;
	R->ForceNetUpdate();
	if (Rubix > 0)
	{
		R->ClientSoutien(Geste, Rubix, Detail);
	}
	UE_LOG(LogTemp, Log, TEXT("[Soutien] %s : %s x%d -> +%d RUBIX (%s)"), *R->Nom, *NomGeste(Geste), Fois, Rubix, *Detail);
}

void ASoutienChelles::SignalerSoutien(APlayerController* Joueur, const FString& Action, int32 Fois)
{
	if (GetNetMode() == NM_Client || !Reglages.bActif || !Joueur)
	{
		return;
	}
	uint8 Geste = EGesteSoutien::Autre;
	if (Action.Equals(TEXT("Reanimation"), ESearchCase::IgnoreCase)) Geste = EGesteSoutien::Reanimation;
	else if (Action.Equals(TEXT("Soin"), ESearchCase::IgnoreCase)) Geste = EGesteSoutien::Soin;
	else if (Action.Equals(TEXT("Munitions"), ESearchCase::IgnoreCase)) Geste = EGesteSoutien::Munitions;
	else if (Action.Equals(TEXT("Objectif"), ESearchCase::IgnoreCase)) Geste = EGesteSoutien::Objectif;
	else if (Action.Equals(TEXT("Marquage"), ESearchCase::IgnoreCase)) Geste = EGesteSoutien::Marquage;
	if (Geste == EGesteSoutien::Autre)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Soutien] Geste inconnu : %s"), *Action);
		return;
	}
	Recompenser(Joueur, Geste, FMath::Max(1, Fois), FString());
}

// ---- Reanimations (Dernier Refuge : Releves, PvP : Reanimations, comptees par ces plugins)
void ASoutienChelles::SuivreReanimations()
{
	UWorld* W = GetWorld();
	const TPair<UClass*, const TCHAR*> Sources[] = {
		TPair<UClass*, const TCHAR*>(ClasseSurvieRelais, TEXT("Releves")),
		TPair<UClass*, const TCHAR*>(ClassePvPRelais, TEXT("Reanimations")) };
	for (const TPair<UClass*, const TCHAR*>& S : Sources)
	{
		if (!S.Key)
		{
			continue;
		}
		for (TActorIterator<AActor> It(W, S.Key); It; ++It)
		{
			int32 Valeur = 0;
			if (!SoutienLireEntier(*It, S.Value, Valeur))
			{
				continue;
			}
			int32* Avant = Releves.Find(*It);
			if (!Avant)
			{
				Releves.Add(*It, Valeur);
				continue;
			}
			const int32 Ecart = Valeur - *Avant;
			*Avant = Valeur; // remis a zero a chaque nouvelle partie / manche : on suit
			if (Ecart > 0)
			{
				Recompenser(Cast<APlayerController>(It->GetOwner()), EGesteSoutien::Reanimation, Ecart, TEXT("ami relev\u00E9"));
			}
		}
	}
	for (auto It = Releves.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

// ---- Caisses de munitions (ChellesArmes) : celui qui la prend partage avec les amis autour
int32 ASoutienChelles::DonnerMunitions(APlayerController* PC, const TCHAR* Propriete, int32 Quantite) const
{
	UWorld* W = GetWorld();
	if (!PC || !W || Quantite <= 0 || !ClasseArsenalRelais)
	{
		return 0;
	}
	for (TActorIterator<AActor> It(W, ClasseArsenalRelais); It; ++It)
	{
		if (It->GetOwner() != PC)
		{
			continue;
		}
		if (FIntProperty* P = FindFProperty<FIntProperty>(It->GetClass(), Propriete))
		{
			P->SetPropertyValue_InContainer(*It, P->GetPropertyValue_InContainer(*It) + Quantite);
			It->ForceNetUpdate();
			return Quantite;
		}
		return 0;
	}
	return 0;
}

void ASoutienChelles::SuivreCaisses()
{
	UWorld* W = GetWorld();
	if (!ClasseCaisseMunitions)
	{
		return;
	}
	for (TActorIterator<AActor> It(W, ClasseCaisseMunitions); It; ++It)
	{
		AActor* Caisse = *It;
		bool bVide = false;
		if (!SoutienLireBooleen(Caisse, TEXT("bVide"), bVide))
		{
			continue;
		}
		bool* Avant = Caisses.Find(Caisse);
		if (!Avant)
		{
			Caisses.Add(Caisse, bVide);
			continue;
		}
		const bool bVientDEtrePrise = bVide && !*Avant;
		*Avant = bVide;
		if (!bVientDEtrePrise)
		{
			continue;
		}
		// celui qui l'a prise : le joueur le plus proche de la caisse
		APlayerController* Preneur = nullptr;
		float Plus = 450.f;
		for (FConstPlayerControllerIterator P = W->GetPlayerControllerIterator(); P; ++P)
		{
			APlayerController* PC = P->Get();
			APawn* Pion = PC ? PC->GetPawn() : nullptr;
			const float D = Pion ? FVector::Dist(Pion->GetActorLocation(), Caisse->GetActorLocation()) : 1e9f;
			if (D < Plus)
			{
				Plus = D;
				Preneur = PC;
			}
		}
		if (!Preneur)
		{
			continue;
		}
		const FVector Ici = Preneur->GetPawn()->GetActorLocation();
		int32 Servis = 0;
		for (FConstPlayerControllerIterator P = W->GetPlayerControllerIterator(); P && Servis < Reglages.MunitionsAmisMax; ++P)
		{
			APlayerController* Ami = P->Get();
			APawn* Pion = Ami ? Ami->GetPawn() : nullptr;
			if (!Ami || Ami == Preneur || !SoutienPionVivant(Pion) || FVector::Dist(Pion->GetActorLocation(), Ici) > Reglages.MunitionsRayon)
			{
				continue;
			}
			const int32 Donne = DonnerMunitions(Ami, TEXT("ChargeMitrailleuse"), Reglages.MunitionsMitrailleuse)
				+ DonnerMunitions(Ami, TEXT("ChargeFlammes"), Reglages.MunitionsFlammes);
			if (Donne > 0)
			{
				++Servis;
				if (ARelaisSoutien* RA = RelaisDe(Ami))
				{
					RA->ClientSoutien(EGesteSoutien::Autre, 0, FString::Printf(TEXT("MUNITIONS RE\u00C7UES DE %s"), *SoutienNomJoueur(Preneur).ToUpper()));
				}
			}
		}
		if (Servis > 0)
		{
			Recompenser(Preneur, EGesteSoutien::Munitions, Servis, FString::Printf(TEXT("%d ami%s servi%s"), Servis, Servis > 1 ? TEXT("s") : TEXT(""), Servis > 1 ? TEXT("s") : TEXT("")));
		}
	}
	for (auto It = Caisses.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

// ---- Objectifs : Mairie a defendre (ChellesMissions), Refuge pendant une vague (ChellesSurvie), zones taguees
bool ASoutienChelles::CentreObjectif(TArray<FVector>& Centres) const
{
	UWorld* W = GetWorld();
	if (Reglages.bObjectifMairie && ClasseMissions)
	{
		for (TActorIterator<AActor> It(W, ClasseMissions); It; ++It)
		{
			int32 Mission = 0, Phase = 0;
			bool bConnue = false;
			FVector Cible = FVector::ZeroVector;
			// Mission 2 = DEFENDRE LA MAIRIE, Phase 2 = en cours
			if (SoutienLireOctet(*It, TEXT("Mission"), Mission) && Mission == 2
				&& SoutienLireOctet(*It, TEXT("Phase"), Phase) && Phase == 2
				&& SoutienLireBooleen(*It, TEXT("bCibleConnue"), bConnue) && bConnue
				&& SoutienLireVecteur(*It, TEXT("Cible"), Cible))
			{
				Centres.Add(Cible);
			}
			break;
		}
	}
	if (Reglages.bObjectifRefuge && ClasseSurvie && ClasseStandRefuge)
	{
		for (TActorIterator<AActor> It(W, ClasseSurvie); It; ++It)
		{
			int32 Mode = 0, Etat = 0;
			// Mode 1 = DERNIER REFUGE, Etat 2 = vague en cours
			if (SoutienLireOctet(*It, TEXT("Mode"), Mode) && Mode == 1 && SoutienLireOctet(*It, TEXT("Etat"), Etat) && Etat == 2)
			{
				FVector Somme = FVector::ZeroVector;
				int32 N = 0;
				for (TActorIterator<AActor> S(W, ClasseStandRefuge); S; ++S)
				{
					Somme += S->GetActorLocation();
					++N;
				}
				if (N > 0)
				{
					Centres.Add(Somme / N);
				}
			}
			break;
		}
	}
	if (Reglages.bObjectifZones)
	{
		for (const TWeakObjectPtr<AActor>& Z : Zones)
		{
			if (Z.IsValid())
			{
				Centres.Add(Z->GetActorLocation());
			}
		}
	}
	return Centres.Num() > 0;
}

void ASoutienChelles::SuivreObjectifs(float Dt)
{
	UWorld* W = GetWorld();
	TArray<FVector> Centres;
	CentreObjectif(Centres);
	for (FConstPlayerControllerIterator P = W->GetPlayerControllerIterator(); P; ++P)
	{
		APlayerController* PC = P->Get();
		APawn* Pion = PC ? PC->GetPawn() : nullptr;
		bool bSur = false;
		if (Pion && Centres.Num() > 0 && SoutienPionVivant(Pion))
		{
			const FVector Ou = Pion->GetActorLocation();
			for (const FVector& C : Centres)
			{
				if (FVector::Dist2D(Ou, C) <= Reglages.ObjectifRayon && FMath::Abs(Ou.Z - C.Z) < 1500.f)
				{
					bSur = true;
					break;
				}
			}
		}
		ARelaisSoutien* R = RelaisDe(PC);
		if (R && R->bSurObjectif != bSur)
		{
			R->bSurObjectif = bSur;
			R->ForceNetUpdate();
		}
		if (!bSur)
		{
			continue;
		}
		float& T = TempsObjectif.FindOrAdd(PC);
		T += Dt;
		if (T >= Reglages.ObjectifIntervalle)
		{
			T -= Reglages.ObjectifIntervalle;
			Recompenser(PC, EGesteSoutien::Objectif, FMath::RoundToInt(Reglages.ObjectifIntervalle),
				Reglages.ObjectifMultiplicateur > 1.f ? FString::Printf(TEXT("RUBIX x%g"), Reglages.ObjectifMultiplicateur) : FString());
		}
	}
}

// ---- Marquage
void ASoutienChelles::MarquerServeur(ARelaisSoutien* R, AActor* Cible)
{
	UWorld* W = GetWorld();
	APlayerController* PC = R ? Cast<APlayerController>(R->GetOwner()) : nullptr;
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	if (!W || !Reglages.bActif || !Reglages.bMarquage || !Pion || !IsValid(Cible) || !EstEnnemi(Cible) || EstMort(Cible)
		|| FVector::Dist(Pion->GetActorLocation(), Cible->GetActorLocation()) > Reglages.MarquagePortee + 500.f)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	float& Dernier = DernierMarquage.FindOrAdd(PC);
	if (Maintenant - Dernier < 1.f)
	{
		return;
	}
	int32 MesReperes = 0;
	for (TActorIterator<AMarqueSoutien> It(W); It; ++It)
	{
		if (It->Cible == Cible)
		{
			return; // deja marque
		}
		if (It->Marqueur.Get() == PC)
		{
			++MesReperes;
		}
	}
	if (MesReperes >= Reglages.MarquageMax)
	{
		return;
	}
	Dernier = Maintenant;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMarqueSoutien* M = W->SpawnActor<AMarqueSoutien>(AMarqueSoutien::StaticClass(), FTransform(Cible->GetActorLocation()), Params);
	if (!M)
	{
		return;
	}
	M->Marqueur = PC;
	M->NomMarqueur = R->Nom;
	M->Ecouter(Cible);
	M->SetLifeSpan(Reglages.MarquageDuree); // apres le BeginPlay
	UE_LOG(LogTemp, Log, TEXT("[Soutien] %s marque %s."), *R->Nom, *GetNameSafe(Cible));
}

void ASoutienChelles::SuivreMarques()
{
	UWorld* W = GetWorld();
	TArray<AMarqueSoutien*> Finis;
	for (TActorIterator<AMarqueSoutien> It(W); It; ++It)
	{
		if (!IsValid(It->Cible) || EstMort(It->Cible))
		{
			Finis.Add(*It);
		}
	}
	const float Maintenant = W->GetTimeSeconds();
	for (AMarqueSoutien* M : Finis)
	{
		APlayerController* Marqueur = M->Marqueur.Get();
		AController* Tireur = M->DernierTireur.Get();
		if (Marqueur && Tireur && Maintenant - M->HeureCoup <= 5.f && (Tireur != Marqueur || Reglages.bMarquageMemeSiTuLeTues))
		{
			Recompenser(Marqueur, EGesteSoutien::Marquage, 1,
				Tireur == Marqueur ? FString(TEXT("par toi")) : FString::Printf(TEXT("par %s"), *SoutienNomJoueur(Cast<APlayerController>(Tireur))));
		}
		M->Destroy();
	}
}

// =====================================================================================================
// Ennemis
// =====================================================================================================

bool ASoutienChelles::EstEnnemi(const AActor* Acteur)
{
	const ACharacter* Perso = Cast<ACharacter>(Acteur);
	if (!Perso || Perso->IsPlayerControlled())
	{
		return false;
	}
	static const FName MarqueZombie(TEXT("ChellesZombie"));
	static const FName MarqueEnnemi(TEXT("ChellesEnnemiAuto"));
	if (Perso->Tags.Contains(MarqueZombie) || Perso->Tags.Contains(MarqueEnnemi))
	{
		return true;
	}
	for (const UClass* C = Perso->GetClass(); C; C = C->GetSuperClass())
	{
		if (C->GetPathName().Contains(TEXT("/FPS_Game/Blueprints/Bonus/AI/")))
		{
			return true;
		}
	}
	return false;
}

bool ASoutienChelles::EstMort(const AActor* Acteur)
{
	if (!IsValid(Acteur) || Acteur->IsPendingKillPending())
	{
		return true;
	}
	bool bMort = false;
	for (const TCHAR* Nom : { TEXT("isDead"), TEXT("IsDead"), TEXT("bIsDead"), TEXT("Dead") })
	{
		if (SoutienLireBooleen(Acteur, Nom, bMort) && bMort)
		{
			return true;
		}
	}
	return Acteur->GetLifeSpan() > 0.f; // corps qui va disparaitre
}

// =====================================================================================================
// Machine du joueur
// =====================================================================================================

void ASoutienChelles::JoueurLocal(float Dt)
{
	AgeAnnonce += Dt;
	APlayerController* PC = PCLocal();
	if (PC && Reglages.bMarquage)
	{
		Viser(PC, Dt);
	}
}

void ASoutienChelles::Viser(APlayerController* PC, float Dt)
{
	UWorld* W = GetWorld();
	APawn* Pion = PC->GetPawn();
	// viser = clic droit maintenu, a pied, sans souris a l'ecran (pas dans un menu)
	if (!W || !Cast<ACharacter>(Pion) || PC->bShowMouseCursor || !PC->IsInputKeyDown(EKeys::RightMouseButton))
	{
		CibleVisee = nullptr;
		TempsVisee = 0.f;
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	if (Maintenant >= ProchaineVisee)
	{
		ProchaineVisee = Maintenant + 0.15f;
		FVector Oeil;
		FRotator Regard;
		PC->GetPlayerViewPoint(Oeil, Regard);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SoutienVisee), false, Pion);
		TArray<AActor*> Attaches;
		Pion->GetAttachedActors(Attaches);
		Q.AddIgnoredActors(Attaches);
		FCollisionObjectQueryParams Objets;
		Objets.AddObjectTypesToQuery(ECC_WorldStatic);
		Objets.AddObjectTypesToQuery(ECC_WorldDynamic);
		Objets.AddObjectTypesToQuery(ECC_Pawn);
		Objets.AddObjectTypesToQuery(ECC_PhysicsBody);
		FHitResult Impact;
		AActor* Vu = nullptr;
		if (W->SweepSingleByObjectType(Impact, Oeil, Oeil + Regard.Vector() * Reglages.MarquagePortee, FQuat::Identity, Objets, FCollisionShape::MakeSphere(35.f), Q))
		{
			AActor* A = Impact.GetActor();
			if (EstEnnemi(A) && !EstMort(A))
			{
				Vu = A;
			}
		}
		if (Vu != CibleVisee.Get())
		{
			CibleVisee = Vu;
			TempsVisee = 0.f;
		}
	}
	AActor* Cible = CibleVisee.Get();
	if (!Cible)
	{
		return;
	}
	TempsVisee += Dt;
	if (TempsVisee < Reglages.MarquageVisee || DejaDemande.Get() == Cible)
	{
		return;
	}
	for (TActorIterator<AMarqueSoutien> It(W); It; ++It)
	{
		if (It->Cible == Cible)
		{
			DejaDemande = Cible;
			return; // deja marque par quelqu'un
		}
	}
	for (TActorIterator<ARelaisSoutien> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			It->ServeurMarquer(Cible);
			DejaDemande = Cible;
			Son(Reglages.SonMarque, 0.45f);
			break;
		}
	}
}

void ASoutienChelles::SoutienLocal(uint8 Geste, int32 Rubix, const FString& Detail)
{
	if (Rubix > 0)
	{
		DonnerRubixLocaux(Rubix, SoutienRaison(Geste));
	}
	if (Geste == EGesteSoutien::Autre)
	{
		Annonce = Detail;
		GainAnnonce.Reset();
	}
	else
	{
		Annonce = NomGeste(Geste);
		GainAnnonce = Detail.IsEmpty() ? FString::Printf(TEXT("+%d RUBIX"), Rubix) : FString::Printf(TEXT("+%d RUBIX   -   %s"), Rubix, *Detail);
	}
	AgeAnnonce = 0.f;
	Son(Reglages.SonSoutien, Geste == EGesteSoutien::Objectif ? 0.2f : 0.5f);
}

void ASoutienChelles::DonnerRubixLocaux(int32 Quantite, const FString& Raison) const
{
	// les RUBIX sont tenus par le plugin ChellesCommerces sur la machine du joueur : on passe par sa commande
	IConsoleObject* Objet = IConsoleManager::Get().FindConsoleObject(TEXT("Chelles.Commerces"));
	IConsoleCommand* Cmd = Objet ? Objet->AsCommand() : nullptr;
	if (!Cmd)
	{
		UE_LOG(LogTemp, Log, TEXT("[Soutien] +%d RUBIX : plugin ChellesCommerces absent, non comptes."), Quantite);
		return;
	}
	TArray<FString> Arguments;
	Arguments.Add(TEXT("Pieces"));
	Arguments.Add(FString::FromInt(Quantite));
	Arguments.Add(Raison);
	FOutputDeviceNull Rien;
	Cmd->Execute(Arguments, GetWorld(), Rien);
}

void ASoutienChelles::Son(const FString& Chemin, float Volume) const
{
	if (Chemin.IsEmpty())
	{
		return;
	}
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Chemin))
	{
		UGameplayStatics::PlaySound2D(this, S, Volume);
	}
}

bool ASoutienChelles::SurObjectif() const
{
	APlayerController* PC = PCLocal();
	UWorld* W = GetWorld();
	if (!PC || !W)
	{
		return false;
	}
	for (TActorIterator<ARelaisSoutien> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return It->bSurObjectif;
		}
	}
	return false;
}

bool ASoutienChelles::EcranVisible() const
{
	if (!Reglages.bActif || !Reglages.bAfficher)
	{
		return false;
	}
	APlayerController* PC = PCLocal();
	return PC && PC->GetPawn();
}

void ASoutienChelles::Reperes(TArray<AMarqueSoutien*>& Liste) const
{
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AMarqueSoutien> It(W); It; ++It)
		{
			if (IsValid(It->Cible) && !EstMort(It->Cible))
			{
				Liste.Add(*It);
			}
		}
	}
}

// =====================================================================================================
// Console
// =====================================================================================================

void ASoutienChelles::Commande(const TArray<FString>& Arguments)
{
	const FString Quoi = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("Info"));
	if (Quoi.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		Reglages.Lire();
		TrouverClasses();
		UE_LOG(LogTemp, Log, TEXT("[Soutien] Soutien.txt relu."));
		return;
	}
	if (Quoi.Equals(TEXT("Test"), ESearchCase::IgnoreCase))
	{
		if (GetNetMode() != NM_Client)
		{
			Recompenser(PCLocal(), EGesteSoutien::Soin, 1, TEXT("test"));
		}
		return;
	}
	UWorld* W = GetWorld();
	for (TActorIterator<ARelaisSoutien> It(W); It; ++It)
	{
		const FString T = FString::Printf(TEXT("[Soutien] %s : %d reanimations, %d soins, %d partages de munitions, %d s sur l'objectif, %d marquages -> %d RUBIX de soutien%s"),
			*It->Nom, It->Compteur(EGesteSoutien::Reanimation), It->Compteur(EGesteSoutien::Soin), It->Compteur(EGesteSoutien::Munitions),
			It->Compteur(EGesteSoutien::Objectif), It->Compteur(EGesteSoutien::Marquage), It->RubixSoutien,
			It->bSurObjectif ? TEXT(" (sur l'objectif)") : TEXT(""));
		UE_LOG(LogTemp, Log, TEXT("%s"), *T);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 8.f, FColor::Green, T);
		}
	}
}
