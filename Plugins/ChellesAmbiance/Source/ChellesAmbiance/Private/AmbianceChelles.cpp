// CHELLES 3D - Sons d'ambiance du quartier (UE 4.27)
#include "AmbianceChelles.h"

#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Landscape.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundNodeWavePlayer.h"
#include "Sound/SoundWave.h"
#include "UObject/UnrealType.h"

namespace
{
	struct FCoucheParDefaut
	{
		const TCHAR* Nom;
		const TCHAR* Chemin;
		float Volume;
	};

	// Sons deja presents dans le projet (aucun son ajoute).
	const FCoucheParDefaut CouchesParDefaut[] = {
		{ TEXT("Ville"),   TEXT("/Game/DV_Car_Horo/Demonstration_map/Sounds/Wave/S_City_Ambience"), 0.30f },
		{ TEXT("Oiseaux"), TEXT("/Game/Audio/Ambient_Loop/Wind_Gentle_Birds02"), 0.35f },
		{ TEXT("Vent"),    TEXT("/Game/Audio/Ambient_Loop/Wind_Gentle_Breeze_Loop02"), 0.20f },
		{ TEXT("Nuit"),    TEXT("/Game/Audio/Ambient_Loop/Distant_Wind02Loop"), 0.35f },
		{ TEXT("Neige"),   TEXT("/Game/Audio/SoundFX/15_Howling_wind"), 0.30f },
		{ TEXT("Zombie"),  TEXT("/Game/Audio/Menu/zapsplat_horror_landscape_drone_dark_night_43217"), 0.55f },
	};

	const TCHAR* OiseauxParDefaut[] = {
		TEXT("Birds_Random_Amb_A01"), TEXT("Birds_Random_Amb_A02"), TEXT("Birds_Random_Amb_A04"),
		TEXT("Birds_Random_Amb_A05"), TEXT("Birds_Random_Amb_A08"), TEXT("Birds_Random_Amb_A09"),
		TEXT("Birds_Random_Amb_A10"), TEXT("Birds_Random_Amb_B01"), TEXT("Birds_Random_Amb_B02"),
		TEXT("Birds_Random_Amb_B03"), TEXT("Birds_Random_Amb_B04"), TEXT("Birds_Random_Amb_B05"),
		TEXT("Distant_Bird01"), TEXT("Distant_Bird03"), TEXT("Distant_Bird05"), TEXT("Distant_Bird08"),
	};

	// Rafales de vent (sons deja dans le projet, dossier /Game/Audio)
	const TCHAR* RafalesParDefaut[] = {
		TEXT("/Game/Audio/Starter_Wind05"), TEXT("/Game/Audio/Starter_Wind06"),
		TEXT("/Game/Audio/Camera/Camera_Cine_Pullout_Gust"), TEXT("/Game/Audio/Leaves/Leaves_Wind_Swirl03"),
	};
	const TCHAR* FeuillesParDefaut[] = {
		TEXT("/Game/Audio/Leaves/Tree_Rustle"), TEXT("/Game/Audio/Leaves/Leaves_Swish_Long01"),
		TEXT("/Game/Audio/Leaves/Leaves_Swish_Long07"), TEXT("/Game/Audio/Leaves/Leaves_Swish_Long09"),
	};

	/** "a;b;c" -> liste de chemins (nom seul = dossier /Game/Audio/) */
	TArray<FString> ListeDeSons(const FString& Valeur)
	{
		TArray<FString> Liste, Sortie;
		Valeur.ParseIntoArray(Liste, TEXT(";"), true);
		for (FString& S : Liste)
		{
			S.TrimStartAndEndInline();
			if (!S.IsEmpty() && !S.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase))
			{
				Sortie.Add(S.StartsWith(TEXT("/")) ? S : FString(TEXT("/Game/Audio/")) + S);
			}
		}
		return Sortie;
	}

	float Lisse(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / (B - A), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	bool Oui(const FString& V)
	{
		return V.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || V.Equals(TEXT("Yes"), ESearchCase::IgnoreCase)
			|| V.Equals(TEXT("True"), ESearchCase::IgnoreCase) || V == TEXT("1");
	}

	FString CheminFichier()
	{
		return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesAmbiance"), TEXT("Ambiance.txt"));
	}

	void Message(const FString& Texte)
	{
		UE_LOG(LogTemp, Log, TEXT("[Ambiance] %s"), *Texte);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor(120, 200, 255), FString(TEXT("[Ambiance] ")) + Texte);
		}
	}
}

AAmbianceChelles::AAmbianceChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	SetReplicates(false);
	SetCanBeDamaged(false);
}

void AAmbianceChelles::BeginPlay()
{
	Super::BeginPlay();
	LireReglages();
	PreparerCouches();
	ProchainOiseau = FMath::FRandRange(Reglages.OiseauxIntervalleMin, Reglages.OiseauxIntervalleMax);
	ProchaineRafale = FMath::FRandRange(15.f, Reglages.RafalesIntervalleMin);
	UE_LOG(LogTemp, Log, TEXT("[Ambiance] Pret (%d couches, %d chants d'oiseaux, %d rafales de vent). Console : Chelles.Ambiance Info"),
		Couches.Num(), SonsOiseaux.Num(), SonsRafales.Num());
}

void AAmbianceChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	for (FCoucheAmbiance& C : Couches)
	{
		if (C.Lecteur)
		{
			C.Lecteur->Stop();
			C.Lecteur->DestroyComponent();
			C.Lecteur = nullptr;
		}
	}
	if (UAudioComponent* R = LecteurRafale.Get())
	{
		R->Stop();
	}
	Super::EndPlay(Raison);
}

// ---------------------------------------------------------------- Reglages

void AAmbianceChelles::LireReglages()
{
	Reglages = FReglagesAmbiance();
	for (const FCoucheParDefaut& D : CouchesParDefaut)
	{
		Reglages.Sons.Add(D.Nom, D.Chemin);
		Reglages.Volumes.Add(D.Nom, D.Volume);
	}
	for (const TCHAR* Nom : OiseauxParDefaut)
	{
		Reglages.OiseauxSons.Add(FString(TEXT("/Game/Audio/Ambient_NonLoop/")) + Nom);
	}
	for (const TCHAR* Chemin : RafalesParDefaut)
	{
		Reglages.RafalesSons.Add(Chemin);
	}
	for (const TCHAR* Chemin : FeuillesParDefaut)
	{
		Reglages.FeuillesSons.Add(Chemin);
	}

	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *CheminFichier()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Ambiance] %s introuvable : reglages par defaut."), *CheminFichier());
		return;
	}
	for (FString Ligne : Lignes)
	{
		Ligne.TrimStartAndEndInline();
		if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT("#")))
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
		const float Nombre = FCString::Atof(*Valeur.Replace(TEXT(","), TEXT(".")));

		if (Cle == TEXT("Actif")) { Reglages.bActif = Oui(Valeur); }
		else if (Cle == TEXT("Volume")) { Reglages.Volume = FMath::Clamp(Nombre, 0.f, 2.f); }
		else if (Cle == TEXT("FonduSecondes")) { Reglages.FonduSecondes = FMath::Max(0.2f, Nombre); }
		else if (Cle == TEXT("Neige")) { Reglages.Neige = Valeur; }
		else if (Cle == TEXT("OiseauxPonctuels")) { Reglages.bOiseauxPonctuels = Oui(Valeur); }
		else if (Cle == TEXT("OiseauxIntervalleMin")) { Reglages.OiseauxIntervalleMin = FMath::Max(1.f, Nombre); }
		else if (Cle == TEXT("OiseauxIntervalleMax")) { Reglages.OiseauxIntervalleMax = FMath::Max(1.f, Nombre); }
		else if (Cle == TEXT("OiseauxVolume")) { Reglages.OiseauxVolume = FMath::Clamp(Nombre, 0.f, 2.f); }
		else if (Cle == TEXT("OiseauxSons"))
		{
			TArray<FString> Liste;
			Valeur.ParseIntoArray(Liste, TEXT(";"), true);
			Reglages.OiseauxSons.Reset();
			for (FString& S : Liste)
			{
				S.TrimStartAndEndInline();
				if (!S.IsEmpty())
				{
					Reglages.OiseauxSons.Add(S.StartsWith(TEXT("/")) ? S : FString(TEXT("/Game/Audio/Ambient_NonLoop/")) + S);
				}
			}
		}
		else if (Cle == TEXT("Rafales")) { Reglages.bRafales = Oui(Valeur); }
		else if (Cle == TEXT("RafalesIntervalleMin")) { Reglages.RafalesIntervalleMin = FMath::Max(5.f, Nombre); }
		else if (Cle == TEXT("RafalesIntervalleMax")) { Reglages.RafalesIntervalleMax = FMath::Max(5.f, Nombre); }
		else if (Cle == TEXT("RafalesVolume")) { Reglages.RafalesVolume = FMath::Clamp(Nombre, 0.f, 2.f); }
		else if (Cle == TEXT("RafalesBoostVent")) { Reglages.RafalesBoostVent = FMath::Clamp(Nombre, 0.f, 5.f); }
		else if (Cle == TEXT("RafalesDureeMin")) { Reglages.RafalesDureeMin = FMath::Max(2.f, Nombre); }
		else if (Cle == TEXT("RafalesDureeMax")) { Reglages.RafalesDureeMax = FMath::Max(2.f, Nombre); }
		else if (Cle == TEXT("RafalesSons")) { Reglages.RafalesSons = ListeDeSons(Valeur); }
		else if (Cle == TEXT("FeuillesSons")) { Reglages.FeuillesSons = ListeDeSons(Valeur); }
		else if (Cle.EndsWith(TEXT(".Son")))
		{
			Reglages.Sons.Add(Cle.LeftChop(4), Valeur);
		}
		else if (Cle.EndsWith(TEXT(".Volume")))
		{
			Reglages.Volumes.Add(Cle.LeftChop(7), FMath::Clamp(Nombre, 0.f, 2.f));
		}
	}
	if (Reglages.OiseauxIntervalleMax < Reglages.OiseauxIntervalleMin)
	{
		Reglages.OiseauxIntervalleMax = Reglages.OiseauxIntervalleMin;
	}
	Reglages.RafalesIntervalleMax = FMath::Max(Reglages.RafalesIntervalleMax, Reglages.RafalesIntervalleMin);
	Reglages.RafalesDureeMax = FMath::Max(Reglages.RafalesDureeMax, Reglages.RafalesDureeMin);
}

void AAmbianceChelles::PreparerCouches()
{
	for (FCoucheAmbiance& C : Couches)
	{
		if (C.Lecteur)
		{
			C.Lecteur->Stop();
			C.Lecteur->DestroyComponent();
		}
	}
	Couches.Reset();
	for (const FCoucheParDefaut& D : CouchesParDefaut)
	{
		FCoucheAmbiance C;
		C.Nom = D.Nom;
		C.Chemin = Reglages.Sons.FindRef(D.Nom);
		C.VolumeMax = Reglages.Volumes.Contains(D.Nom) ? Reglages.Volumes[D.Nom] : D.Volume;
		Couches.Add(C);
	}
	SonsOiseaux.Reset();
	if (Reglages.bOiseauxPonctuels)
	{
		for (const FString& Chemin : Reglages.OiseauxSons)
		{
			if (USoundBase* S = ChargerSon(Chemin, false))
			{
				SonsOiseaux.Add(S);
			}
		}
	}
	SonsRafales.Reset();
	SonsFeuilles.Reset();
	if (Reglages.bRafales)
	{
		for (const FString& Chemin : Reglages.RafalesSons)
		{
			if (USoundBase* S = ChargerSon(Chemin, false))
			{
				SonsRafales.Add(S);
			}
		}
		for (const FString& Chemin : Reglages.FeuillesSons)
		{
			if (USoundBase* S = ChargerSon(Chemin, false))
			{
				SonsFeuilles.Add(S);
			}
		}
	}
	ProchainEtat = 0.f;
	ProchaineRecherche = 0.f;
}

FCoucheAmbiance* AAmbianceChelles::Couche(const TCHAR* Nom)
{
	for (FCoucheAmbiance& C : Couches)
	{
		if (C.Nom == Nom)
		{
			return &C;
		}
	}
	return nullptr;
}

/** Charge un son du projet. Un SoundWave est mis dans un petit SoundCue en boucle (le fichier du pack n'est pas modifie). */
USoundBase* AAmbianceChelles::ChargerSon(const FString& CheminBrut, bool bBoucle)
{
	FString Chemin = CheminBrut;
	Chemin.TrimStartAndEndInline();
	if (Chemin.IsEmpty() || Chemin.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase))
	{
		return nullptr;
	}
	if (!Chemin.Contains(TEXT(".")))
	{
		FString Nom;
		Chemin.Split(TEXT("/"), nullptr, &Nom, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		Chemin += TEXT(".") + Nom;
	}
	USoundBase* Son = LoadObject<USoundBase>(nullptr, *Chemin, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Son)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Ambiance] Son introuvable : %s (verifiez Ambiance.txt)"), *Chemin);
		return nullptr;
	}
	USoundWave* Onde = Cast<USoundWave>(Son);
	if (!bBoucle || !Onde || Onde->bLooping)
	{
		return Son;
	}
	USoundCue* Cue = NewObject<USoundCue>(this);
	USoundNodeWavePlayer* Lecteur = NewObject<USoundNodeWavePlayer>(Cue);
	Lecteur->SetSoundWave(Onde);
	Lecteur->bLooping = true;
	Cue->FirstNode = Lecteur;
	Cue->CacheAggregateValues();
	return Cue;
}

float AAmbianceChelles::VolumeOptions() const
{
	float V = 1.f;
	if (GConfig)
	{
		GConfig->GetFloat(TEXT("ChellesMenu"), TEXT("VolumeAmbiance"), V, GGameUserSettingsIni);
	}
	return FMath::Clamp(V, 0.f, 1.f);
}

// ---------------------------------------------------------------- Etat du monde

UDirectionalLightComponent* AAmbianceChelles::TrouverSoleil()
{
	UWorld* Monde = GetWorld();
	if (!Monde)
	{
		return nullptr;
	}
	// 1. La lumiere branchee sur le ciel GoodSky (script Tools/CycleJourNuit)
	if (!CielGoodSky.IsValid())
	{
		for (TActorIterator<AActor> It(Monde); It; ++It)
		{
			if (It->GetClass()->GetName().Contains(TEXT("GoodSky")))
			{
				CielGoodSky = *It;
				break;
			}
		}
	}
	if (AActor* Ciel = CielGoodSky.Get())
	{
		for (TFieldIterator<FObjectProperty> P(Ciel->GetClass()); P; ++P)
		{
			if (P->GetName().Contains(TEXT("Directional light")))
			{
				if (ADirectionalLight* L = Cast<ADirectionalLight>(P->GetObjectPropertyValue_InContainer(Ciel)))
				{
					if (UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(L->GetLightComponent()))
					{
						return C;
					}
				}
			}
		}
	}
	// 2. Sinon le soleil le plus fort du niveau (celui de l'atmosphere en priorite)
	UDirectionalLightComponent* Meilleur = nullptr;
	float Score = -1.f;
	for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
	{
		UDirectionalLightComponent* C = *It;
		if (!C || C->GetWorld() != Monde || C->IsPendingKill())
		{
			continue;
		}
		const float S = C->Intensity + (C->IsUsedAsAtmosphereSunLight() ? 1000.f : 0.f);
		if (S > Score)
		{
			Score = S;
			Meilleur = C;
		}
	}
	return Meilleur;
}

float AAmbianceChelles::JourActuel()
{
	// Heure du ciel GoodSky, si elle avance en jeu
	if (AActor* Ciel = CielGoodSky.Get())
	{
		for (TFieldIterator<FFloatProperty> P(Ciel->GetClass()); P; ++P)
		{
			if (P->GetName().Contains(TEXT("Time of Day")))
			{
				const float Heure = P->GetPropertyValue_InContainer(Ciel);
				if (HeurePrecedente >= 0.f && !FMath::IsNearlyEqual(Heure, HeurePrecedente, 0.0001f))
				{
					bHeureVivante = true;
				}
				HeurePrecedente = Heure;
				if (bHeureVivante && Heure >= 0.f && Heure <= 24.f)
				{
					// meme horaires que la nuit orangee : nuit avant 4h50 et apres 20h
					return Heure <= 12.f ? Lisse(4.8f, 6.2f, Heure) : 1.f - Lisse(18.6f, 20.f, Heure);
				}
				break;
			}
		}
	}

	// Sinon : hauteur du soleil (et sa force, si le ciel le remplace par la lune la nuit)
	UDirectionalLightComponent* S = Soleil.Get();
	if (!S)
	{
		return Jour;
	}
	if (!S->IsVisible() || !S->bAffectsWorld)
	{
		return 0.f;
	}
	const FVector Direction = S->GetDirection();
	const float Hauteur = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-Direction.Z, -1.f, 1.f)));
	IntensiteMax = FMath::Max(IntensiteMax, S->Intensity);
	const float ParForce = IntensiteMax > KINDA_SMALL_NUMBER ? Lisse(0.08f, 0.35f, S->Intensity / IntensiteMax) : 1.f;
	return FMath::Min(Lisse(-6.f, 8.f, Hauteur), ParForce);
}

bool AAmbianceChelles::NeigePresente() const
{
	if (Reglages.Neige.Equals(TEXT("Oui"), ESearchCase::IgnoreCase))
	{
		return true;
	}
	if (Reglages.Neige.Equals(TEXT("Non"), ESearchCase::IgnoreCase))
	{
		return false;
	}
	return bNeigeDetectee;
}

bool AAmbianceChelles::InvasionEnCours() const
{
	for (const TWeakObjectPtr<AActor>& Ptr : Invasions)
	{
		AActor* A = Ptr.Get();
		if (!A)
		{
			continue;
		}
		if (FBoolProperty* P = FindFProperty<FBoolProperty>(A->GetClass(), TEXT("bInvasionEnCours")))
		{
			if (P->GetPropertyValue_InContainer(A))
			{
				return true;
			}
		}
	}
	return false;
}

void AAmbianceChelles::MettreAJourEtat()
{
	UWorld* Monde = GetWorld();
	if (!Monde)
	{
		return;
	}
	const float Maintenant = Monde->GetTimeSeconds();

	// Recherche (lente) des acteurs utiles : soleil, neige, invasion zombie
	if (Maintenant >= ProchaineRecherche)
	{
		ProchaineRecherche = Maintenant + 10.f;
		Soleil = TrouverSoleil();
		Invasions.Reset();
		bNeigeDetectee = false;
		for (TActorIterator<AActor> It(Monde); It; ++It)
		{
			const FString Classe = It->GetClass()->GetName();
			if (Classe.Contains(TEXT("InvasionZombies")))
			{
				Invasions.Add(*It);
			}
			else if (Classe == TEXT("EmpreintesNeige"))
			{
				bNeigeDetectee = true;
			}
			else if (!bNeigeDetectee && It->IsA<ALandscapeProxy>())
			{
				for (const FName& Tag : It->Tags)
				{
					if (Tag.ToString().StartsWith(TEXT("ChellesNeigeAncienSol=")))
					{
						bNeigeDetectee = true;
						break;
					}
				}
			}
		}
	}

	Jour = JourActuel();
	Zombie = InvasionEnCours() ? 1.f : 0.f;
	NeigeFacteur = NeigePresente() ? 1.f : 0.f;

	if (Force == TEXT("Jour")) { Jour = 1.f; }
	else if (Force == TEXT("Nuit")) { Jour = 0.f; }
	else if (Force == TEXT("Neige")) { NeigeFacteur = 1.f; }
	else if (Force == TEXT("Zombie")) { Zombie = 1.f; }

	const float Nuit = 1.f - Jour;
	const float Global = (bCoupe || !Reglages.bActif) ? 0.f : Reglages.Volume * VolumeOptions();

	for (FCoucheAmbiance& C : Couches)
	{
		float F = 0.f;
		if (C.Nom == TEXT("Ville"))        { F = (0.4f + 0.6f * Jour) * (1.f - 0.6f * Zombie); }
		else if (C.Nom == TEXT("Oiseaux")) { F = Jour * (1.f - 0.8f * NeigeFacteur) * (1.f - Zombie); }
		else if (C.Nom == TEXT("Vent"))    { F = (0.6f + 0.4f * Nuit) * (1.f - 0.7f * NeigeFacteur) * (bRafaleEnCours ? 1.f + Reglages.RafalesBoostVent : 1.f); }
		else if (C.Nom == TEXT("Nuit"))    { F = Nuit * (1.f - 0.6f * Zombie) * (1.f - 0.5f * NeigeFacteur); }
		else if (C.Nom == TEXT("Neige"))   { F = NeigeFacteur * (0.6f + 0.4f * Nuit); }
		else if (C.Nom == TEXT("Zombie"))  { F = Zombie; }
		C.Cible = FMath::Clamp(F * C.VolumeMax * Global, 0.f, 2.f);
	}
}

// ---------------------------------------------------------------- Lecture

void AAmbianceChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* Monde = GetWorld();
	if (!Monde)
	{
		return;
	}
	const float Maintenant = Monde->GetTimeSeconds();
	if (Maintenant >= ProchainEtat)
	{
		ProchainEtat = Maintenant + 0.5f;
		MettreAJourEtat();
	}

	const float Vitesse = 1.f / FMath::Max(0.2f, Reglages.FonduSecondes);
	for (FCoucheAmbiance& C : Couches)
	{
		if (C.Cible > 0.001f && !C.Son && !C.bChargementTente)
		{
			C.bChargementTente = true;
			C.Son = ChargerSon(C.Chemin, true);
		}
		if (!C.Son)
		{
			continue;
		}
		C.Actuel = FMath::FInterpConstantTo(C.Actuel, C.Cible, DeltaSeconds, Vitesse);
		if (C.Actuel > 0.001f)
		{
			if (!C.Lecteur)
			{
				C.Lecteur = UGameplayStatics::CreateSound2D(this, C.Son, 1.f, 1.f, 0.f, nullptr, false, false);
			}
			if (C.Lecteur)
			{
				C.Lecteur->SetVolumeMultiplier(C.Actuel);
				if (!C.Lecteur->IsPlaying())
				{
					C.Lecteur->Play(0.f);
				}
			}
		}
		else if (C.Lecteur && C.Lecteur->IsPlaying())
		{
			C.Lecteur->Stop();
		}
	}

	// Chants d'oiseaux de temps en temps, le jour
	ProchainOiseau -= DeltaSeconds;
	if (ProchainOiseau <= 0.f)
	{
		ProchainOiseau = FMath::FRandRange(Reglages.OiseauxIntervalleMin, Reglages.OiseauxIntervalleMax);
		JouerOiseauPonctuel();
	}

	// Rafales de vent de temps en temps
	MettreAJourRafale(Maintenant);
}

void AAmbianceChelles::MettreAJourRafale(float Maintenant)
{
	if (bRafaleEnCours && Maintenant >= FinRafale)
	{
		bRafaleEnCours = false;
		if (UAudioComponent* R = LecteurRafale.Get())
		{
			R->FadeOut(3.f, 0.f); // le vent retombe doucement
		}
		LecteurRafale.Reset();
		ProchainEtat = 0.f; // le vent doux redescend tout de suite
	}
	if (!bRafaleEnCours && Maintenant >= ProchaineRafale)
	{
		ProchaineRafale = Maintenant + FMath::FRandRange(Reglages.RafalesIntervalleMin, Reglages.RafalesIntervalleMax);
		JouerRafale();
	}
}

void AAmbianceChelles::JouerRafale()
{
	UWorld* Monde = GetWorld();
	if (!Monde || !Reglages.bRafales || bCoupe || !Reglages.bActif || SonsRafales.Num() == 0)
	{
		return;
	}
	const float Global = Reglages.Volume * VolumeOptions();
	// Un peu plus fort la nuit et quand il neige, plus discret pendant l'invasion
	const float Volume = Reglages.RafalesVolume * Global * (0.85f + 0.3f * (1.f - Jour)) * (1.f + 0.3f * NeigeFacteur)
		* (1.f - 0.5f * Zombie) * FMath::FRandRange(0.7f, 1.f);
	if (Volume < 0.01f)
	{
		return;
	}
	const float Maintenant = Monde->GetTimeSeconds();
	const float Duree = FMath::FRandRange(Reglages.RafalesDureeMin, Reglages.RafalesDureeMax);

	USoundBase* Son = SonsRafales[FMath::RandRange(0, SonsRafales.Num() - 1)];
	if (UAudioComponent* R = UGameplayStatics::CreateSound2D(this, Son, 1.f, FMath::FRandRange(0.9f, 1.08f), 0.f, nullptr, false, true))
	{
		R->FadeIn(FMath::FRandRange(1.2f, 2.5f), Volume);
		LecteurRafale = R;
	}

	// Les arbres bruissent avec la rafale (le jour, pas sous la neige)
	if (SonsFeuilles.Num() > 0 && Jour > 0.3f && NeigeFacteur < 0.5f && FMath::FRand() < 0.6f)
	{
		USoundBase* Feuilles = SonsFeuilles[FMath::RandRange(0, SonsFeuilles.Num() - 1)];
		UGameplayStatics::PlaySound2D(this, Feuilles, Volume * 0.6f * Jour, FMath::FRandRange(0.92f, 1.06f), 0.f);
	}

	bRafaleEnCours = true;
	FinRafale = Maintenant + Duree;
	ProchainEtat = 0.f; // le vent doux monte avec la rafale
	UE_LOG(LogTemp, Log, TEXT("[Ambiance] Rafale de vent (%s, %.0f s)"), *GetNameSafe(Son), Duree);
}

void AAmbianceChelles::JouerOiseauPonctuel()
{
	if (SonsOiseaux.Num() == 0 || bCoupe || !Reglages.bActif || Jour < 0.3f || Zombie > 0.5f)
	{
		return;
	}
	USoundBase* Son = SonsOiseaux[FMath::RandRange(0, SonsOiseaux.Num() - 1)];
	const float Volume = Reglages.OiseauxVolume * Reglages.Volume * VolumeOptions() * Jour
		* (1.f - 0.7f * NeigeFacteur) * FMath::FRandRange(0.6f, 1.f);
	if (Son && Volume > 0.01f)
	{
		UGameplayStatics::PlaySound2D(this, Son, Volume, FMath::FRandRange(0.92f, 1.08f));
	}
}

// ---------------------------------------------------------------- Console

void AAmbianceChelles::Commande(const TArray<FString>& Arguments)
{
	const FString A = Arguments.Num() > 0 ? Arguments[0] : FString();
	if (A.IsEmpty())
	{
		bCoupe = !bCoupe;
		Message(bCoupe ? TEXT("coupee") : TEXT("remise"));
	}
	else if (A == TEXT("0")) { bCoupe = true; Message(TEXT("coupee")); }
	else if (A == TEXT("1")) { bCoupe = false; Message(TEXT("remise")); }
	else if (A.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		LireReglages();
		PreparerCouches();
		Message(TEXT("Ambiance.txt relu"));
	}
	else if (A.Equals(TEXT("Auto"), ESearchCase::IgnoreCase)) { Force.Empty(); Message(TEXT("mode automatique")); }
	else if (A.Equals(TEXT("Rafale"), ESearchCase::IgnoreCase) || A.Equals(TEXT("Vent"), ESearchCase::IgnoreCase))
	{
		FinRafale = -1.f;
		bRafaleEnCours = false;
		JouerRafale();
		Message(SonsRafales.Num() > 0 ? TEXT("rafale de vent") : TEXT("aucun son de rafale trouve (voir RafalesSons dans Ambiance.txt)"));
	}
	else if (A.Equals(TEXT("Jour"), ESearchCase::IgnoreCase)) { Force = TEXT("Jour"); Message(TEXT("test : jour (Chelles.Ambiance Auto pour revenir)")); }
	else if (A.Equals(TEXT("Nuit"), ESearchCase::IgnoreCase)) { Force = TEXT("Nuit"); Message(TEXT("test : nuit (Chelles.Ambiance Auto pour revenir)")); }
	else if (A.Equals(TEXT("Neige"), ESearchCase::IgnoreCase)) { Force = TEXT("Neige"); Message(TEXT("test : neige (Chelles.Ambiance Auto pour revenir)")); }
	else if (A.Equals(TEXT("Zombie"), ESearchCase::IgnoreCase)) { Force = TEXT("Zombie"); Message(TEXT("test : invasion (Chelles.Ambiance Auto pour revenir)")); }

	MettreAJourEtat();
	FString Etat = FString::Printf(TEXT("rafales %d sons (prochaine dans %.0f s) | jour %d %% | neige %s | invasion %s | volume options %d %% | soleil %s"),
		SonsRafales.Num(), FMath::Max(0.f, ProchaineRafale - (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f)),
		FMath::RoundToInt(Jour * 100.f), NeigeFacteur > 0.5f ? TEXT("oui") : TEXT("non"),
		Zombie > 0.5f ? TEXT("oui") : TEXT("non"), FMath::RoundToInt(VolumeOptions() * 100.f),
		Soleil.IsValid() ? TEXT("trouve") : TEXT("introuvable"));
	for (const FCoucheAmbiance& C : Couches)
	{
		Etat += FString::Printf(TEXT(" | %s %d%%%s"), *C.Nom, FMath::RoundToInt(C.Cible * 100.f),
			(C.bChargementTente && !C.Son) ? TEXT(" (son introuvable)") : TEXT(""));
	}
	Message(Etat);
}
