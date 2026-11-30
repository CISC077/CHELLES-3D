// CHELLES 3D - Sons du vol et des pouvoirs (UE 4.27)
// Ne modifie aucun autre plugin : on regarde les personnages, les projectiles et les relais de pouvoirs
// (lus par leur nom, sans dependance de compilation) et on joue un son pour chaque action.
#include "SonsPouvoirs.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/UnrealType.h"

namespace
{
	// Numeros des pouvoirs de ChellesPouvoirs (PouvoirsTypes.h : Envol, BouleDeFeu, Verre, Cameleon, Gel)
	constexpr int32 PouvoirVerre = 2;
	constexpr int32 PouvoirCameleon = 3;
	constexpr int32 PouvoirGel = 4;

	const TCHAR* NomPouvoir(int32 Quel)
	{
		switch (Quel)
		{
		case PouvoirVerre:    return TEXT("Pouvoir.Verre");
		case PouvoirCameleon: return TEXT("Pouvoir.Cameleon");
		case PouvoirGel:      return TEXT("Pouvoir.Gel");
		default:              return nullptr;
		}
	}

	// Types des tirs speciaux de ChellesArmes (ArmesTypes.h : Aucun, Laser, Feu, Glace, Foudre)
	const TCHAR* NomTir(int32 Type)
	{
		switch (Type)
		{
		case 1:  return TEXT("Laser");
		case 2:  return TEXT("Feu");
		case 3:  return TEXT("Glace");
		case 4:  return TEXT("Foudre");
		default: return nullptr;
		}
	}

	bool EstUneCleDeSon(const FString& Cle)
	{
		static const TCHAR* Prefixes[] = { TEXT("Vol."), TEXT("JetPack."), TEXT("Laser."), TEXT("Feu."), TEXT("Glace."), TEXT("Foudre."), TEXT("Pouvoir.") };
		for (const TCHAR* P : Prefixes)
		{
			if (Cle.StartsWith(P, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}

	bool LireOui(const FString& V)
	{
		return V.StartsWith(TEXT("O"), ESearchCase::IgnoreCase) || V.StartsWith(TEXT("Y"), ESearchCase::IgnoreCase)
			|| V.StartsWith(TEXT("1")) || V.StartsWith(TEXT("V"), ESearchCase::IgnoreCase);
	}

	/** "/Game/Dossier/Son" ou "SoundCue'/Game/Dossier/Son.Son'" -> "/Game/Dossier/Son.Son" */
	FString CheminObjet(FString Brut)
	{
		Brut.TrimStartAndEndInline();
		int32 Guillemet = INDEX_NONE;
		if (Brut.FindChar(TEXT('\''), Guillemet))
		{
			const int32 Fin = Brut.Find(TEXT("'"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
			if (Fin > Guillemet)
			{
				Brut = Brut.Mid(Guillemet + 1, Fin - Guillemet - 1);
			}
		}
		Brut.ReplaceInline(TEXT("\""), TEXT(""));
		int32 Barre = INDEX_NONE;
		Brut.FindLastChar(TEXT('/'), Barre);
		const FString Nom = Barre != INDEX_NONE ? Brut.Mid(Barre + 1) : Brut;
		if (!Nom.IsEmpty() && !Nom.Contains(TEXT(".")))
		{
			Brut += TEXT(".") + Nom;
		}
		return Brut;
	}
}

ASonsPouvoirs::ASonsPouvoirs()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // apres les deplacements de l'image
	bReplicates = false;
	SetCanBeDamaged(false);
}

// ---------------------------------------------------------------------------
// Demarrage / arret
// ---------------------------------------------------------------------------

void ASonsPouvoirs::BeginPlay()
{
	Super::BeginPlay();

	Attenuation = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& R = Attenuation->Attenuation;
	R.bAttenuate = true;
	R.bSpatialize = true;
	R.AttenuationShape = EAttenuationShape::Sphere;
	R.AttenuationShapeExtents = FVector(300.f, 0.f, 0.f);
	R.DistanceAlgorithm = EAttenuationDistanceModel::Linear;

	ChargerReglages();
	TrouverClasses();
	VolumeMenu = LireVolumeMenu();

	if (UWorld* W = GetWorld())
	{
		PoigneeApparition = W->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ASonsPouvoirs::ActeurApparu));
	}
	UE_LOG(LogTemp, Log, TEXT("[SonsPouvoirs] pret (%d sons regles, tirs=%s, pouvoirs=%s)."), Sons.Num(),
		ClasseTirSpecial ? TEXT("oui") : TEXT("non"), ClasseRelais ? TEXT("oui") : TEXT("non"));
}

void ASonsPouvoirs::EndPlay(const EEndPlayReason::Type Raison)
{
	if (UWorld* W = GetWorld())
	{
		W->RemoveOnActorSpawnedHandler(PoigneeApparition);
	}
	for (TPair<TWeakObjectPtr<ACharacter>, FVolant>& P : Volants)
	{
		ArreterBoucle(P.Value, 0.f);
	}
	Volants.Empty();
	Projectiles.Empty();
	Super::EndPlay(Raison);
}

void ASonsPouvoirs::TrouverClasses()
{
	// Lus par leur nom : si un plugin est retire, la partie correspondante ne fait simplement rien
	ClasseTirSpecial = FindObject<UClass>(nullptr, TEXT("/Script/ChellesArmes.TirSpecialChelles"));
	ClasseBouleDeFeu = FindObject<UClass>(nullptr, TEXT("/Script/ChellesPouvoirs.BouleDeFeuChelles"));
	ClasseRelais = FindObject<UClass>(nullptr, TEXT("/Script/ChellesPouvoirs.PouvoirsRelais"));
}

// ---------------------------------------------------------------------------
// Reglages
// ---------------------------------------------------------------------------

FString ASonsPouvoirs::CheminReglages() const
{
	return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesSonsPouvoirs"), TEXT("SonsPouvoirs.txt"));
}

void ASonsPouvoirs::ChargerReglages()
{
	Sons.Empty();
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *CheminReglages()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[SonsPouvoirs] %s introuvable : aucun son."), *CheminReglages());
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

		if (EstUneCleDeSon(Cle))
		{
			// chemin | volume | hauteur
			TArray<FString> Morceaux;
			Valeur.ParseIntoArray(Morceaux, TEXT("|"), false);
			FSonReglage S;
			S.Chemin = Morceaux.Num() > 0 ? Morceaux[0].TrimStartAndEnd() : FString();
			if (S.Chemin.IsEmpty() || S.Chemin.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase) || S.Chemin.Equals(TEXT("Rien"), ESearchCase::IgnoreCase))
			{
				S.Chemin.Empty(); // garde la cle : "Aucun" coupe ce son (et pas de remplacement par Vol.xxx)
			}
			if (Morceaux.Num() > 1 && !Morceaux[1].TrimStartAndEnd().IsEmpty())
			{
				S.Volume = FMath::Max(0.f, FCString::Atof(*Morceaux[1].TrimStartAndEnd()));
			}
			if (Morceaux.Num() > 2 && !Morceaux[2].TrimStartAndEnd().IsEmpty())
			{
				S.Hauteur = FMath::Clamp(FCString::Atof(*Morceaux[2].TrimStartAndEnd()), 0.2f, 4.f);
			}
			Sons.Add(Cle, S);
			continue;
		}

		const float Nombre = FCString::Atof(*Valeur);
		if (Cle == TEXT("Actif"))                       bActif = LireOui(Valeur);
		else if (Cle == TEXT("Volume"))                 VolumeGeneral = FMath::Max(0.f, Nombre);
		else if (Cle == TEXT("Distance"))               DistanceMax = FMath::Max(5.f, Nombre) * 100.f;
		else if (Cle == TEXT("BouclesMax"))             BouclesMax = FMath::Max(0, FCString::Atoi(*Valeur));
		else if (Cle == TEXT("VolPourTous"))            bVolPourTous = LireOui(Valeur);
		else if (Cle == TEXT("SeuilVirage"))            SeuilVirage = FMath::Max(10.f, Nombre);
		else if (Cle == TEXT("PauseVirage"))            PauseVirage = FMath::Max(0.1f, Nombre);
		else if (Cle == TEXT("VitesseMiniVirage"))      VitesseMiniVirage = FMath::Max(0.f, Nombre) * 100.f / 3.6f;
		else if (Cle == TEXT("VitesseReference"))       VitesseReference = FMath::Max(1.f, Nombre) * 100.f / 3.6f;
		else if (Cle == TEXT("DelaiAtterrissage"))      DelaiAtterrissage = FMath::Max(0.2f, Nombre);
		else if (Cle == TEXT("VitesseAtterrissageFort")) VitesseAtterrissageFort = FMath::Max(1.f, Nombre) * 100.f / 3.6f;
		else if (Cle == TEXT("IntervalleTirs"))         IntervalleTirs = FMath::Max(0.f, Nombre);
		else if (Cle == TEXT("VitesseMonter"))          VitesseMonter = FMath::Max(1.f, Nombre) * 100.f / 3.6f;
		else if (Cle == TEXT("VitesseDescendre"))       VitesseDescendre = FMath::Max(1.f, Nombre) * 100.f / 3.6f;
		else if (Cle == TEXT("PauseMonterDescendre"))   PauseMonterDescendre = FMath::Max(0.1f, Nombre);
		else if (Cle == TEXT("AngleLooping"))           AngleLooping = FMath::Clamp(Nombre, 90.f, 720.f);
		else if (Cle == TEXT("DureeLooping"))           DureeLooping = FMath::Max(0.5f, Nombre);
		else if (Cle == TEXT("VitesseSupersonique"))    VitesseSupersonique = FMath::Max(1.f, Nombre) * 100.f / 3.6f;
	}

	if (Attenuation)
	{
		Attenuation->Attenuation.FalloffDistance = DistanceMax;
	}
}

float ASonsPouvoirs::LireVolumeMenu() const
{
	// Curseur OPTIONS > AUDIO > EFFETS du menu Chelles (GameUserSettings.ini [ChellesMenu] VolumeEffets)
	float V = 1.f;
	if (GConfig)
	{
		GConfig->GetFloat(TEXT("ChellesMenu"), TEXT("VolumeEffets"), V, GGameUserSettingsIni);
	}
	return FMath::Clamp(V, 0.f, 1.f);
}

USoundBase* ASonsPouvoirs::SonPour(const FString& Cle, float& OutVolume, float& OutHauteur)
{
	FSonReglage* S = Sons.Find(Cle);
	if (!S || S->Chemin.IsEmpty())
	{
		return nullptr;
	}
	if (!S->bCharge)
	{
		S->bCharge = true;
		USoundBase* Charge = LoadObject<USoundBase>(nullptr, *CheminObjet(S->Chemin));
		if (Charge)
		{
			S->Son = Charge;
			SonsCharges.AddUnique(Charge);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[SonsPouvoirs] Son introuvable pour %s : %s (verifiez SonsPouvoirs.txt)"), *Cle, *S->Chemin);
		}
	}
	OutVolume = S->Volume;
	OutHauteur = S->Hauteur;
	return S->Son.Get();
}

bool ASonsPouvoirs::Jouer(const FString& Cle, const FVector& Lieu, float FacteurVolume, float FacteurHauteur)
{
	if (!bActif)
	{
		return false;
	}
	float Vol = 1.f, Hauteur = 1.f;
	USoundBase* Son = SonPour(Cle, Vol, Hauteur);
	if (!Son)
	{
		return false;
	}
	const float Total = Vol * VolumeGeneral * VolumeMenu * FacteurVolume;
	if (Total <= 0.01f)
	{
		return true; // regle a 0 : silence voulu
	}
	UGameplayStatics::PlaySoundAtLocation(this, Son, Lieu, Total, Hauteur * FacteurHauteur, 0.f, Attenuation);
	++SonsJoues;
	return true;
}

bool ASonsPouvoirs::JouerAvecCouches(const FString& Cle, const FVector& Lieu)
{
	const bool bJoue = Jouer(Cle, Lieu);
	if (bJoue)
	{
		// Sons superposes (ex. souffle + boum) pour un rendu "film de super-heros"
		Jouer(Cle + TEXT(".Couche"), Lieu);
		Jouer(Cle + TEXT(".Couche2"), Lieu);
	}
	return bJoue;
}

FString ASonsPouvoirs::CleVol(bool bJetPack, const TCHAR* Action) const
{
	if (bJetPack)
	{
		const FString CleJet = FString(TEXT("JetPack.")) + Action;
		if (Sons.Contains(CleJet))
		{
			return CleJet;
		}
	}
	return FString(TEXT("Vol.")) + Action;
}

// ---------------------------------------------------------------------------
// Chaque image
// ---------------------------------------------------------------------------

void ASonsPouvoirs::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Horloge += DeltaSeconds;

	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}

	if (Horloge >= ProchainMenu)
	{
		ProchainMenu = Horloge + 2.f;
		VolumeMenu = LireVolumeMenu();
		if (!ClasseTirSpecial || !ClasseBouleDeFeu || !ClasseRelais)
		{
			TrouverClasses();
		}
	}

	// Ou est l'oreille du joueur de cette machine
	FVector Ecoute = FVector::ZeroVector;
	if (APlayerController* PC = W->GetFirstPlayerController())
	{
		FVector Devant, Droite;
		PC->GetAudioListenerPosition(Ecoute, Devant, Droite);
	}

	TraiterNouveaux();

	if (!bActif)
	{
		for (TPair<TWeakObjectPtr<ACharacter>, FVolant>& P : Volants)
		{
			ArreterBoucle(P.Value, 0.3f);
		}
		return;
	}

	SuivreVols(DeltaSeconds, Ecoute);

	if (Horloge >= ProchainPouvoirs)
	{
		ProchainPouvoirs = Horloge + 0.1f;
		SuivrePouvoirs();
	}
}

// ---------------------------------------------------------------------------
// VOL : decollage, en vol, virages, atterrissage
// ---------------------------------------------------------------------------

bool ASonsPouvoirs::EstEnVol(ACharacter* Perso, FVolant& Etat) const
{
	// Composant du pack SuperheroFlight (Spider, PANTERA...) : sa variable IsFlying
	// (cherche de nouveau toutes les 2 s : la roue des modes peut l'ajouter en cours de partie)
	if (!Etat.CompVol.IsValid() && Horloge >= Etat.ProchaineRechercheComp)
	{
		Etat.ProchaineRechercheComp = Horloge + 2.f;
		for (UActorComponent* C : Perso->GetComponents())
		{
			if (C && C->GetClass()->GetName().Contains(TEXT("SuperheroFlight")))
			{
				Etat.CompVol = C;
				break;
			}
		}
	}
	if (UActorComponent* Vol = Etat.CompVol.Get())
	{
		if (FBoolProperty* P = FindFProperty<FBoolProperty>(Vol->GetClass(), TEXT("IsFlying")))
		{
			if (P->GetPropertyValue_InContainer(Vol))
			{
				return true;
			}
		}
	}
	// ENVOL (ChellesPouvoirs), JetPack, vol de la roue : tous passent le personnage en mode "Flying"
	const UCharacterMovementComponent* M = Perso->GetCharacterMovement();
	return M && M->MovementMode == MOVE_Flying;
}

bool ASonsPouvoirs::PorteUnJetPack(ACharacter* Perso)
{
	UWorld* W = Perso ? Perso->GetWorld() : nullptr;
	UClass* Classe = FindObject<UClass>(nullptr, TEXT("/Script/ChellesJetPack.JetPackChelles"));
	if (!W || !Classe)
	{
		return false;
	}
	FObjectProperty* Porteur = FindFProperty<FObjectProperty>(Classe, TEXT("Porteur"));
	if (!Porteur)
	{
		return false;
	}
	for (TActorIterator<AActor> It(W, Classe); It; ++It)
	{
		if (Porteur->GetObjectPropertyValue_InContainer(*It) == Perso)
		{
			return true;
		}
	}
	return false;
}

int32 ASonsPouvoirs::BouclesActives() const
{
	int32 N = 0;
	for (const TPair<TWeakObjectPtr<ACharacter>, FVolant>& P : Volants)
	{
		if (P.Value.Boucle.IsValid())
		{
			++N;
		}
	}
	return N;
}

void ASonsPouvoirs::DemarrerBoucle(ACharacter* Perso, FVolant& Etat)
{
	float Vol = 1.f, Hauteur = 1.f;
	USoundBase* Son = SonPour(CleVol(Etat.bJetPack, TEXT("Boucle")), Vol, Hauteur);
	if (!Son || !Perso->GetRootComponent())
	{
		return;
	}
	UAudioComponent* C = UGameplayStatics::SpawnSoundAttached(Son, Perso->GetRootComponent(), NAME_None, FVector::ZeroVector,
		EAttachLocation::KeepRelativeOffset, true, Vol * VolumeGeneral * VolumeMenu, Hauteur, 0.f, Attenuation, nullptr, false);
	if (C)
	{
		C->FadeIn(0.5f, Vol * VolumeGeneral * VolumeMenu);
		Etat.Boucle = C;
		Etat.VolumeBoucle = Vol;
		Etat.HauteurBoucle = Hauteur;
	}
}

void ASonsPouvoirs::ArreterBoucle(FVolant& Etat, float Fondu)
{
	if (UAudioComponent* C = Etat.Boucle.Get())
	{
		C->bAutoDestroy = true;
		if (Fondu > 0.f)
		{
			C->FadeOut(Fondu, 0.f);
		}
		else
		{
			C->Stop();
		}
	}
	Etat.Boucle = nullptr;
}

void ASonsPouvoirs::SuivreVols(float DeltaSeconds, const FVector& Ecoute)
{
	UWorld* W = GetWorld();

	// Liste des personnages proches, refaite deux fois par seconde
	if (Horloge >= ProchaineRecherche)
	{
		ProchaineRecherche = Horloge + 0.5f;
		Persos.Reset();
		const float Rayon = DistanceMax * 1.5f;
		for (TActorIterator<ACharacter> It(W); It; ++It)
		{
			ACharacter* P = *It;
			if (!P || P->IsPendingKill())
			{
				continue;
			}
			if (!bVolPourTous && !P->GetPlayerState())
			{
				continue; // seulement les joueurs
			}
			if (FVector::DistSquared(P->GetActorLocation(), Ecoute) <= Rayon * Rayon || Volants.Contains(P))
			{
				Persos.Add(P);
			}
		}
	}

	for (const TWeakObjectPtr<ACharacter>& Faible : Persos)
	{
		ACharacter* P = Faible.Get();
		if (!P || P->IsPendingKill())
		{
			continue;
		}
		FVolant& E = Volants.FindOrAdd(Faible);
		E.VuA = Horloge;

		const bool bVol = EstEnVol(P, E);
		const FVector Lieu = P->GetActorLocation();
		const FVector Vitesse = P->GetVelocity();
		const bool bProche = FVector::DistSquared(Lieu, Ecoute) <= DistanceMax * DistanceMax;

		// --- DECOLLAGE
		if (bVol && !E.bVolait)
		{
			E.bJetPack = PorteUnJetPack(P);
			E.bRetombe = false;
			E.bCapConnu = false;
			E.Virage = 0.f;
			E.bGaucheArme = true;
			E.bDroiteArme = true;
			E.bMonterArme = true;
			E.bDescendreArme = true;
			E.bSuperArme = true;
			E.RotationCumulee = 0.f;
			E.DerniereDirection = FVector::ZeroVector;
			if (bProche)
			{
				JouerAvecCouches(CleVol(E.bJetPack, TEXT("Decollage")), Lieu);
			}
		}

		// --- FIN DU VOL : on attend qu'il touche le sol pour le son d'atterrissage
		if (!bVol && E.bVolait)
		{
			E.bRetombe = true;
			E.FinRetombe = Horloge + DelaiAtterrissage;
			E.PireChute = FMath::Max(0.f, -Vitesse.Z);
			ArreterBoucle(E, 0.6f);
		}
		E.bVolait = bVol;

		if (bVol)
		{
			// --- EN VOL : boucle qui suit le personnage, plus forte et plus aigue avec la vitesse
			if (bProche)
			{
				if (!E.Boucle.IsValid() && BouclesActives() < BouclesMax)
				{
					DemarrerBoucle(P, E);
				}
			}
			else
			{
				ArreterBoucle(E, 0.5f);
			}
			if (UAudioComponent* C = E.Boucle.Get())
			{
				const float Rapport = FMath::Clamp(Vitesse.Size() / VitesseReference, 0.f, 2.f);
				C->SetVolumeMultiplier(E.VolumeBoucle * VolumeGeneral * VolumeMenu * (0.45f + 0.55f * FMath::Min(Rapport, 1.4f)));
				C->SetPitchMultiplier(E.HauteurBoucle * (0.85f + 0.25f * FMath::Min(Rapport, 1.6f)));
				if (!C->IsPlaying())
				{
					C->Play(); // le son du pack n'est pas en boucle : on le relance
				}
			}

			// --- VIRAGES : changement de direction de la vitesse (pas la camera, pour ne pas sonner en regardant autour)
			const FVector Plat(Vitesse.X, Vitesse.Y, 0.f);
			if (Plat.Size() >= VitesseMiniVirage && DeltaSeconds > KINDA_SMALL_NUMBER)
			{
				const float Cap = Plat.Rotation().Yaw;
				if (E.bCapConnu)
				{
					const float Taux = FMath::FindDeltaAngleDegrees(E.DernierCap, Cap) / DeltaSeconds; // + = vers la droite
					E.Virage = FMath::FInterpTo(E.Virage, Taux, DeltaSeconds, 8.f);
				}
				E.DernierCap = Cap;
				E.bCapConnu = true;
			}
			else
			{
				E.bCapConnu = false;
				E.Virage = FMath::FInterpTo(E.Virage, 0.f, DeltaSeconds, 8.f);
			}

			if (E.Virage > SeuilVirage && E.bDroiteArme && Horloge >= E.ProchainDroite)
			{
				E.bDroiteArme = false;
				E.ProchainDroite = Horloge + PauseVirage;
				if (bProche)
				{
					JouerAvecCouches(CleVol(E.bJetPack, TEXT("VirageDroite")), Lieu);
				}
			}
			else if (E.Virage < -SeuilVirage && E.bGaucheArme && Horloge >= E.ProchainGauche)
			{
				E.bGaucheArme = false;
				E.ProchainGauche = Horloge + PauseVirage;
				if (bProche)
				{
					JouerAvecCouches(CleVol(E.bJetPack, TEXT("VirageGauche")), Lieu);
				}
			}
			// Le virage est fini (on va de nouveau tout droit) : le prochain virage pourra sonner
			if (E.Virage < SeuilVirage * 0.4f)
			{
				E.bDroiteArme = true;
			}
			if (E.Virage > -SeuilVirage * 0.4f)
			{
				E.bGaucheArme = true;
			}

			// --- MONTER / DESCENDRE (piquer) : au moment ou ca commence
			if (Vitesse.Z >= VitesseMonter && E.bMonterArme && Horloge >= E.ProchainVertical)
			{
				E.bMonterArme = false;
				E.ProchainVertical = Horloge + PauseMonterDescendre;
				if (bProche)
				{
					JouerAvecCouches(CleVol(E.bJetPack, TEXT("Monter")), Lieu);
				}
			}
			else if (-Vitesse.Z >= VitesseDescendre && E.bDescendreArme && Horloge >= E.ProchainVertical)
			{
				E.bDescendreArme = false;
				E.ProchainVertical = Horloge + PauseMonterDescendre;
				if (bProche)
				{
					JouerAvecCouches(CleVol(E.bJetPack, TEXT("Descendre")), Lieu);
				}
			}
			if (Vitesse.Z < VitesseMonter * 0.4f)
			{
				E.bMonterArme = true;
			}
			if (-Vitesse.Z < VitesseDescendre * 0.4f)
			{
				E.bDescendreArme = true;
			}

			// --- LOOPING : la direction du vol tourne de haut en bas (monte a la verticale, passe sur le dos, redescend)
			const float Efface = DeltaSeconds > 0.f ? FMath::Exp(-DeltaSeconds / DureeLooping) : 1.f;
			E.RotationCumulee *= Efface;
			if (Vitesse.Size() >= VitesseMiniVirage)
			{
				const FVector Dir = Vitesse.GetSafeNormal();
				if (!E.DerniereDirection.IsNearlyZero())
				{
					const FVector Avant = E.DerniereDirection;
					const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Avant, Dir), -1.f, 1.f)));
					// On ne compte que la rotation "verticale" (pas les virages a plat)
					const float Vertical = FMath::Abs(Dir.Z - Avant.Z);
					const float ChangementAPlat = FVector2D(Dir.X - Avant.X, Dir.Y - Avant.Y).Size();
					if (Vertical >= ChangementAPlat * 0.5f)
					{
						E.RotationCumulee += Angle;
					}
				}
				E.DerniereDirection = Dir;
				const float Inclinaison = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Dir.Z, -1.f, 1.f)));
				E.PlusHautPique = FMath::Max(E.PlusHautPique * Efface, Inclinaison);
				E.PlusBasPique = FMath::Min(E.PlusBasPique * Efface, Inclinaison);
			}
			else
			{
				E.DerniereDirection = FVector::ZeroVector;
			}
			if (E.RotationCumulee >= AngleLooping && E.PlusHautPique >= 55.f && E.PlusBasPique <= -25.f && Horloge >= E.ProchainLooping)
			{
				E.ProchainLooping = Horloge + DureeLooping;
				E.RotationCumulee = 0.f;
				E.PlusHautPique = 0.f;
				E.PlusBasPique = 0.f;
				if (bProche)
				{
					JouerAvecCouches(CleVol(E.bJetPack, TEXT("Looping")), Lieu);
				}
			}

			// --- MUR DU SON : il depasse la grande vitesse (bang + souffle)
			const float VitesseTotale = Vitesse.Size();
			if (VitesseTotale >= VitesseSupersonique && E.bSuperArme)
			{
				E.bSuperArme = false;
				if (bProche)
				{
					JouerAvecCouches(CleVol(E.bJetPack, TEXT("Supersonique")), Lieu);
				}
			}
			else if (VitesseTotale < VitesseSupersonique * 0.7f)
			{
				E.bSuperArme = true;
			}
		}

		// --- ATTERRISSAGE : il touche le sol apres le vol
		if (E.bRetombe && !bVol)
		{
			E.PireChute = FMath::Max(E.PireChute, -Vitesse.Z);
			const UCharacterMovementComponent* M = P->GetCharacterMovement();
			const bool bAuSol = M && (M->MovementMode == MOVE_Walking || M->MovementMode == MOVE_NavWalking);
			if (bAuSol)
			{
				E.bRetombe = false;
				if (bProche)
				{
					const bool bFort = E.PireChute >= VitesseAtterrissageFort;
					if (!bFort || !JouerAvecCouches(CleVol(E.bJetPack, TEXT("AtterrissageFort")), Lieu))
					{
						JouerAvecCouches(CleVol(E.bJetPack, TEXT("Atterrissage")), Lieu);
					}
				}
			}
			else if (Horloge > E.FinRetombe)
			{
				E.bRetombe = false; // il est reparti (vol repris, eau...) : pas de son
			}
		}
	}

	// Menage : personnages disparus ou loin et au sol depuis un moment
	for (auto It = Volants.CreateIterator(); It; ++It)
	{
		FVolant& E = It.Value();
		const bool bParti = !It.Key().IsValid();
		if (bParti || (!E.bVolait && !E.bRetombe && Horloge - E.VuA > 3.f) || (Horloge - E.VuA > 10.f))
		{
			ArreterBoucle(E, bParti ? 0.f : 0.4f);
			It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------
// TIRS SPECIAUX (laser, feu, glace, foudre) et BOULE DE FEU du pouvoir
// ---------------------------------------------------------------------------

void ASonsPouvoirs::ActeurApparu(AActor* Acteur)
{
	if (!Acteur)
	{
		return;
	}
	if ((ClasseTirSpecial && Acteur->IsA(ClasseTirSpecial)) || (ClasseBouleDeFeu && Acteur->IsA(ClasseBouleDeFeu)))
	{
		// Le type du tir (laser, feu...) n'est pas encore connu a cette seconde : on regarde a l'image suivante
		NouveauxActeurs.Add(Acteur);
	}
}

void ASonsPouvoirs::TraiterNouveaux()
{
	if (NouveauxActeurs.Num() == 0)
	{
		return;
	}
	UWorld* W = GetWorld();
	FVector Ecoute = FVector::ZeroVector;
	if (APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr)
	{
		FVector Devant, Droite;
		PC->GetAudioListenerPosition(Ecoute, Devant, Droite);
	}

	TArray<TWeakObjectPtr<AActor>> Liste = MoveTemp(NouveauxActeurs);
	NouveauxActeurs.Reset();
	for (const TWeakObjectPtr<AActor>& Faible : Liste)
	{
		AActor* A = Faible.Get();
		if (!A || A->IsPendingKill())
		{
			continue;
		}

		FString Prefixe;
		if (ClasseBouleDeFeu && A->IsA(ClasseBouleDeFeu))
		{
			Prefixe = TEXT("Pouvoir.BouleDeFeu");
		}
		else if (ClasseTirSpecial && A->IsA(ClasseTirSpecial))
		{
			int32 Type = 0;
			if (FByteProperty* P = FindFProperty<FByteProperty>(A->GetClass(), TEXT("Type")))
			{
				Type = P->GetPropertyValue_InContainer(A);
			}
			if (const TCHAR* Nom = NomTir(Type))
			{
				Prefixe = Nom;
			}
		}
		if (Prefixe.IsEmpty())
		{
			continue;
		}

		Projectiles.Add(A, FProjectileSuivi{ Prefixe });
		A->OnDestroyed.AddUniqueDynamic(this, &ASonsPouvoirs::ProjectileDetruit);

		if (!bActif || FVector::DistSquared(A->GetActorLocation(), Ecoute) > DistanceMax * DistanceMax)
		{
			continue;
		}
		// Le laser tire tres vite : un son de depart toutes les IntervalleTirs secondes au plus
		float& Dernier = DernierDepart.FindOrAdd(Prefixe + TEXT(".Depart"));
		if (Horloge - Dernier >= IntervalleTirs || Dernier <= 0.f)
		{
			Dernier = Horloge;
			JouerAvecCouches(Prefixe + TEXT(".Depart"), A->GetActorLocation());
		}
	}
}

void ASonsPouvoirs::ProjectileDetruit(AActor* Acteur)
{
	FProjectileSuivi Suivi;
	if (!Acteur || !Projectiles.RemoveAndCopyValue(Acteur, Suivi))
	{
		return;
	}
	UWorld* W = GetWorld();
	if (!W || W->bIsTearingDown || !bActif)
	{
		return;
	}
	// Tir special : cache au moment de l'impact. Pas cache = il a fini sa course sans rien toucher : pas de son.
	const bool bImpact = Suivi.Prefixe.StartsWith(TEXT("Pouvoir.")) || Acteur->IsHidden();
	if (!bImpact)
	{
		return;
	}
	FVector Ecoute = FVector::ZeroVector;
	if (APlayerController* PC = W->GetFirstPlayerController())
	{
		FVector Devant, Droite;
		PC->GetAudioListenerPosition(Ecoute, Devant, Droite);
	}
	const FVector Lieu = Acteur->GetActorLocation();
	if (FVector::DistSquared(Lieu, Ecoute) > DistanceMax * DistanceMax)
	{
		return;
	}
	float& Dernier = DernierDepart.FindOrAdd(Suivi.Prefixe + TEXT(".Impact"));
	if (Horloge - Dernier >= IntervalleTirs || Dernier <= 0.f)
	{
		Dernier = Horloge;
		JouerAvecCouches(Suivi.Prefixe + TEXT(".Impact"), Lieu);
	}
}

// ---------------------------------------------------------------------------
// POUVOIRS : effet verre, cameleon, gel (lus sur les relais copies chez tous)
// ---------------------------------------------------------------------------

void ASonsPouvoirs::SuivrePouvoirs()
{
	UWorld* W = GetWorld();
	if (!W || !ClasseRelais)
	{
		return;
	}
	FArrayProperty* ProprieteFin = FindFProperty<FArrayProperty>(ClasseRelais, TEXT("FinEffet"));
	FObjectProperty* ProprietePion = FindFProperty<FObjectProperty>(ClasseRelais, TEXT("Pion"));
	FObjectProperty* ProprieteCible = FindFProperty<FObjectProperty>(ClasseRelais, TEXT("CibleGel"));
	if (!ProprieteFin || !CastField<FFloatProperty>(ProprieteFin->Inner))
	{
		return;
	}

	const AGameStateBase* Etat = W->GetGameState();
	const float Maintenant = Etat ? Etat->GetServerWorldTimeSeconds() : W->GetTimeSeconds();

	FVector Ecoute = FVector::ZeroVector;
	if (APlayerController* PC = W->GetFirstPlayerController())
	{
		FVector Devant, Droite;
		PC->GetAudioListenerPosition(Ecoute, Devant, Droite);
	}
	const float Rayon2 = DistanceMax * DistanceMax;

	for (TActorIterator<AActor> It(W, ClasseRelais); It; ++It)
	{
		AActor* R = *It;
		FScriptArrayHelper Tableau(ProprieteFin, ProprieteFin->ContainerPtrToValuePtr<void>(R));
		TArray<float> Fins;
		for (int32 i = 0; i < Tableau.Num(); ++i)
		{
			Fins.Add(*reinterpret_cast<const float*>(Tableau.GetRawPtr(i)));
		}

		const bool bConnu = Relais.Contains(R);
		FRelaisSuivi& S = Relais.FindOrAdd(R);
		if (!bConnu)
		{
			// Premiere fois qu'on voit ce joueur : on note, sans jouer les pouvoirs deja en cours
			S.FinEffet = Fins;
			S.Actif.Init(false, Fins.Num());
			for (int32 i = 0; i < Fins.Num(); ++i)
			{
				S.Actif[i] = Fins[i] > Maintenant;
			}
			continue;
		}

		AActor* Pion = ProprietePion ? Cast<AActor>(ProprietePion->GetObjectPropertyValue_InContainer(R)) : nullptr;
		AActor* Cible = ProprieteCible ? Cast<AActor>(ProprieteCible->GetObjectPropertyValue_InContainer(R)) : nullptr;
		const FVector LieuPion = Pion ? Pion->GetActorLocation() : R->GetActorLocation();
		const bool bPionProche = FVector::DistSquared(LieuPion, Ecoute) <= Rayon2;

		S.Actif.SetNum(Fins.Num());
		S.FinEffet.SetNum(Fins.Num());
		for (int32 i = 0; i < Fins.Num(); ++i)
		{
			const TCHAR* Nom = NomPouvoir(i);
			const bool bNouveau = Fins[i] > S.FinEffet[i] + 0.05f; // le serveur vient de lancer ce pouvoir
			const bool bEnCours = Fins[i] > Maintenant;
			if (Nom)
			{
				const FString Base(Nom);
				if (bNouveau)
				{
					if (bPionProche)
					{
						JouerAvecCouches(Base, LieuPion);
					}
					if (i == PouvoirGel && Cible && FVector::DistSquared(Cible->GetActorLocation(), Ecoute) <= Rayon2)
					{
						JouerAvecCouches(Base + TEXT(".Cible"), Cible->GetActorLocation());
					}
				}
				else if (S.Actif[i] && !bEnCours)
				{
					// Fin de l'effet : on redevient visible, l'apparence revient, la glace casse
					const FVector LieuFin = (i == PouvoirGel && Cible) ? Cible->GetActorLocation() : LieuPion;
					if (FVector::DistSquared(LieuFin, Ecoute) <= Rayon2)
					{
						JouerAvecCouches(Base + TEXT(".Fin"), LieuFin);
					}
				}
			}
			S.FinEffet[i] = Fins[i];
			S.Actif[i] = bEnCours;
		}
	}

	for (auto It = Relais.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------
// Console : Chelles.SonsPouvoirs
// ---------------------------------------------------------------------------

void ASonsPouvoirs::Commande(const TArray<FString>& Arguments)
{
	const FString Quoi = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("Info"));
	FString Texte;
	if (Quoi == TEXT("0"))
	{
		bActif = false;
		Texte = TEXT("Sons du vol et des pouvoirs : COUPES");
	}
	else if (Quoi == TEXT("1"))
	{
		bActif = true;
		Texte = TEXT("Sons du vol et des pouvoirs : ACTIFS");
	}
	else if (Quoi.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		for (TPair<TWeakObjectPtr<ACharacter>, FVolant>& P : Volants)
		{
			ArreterBoucle(P.Value, 0.f);
		}
		ChargerReglages();
		Texte = FString::Printf(TEXT("SonsPouvoirs.txt relu : %d sons"), Sons.Num());
	}
	else if (Quoi.Equals(TEXT("Test"), ESearchCase::IgnoreCase) && Arguments.Num() > 1)
	{
		FVector Ecoute = GetActorLocation();
		if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			FVector Devant, Droite;
			PC->GetAudioListenerPosition(Ecoute, Devant, Droite);
			Ecoute += Devant * 150.f;
		}
		const bool bOk = JouerAvecCouches(Arguments[1], Ecoute);
		Texte = FString::Printf(TEXT("Test %s : %s"), *Arguments[1], bOk ? TEXT("joue") : TEXT("pas de son (cle inconnue, Aucun ou son introuvable)"));
	}
	else
	{
		int32 EnVol = 0;
		for (const TPair<TWeakObjectPtr<ACharacter>, FVolant>& P : Volants)
		{
			EnVol += P.Value.bVolait ? 1 : 0;
		}
		Texte = FString::Printf(TEXT("SonsPouvoirs : %s, %d en vol, %d boucles, %d sons joues, tirs %s, pouvoirs %s"),
			bActif ? TEXT("actif") : TEXT("coupe"), EnVol, BouclesActives(), SonsJoues,
			ClasseTirSpecial ? TEXT("oui") : TEXT("non"), ClasseRelais ? TEXT("oui") : TEXT("non"));
	}
	UE_LOG(LogTemp, Log, TEXT("[SonsPouvoirs] %s"), *Texte);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Cyan, Texte);
	}
}
