// CHELLES 3D - Rythme (2026-12-02) : reapparition rapide, retour de kill, evenements surprise, ecran de fin.
#include "RythmeChelles.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "UObject/EnumProperty.h"
#include "UObject/UnrealType.h"

namespace
{
	const FName TagSuiviRythme(TEXT("ChellesSuiviRythme"));
	const FLinearColor RougeRythme(1.f, 0.25f, 0.2f, 1.f);
	const FLinearColor OrRythme(1.f, 0.8f, 0.2f, 1.f);
	const FLinearColor CyanRythme(0.3f, 0.9f, 1.f, 1.f);

	bool RyOui(const FString& T)
	{
		return T.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || T.Equals(TEXT("1")) || T.Equals(TEXT("true"), ESearchCase::IgnoreCase)
			|| T.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
	}

	bool RyLireEntier(const UObject* O, const TCHAR* Nom, int32& Valeur)
	{
		if (!O)
		{
			return false;
		}
		FProperty* P = FindFProperty<FProperty>(O->GetClass(), Nom);
		if (FIntProperty* I = CastField<FIntProperty>(P))
		{
			Valeur = I->GetPropertyValue_InContainer(O);
			return true;
		}
		if (FByteProperty* B = CastField<FByteProperty>(P))
		{
			Valeur = B->GetPropertyValue_InContainer(O);
			return true;
		}
		if (FEnumProperty* E = CastField<FEnumProperty>(P))
		{
			Valeur = (int32)E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(O));
			return true;
		}
		return false;
	}

	FNumericProperty* RyVie(const UObject* O, bool bMax)
	{
		if (!O)
		{
			return nullptr;
		}
		static const TCHAR* Vies[] = { TEXT("HealthCurrent"), TEXT("Health"), TEXT("CurrentHealth"), TEXT("Vie") };
		static const TCHAR* Maxs[] = { TEXT("HealthMax"), TEXT("MaxHealth"), TEXT("VieMax") };
		const TCHAR** Noms = bMax ? Maxs : Vies;
		const int32 N = bMax ? 3 : 4;
		for (int32 i = 0; i < N; ++i)
		{
			if (FNumericProperty* P = FindFProperty<FNumericProperty>(O->GetClass(), Noms[i]))
			{
				return P;
			}
		}
		return nullptr;
	}

	double RyLire(FNumericProperty* P, const UObject* O)
	{
		const void* Ptr = P->ContainerPtrToValuePtr<void>(O);
		return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(Ptr) : (double)P->GetSignedIntPropertyValue(Ptr);
	}

	FString RyNom(const APlayerController* PC)
	{
		return (PC && PC->PlayerState) ? PC->PlayerState->GetPlayerName() : FString(TEXT("Joueur"));
	}
}

// =====================================================================================================
// Reglages
// =====================================================================================================

void FReglagesRythme::Lire()
{
	*this = FReglagesRythme();
	const FString Chemin = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesRythme"), TEXT("Rythme.txt"));
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Rythme] %s introuvable : reglages par defaut."), *Chemin);
		return;
	}
	for (FString Ligne : Lignes)
	{
		Ligne.TrimStartAndEndInline();
		if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT("#")) || Ligne.StartsWith(TEXT(";")))
		{
			continue;
		}
		FString Cle, Valeur;
		if (!Ligne.Split(TEXT("="), &Cle, &Valeur))
		{
			continue;
		}
		Cle.TrimStartAndEndInline();
		Valeur.TrimStartAndEndInline();
		const float N = FCString::Atof(*Valeur.Replace(TEXT(","), TEXT(".")));
		auto Est = [&Cle](const TCHAR* Nom) { return Cle.Equals(Nom, ESearchCase::IgnoreCase); };

		if (Est(TEXT("Rythme.Actif"))) bActif = RyOui(Valeur);
		else if (Est(TEXT("Reapparition"))) bReapparition = RyOui(Valeur);
		else if (Est(TEXT("Reapparition.Secondes"))) DelaiReapparition = FMath::Clamp(N, 1.f, 60.f);
		else if (Est(TEXT("Kill.Retour"))) bRetourKill = RyOui(Valeur);
		else if (Est(TEXT("Kill.Secousse"))) Secousse = FMath::Clamp(N, 0.f, 5.f);
		else if (Est(TEXT("Kill.SerieSecondes"))) SerieSecondes = FMath::Clamp(N, 0.5f, 30.f);
		else if (Est(TEXT("Evenements"))) bEvenements = RyOui(Valeur);
		else if (Est(TEXT("Evenements.PremierMinutes"))) PremierEvenement = FMath::Clamp(N, 0.2f, 120.f) * 60.f;
		else if (Est(TEXT("Evenements.EcartMinMinutes"))) EcartMin = FMath::Clamp(N, 0.5f, 240.f) * 60.f;
		else if (Est(TEXT("Evenements.EcartMaxMinutes"))) EcartMax = FMath::Clamp(N, 0.5f, 240.f) * 60.f;
		else if (Est(TEXT("Largage"))) bLargage = RyOui(Valeur);
		else if (Est(TEXT("Largage.Rubix"))) LargageRubix = FMath::Clamp(FMath::RoundToInt(N), 0, 10000);
		else if (Est(TEXT("Largage.Munitions"))) LargageMunitions = FMath::Clamp(FMath::RoundToInt(N), 0, 10000);
		else if (Est(TEXT("Largage.Secondes"))) LargageDuree = FMath::Clamp(N, 20.f, 1200.f);
		else if (Est(TEXT("Brouillard"))) bBrouillard = RyOui(Valeur);
		else if (Est(TEXT("Brouillard.Secondes"))) BrouillardDuree = FMath::Clamp(N, 5.f, 600.f);
		else if (Est(TEXT("Brouillard.Densite"))) BrouillardDensite = FMath::Clamp(N, 0.001f, 0.5f);
		else if (Est(TEXT("Adrenaline"))) bAdrenaline = RyOui(Valeur);
		else if (Est(TEXT("Adrenaline.Secondes"))) AdrenalineDuree = FMath::Clamp(N, 5.f, 600.f);
		else if (Est(TEXT("Adrenaline.Vitesse"))) AdrenalineVitesse = FMath::Clamp(N, 1.f, 3.f);
		else if (Est(TEXT("EcranFin"))) bEcranFin = RyOui(Valeur);
		else if (Est(TEXT("EcranFin.Secondes"))) EcranFinDuree = FMath::Clamp(N, 3.f, 60.f);
		else if (Est(TEXT("Son.Kill"))) SonKill = Valeur;
		else if (Est(TEXT("Son.Evenement"))) SonEvenement = Valeur;
	}
	EcartMax = FMath::Max(EcartMax, EcartMin);
}

// =====================================================================================================
// Base
// =====================================================================================================

ARythmeChelles::ARythmeChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	SetActorHiddenInGame(true);
}

void ARythmeChelles::BeginPlay()
{
	Super::BeginPlay();
	Reglages.Lire();
	ClassePvP = FindObject<UClass>(ANY_PACKAGE, TEXT("PvPChelles"));
	ClasseSurvie = FindObject<UClass>(ANY_PACKAGE, TEXT("SurvieChelles"));
	ClasseArsenalRelais = FindObject<UClass>(ANY_PACKAGE, TEXT("ArsenalRelais"));
	ClasseRelaisSoutien = FindObject<UClass>(ANY_PACKAGE, TEXT("RelaisSoutien"));
	if (GetNetMode() != NM_DedicatedServer)
	{
		CreerEcran();
	}
	UE_LOG(LogTemp, Log, TEXT("[Rythme] Pret (%s) : reapparition %s en %.0f s, evenements %s, ecran de fin %s."),
		Reglages.bActif ? TEXT("actif") : TEXT("DESACTIVE"), Reglages.bReapparition ? TEXT("oui") : TEXT("non"), Reglages.DelaiReapparition,
		Reglages.bEvenements ? TEXT("oui") : TEXT("non"), Reglages.bEcranFin ? TEXT("oui") : TEXT("non"));
}

void ARythmeChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	Brouillard(false);
	RetirerEcran();
	Super::EndPlay(Raison);
}

void ARythmeChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W || !Reglages.bActif)
	{
		return;
	}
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
			ProchainSuivi = Maintenant + 0.25f;
			TickServeur(Maintenant);
		}
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		JoueurLocal(FMath::Min(DeltaSeconds, 1.f));
	}
}

APlayerController* ARythmeChelles::PCLocal() const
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

ARelaisRythme* ARythmeChelles::RelaisDe(APlayerController* PC) const
{
	UWorld* W = GetWorld();
	if (!PC || !W)
	{
		return nullptr;
	}
	for (TActorIterator<ARelaisRythme> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

void ARythmeChelles::GererRelais()
{
	UWorld* W = GetWorld();
	TArray<APlayerController*> Servis;
	TArray<ARelaisRythme*> Liste;
	for (TActorIterator<ARelaisRythme> It(W); It; ++It)
	{
		Liste.Add(*It);
	}
	for (ARelaisRythme* R : Liste)
	{
		APlayerController* PC = Cast<APlayerController>(R->GetOwner());
		if (!PC)
		{
			R->Destroy();
			continue;
		}
		Servis.Add(PC);
		const FString Nom = RyNom(PC);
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
		if (ARelaisRythme* R = W->SpawnActor<ARelaisRythme>(ARelaisRythme::StaticClass(), FTransform::Identity, Params))
		{
			R->Nom = RyNom(PC);
		}
	}
	for (auto It = Etats.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

// =====================================================================================================
// Ennemis
// =====================================================================================================

bool ARythmeChelles::EstEnnemi(const AActor* Acteur)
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

bool ARythmeChelles::EstMort(const AActor* Acteur)
{
	if (!IsValid(Acteur) || Acteur->IsPendingKillPending())
	{
		return true;
	}
	for (const TCHAR* Nom : { TEXT("isDead"), TEXT("IsDead"), TEXT("bIsDead"), TEXT("Dead") })
	{
		if (FBoolProperty* B = FindFProperty<FBoolProperty>(Acteur->GetClass(), Nom))
		{
			if (B->GetPropertyValue_InContainer(Acteur))
			{
				return true;
			}
		}
	}
	if (const APawn* P = Cast<APawn>(Acteur))
	{
		if (FNumericProperty* V = RyVie(P, false))
		{
			if (RyLire(V, P) <= 0.0)
			{
				return true;
			}
		}
	}
	return Acteur->GetLifeSpan() > 0.f; // corps qui va disparaitre
}

void ARythmeChelles::SuivreEnnemis()
{
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* E = *It;
		if (!IsValid(E) || E->Tags.Contains(TagSuiviRythme) || !EstEnnemi(E) || EstMort(E))
		{
			continue;
		}
		E->Tags.AddUnique(TagSuiviRythme);
		E->OnTakeAnyDamage.AddUniqueDynamic(this, &ARythmeChelles::EnnemiTouche);
	}
}

void ARythmeChelles::EnnemiTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur)
{
	if (!Touche || Degats <= 0.f || !GetWorld())
	{
		return;
	}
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
	if (!Tireur || !Tireur->IsPlayerController())
	{
		return;
	}
	static const FName MarqueZombie(TEXT("ChellesZombie"));
	FCibleRythme& C = Cibles.FindOrAdd(Touche);
	C.Tireur = Tireur;
	C.Heure = GetWorld()->GetTimeSeconds();
	C.bZombie = Touche->Tags.Contains(MarqueZombie);
}

void ARythmeChelles::VerifierMorts(float Maintenant)
{
	TArray<TPair<TWeakObjectPtr<AController>, bool>> Tueurs;
	for (auto It = Cibles.CreateIterator(); It; ++It)
	{
		AActor* E = It.Key().Get();
		const FCibleRythme& C = It.Value();
		if (EstMort(E))
		{
			if (Maintenant - C.Heure <= 4.f && C.Tireur.IsValid())
			{
				Tueurs.Add(TPair<TWeakObjectPtr<AController>, bool>(C.Tireur, C.bZombie));
			}
			if (IsValid(E))
			{
				E->OnTakeAnyDamage.RemoveDynamic(this, &ARythmeChelles::EnnemiTouche);
			}
			It.RemoveCurrent();
		}
		else if (Maintenant - C.Heure > 60.f)
		{
			It.RemoveCurrent();
		}
	}
	for (const TPair<TWeakObjectPtr<AController>, bool>& T : Tueurs)
	{
		APlayerController* PC = Cast<APlayerController>(T.Key.Get());
		ARelaisRythme* R = RelaisDe(PC);
		if (!R)
		{
			continue;
		}
		FEtatRythme& E = Etats.FindOrAdd(PC);
		E.Serie = (Maintenant - E.DernierKill <= Reglages.SerieSecondes) ? E.Serie + 1 : 1;
		E.DernierKill = Maintenant;
		++R->Kills;
		R->ForceNetUpdate();
		if (Reglages.bRetourKill)
		{
			R->ClientKill(T.Value, E.Serie);
		}
	}
}

// =====================================================================================================
// Serveur : reapparition rapide
// =====================================================================================================

bool ARythmeChelles::RefugeEnCours() const
{
	if (!ClasseSurvie)
	{
		return false;
	}
	for (TActorIterator<AActor> It(GetWorld(), ClasseSurvie); It; ++It)
	{
		int32 Mode = 0;
		return RyLireEntier(*It, TEXT("Mode"), Mode) && Mode == 1; // DERNIER REFUGE : ses propres regles
	}
	return false;
}

void ARythmeChelles::Reapparitions(float Maintenant)
{
	UWorld* W = GetWorld();
	const bool bRefuge = RefugeEnCours();
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ARelaisRythme* R = RelaisDe(PC);
		if (!PC || !R)
		{
			continue;
		}
		FEtatRythme& E = Etats.FindOrAdd(PC);
		APawn* Pion = PC->GetPawn();
		const bool bPerso = Cast<ACharacter>(Pion) != nullptr;
		if (bPerso && !EstMort(Pion))
		{
			E.bAvaitPerso = true;
			E.MortA = -1.f;
			continue;
		}
		if (Pion && !bPerso)
		{
			continue; // en vehicule
		}
		if (!E.bAvaitPerso)
		{
			continue; // pas encore entre en jeu (menu)
		}
		if (E.MortA < 0.f)
		{
			E.MortA = Maintenant;
			++R->Morts;
			R->ForceNetUpdate();
			if (Reglages.bReapparition && !bRefuge)
			{
				R->ClientMort(Reglages.DelaiReapparition);
			}
			continue;
		}
		if (Reglages.bReapparition && !bRefuge && Maintenant - E.MortA >= Reglages.DelaiReapparition)
		{
			if (AGameModeBase* Jeu = W->GetAuthGameMode())
			{
				UE_LOG(LogTemp, Log, TEXT("[Rythme] %s : reapparition rapide."), *RyNom(PC));
				E.MortA = Maintenant + 30.f; // pas deux fois de suite
				PC->UnPossess();
				Jeu->RestartPlayer(PC);
			}
		}
	}
}

// =====================================================================================================
// Serveur : evenements surprise
// =====================================================================================================

void ARythmeChelles::TickServeur(float Maintenant)
{
	if (Maintenant >= ProchainEnnemis)
	{
		ProchainEnnemis = Maintenant + 1.f;
		SuivreEnnemis();
	}
	VerifierMorts(Maintenant);
	Reapparitions(Maintenant);
	Evenements(Maintenant);
	SuivreLargages();
}

void ARythmeChelles::Evenements(float Maintenant)
{
	if (FinAdrenaline > 0.f && Maintenant >= FinAdrenaline)
	{
		FinAdrenaline = -1.f;
		Adrenaline(1.f / FMath::Max(Reglages.AdrenalineVitesse, 0.01f));
	}
	if (!Reglages.bEvenements)
	{
		return;
	}
	if (ProchainEvenement < 0.f)
	{
		ProchainEvenement = Maintenant + Reglages.PremierEvenement;
		return;
	}
	if (Maintenant < ProchainEvenement)
	{
		return;
	}
	ProchainEvenement = Maintenant + FMath::FRandRange(Reglages.EcartMin, Reglages.EcartMax);
	TArray<uint8> Possibles;
	if (Reglages.bLargage) Possibles.Add(EEvenementRythme::Largage);
	if (Reglages.bBrouillard) Possibles.Add(EEvenementRythme::Brouillard);
	if (Reglages.bAdrenaline && FinAdrenaline < 0.f) Possibles.Add(EEvenementRythme::Adrenaline);
	if (Possibles.Num() > 1)
	{
		Possibles.Remove((uint8)DernierEvenement); // jamais deux fois le meme de suite
	}
	if (Possibles.Num() > 0 && !RefugeEnCours())
	{
		Lancer(Possibles[FMath::RandRange(0, Possibles.Num() - 1)]);
	}
}

void ARythmeChelles::Annoncer(uint8 Type, float Duree, const FVector& Lieu, const FString& Texte)
{
	for (TActorIterator<ARelaisRythme> It(GetWorld()); It; ++It)
	{
		It->ClientEvenement(Type, Duree, Lieu, Texte);
	}
}

void ARythmeChelles::Lancer(uint8 Type)
{
	UWorld* W = GetWorld();
	DernierEvenement = Type;
	switch (Type)
	{
	case EEvenementRythme::Largage:
	{
		// pres d'un joueur au hasard, a 15-40 m
		TArray<APawn*> Pions;
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		{
			if (APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr)
			{
				Pions.Add(P);
			}
		}
		if (Pions.Num() == 0)
		{
			return;
		}
		const FVector Centre = Pions[FMath::RandRange(0, Pions.Num() - 1)]->GetActorLocation();
		FVector Point = Centre;
		bool bSol = false;
		for (int32 Essai = 0; Essai < 8 && !bSol; ++Essai)
		{
			const FVector2D D = FMath::RandPointInCircle(1.f).GetSafeNormal() * FMath::FRandRange(1500.f, 4000.f);
			const FVector Haut(Centre.X + D.X, Centre.Y + D.Y, Centre.Z + 5000.f);
			FHitResult Impact;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(RythmeLargage), false);
			if (W->LineTraceSingleByChannel(Impact, Haut, Haut - FVector(0.f, 0.f, 12000.f), ECC_Visibility, Q)
				&& FMath::Abs(Impact.ImpactPoint.Z - Centre.Z) < 1500.f)
			{
				Point = Impact.ImpactPoint;
				bSol = true;
			}
		}
		if (!bSol)
		{
			Point = Centre + FVector(600.f, 0.f, -80.f);
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ALargageRythme* L = W->SpawnActor<ALargageRythme>(ALargageRythme::StaticClass(), FTransform(Point + FVector(0.f, 0.f, 4000.f)), Params);
		if (L)
		{
			L->Sol = Point.Z + 45.f;
			L->SetLifeSpan(Reglages.LargageDuree);
		}
		Annoncer(Type, Reglages.LargageDuree, Point, TEXT("Une caisse tombe du ciel : le premier qui l'ouvre gagne des RUBIX, de la vie et des munitions !"));
		UE_LOG(LogTemp, Log, TEXT("[Rythme] Evenement : LARGAGE en %s"), *Point.ToString());
		break;
	}
	case EEvenementRythme::Brouillard:
		Annoncer(Type, Reglages.BrouillardDuree, FVector::ZeroVector, TEXT("Un brouillard \u00E9pais tombe sur Chelles..."));
		UE_LOG(LogTemp, Log, TEXT("[Rythme] Evenement : BROUILLARD"));
		break;
	case EEvenementRythme::Adrenaline:
		FinAdrenaline = W->GetTimeSeconds() + Reglages.AdrenalineDuree;
		Adrenaline(Reglages.AdrenalineVitesse);
		Annoncer(Type, Reglages.AdrenalineDuree, FVector::ZeroVector,
			FString::Printf(TEXT("Tout le monde court %d %% plus vite pendant %d s !"), FMath::RoundToInt((Reglages.AdrenalineVitesse - 1.f) * 100.f), FMath::RoundToInt(Reglages.AdrenalineDuree)));
		UE_LOG(LogTemp, Log, TEXT("[Rythme] Evenement : ADRENALINE"));
		break;
	default:
		break;
	}
}

void ARythmeChelles::Adrenaline(float Multiplicateur)
{
	// multiplie (puis divise a la fin) : ne casse pas les autres bonus de course (cartes, cafe du bar)
	UWorld* W = GetWorld();
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		ACharacter* Perso = It->Get() ? Cast<ACharacter>(It->Get()->GetPawn()) : nullptr;
		if (UCharacterMovementComponent* M = Perso ? Perso->GetCharacterMovement() : nullptr)
		{
			M->MaxWalkSpeed *= Multiplicateur;
		}
	}
	if (Multiplicateur < 1.f)
	{
		Annoncer(EEvenementRythme::Fin, 0.f, FVector::ZeroVector, TEXT("Fin de l'ADR\u00C9NALINE"));
	}
}

void ARythmeChelles::SuivreLargages()
{
	UWorld* W = GetWorld();
	for (TActorIterator<ALargageRythme> It(W); It; ++It)
	{
		ALargageRythme* L = *It;
		if (!L->bPose || L->bOuvert)
		{
			continue;
		}
		for (FConstPlayerControllerIterator P = W->GetPlayerControllerIterator(); P; ++P)
		{
			APlayerController* PC = P->Get();
			APawn* Pion = PC ? PC->GetPawn() : nullptr;
			if (Pion && !EstMort(Pion) && FVector::Dist(Pion->GetActorLocation(), L->GetActorLocation()) < 260.f)
			{
				OuvrirLargage(L, PC);
				break;
			}
		}
	}
}

void ARythmeChelles::OuvrirLargage(ALargageRythme* L, APlayerController* PC)
{
	L->bOuvert = true;
	L->ForceNetUpdate();
	L->SetLifeSpan(1.5f);
	// vie au maximum
	if (APawn* Pion = PC->GetPawn())
	{
		FNumericProperty* V = RyVie(Pion, false);
		FNumericProperty* M = RyVie(Pion, true);
		if (V && M)
		{
			void* Ptr = V->ContainerPtrToValuePtr<void>(Pion);
			const double Max = RyLire(M, Pion);
			if (V->IsFloatingPoint()) V->SetFloatingPointPropertyValue(Ptr, Max);
			else V->SetIntPropertyValue(Ptr, (int64)FMath::RoundToInt((float)Max));
			Pion->ForceNetUpdate();
		}
	}
	// munitions lourdes (ChellesArmes)
	if (ClasseArsenalRelais)
	{
		for (TActorIterator<AActor> It(GetWorld(), ClasseArsenalRelais); It; ++It)
		{
			if (It->GetOwner() != PC)
			{
				continue;
			}
			if (FIntProperty* P = FindFProperty<FIntProperty>(It->GetClass(), TEXT("ChargeMitrailleuse")))
			{
				P->SetPropertyValue_InContainer(*It, P->GetPropertyValue_InContainer(*It) + Reglages.LargageMunitions);
			}
			if (FIntProperty* P = FindFProperty<FIntProperty>(It->GetClass(), TEXT("ChargeFlammes")))
			{
				P->SetPropertyValue_InContainer(*It, P->GetPropertyValue_InContainer(*It) + Reglages.LargageMunitions * 2 / 3);
			}
			It->ForceNetUpdate();
			break;
		}
	}
	const FString Nom = RyNom(PC);
	for (TActorIterator<ARelaisRythme> It(GetWorld()); It; ++It)
	{
		const bool bLui = It->GetOwner() == PC;
		It->ClientEvenement(EEvenementRythme::LargageOuvert, bLui ? (float)Reglages.LargageRubix : 0.f, L->GetActorLocation(),
			bLui ? FString::Printf(TEXT("+%d RUBIX, vie pleine, munitions !"), Reglages.LargageRubix)
			     : FString::Printf(TEXT("%s a ouvert le largage"), *Nom));
	}
	UE_LOG(LogTemp, Log, TEXT("[Rythme] %s ouvre le largage."), *Nom);
}

// =====================================================================================================
// Machine du joueur
// =====================================================================================================

void ARythmeChelles::Afficher(const FString& LeGrand, const FString& LePetit, const FLinearColor& LaCouleur)
{
	Grand = LeGrand;
	Petit = LePetit;
	Couleur = LaCouleur;
	AgeTexte = 0.f;
}

void ARythmeChelles::KillLocal(bool bZombie, int32 Serie)
{
	AgeKill = 0.f;
	FString T = TEXT("\u00C9LIMIN\u00C9 !");
	if (Serie == 2) T = TEXT("DOUBL\u00C9 !");
	else if (Serie == 3) T = TEXT("TRIPL\u00C9 !");
	else if (Serie >= 4) T = FString::Printf(TEXT("S\u00C9RIE x%d !"), Serie);
	Afficher(T, bZombie ? TEXT("zombie") : TEXT("ennemi"), Serie >= 2 ? OrRythme : RougeRythme);
	Son(Reglages.SonKill, FMath::Min(0.35f + 0.1f * Serie, 0.8f));
	APlayerController* PC = PCLocal();
	if (PC && Reglages.Secousse > 0.f)
	{
		PC->AddPitchInput(-Reglages.Secousse);
		UWorld* W = GetWorld();
		RetourSecousse = W ? W->GetTimeSeconds() + 0.08f : -1.f;
	}
}

void ARythmeChelles::MortLocale(float Delai)
{
	UWorld* W = GetWorld();
	FinReapparition = W ? W->GetTimeSeconds() + Delai : -1.f;
}

FString ARythmeChelles::TexteReapparition() const
{
	const UWorld* W = GetWorld();
	if (!W || FinReapparition < 0.f)
	{
		return FString();
	}
	const float Reste = FinReapparition - W->GetTimeSeconds();
	if (Reste <= 0.f)
	{
		return FString();
	}
	return FString::Printf(TEXT("R\u00C9APPARITION DANS %d"), FMath::CeilToInt(Reste));
}

void ARythmeChelles::EvenementLocal(uint8 Type, float Duree, FVector Lieu, const FString& Texte)
{
	UWorld* W = GetWorld();
	const float Maintenant = W ? W->GetTimeSeconds() : 0.f;
	switch (Type)
	{
	case EEvenementRythme::Largage:
		Afficher(TEXT("LARGAGE !"), Texte, OrRythme);
		break;
	case EEvenementRythme::Brouillard:
		Afficher(TEXT("BROUILLARD !"), Texte, CyanRythme);
		FinBrouillard = Maintenant + Duree;
		Brouillard(true);
		break;
	case EEvenementRythme::Adrenaline:
		Afficher(TEXT("ADR\u00C9NALINE !"), Texte, RougeRythme);
		FinVitesse = Maintenant + Duree;
		VitesseLocale(Reglages.AdrenalineVitesse);
		break;
	case EEvenementRythme::LargageOuvert:
		Afficher(TEXT("LARGAGE OUVERT"), Texte, OrRythme);
		if (Duree > 0.f)
		{
			DonnerRubixLocaux(FMath::RoundToInt(Duree), TEXT("largage"));
		}
		break;
	case EEvenementRythme::Fin:
		FinVitesse = -1.f;
		VitesseLocale(1.f);
		break;
	default:
		break;
	}
	if (Type != EEvenementRythme::Fin)
	{
		Son(Reglages.SonEvenement, 0.6f);
	}
}

void ARythmeChelles::VitesseLocale(float Multiplicateur)
{
	if (GetNetMode() != NM_Client)
	{
		return; // solo / hote : deja fait par le serveur
	}
	APlayerController* PC = PCLocal();
	ACharacter* Perso = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UCharacterMovementComponent* M = Perso ? Perso->GetCharacterMovement() : nullptr;
	if (!M)
	{
		MultVitesse = 1.f;
		return;
	}
	// on retire l'ancien bonus (s'il etait sur ce personnage) puis on met le nouveau
	if (PionVitesse.Get() == Perso && MultVitesse > 0.f)
	{
		M->MaxWalkSpeed /= MultVitesse;
	}
	M->MaxWalkSpeed *= Multiplicateur;
	MultVitesse = Multiplicateur;
	PionVitesse = Perso;
}

void ARythmeChelles::Brouillard(bool bAllumer)
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	if (!bAllumer)
	{
		for (const TPair<TWeakObjectPtr<UActorComponent>, float>& B : Brouillards)
		{
			if (UExponentialHeightFogComponent* C = Cast<UExponentialHeightFogComponent>(B.Key.Get()))
			{
				C->SetFogDensity(B.Value);
			}
		}
		Brouillards.Reset();
		if (BrouillardAjoute.IsValid())
		{
			BrouillardAjoute->Destroy();
		}
		BrouillardAjoute = nullptr;
		return;
	}
	if (Brouillards.Num() > 0 || BrouillardAjoute.IsValid())
	{
		return; // deja allume
	}
	for (TActorIterator<AExponentialHeightFog> It(W); It; ++It)
	{
		if (UExponentialHeightFogComponent* C = It->GetComponent())
		{
			Brouillards.Add(TPair<TWeakObjectPtr<UActorComponent>, float>(C, C->FogDensity));
			C->SetFogDensity(FMath::Max(C->FogDensity, Reglages.BrouillardDensite));
		}
	}
	if (Brouillards.Num() == 0)
	{
		// pas de brouillard dans la carte : on en pose un, seulement sur cette machine
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		APlayerController* PC = PCLocal();
		const FVector Ou = (PC && PC->GetPawn()) ? PC->GetPawn()->GetActorLocation() : FVector::ZeroVector;
		if (AExponentialHeightFog* F = W->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FTransform(Ou - FVector(0.f, 0.f, 500.f)), Params))
		{
			if (UExponentialHeightFogComponent* C = F->GetComponent())
			{
				C->SetFogDensity(Reglages.BrouillardDensite);
			}
			BrouillardAjoute = F;
		}
	}
}

void ARythmeChelles::JoueurLocal(float Dt)
{
	AgeTexte += Dt;
	AgeKill += Dt;
	AgeBilan += Dt;
	UWorld* W = GetWorld();
	const float Maintenant = W ? W->GetTimeSeconds() : 0.f;
	if (RetourSecousse > 0.f && Maintenant >= RetourSecousse)
	{
		RetourSecousse = -1.f;
		if (APlayerController* PC = PCLocal())
		{
			PC->AddPitchInput(Reglages.Secousse);
		}
	}
	if (FinBrouillard > 0.f && Maintenant >= FinBrouillard)
	{
		FinBrouillard = -1.f;
		Brouillard(false);
	}
	if (FinVitesse > 0.f && Maintenant >= FinVitesse + 2.f)
	{
		FinVitesse = -1.f; // le message de fin du serveur n'est pas arrive
		VitesseLocale(1.f);
	}
	if (APlayerController* PC = PCLocal())
	{
		if (FinReapparition > 0.f && PC->GetPawn() && !EstMort(PC->GetPawn()) && Maintenant < FinReapparition - 0.5f)
		{
			// deja revenu (reanimateur, ami...)
		}
	}
	if (Reglages.bEcranFin)
	{
		SuivreFinsDeManche();
	}
}

void ARythmeChelles::Photographier()
{
	// compteurs de chacun au debut de la manche : l'ecran de fin montrera ce qui a ete fait PENDANT la manche
	Photo.Reset();
	UWorld* W = GetWorld();
	for (TActorIterator<ARelaisRythme> It(W); It; ++It)
	{
		TArray<int32> C;
		C.Add(It->Kills);
		Photo.Add(It->Nom, C);
	}
	if (ClasseRelaisSoutien)
	{
		for (TActorIterator<AActor> It(W, ClasseRelaisSoutien); It; ++It)
		{
			FStrProperty* PN = FindFProperty<FStrProperty>(It->GetClass(), TEXT("Nom"));
			FArrayProperty* PA = FindFProperty<FArrayProperty>(It->GetClass(), TEXT("Compteurs"));
			if (!PN || !PA)
			{
				continue;
			}
			const FString Nom = PN->GetPropertyValue_InContainer(*It);
			TArray<int32>& C = Photo.FindOrAdd(Nom);
			if (C.Num() == 0)
			{
				C.Add(0);
			}
			const TArray<int32>* Valeurs = PA->ContainerPtrToValuePtr<TArray<int32>>(*It);
			if (Valeurs)
			{
				C.Append(*Valeurs);
			}
		}
	}
}

void ARythmeChelles::SuivreFinsDeManche()
{
	UWorld* W = GetWorld();
	if (ClassePvP)
	{
		for (TActorIterator<AActor> It(W, ClassePvP); It; ++It)
		{
			int32 Etat = 0; // 0 attente, 1 en cours, 2 scores
			if (RyLireEntier(*It, TEXT("Manche"), Etat))
			{
				if (Etat == 1 && EtatPvPVu != 1)
				{
					Photographier();
				}
				if (Etat == 2 && EtatPvPVu == 1)
				{
					FaireBilan(TEXT("FIN DE LA MANCHE PvP"));
				}
				EtatPvPVu = Etat;
			}
			break;
		}
	}
	if (ClasseSurvie)
	{
		for (TActorIterator<AActor> It(W, ClasseSurvie); It; ++It)
		{
			int32 Mode = 0, Etat = 0; // Etat : 0 inactif, 1 pause, 2 vague, 3 fin
			if (RyLireEntier(*It, TEXT("Mode"), Mode) && RyLireEntier(*It, TEXT("Etat"), Etat))
			{
				const int32 E = Mode == 1 ? Etat : 0;
				if ((E == 1 || E == 2) && (EtatSurvieVu == 0 || EtatSurvieVu == 3))
				{
					Photographier();
				}
				if (E == 3 && EtatSurvieVu != 3 && EtatSurvieVu > 0)
				{
					FaireBilan(TEXT("FIN DU DERNIER REFUGE"));
				}
				EtatSurvieVu = E;
			}
			break;
		}
	}
}

void ARythmeChelles::FaireBilan(const FString& Titre)
{
	UWorld* W = GetWorld();
	// Colonnes : 0 eliminations, puis les compteurs de ChellesSoutien (reanimation, soin, munitions, objectif, marquage)
	struct FLigne { FString Nom; TArray<int32> Valeurs; };
	TArray<FLigne> Joueurs;
	auto Trouver = [&Joueurs](const FString& Nom) -> FLigne&
	{
		for (FLigne& L : Joueurs)
		{
			if (L.Nom == Nom)
			{
				return L;
			}
		}
		FLigne& L = Joueurs.AddDefaulted_GetRef();
		L.Nom = Nom;
		L.Valeurs.Init(0, 6);
		return L;
	};
	for (TActorIterator<ARelaisRythme> It(W); It; ++It)
	{
		Trouver(It->Nom).Valeurs[0] = It->Kills;
	}
	if (ClasseRelaisSoutien)
	{
		for (TActorIterator<AActor> It(W, ClasseRelaisSoutien); It; ++It)
		{
			FStrProperty* PN = FindFProperty<FStrProperty>(It->GetClass(), TEXT("Nom"));
			FArrayProperty* PA = FindFProperty<FArrayProperty>(It->GetClass(), TEXT("Compteurs"));
			if (!PN || !PA)
			{
				continue;
			}
			FLigne& L = Trouver(PN->GetPropertyValue_InContainer(*It));
			if (const TArray<int32>* Valeurs = PA->ContainerPtrToValuePtr<TArray<int32>>(*It))
			{
				for (int32 i = 0; i < 5 && i < Valeurs->Num(); ++i)
				{
					L.Valeurs[i + 1] = (*Valeurs)[i];
				}
			}
		}
	}
	// on retire ce qui etait deja fait au debut de la manche
	for (FLigne& L : Joueurs)
	{
		if (const TArray<int32>* Avant = Photo.Find(L.Nom))
		{
			for (int32 i = 0; i < 6 && i < Avant->Num(); ++i)
			{
				L.Valeurs[i] = FMath::Max(0, L.Valeurs[i] - (*Avant)[i]);
			}
		}
	}
	const TCHAR* Titres[6] = { TEXT("MEILLEUR TIREUR"), TEXT("LE PLUS DE R\u00C9ANIMATIONS"), TEXT("LE PLUS DE SOINS"),
		TEXT("LE PLUS DE MUNITIONS FOURNIES"), TEXT("LE PLUS LONGTEMPS SUR L'OBJECTIF"), TEXT("MEILLEUR \u00C9CLAIREUR") };
	const TCHAR* Unites[6] = { TEXT("\u00E9liminations"), TEXT("r\u00E9animations"), TEXT("soins"), TEXT("amis servis"), TEXT("s"), TEXT("marquages") };
	FString T = Titre + TEXT("\n");
	int32 Lignes = 0;
	for (int32 i = 0; i < 6; ++i)
	{
		const FLigne* Meilleur = nullptr;
		for (const FLigne& L : Joueurs)
		{
			if (L.Valeurs[i] > 0 && (!Meilleur || L.Valeurs[i] > Meilleur->Valeurs[i]))
			{
				Meilleur = &L;
			}
		}
		if (Meilleur)
		{
			T += FString::Printf(TEXT("\n%s : %s (%d %s)"), Titres[i], *Meilleur->Nom, Meilleur->Valeurs[i], Unites[i]);
			++Lignes;
		}
	}
	APlayerController* PC = PCLocal();
	const FString MonNom = RyNom(PC);
	for (const FLigne& L : Joueurs)
	{
		if (L.Nom == MonNom)
		{
			T += FString::Printf(TEXT("\n\nTOI : %d \u00E9liminations, %d r\u00E9animations, %d soins, %d munitions, %d s sur l'objectif, %d marquages"),
				L.Valeurs[0], L.Valeurs[1], L.Valeurs[2], L.Valeurs[3], L.Valeurs[4], L.Valeurs[5]);
		}
	}
	if (Lignes == 0)
	{
		T += TEXT("\nPersonne n'a encore marqu\u00E9 de points : \u00E0 la prochaine !");
	}
	Bilan = T;
	AgeBilan = 0.f;
	Photographier(); // la manche suivante repart de zero
}

void ARythmeChelles::DonnerRubixLocaux(int32 Quantite, const FString& Raison) const
{
	IConsoleObject* Objet = IConsoleManager::Get().FindConsoleObject(TEXT("Chelles.Commerces"));
	IConsoleCommand* Cmd = Objet ? Objet->AsCommand() : nullptr;
	if (!Cmd || Quantite <= 0)
	{
		return;
	}
	TArray<FString> Arguments;
	Arguments.Add(TEXT("Pieces"));
	Arguments.Add(FString::FromInt(Quantite));
	Arguments.Add(Raison);
	FOutputDeviceNull Rien;
	Cmd->Execute(Arguments, GetWorld(), Rien);
}

void ARythmeChelles::Son(const FString& Chemin, float Volume) const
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

bool ARythmeChelles::EcranVisible() const
{
	return Reglages.bActif && PCLocal() != nullptr;
}

void ARythmeChelles::Largages(TArray<ALargageRythme*>& Liste) const
{
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<ALargageRythme> It(W); It; ++It)
		{
			if (!It->bOuvert)
			{
				Liste.Add(*It);
			}
		}
	}
}

// =====================================================================================================
// Console
// =====================================================================================================

void ARythmeChelles::Commande(const TArray<FString>& Arguments)
{
	const FString Quoi = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("Info"));
	if (Quoi.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		Reglages.Lire();
		return;
	}
	if (Quoi.Equals(TEXT("Bilan"), ESearchCase::IgnoreCase))
	{
		FaireBilan(TEXT("BILAN DE LA PARTIE"));
		return;
	}
	if (GetNetMode() != NM_Client)
	{
		if (Quoi.Equals(TEXT("Largage"), ESearchCase::IgnoreCase)) { Lancer(EEvenementRythme::Largage); return; }
		if (Quoi.Equals(TEXT("Brouillard"), ESearchCase::IgnoreCase)) { Lancer(EEvenementRythme::Brouillard); return; }
		if (Quoi.Equals(TEXT("Adrenaline"), ESearchCase::IgnoreCase))
		{
			if (FinAdrenaline < 0.f)
			{
				Lancer(EEvenementRythme::Adrenaline);
			}
			return;
		}
	}
	const UWorld* W = GetWorld();
	const FString T = FString::Printf(TEXT("[Rythme] prochain evenement dans %.0f s, %d ennemis suivis"),
		W && ProchainEvenement > 0.f ? ProchainEvenement - W->GetTimeSeconds() : -1.f, Cibles.Num());
	UE_LOG(LogTemp, Log, TEXT("%s"), *T);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Yellow, T);
	}
}
