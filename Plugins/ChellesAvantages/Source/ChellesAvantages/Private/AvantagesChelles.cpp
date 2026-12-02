// CHELLES 3D - Avantages (2026-12-02) : cartes d'avantages de manche. Voir AvantagesChelles.h.
#include "AvantagesChelles.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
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
	bool AvOui(const FString& T)
	{
		return T.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || T.Equals(TEXT("1")) || T.Equals(TEXT("true"), ESearchCase::IgnoreCase)
			|| T.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
	}

	FNumericProperty* AvPropriete(const UObject* O, std::initializer_list<const TCHAR*> Noms)
	{
		if (!O)
		{
			return nullptr;
		}
		for (const TCHAR* Nom : Noms)
		{
			if (FNumericProperty* P = FindFProperty<FNumericProperty>(O->GetClass(), Nom))
			{
				return P;
			}
		}
		return nullptr;
	}

	double AvLire(FNumericProperty* P, const UObject* O)
	{
		const void* Ptr = P->ContainerPtrToValuePtr<void>(O);
		return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(Ptr) : (double)P->GetSignedIntPropertyValue(Ptr);
	}

	void AvEcrire(FNumericProperty* P, UObject* O, double V)
	{
		void* Ptr = P->ContainerPtrToValuePtr<void>(O);
		if (P->IsFloatingPoint())
		{
			P->SetFloatingPointPropertyValue(Ptr, V);
		}
		else
		{
			P->SetIntPropertyValue(Ptr, (int64)FMath::RoundToInt((float)V));
		}
	}

	FNumericProperty* AvVie(const APawn* P) { return AvPropriete(P, { TEXT("HealthCurrent"), TEXT("Health"), TEXT("CurrentHealth"), TEXT("Vie") }); }
	FNumericProperty* AvVieMax(const APawn* P) { return AvPropriete(P, { TEXT("HealthMax"), TEXT("MaxHealth"), TEXT("VieMax") }); }

	/** Vie et vie max (false si illisible). */
	bool AvLireVie(APawn* P, double& Vie, double& Max)
	{
		FNumericProperty* V = AvVie(P);
		if (!V)
		{
			return false;
		}
		Vie = AvLire(V, P);
		FNumericProperty* M = AvVieMax(P);
		Max = M ? AvLire(M, P) : FMath::Max(100.0, Vie);
		return Max > 0.0;
	}

	void AvMettreVie(APawn* P, double Nouvelle)
	{
		if (FNumericProperty* V = AvVie(P))
		{
			AvEcrire(V, P, Nouvelle);
			P->ForceNetUpdate();
		}
	}

	bool AvMort(const APawn* P)
	{
		if (!IsValid(P) || P->IsPendingKillPending())
		{
			return true;
		}
		for (const TCHAR* Nom : { TEXT("isDead"), TEXT("IsDead"), TEXT("bIsDead"), TEXT("Dead") })
		{
			if (FBoolProperty* B = FindFProperty<FBoolProperty>(P->GetClass(), Nom))
			{
				if (B->GetPropertyValue_InContainer(P))
				{
					return true;
				}
			}
		}
		if (FNumericProperty* V = AvVie(P))
		{
			return AvLire(V, P) <= 0.0;
		}
		return false;
	}

	bool AvLireEntier(const UObject* O, const TCHAR* Nom, int32& Valeur)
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
}

// =====================================================================================================
// Reglages
// =====================================================================================================

void FReglagesAvantages::Lire()
{
	*this = FReglagesAvantages();
	const FString Chemin = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesAvantages"), TEXT("Avantages.txt"));
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Avantages] %s introuvable : reglages par defaut."), *Chemin);
		return;
	}
	const TCHAR* Noms[EAvantage::Nombre] = { TEXT("Sprinteur"), TEXT("Kangourou"), TEXT("Blinde"), TEXT("Regeneration"),
		TEXT("Ravitaille"), TEXT("SecondSouffle"), TEXT("Pactole"), TEXT("Erudit") };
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

		if (Est(TEXT("Avantages.Actif"))) bActif = AvOui(Valeur);
		else if (Est(TEXT("Avantages.AuDepart"))) bAuDepart = AvOui(Valeur);
		else if (Est(TEXT("Avantages.ApresMort"))) bApresMort = AvOui(Valeur);
		else if (Est(TEXT("Avantages.Secondes"))) Delai = FMath::Clamp(N, 3.f, 120.f);
		else if (Est(TEXT("Compensation.PointsMax"))) PointsMax = FMath::Clamp(FMath::RoundToInt(N), 0, 3);
		else if (Est(TEXT("Son.Carte"))) SonCarte = Valeur;
		else if (Est(TEXT("Son.Choix"))) SonChoix = Valeur;
		else if (Cle.StartsWith(TEXT("Carte."), ESearchCase::IgnoreCase))
		{
			// Carte.Sprinteur = 10 | 20   (normale | puissante ; 0 = carte retiree)
			const FString Nom = Cle.Mid(6);
			FString A, B;
			if (!Valeur.Split(TEXT("|"), &A, &B))
			{
				A = Valeur;
				B = Valeur;
			}
			for (int32 i = 0; i < EAvantage::Nombre; ++i)
			{
				if (Nom.Equals(Noms[i], ESearchCase::IgnoreCase))
				{
					Normal[i] = FMath::Max(0.f, FCString::Atof(*A.TrimStartAndEnd().Replace(TEXT(","), TEXT("."))));
					Puissant[i] = FMath::Max(0.f, FCString::Atof(*B.TrimStartAndEnd().Replace(TEXT(","), TEXT("."))));
				}
			}
		}
	}
}

// =====================================================================================================
// Base
// =====================================================================================================

AAvantagesChelles::AAvantagesChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	SetActorHiddenInGame(true);
}

void AAvantagesChelles::BeginPlay()
{
	Super::BeginPlay();
	Reglages.Lire();
	ClassePvP = FindObject<UClass>(ANY_PACKAGE, TEXT("PvPChelles"));
	ClasseSurvie = FindObject<UClass>(ANY_PACKAGE, TEXT("SurvieChelles"));
	ClasseArsenalRelais = FindObject<UClass>(ANY_PACKAGE, TEXT("ArsenalRelais"));
	if (GetNetMode() != NM_DedicatedServer)
	{
		CreerEcran();
	}
	UE_LOG(LogTemp, Log, TEXT("[Avantages] Pret (%s), %.0f s pour choisir, %d points de compensation au plus."),
		Reglages.bActif ? TEXT("actif") : TEXT("DESACTIVE"), Reglages.Delai, Reglages.PointsMax);
}

void AAvantagesChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	FermerFenetre();
	RetirerEcran();
	Super::EndPlay(Raison);
}

void AAvantagesChelles::Tick(float DeltaSeconds)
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

APlayerController* AAvantagesChelles::PCLocal() const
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

ARelaisAvantages* AAvantagesChelles::RelaisDe(APlayerController* PC) const
{
	UWorld* W = GetWorld();
	if (!PC || !W)
	{
		return nullptr;
	}
	for (TActorIterator<ARelaisAvantages> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

void AAvantagesChelles::GererRelais()
{
	UWorld* W = GetWorld();
	TArray<APlayerController*> Servis;
	TArray<ARelaisAvantages*> Liste;
	for (TActorIterator<ARelaisAvantages> It(W); It; ++It)
	{
		Liste.Add(*It);
	}
	for (ARelaisAvantages* R : Liste)
	{
		APlayerController* PC = Cast<APlayerController>(R->GetOwner());
		if (!PC)
		{
			R->Destroy();
			continue;
		}
		Servis.Add(PC);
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
		W->SpawnActor<ARelaisAvantages>(ARelaisAvantages::StaticClass(), FTransform::Identity, Params);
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
// Serveur
// =====================================================================================================

void AAvantagesChelles::TickServeur(float Maintenant)
{
	UWorld* W = GetWorld();
	SuivreManches();
	const bool bRegen = Maintenant >= ProchaineRegen;
	if (bRegen)
	{
		ProchaineRegen = Maintenant + 1.f;
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || !RelaisDe(PC))
		{
			continue; // le relais arrive dans 2 s au plus
		}
		FEtatAvantages& E = Etats.FindOrAdd(PC);
		ACharacter* Perso = Cast<ACharacter>(PC->GetPawn());

		// mort : la carte est perdue, un point de compensation est gagne
		if (E.bAvaitPerso && !E.bMort && (!E.Perso.IsValid() || AvMort(E.Perso.Get())))
		{
			E.bMort = true;
			E.Points = FMath::Min(E.Points + 1, Reglages.PointsMax);
			Retirer(PC, E);
			MettreAJourRelais(PC, E);
		}

		// nouveau personnage (arrivee en jeu ou reapparition)
		if (Perso && Perso != E.Perso.Get() && !AvMort(Perso))
		{
			const bool bAncienVivant = E.Perso.IsValid() && !AvMort(E.Perso.Get());
			E.Perso = Perso;
			Perso->OnTakeAnyDamage.AddUniqueDynamic(this, &AAvantagesChelles::JoueurTouche);
			if (bAncienVivant)
			{
				// simple changement de personnage (apparence) : la carte suit
				Appliquer(PC, E);
			}
			else
			{
				const bool bReapparition = E.bAvaitPerso;
				E.bAvaitPerso = true;
				E.bMort = false;
				E.bSouffleUtilise = false;
				if (bReapparition ? Reglages.bApresMort : Reglages.bAuDepart)
				{
					Proposer(PC, E);
				}
			}
		}

		// temps ecoule pour choisir : premiere carte
		if (E.FinChoix > 0.f && Maintenant > E.FinChoix + 2.f)
		{
			if (ARelaisAvantages* R = RelaisDe(PC))
			{
				ChoisirServeur(R, 0);
			}
		}

		// effets qui durent
		APawn* Pion = E.Perso.Get();
		if (E.Carte == EAvantage::Aucun || !Pion || AvMort(Pion))
		{
			continue;
		}
		const float V = Reglages.Valeur(E.Carte, E.bPuissante);
		if (E.Carte == EAvantage::Regeneration && bRegen)
		{
			double Vie = 0.0, Max = 0.0;
			if (AvLireVie(Pion, Vie, Max) && Vie > 0.0 && Vie < Max)
			{
				AvMettreVie(Pion, FMath::Min(Max, Vie + V));
			}
		}
		else if (E.Carte == EAvantage::Ravitaille && Maintenant >= E.ProchainRavitaillement)
		{
			E.ProchainRavitaillement = Maintenant + 90.f;
			DonnerMunitions(PC, FMath::RoundToInt(V), FMath::RoundToInt(V * 0.6f));
		}
	}
}

void AAvantagesChelles::SuivreManches()
{
	UWorld* W = GetWorld();
	bool bNouvelle = false;
	FString Quoi;
	if (ClassePvP)
	{
		for (TActorIterator<AActor> It(W, ClassePvP); It; ++It)
		{
			int32 Manche = 0;
			if (AvLireEntier(*It, TEXT("NumeroManche"), Manche))
			{
				if (MancheVue >= 0 && Manche > MancheVue && Manche > 0)
				{
					bNouvelle = true;
					Quoi = FString::Printf(TEXT("MANCHE PvP %d"), Manche);
				}
				MancheVue = Manche;
			}
			break;
		}
	}
	if (ClasseSurvie)
	{
		for (TActorIterator<AActor> It(W, ClasseSurvie); It; ++It)
		{
			int32 Mode = 0, Vague = 0;
			if (AvLireEntier(*It, TEXT("Mode"), Mode) && AvLireEntier(*It, TEXT("Vague"), Vague))
			{
				const int32 V = (Mode == 1) ? Vague : 0; // 1 = DERNIER REFUGE
				if (VagueVue >= 0 && V >= 1 && (VagueVue == 0 || V < VagueVue))
				{
					bNouvelle = true;
					Quoi = TEXT("DERNIER REFUGE");
				}
				VagueVue = V;
			}
			break;
		}
	}
	if (!bNouvelle)
	{
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("[Avantages] Nouvelle manche (%s) : nouvelles cartes pour tout le monde."), *Quoi);
	for (auto It = Etats.CreateIterator(); It; ++It)
	{
		APlayerController* PC = It.Key().Get();
		FEtatAvantages& E = It.Value();
		if (PC && E.Perso.IsValid() && !AvMort(E.Perso.Get()))
		{
			Retirer(PC, E);
			E.bSouffleUtilise = false;
			Proposer(PC, E);
		}
	}
}

void AAvantagesChelles::Proposer(APlayerController* PC, FEtatAvantages& E)
{
	ARelaisAvantages* R = RelaisDe(PC);
	if (!R)
	{
		return;
	}
	TArray<uint8> Pioche;
	for (uint8 i = 0; i < EAvantage::Nombre; ++i)
	{
		if (Reglages.Normal[i] > 0.f || Reglages.Puissant[i] > 0.f)
		{
			Pioche.Add(i);
		}
	}
	if (Pioche.Num() == 0)
	{
		return;
	}
	E.Proposees.Reset();
	while (E.Proposees.Num() < 3 && Pioche.Num() > 0)
	{
		const int32 i = FMath::RandRange(0, Pioche.Num() - 1);
		E.Proposees.Add(Pioche[i]);
		Pioche.RemoveAtSwap(i);
	}
	// points de compensation : une carte puissante par point, utilises pour ce tirage seulement
	const int32 NbPuissantes = FMath::Min(E.Points, E.Proposees.Num());
	E.Masque = 0;
	TArray<int32> Places;
	for (int32 i = 0; i < E.Proposees.Num(); ++i)
	{
		Places.Add(i);
	}
	for (int32 k = 0; k < NbPuissantes; ++k)
	{
		const int32 j = FMath::RandRange(0, Places.Num() - 1);
		E.Masque |= (1 << Places[j]);
		Places.RemoveAtSwap(j);
	}
	E.Points -= NbPuissantes;
	E.FinChoix = GetWorld()->GetTimeSeconds() + Reglages.Delai;
	MettreAJourRelais(PC, E);
	R->ClientProposer(E.Proposees, E.Masque, Reglages.Delai);
	UE_LOG(LogTemp, Log, TEXT("[Avantages] Cartes proposees a %s : %s / %s / %s (puissantes %d)"), *GetNameSafe(PC),
		*NomCarte(E.Proposees.IsValidIndex(0) ? E.Proposees[0] : 255), *NomCarte(E.Proposees.IsValidIndex(1) ? E.Proposees[1] : 255),
		*NomCarte(E.Proposees.IsValidIndex(2) ? E.Proposees[2] : 255), NbPuissantes);
}

void AAvantagesChelles::ChoisirServeur(ARelaisAvantages* R, uint8 Index)
{
	APlayerController* PC = R ? Cast<APlayerController>(R->GetOwner()) : nullptr;
	FEtatAvantages* E = PC ? Etats.Find(PC) : nullptr;
	if (!E || E->FinChoix <= 0.f || E->Proposees.Num() == 0)
	{
		return;
	}
	const int32 i = FMath::Clamp((int32)Index, 0, E->Proposees.Num() - 1);
	Retirer(PC, *E);
	E->Carte = E->Proposees[i];
	E->bPuissante = (E->Masque & (1 << i)) != 0;
	E->FinChoix = -1.f;
	E->ProchainRavitaillement = 0.f; // ravitaille : tout de suite
	Appliquer(PC, *E);
	MettreAJourRelais(PC, *E);
	R->ClientCarte(E->Carte, E->bPuissante, FString::Printf(TEXT("%s%s"), *NomCarte(E->Carte), E->bPuissante ? TEXT(" PUISSANTE") : TEXT("")));
	UE_LOG(LogTemp, Log, TEXT("[Avantages] %s choisit %s%s."), *GetNameSafe(PC), *NomCarte(E->Carte), E->bPuissante ? TEXT(" (puissante)") : TEXT(""));
}

void AAvantagesChelles::Appliquer(APlayerController* PC, FEtatAvantages& E)
{
	ACharacter* Perso = E.Perso.Get();
	UCharacterMovementComponent* M = Perso ? Perso->GetCharacterMovement() : nullptr;
	const float V = Reglages.Valeur(E.Carte, E.bPuissante);
	float MultVitesse = 1.f, MultSaut = 1.f;
	if (E.Carte == EAvantage::Sprinteur) MultVitesse = 1.f + V / 100.f;
	if (E.Carte == EAvantage::Kangourou) MultSaut = 1.f + V / 100.f;
	if (M)
	{
		E.VitesseBase = M->MaxWalkSpeed;
		E.SautBase = M->JumpZVelocity;
		M->MaxWalkSpeed = E.VitesseBase * MultVitesse;
		M->JumpZVelocity = E.SautBase * MultSaut;
	}
	if (MultVitesse != 1.f || MultSaut != 1.f)
	{
		if (ARelaisAvantages* R = RelaisDe(PC))
		{
			R->ClientMouvement(MultVitesse, MultSaut);
		}
	}
}

void AAvantagesChelles::Retirer(APlayerController* PC, FEtatAvantages& E)
{
	const bool bMouvement = E.Carte == EAvantage::Sprinteur || E.Carte == EAvantage::Kangourou;
	ACharacter* Perso = E.Perso.Get();
	if (bMouvement && Perso && E.VitesseBase > 0.f)
	{
		if (UCharacterMovementComponent* M = Perso->GetCharacterMovement())
		{
			M->MaxWalkSpeed = E.VitesseBase;
			M->JumpZVelocity = E.SautBase;
		}
	}
	if (bMouvement)
	{
		if (ARelaisAvantages* R = RelaisDe(PC))
		{
			R->ClientMouvement(1.f, 1.f);
		}
	}
	E.Carte = EAvantage::Aucun;
	E.bPuissante = false;
	E.VitesseBase = 0.f;
	E.SautBase = 0.f;
}

void AAvantagesChelles::MettreAJourRelais(APlayerController* PC, const FEtatAvantages& E)
{
	if (ARelaisAvantages* R = RelaisDe(PC))
	{
		R->Carte = E.Carte;
		R->bPuissante = E.bPuissante;
		R->Points = E.Points;
		R->ForceNetUpdate();
	}
}

void AAvantagesChelles::DonnerMunitions(APlayerController* PC, int32 Mitrailleuse, int32 Flammes) const
{
	UWorld* W = GetWorld();
	if (!PC || !W || !ClasseArsenalRelais)
	{
		return;
	}
	for (TActorIterator<AActor> It(W, ClasseArsenalRelais); It; ++It)
	{
		if (It->GetOwner() != PC)
		{
			continue;
		}
		if (FIntProperty* P = FindFProperty<FIntProperty>(It->GetClass(), TEXT("ChargeMitrailleuse")))
		{
			P->SetPropertyValue_InContainer(*It, P->GetPropertyValue_InContainer(*It) + Mitrailleuse);
		}
		if (FIntProperty* P = FindFProperty<FIntProperty>(It->GetClass(), TEXT("ChargeFlammes")))
		{
			P->SetPropertyValue_InContainer(*It, P->GetPropertyValue_InContainer(*It) + Flammes);
		}
		It->ForceNetUpdate();
		return;
	}
}

void AAvantagesChelles::JoueurTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur)
{
	APawn* Pion = Cast<APawn>(Touche);
	APlayerController* PC = Pion ? Cast<APlayerController>(Pion->GetController()) : nullptr;
	FEtatAvantages* E = PC ? Etats.Find(PC) : nullptr;
	if (!E || Degats <= 0.f || E->Carte == EAvantage::Aucun || E->Perso.Get() != Pion)
	{
		return;
	}
	double Vie = 0.0, Max = 0.0;
	if (!AvLireVie(Pion, Vie, Max) || Vie <= 0.0)
	{
		return; // la vie a deja ete retiree par le Blueprint du personnage ; mort = rien a rendre
	}
	const float V = Reglages.Valeur(E->Carte, E->bPuissante);
	if (E->Carte == EAvantage::Blinde)
	{
		AvMettreVie(Pion, FMath::Min(Max, Vie + double(Degats) * FMath::Clamp(V, 0.f, 90.f) / 100.0));
	}
	else if (E->Carte == EAvantage::SecondSouffle && !E->bSouffleUtilise && Vie < Max * 0.25)
	{
		E->bSouffleUtilise = true;
		AvMettreVie(Pion, FMath::Max(Vie, Max * FMath::Clamp(V, 1.f, 100.f) / 100.0));
		if (ARelaisAvantages* R = RelaisDe(PC))
		{
			R->ClientCarte(EAvantage::Aucun, false, TEXT("SECOND SOUFFLE !"));
		}
	}
}

// =====================================================================================================
// Textes
// =====================================================================================================

FString AAvantagesChelles::NomCarte(uint8 Carte)
{
	switch (Carte)
	{
	case EAvantage::Sprinteur: return TEXT("SPRINTEUR");
	case EAvantage::Kangourou: return TEXT("KANGOUROU");
	case EAvantage::Blinde: return TEXT("BLIND\u00C9");
	case EAvantage::Regeneration: return TEXT("R\u00C9G\u00C9N\u00C9RATION");
	case EAvantage::Ravitaille: return TEXT("RAVITAILL\u00C9");
	case EAvantage::SecondSouffle: return TEXT("SECOND SOUFFLE");
	case EAvantage::Pactole: return TEXT("PACTOLE");
	case EAvantage::Erudit: return TEXT("\u00C9RUDIT");
	default: return TEXT("AUCUN");
	}
}

FString AAvantagesChelles::TexteCarte(uint8 Carte, bool bPuissante) const
{
	const int32 V = FMath::RoundToInt(Reglages.Valeur(Carte, bPuissante));
	switch (Carte)
	{
	case EAvantage::Sprinteur: return FString::Printf(TEXT("Course +%d %%"), V);
	case EAvantage::Kangourou: return FString::Printf(TEXT("Saut +%d %%"), V);
	case EAvantage::Blinde: return FString::Printf(TEXT("D\u00E9g\u00E2ts re\u00E7us -%d %%"), V);
	case EAvantage::Regeneration: return FString::Printf(TEXT("+%d vie chaque seconde"), V);
	case EAvantage::Ravitaille: return FString::Printf(TEXT("+%d munitions lourdes\ntoutes les 90 s"), V);
	case EAvantage::SecondSouffle: return FString::Printf(TEXT("Une fois : presque mort,\ntu remontes \u00E0 %d %% de vie"), V);
	case EAvantage::Pactole: return FString::Printf(TEXT("+%d RUBIX tout de suite"), V);
	case EAvantage::Erudit: return FString::Printf(TEXT("+%d XP tout de suite"), V);
	default: return FString();
	}
}

// =====================================================================================================
// Machine du joueur
// =====================================================================================================

void AAvantagesChelles::ProposerLocal(const TArray<uint8>& Cartes, uint8 Puissantes, float Delai)
{
	CartesLocales = Cartes;
	PuissantesLocales = Puissantes;
	UWorld* W = GetWorld();
	FinChoixLocal = (W ? W->GetTimeSeconds() : 0.f) + Delai;
	bChoixEnAttente = true; // la fenetre s'ouvre des qu'aucun menu n'est ouvert
}

void AAvantagesChelles::JoueurLocal(float Dt)
{
	AgeAnnonce += Dt;
	UWorld* W = GetWorld();
	APlayerController* PC = PCLocal();
	if (!W || !PC)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	if (bChoixEnAttente && !bFenetreOuverte)
	{
		if (Maintenant > FinChoixLocal)
		{
			bChoixEnAttente = false; // le serveur a deja pris la 1re carte
		}
		else if (PC->GetPawn() && !PC->bShowMouseCursor)
		{
			OuvrirFenetre();
		}
	}
	if (bFenetreOuverte && Maintenant > FinChoixLocal)
	{
		FermerFenetre();
	}
	// course / saut : un nouveau personnage repart des valeurs normales
	ACharacter* Perso = Cast<ACharacter>(PC->GetPawn());
	if (Perso && Perso != PersoLocal.Get() && GetNetMode() == NM_Client)
	{
		PersoLocal = Perso;
		if (UCharacterMovementComponent* M = Perso->GetCharacterMovement())
		{
			VitesseLocale = M->MaxWalkSpeed;
			SautLocal = M->JumpZVelocity;
		}
		MultVitesseLocal = 1.f;
		MultSautLocal = 1.f;
	}
}

void AAvantagesChelles::MouvementLocal(float MultVitesse, float MultSaut)
{
	if (GetNetMode() != NM_Client)
	{
		return; // solo / hote : le serveur l'a deja fait sur le meme personnage
	}
	APlayerController* PC = PCLocal();
	ACharacter* Perso = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UCharacterMovementComponent* M = Perso ? Perso->GetCharacterMovement() : nullptr;
	if (!M)
	{
		return;
	}
	if (Perso != PersoLocal.Get() || VitesseLocale <= 0.f)
	{
		PersoLocal = Perso;
		VitesseLocale = M->MaxWalkSpeed / FMath::Max(MultVitesseLocal, 0.01f);
		SautLocal = M->JumpZVelocity / FMath::Max(MultSautLocal, 0.01f);
	}
	MultVitesseLocal = MultVitesse;
	MultSautLocal = MultSaut;
	M->MaxWalkSpeed = VitesseLocale * MultVitesse;
	M->JumpZVelocity = SautLocal * MultSaut;
}

void AAvantagesChelles::CarteLocale(uint8 Carte, bool bPuissante, const FString& Message)
{
	bChoixEnAttente = false;
	FermerFenetre();
	const int32 V = FMath::RoundToInt(Reglages.Valeur(Carte, bPuissante));
	if (Carte == EAvantage::Pactole)
	{
		DonnerRubixLocaux(V);
	}
	else if (Carte == EAvantage::Erudit)
	{
		DonnerXPLocale(V);
	}
	Annonce = Carte == EAvantage::Aucun ? Message : FString::Printf(TEXT("%s : %s"), *Message, *TexteCarte(Carte, bPuissante).Replace(TEXT("\n"), TEXT(" ")));
	AgeAnnonce = 0.f;
	Son(Reglages.SonChoix, 0.5f);
}

void AAvantagesChelles::Cliquer(int32 Index)
{
	if (!bFenetreOuverte)
	{
		return;
	}
	if (ARelaisAvantages* R = RelaisDe(PCLocal()))
	{
		R->ServeurChoisir((uint8)FMath::Clamp(Index, 0, 2));
	}
	bChoixEnAttente = false;
	FermerFenetre();
}

void AAvantagesChelles::OuvrirFenetre()
{
	UWorld* W = GetWorld();
	UGameViewportClient* VueJeu = W ? W->GetGameViewport() : nullptr;
	APlayerController* PC = PCLocal();
	if (!VueJeu || !PC || bFenetreOuverte || CartesLocales.Num() == 0)
	{
		return;
	}
	bFenetreOuverte = true;
	Fenetre = CreerFenetre();
	VueJeu->AddViewportWidgetContent(Fenetre.ToSharedRef(), 21);
	bCurseurAvant = PC->bShowMouseCursor;
	PC->bShowMouseCursor = true;
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(Mode);
	PC->SetIgnoreLookInput(true);
	Son(Reglages.SonCarte, 0.4f);
}

void AAvantagesChelles::FermerFenetre()
{
	if (!bFenetreOuverte)
	{
		return;
	}
	bFenetreOuverte = false;
	if (Fenetre.IsValid())
	{
		if (UWorld* W = GetWorld())
		{
			if (UGameViewportClient* VueJeu = W->GetGameViewport())
			{
				VueJeu->RemoveViewportWidgetContent(Fenetre.ToSharedRef());
			}
		}
		Fenetre.Reset();
	}
	if (APlayerController* PC = PCLocal())
	{
		PC->bShowMouseCursor = bCurseurAvant;
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetIgnoreLookInput(false);
	}
}

float AAvantagesChelles::SecondesPourChoisir() const
{
	const UWorld* W = GetWorld();
	return W ? FMath::Max(0.f, FinChoixLocal - W->GetTimeSeconds()) : 0.f;
}

bool AAvantagesChelles::EcranVisible() const
{
	APlayerController* PC = PCLocal();
	return Reglages.bActif && PC && PC->GetPawn();
}

FString AAvantagesChelles::TexteBandeau() const
{
	APlayerController* PC = PCLocal();
	ARelaisAvantages* R = RelaisDe(PC);
	if (!R)
	{
		return FString();
	}
	FString T;
	if (R->Carte != EAvantage::Aucun)
	{
		T = FString::Printf(TEXT("AVANTAGE : %s%s - %s"), *NomCarte(R->Carte), R->bPuissante ? TEXT(" PUISSANT") : TEXT(""),
			*TexteCarte(R->Carte, R->bPuissante).Replace(TEXT("\n"), TEXT(" ")));
	}
	if (R->Points > 0)
	{
		T += FString::Printf(TEXT("%sPOINTS DE COMPENSATION : %d"), T.IsEmpty() ? TEXT("") : TEXT("\n"), R->Points);
	}
	return T;
}

void AAvantagesChelles::DonnerRubixLocaux(int32 Quantite) const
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
	Arguments.Add(TEXT("carte PACTOLE"));
	FOutputDeviceNull Rien;
	Cmd->Execute(Arguments, GetWorld(), Rien);
}

void AAvantagesChelles::DonnerXPLocale(int32 Quantite) const
{
	UWorld* W = GetWorld();
	UClass* Classe = FindObject<UClass>(ANY_PACKAGE, TEXT("PouvoirsChelles"));
	if (!W || !Classe || Quantite <= 0)
	{
		return;
	}
	for (TActorIterator<AActor> It(W, Classe); It; ++It)
	{
		UFunction* F = It->FindFunction(TEXT("GagnerXPBonus"));
		if (!F || F->ParmsSize <= 0)
		{
			return;
		}
		uint8* Params = (uint8*)FMemory_Alloca(F->ParmsSize);
		FMemory::Memzero(Params, F->ParmsSize);
		for (TFieldIterator<FProperty> P(F); P && P->HasAnyPropertyFlags(CPF_Parm); ++P)
		{
			P->InitializeValue_InContainer(Params);
		}
		if (FIntProperty* PQ = CastField<FIntProperty>(F->FindPropertyByName(TEXT("Quantite"))))
		{
			PQ->SetPropertyValue_InContainer(Params, Quantite);
		}
		if (FStrProperty* PR = CastField<FStrProperty>(F->FindPropertyByName(TEXT("Raison"))))
		{
			PR->SetPropertyValue_InContainer(Params, FString(TEXT("carte ERUDIT")));
		}
		It->ProcessEvent(F, Params);
		for (TFieldIterator<FProperty> P(F); P && P->HasAnyPropertyFlags(CPF_Parm); ++P)
		{
			P->DestroyValue_InContainer(Params);
		}
		return;
	}
}

void AAvantagesChelles::Son(const FString& Chemin, float Volume) const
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

// =====================================================================================================
// Console
// =====================================================================================================

void AAvantagesChelles::Commande(const TArray<FString>& Arguments)
{
	const FString Quoi = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("Info"));
	if (Quoi.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		Reglages.Lire();
		return;
	}
	if (GetNetMode() != NM_Client && (Quoi.Equals(TEXT("Tirage"), ESearchCase::IgnoreCase) || Quoi.Equals(TEXT("Points"), ESearchCase::IgnoreCase)))
	{
		APlayerController* PC = PCLocal();
		FEtatAvantages* E = PC ? Etats.Find(PC) : nullptr;
		if (!E)
		{
			return;
		}
		if (Quoi.Equals(TEXT("Points"), ESearchCase::IgnoreCase))
		{
			E->Points = FMath::Clamp(Arguments.Num() > 1 ? FCString::Atoi(*Arguments[1]) : 1, 0, 3);
			MettreAJourRelais(PC, *E);
			return;
		}
		Retirer(PC, *E);
		Proposer(PC, *E);
		return;
	}
	const FString T = TexteBandeau();
	UE_LOG(LogTemp, Log, TEXT("[Avantages] %s"), T.IsEmpty() ? TEXT("aucune carte") : *T);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Yellow, T.IsEmpty() ? FString(TEXT("Avantages : aucune carte")) : T);
	}
}
