// CHELLES 3D - Son de voiture de course (UE 4.27)
#include "SonCourse.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "UObject/UnrealType.h"

namespace
{
	constexpr int32 TauxEchantillon = 44100;

	bool EstOui(const FString& V)
	{
		return V.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || V.Equals(TEXT("Yes"), ESearchCase::IgnoreCase)
			|| V.Equals(TEXT("True"), ESearchCase::IgnoreCase) || V == TEXT("1");
	}

	FString CheminReglages()
	{
		return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesSonCourse"), TEXT("SonCourse.txt"));
	}

	void Message(const FString& Texte)
	{
		UE_LOG(LogTemp, Log, TEXT("[SonCourse] %s"), *Texte);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor(255, 120, 40), FString(TEXT("[Son de course] ")) + Texte);
		}
	}

	/** Lit une variable float du composant de roues (ThrottleInput, BrakeInput, HandbrakeInput...). */
	bool LireVariable(UObject* Objet, const TCHAR* Nom, float& Resultat)
	{
		if (!Objet)
		{
			return false;
		}
		if (FFloatProperty* Prop = FindFProperty<FFloatProperty>(Objet->GetClass(), FName(Nom)))
		{
			Resultat = Prop->GetPropertyValue_InContainer(Objet);
			return true;
		}
		return false;
	}

	UActorComponent* ComposantRoues(const AActor* A)
	{
		if (!A)
		{
			return nullptr;
		}
		TInlineComponentArray<UActorComponent*> Composants;
		A->GetComponents(Composants);
		for (UActorComponent* C : Composants)
		{
			if (C && C->GetClass()->GetName().Contains(TEXT("WheeledVehicleMovement")))
			{
				return C;
			}
		}
		return nullptr;
	}

	TArray<FString> Liste(const FString& Valeur)
	{
		TArray<FString> Morceaux;
		Valeur.ParseIntoArray(Morceaux, TEXT(","), true);
		for (FString& M : Morceaux)
		{
			M.TrimStartAndEndInline();
		}
		Morceaux.RemoveAll([](const FString& M) { return M.IsEmpty(); });
		return Morceaux;
	}
}

// =====================================================================================================
// Son genere
// =====================================================================================================

USonCourseOnde::USonCourseOnde(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetSampleRate(TauxEchantillon);
	NumChannels = 1;
	Duration = INDEFINITELY_LOOPING_DURATION;
	SoundGroup = SOUNDGROUP_Default;
	bLooping = true;
	bCanProcessAsync = true;

	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		Params = MakeUnique<ChellesF1::FParamsF1>();
		Synth = MakeUnique<ChellesF1::FSynthF1>((float)TauxEchantillon);
	}
}

int32 USonCourseOnde::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	if (!Params.IsValid() || !Synth.IsValid() || NumSamples <= 0)
	{
		return 0;
	}
	Tampon.SetNumUninitialized(NumSamples, false);
	Synth->Generer(*Params, Tampon.GetData(), NumSamples);

	OutAudio.Reset();
	OutAudio.AddUninitialized(NumSamples * sizeof(int16));
	int16* Sortie = reinterpret_cast<int16*>(OutAudio.GetData());
	for (int32 i = 0; i < NumSamples; ++i)
	{
		Sortie[i] = (int16)FMath::Clamp(FMath::RoundToInt(Tampon[i] * 32000.f), -32767, 32767);
	}
	return NumSamples;
}

// =====================================================================================================
// Gestionnaire (un par machine)
// =====================================================================================================

ASonCourseChelles::ASonCourseChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bReplicates = false; // (pas SetReplicates dans le constructeur : alerte UE)
	SetCanBeDamaged(false);
}

void ASonCourseChelles::BeginPlay()
{
	Super::BeginPlay();
	LireReglages();
	UE_LOG(LogTemp, Log, TEXT("[SonCourse] Pret : son de course sur les voitures conduites. Console : Chelles.SonCourse Info"));
}

void ASonCourseChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	ToutRetirer();
	Super::EndPlay(Raison);
}

void ASonCourseChelles::LireReglages()
{
	Reglages = FReglagesSonCourse();
	FReglagesSonCourse& R = Reglages;
	R.Exclure = { TEXT("Snowmobile"), TEXT("Bus_sity"), TEXT("VehiculeCirculation") };
	R.SonsCoupes = { TEXT("Engine"), TEXT("Engeine"), TEXT("Moteur"), TEXT("Motor"), TEXT("Diesel"),
		TEXT("Screech"), TEXT("Skid"), TEXT("Gearbox") };
	R.SonJetski = { TEXT("Bugatti") };

	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *CheminReglages()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[SonCourse] %s introuvable : reglages par defaut."), *CheminReglages());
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
		const float F = FCString::Atof(*Valeur.Replace(TEXT(","), TEXT(".")));
		ChellesF1::FReglagesF1& M = R.Moteur;

		if (Cle == TEXT("Actif")) { R.bActif = EstOui(Valeur); }
		else if (Cle == TEXT("Volume")) { R.Volume = FMath::Clamp(F, 0.f, 3.f); }
		else if (Cle == TEXT("Distance")) { R.Distance = FMath::Clamp(F, 10.f, 500.f) * 100.f; }
		else if (Cle == TEXT("VoituresMax")) { R.VoituresMax = FMath::Clamp(FMath::RoundToInt(F), 1, 16); }
		else if (Cle == TEXT("Exclure")) { R.Exclure = Liste(Valeur); }
		else if (Cle == TEXT("SonsCoupes")) { R.SonsCoupes = Liste(Valeur); }
		else if (Cle == TEXT("SonJetski")) { R.SonJetski = Liste(Valeur); }
		else if (Cle == TEXT("CheminSonJetski")) { if (!Valeur.IsEmpty()) { R.CheminSonJetski = Valeur; } }
		else if (Cle == TEXT("JetskiVitesseRef")) { R.JetskiVitesseRef = FMath::Clamp(F, 20.f, 400.f) / 0.036f; }
		else if (Cle == TEXT("JetskiVolume")) { R.JetskiVolume = FMath::Clamp(F, 0.f, 3.f); }
		else if (Cle == TEXT("Ralenti")) { M.Ralenti = FMath::Clamp(F, 500.f, 10000.f); }
		else if (Cle == TEXT("RegimeMax")) { M.RegimeMax = FMath::Clamp(F, 4000.f, 22000.f); }
		else if (Cle == TEXT("Cylindres")) { M.Cylindres = FMath::Clamp(F, 2.f, 16.f); }
		else if (Cle == TEXT("VitesseMax")) { M.VitesseMax = FMath::Clamp(F, 40.f, 500.f); }
		else if (Cle == TEXT("Rapports")) { M.Rapports = FMath::Clamp(FMath::RoundToInt(F), 1, 10); }
		else if (Cle == TEXT("DureeDemarreur")) { M.DureeDemarreur = FMath::Clamp(F, 0.f, 4.f); }
		else if (Cle == TEXT("Petarades")) { M.Petarades = FMath::Clamp(F, 0.f, 3.f); }
		else if (Cle == TEXT("Sifflement")) { M.Sifflement = FMath::Clamp(F, 0.f, 1.f); }
		else if (Cle == TEXT("Rugosite")) { M.Rugosite = FMath::Clamp(F, 0.f, 1.f); }
		else if (Cle == TEXT("Derapage")) { M.Derapage = FMath::Clamp(F, 0.f, 2.f); }
		else if (Cle == TEXT("SeuilGlisse")) { M.SeuilGlisse = FMath::Clamp(F, 0.3f, 20.f); }
	}
	if (R.Moteur.Ralenti > R.Moteur.RegimeMax * 0.6f)
	{
		R.Moteur.Ralenti = R.Moteur.RegimeMax * 0.3f;
	}
	SonJetskiCharge = nullptr; // recharge au besoin (CheminSonJetski a pu changer)
	for (FVoitureCourse& V : Voitures)
	{
		V.Pilote.R = R.Moteur;
	}
}

float ASonCourseChelles::VolumeOptions() const
{
	// Meme curseur que les autres vehicules : OPTIONS > AUDIO > VEHICULES
	float V = 1.f;
	if (GConfig)
	{
		GConfig->GetFloat(TEXT("ChellesMenu"), TEXT("VolumeVehicules"), V, GGameUserSettingsIni);
	}
	return FMath::Clamp(V, 0.f, 1.f);
}

bool ASonCourseChelles::EstExclue(const APawn* P) const
{
	const FString Nom = P->GetClass()->GetName();
	for (const FString& Mot : Reglages.Exclure)
	{
		if (Nom.Contains(Mot, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

bool ASonCourseChelles::PrendSonJetski(const APawn* P) const
{
	const FString Nom = P->GetClass()->GetName();
	for (const FString& Mot : Reglages.SonJetski)
	{
		if (Nom.Contains(Mot, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

FVoitureCourse* ASonCourseChelles::Trouver(const APawn* P)
{
	for (FVoitureCourse& V : Voitures)
	{
		if (V.Voiture.Get() == P)
		{
			return &V;
		}
	}
	return nullptr;
}

void ASonCourseChelles::Rechercher()
{
	// Voitures a roues conduites par un joueur (PlayerState est replique : marche aussi pour les autres joueurs en multi)
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		APawn* P = *It;
		if (!P || P->IsPendingKill() || P->GetPlayerState() == nullptr || Trouver(P) || EstExclue(P))
		{
			continue;
		}
		UActorComponent* Roues = ComposantRoues(P);
		if (!Roues || Voitures.Num() >= Reglages.VoituresMax)
		{
			continue;
		}
		FVoitureCourse V;
		V.Voiture = P;
		V.Roues = Roues;
		V.Pilote.R = Reglages.Moteur;
		V.Pilote.Hasard ^= (uint32)GetTypeHash(P->GetFName()) | 1u;
		V.bJetski = PrendSonJetski(P);
		Voitures.Add(V);
		UE_LOG(LogTemp, Log, TEXT("[SonCourse] %s sur %s"), V.bJetski ? TEXT("Son du jet-ski") : TEXT("Moteur de course"), *P->GetName());
	}
}

void ASonCourseChelles::CouperSonsDuPack(FVoitureCourse& V)
{
	APawn* P = V.Voiture.Get();
	if (!P)
	{
		return;
	}
	TInlineComponentArray<UAudioComponent*> Sons;
	P->GetComponents(Sons);
	for (UAudioComponent* A : Sons)
	{
		if (!A || A == V.Audio.Get() || A->bIsPaused)
		{
			continue;
		}
		const FString Nom = A->GetName() + TEXT(" ") + (A->Sound ? A->Sound->GetName() : FString());
		for (const FString& Mot : Reglages.SonsCoupes)
		{
			if (Nom.Contains(Mot, ESearchCase::IgnoreCase))
			{
				// En pause (et non arrete) : les autres plugins voient toujours "un moteur qui tourne"
				// et n'en rajoutent pas un deuxieme.
				A->SetPaused(true);
				V.SonsEnPause.AddUnique(A);
				break;
			}
		}
	}
}

void ASonCourseChelles::RendreSonsDuPack(FVoitureCourse& V)
{
	for (TWeakObjectPtr<UAudioComponent>& Faible : V.SonsEnPause)
	{
		if (UAudioComponent* A = Faible.Get())
		{
			const FString Nom = A->GetName() + TEXT(" ") + (A->Sound ? A->Sound->GetName() : FString());
			// Les bruits ponctuels (demarrage diesel, crissement...) restes en pause ne doivent pas repartir d'un coup
			if (!Nom.Contains(TEXT("Engine"), ESearchCase::IgnoreCase) && !Nom.Contains(TEXT("Engeine"), ESearchCase::IgnoreCase)
				&& !Nom.Contains(TEXT("Moteur"), ESearchCase::IgnoreCase))
			{
				A->Stop();
			}
			A->SetPaused(false);
		}
	}
	V.SonsEnPause.Reset();
}

void ASonCourseChelles::Retirer(FVoitureCourse& V)
{
	RendreSonsDuPack(V);
	if (UAudioComponent* A = V.Audio.Get())
	{
		A->Stop();
		A->DestroyComponent();
	}
	if (USonCourseOnde* O = V.Onde.Get())
	{
		OndesGardees.Remove(O);
	}
	V.Audio = nullptr;
	V.Onde = nullptr;
}

void ASonCourseChelles::ToutRetirer()
{
	for (FVoitureCourse& V : Voitures)
	{
		Retirer(V);
	}
	Voitures.Reset();
}

void ASonCourseChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* Monde = GetWorld();
	if (!Monde || GetNetMode() == NM_DedicatedServer)
	{
		return; // un serveur sans ecran n'entend rien
	}
	if (bCoupe || !Reglages.bActif)
	{
		if (Voitures.Num() > 0)
		{
			ToutRetirer();
		}
		return;
	}
	const float Maintenant = Monde->GetTimeSeconds();
	if (Maintenant >= ProchaineLectureOptions)
	{
		ProchaineLectureOptions = Maintenant + 0.5f;
		VolumeOptionsCache = VolumeOptions();
	}
	if (Maintenant >= ProchaineRecherche)
	{
		ProchaineRecherche = Maintenant + 0.25f;
		Rechercher();
	}

	FVector Ecoute = FVector::ZeroVector;
	APlayerController* PC = Monde->GetFirstPlayerController();
	if (PC && PC->PlayerCameraManager)
	{
		Ecoute = PC->PlayerCameraManager->GetCameraLocation();
	}
	else if (PC && PC->GetPawn())
	{
		Ecoute = PC->GetPawn()->GetActorLocation();
	}

	const float VolumeGlobal = Reglages.Volume * VolumeOptionsCache;
	for (int32 i = Voitures.Num() - 1; i >= 0; --i)
	{
		FVoitureCourse& V = Voitures[i];
		MettreAJour(V, DeltaSeconds, Ecoute, VolumeGlobal);
		// Voiture disparue, ou joueur descendu et moteur completement eteint : on oublie
		const bool bEteint = V.bJetski ? (!V.Audio.IsValid() || !V.Audio->IsPlaying()) : V.Pilote.Silencieux();
		if (!V.Voiture.IsValid() || (!V.bConduite && bEteint))
		{
			Retirer(V);
			Voitures.RemoveAtSwap(i);
		}
	}
}

void ASonCourseChelles::MettreAJour(FVoitureCourse& V, float Dt, const FVector& Ecoute, float VolumeGlobal)
{
	APawn* P = V.Voiture.Get();
	if (!P || P->IsPendingKill())
	{
		V.Voiture = nullptr;
		return;
	}
	V.bConduite = P->GetPlayerState() != nullptr || P->IsPlayerControlled();
	if (V.bJetski)
	{
		MettreAJourJetski(V, Ecoute, VolumeGlobal);
		return;
	}

	// ---- Ce que fait la voiture
	ChellesF1::FEntreesF1 E;
	E.bConduit = V.bConduite;
	const FVector Vitesse = P->GetVelocity();
	E.Kmh = FVector::DotProduct(Vitesse, P->GetActorForwardVector()) * 0.036f;
	E.GlisseLaterale = FMath::Abs(FVector::DotProduct(Vitesse, P->GetActorRightVector())) / 100.f;
	E.bAuSol = FMath::Abs(Vitesse.Z) < 450.f;

	UActorComponent* Roues = V.Roues.Get();
	float Valeur = 0.f;
	bool bAccelLu = false;
	if (LireVariable(Roues, TEXT("ThrottleInput"), Valeur))
	{
		E.Accelerateur = FMath::Abs(Valeur);
		bAccelLu = true;
	}
	if (LireVariable(Roues, TEXT("BrakeInput"), Valeur))
	{
		E.Frein = FMath::Abs(Valeur);
	}
	if (LireVariable(Roues, TEXT("HandbrakeInput"), Valeur))
	{
		E.FreinAMain = FMath::Abs(Valeur);
	}
	// Notre propre voiture : on lit aussi le clavier / la manette (si le pack ne remplit pas ses variables)
	if (APlayerController* Mien = Cast<APlayerController>(P->GetController()))
	{
		if (Mien->IsLocalController())
		{
			const bool bAvance = Mien->IsInputKeyDown(EKeys::W) || Mien->IsInputKeyDown(EKeys::Z) || Mien->IsInputKeyDown(EKeys::Up);
			const float Gachette = Mien->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
			const float Clavier = FMath::Max(bAvance ? 1.f : 0.f, Gachette);
			if (!bAccelLu || (E.Accelerateur < 0.05f && Clavier > 0.f && E.Kmh > -1.f))
			{
				E.Accelerateur = FMath::Max(E.Accelerateur, Clavier);
			}
			if (Mien->IsInputKeyDown(EKeys::SpaceBar))
			{
				E.FreinAMain = 1.f;
			}
		}
	}

	// ---- Notre son (cree a la montee dans la voiture)
	USonCourseOnde* Onde = V.Onde.Get();
	if (!Onde)
	{
		if (!V.bConduite || !P->GetRootComponent())
		{
			return;
		}
		Onde = NewObject<USonCourseOnde>(this);
		OndesGardees.Add(Onde);
		V.Onde = Onde;
	}
	if (!Onde->Params.IsValid())
	{
		return;
	}
	V.Pilote.Avancer(Dt, E, *Onde->Params);

	UAudioComponent* Audio = V.Audio.Get();
	if (!Audio)
	{
		Audio = NewObject<UAudioComponent>(P, MakeUniqueObjectName(P, UAudioComponent::StaticClass(), TEXT("SonCourseChelles")));
		Audio->bAutoActivate = false;
		Audio->bAutoDestroy = false;
		Audio->bAllowSpatialization = true;
		Audio->bOverrideAttenuation = true;
		Audio->AttenuationOverrides.bAttenuate = true;
		Audio->AttenuationOverrides.bSpatialize = true;
		Audio->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
		Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(600.f, 0.f, 0.f);
		Audio->AttenuationOverrides.FalloffDistance = FMath::Max(1000.f, Reglages.Distance - 600.f);
		Audio->SetSound(Onde);
		Audio->SetupAttachment(P->GetRootComponent());
		Audio->SetRelativeLocation(FVector(-120.f, 0.f, 50.f)); // vers l'arriere : moteur et echappement
		Audio->RegisterComponent();
		V.Audio = Audio;
	}
	V.Distance = FVector::Dist(P->GetActorLocation(), Ecoute);
	const float Volume = (V.Distance > Reglages.Distance || P->IsHidden()) ? 0.f : VolumeGlobal;
	Audio->SetVolumeMultiplier(FMath::Max(Volume, 0.001f));
	if (!Audio->IsPlaying())
	{
		Audio->Play();
	}

	// ---- Pendant qu'on conduit (et pendant que le moteur s'eteint) : les moteurs du pack se taisent
	CouperSonsDuPack(V);
}

void ASonCourseChelles::MettreAJourJetski(FVoitureCourse& V, const FVector& Ecoute, float VolumeGlobal)
{
	// Meme son et meme reglage que le jet-ski de la plage (plugin ChellesJetski) :
	// son moteur SC_Snowmobile_engine, aigu qui monte avec la vitesse, volume 0.7.
	APawn* P = V.Voiture.Get();
	UAudioComponent* Audio = V.Audio.Get();
	if (!Audio)
	{
		if (!V.bConduite || !P->GetRootComponent())
		{
			return;
		}
		if (!SonJetskiCharge)
		{
			SonJetskiCharge = LoadObject<USoundBase>(nullptr, *Reglages.CheminSonJetski);
			if (!SonJetskiCharge)
			{
				UE_LOG(LogTemp, Warning, TEXT("[SonCourse] Son du jet-ski introuvable : %s"), *Reglages.CheminSonJetski);
				return;
			}
		}
		Audio = NewObject<UAudioComponent>(P, MakeUniqueObjectName(P, UAudioComponent::StaticClass(), TEXT("SonJetskiChelles")));
		Audio->bAutoActivate = false;
		Audio->bAutoDestroy = false;
		Audio->bAllowSpatialization = true;
		Audio->SetSound(SonJetskiCharge);
		Audio->SetupAttachment(P->GetRootComponent());
		Audio->SetRelativeLocation(FVector(-120.f, 0.f, 50.f));
		Audio->RegisterComponent();
		V.Audio = Audio;
	}

	V.Distance = FVector::Dist(P->GetActorLocation(), Ecoute);
	if (V.bConduite)
	{
		if (!Audio->IsPlaying() || V.bFondu)
		{
			Audio->Play();
			V.bFondu = false;
		}
		const float Vitesse = P->GetVelocity().Size();
		Audio->SetPitchMultiplier(0.7f + FMath::Clamp(Vitesse / FMath::Max(Reglages.JetskiVitesseRef, 1.f), 0.f, 1.4f) * 0.8f);
		const float Volume = (V.Distance > Reglages.Distance || P->IsHidden()) ? 0.f : Reglages.JetskiVolume * VolumeGlobal;
		Audio->SetVolumeMultiplier(FMath::Max(Volume, 0.001f));
	}
	else if (Audio->IsPlaying() && !V.bFondu)
	{
		Audio->FadeOut(0.5f, 0.f); // comme le jet-ski quand on descend
		V.bFondu = true;
	}

	// Les moteurs du pack (et le moteur de course) se taisent pendant ce temps
	CouperSonsDuPack(V);
}

void ASonCourseChelles::Commande(const TArray<FString>& Arguments)
{
	const FString Ordre = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("Info"));
	if (Ordre == TEXT("0"))
	{
		bCoupe = true;
		ToutRetirer();
		Message(TEXT("coupe (Chelles.SonCourse 1 pour remettre)"));
	}
	else if (Ordre == TEXT("1"))
	{
		bCoupe = false;
		Message(TEXT("remis"));
	}
	else if (Ordre.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		LireReglages();
		Message(FString::Printf(TEXT("SonCourse.txt relu (%s, volume %.2f, %d cylindres, %d vitesses)"),
			Reglages.bActif ? TEXT("actif") : TEXT("inactif"), Reglages.Volume, (int32)Reglages.Moteur.Cylindres, Reglages.Moteur.Rapports));
	}
	else
	{
		Message(FString::Printf(TEXT("%s, %d voiture(s) suivie(s), volume menu %.2f"),
			(bCoupe || !Reglages.bActif) ? TEXT("COUPE") : TEXT("actif"), Voitures.Num(), VolumeOptionsCache));
		for (const FVoitureCourse& V : Voitures)
		{
			const APawn* P = V.Voiture.Get();
			Message(FString::Printf(TEXT("%s : %s, %d tr/min, rapport %d, derapage %.2f, %s pause"),
				P ? *P->GetName() : TEXT("?"), V.bConduite ? TEXT("conduite") : TEXT("s'eteint"),
				FMath::RoundToInt(V.Pilote.Regime), V.Pilote.Rapport, V.Pilote.Glisse,
				*FString::Printf(TEXT("%d son(s) du pack en"), V.SonsEnPause.Num())));
		}
	}
}
