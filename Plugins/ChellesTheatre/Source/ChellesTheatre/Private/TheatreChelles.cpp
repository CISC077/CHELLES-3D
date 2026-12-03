// CHELLES 3D - Ambiance de theatre (UE 4.27)
#include "TheatreChelles.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Interfaces/IPluginManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWaveProcedural.h"

DEFINE_LOG_CATEGORY_STATIC(LogChellesTheatre, Log, All);

namespace
{
	/** Lit un .wav PCM 16 bits. */
	bool DecoderWav(const TArray<uint8>& Octets, FSonTheatre& Sortie)
	{
		if (Octets.Num() < 44 || FMemory::Memcmp(Octets.GetData(), "RIFF", 4) != 0 || FMemory::Memcmp(Octets.GetData() + 8, "WAVE", 4) != 0)
		{
			return false;
		}
		auto Lire16 = [&Octets](int32 i) { return int32(Octets[i]) | (int32(Octets[i + 1]) << 8); };
		auto Lire32 = [&Octets](int32 i) { return int32(uint32(Octets[i]) | (uint32(Octets[i + 1]) << 8) | (uint32(Octets[i + 2]) << 16) | (uint32(Octets[i + 3]) << 24)); };

		bool bFormatOk = false;
		int32 Pos = 12;
		while (Pos + 8 <= Octets.Num())
		{
			const int32 Taille = Lire32(Pos + 4);
			const int32 Debut = Pos + 8;
			if (Taille < 0)
			{
				return false;
			}
			if (FMemory::Memcmp(Octets.GetData() + Pos, "fmt ", 4) == 0 && Taille >= 16)
			{
				const int32 Format = Lire16(Debut);
				Sortie.Canaux = Lire16(Debut + 2);
				Sortie.Frequence = Lire32(Debut + 4);
				const int32 Bits = Lire16(Debut + 14);
				bFormatOk = ((Format == 1 || Format == 0xFFFE) && Bits == 16 && Sortie.Canaux > 0 && Sortie.Canaux <= 2 && Sortie.Frequence > 0);
			}
			else if (FMemory::Memcmp(Octets.GetData() + Pos, "data", 4) == 0)
			{
				if (!bFormatOk)
				{
					return false;
				}
				int32 Utile = FMath::Min(Taille, Octets.Num() - Debut);
				Utile -= Utile % (2 * Sortie.Canaux);
				Sortie.PCM.SetNumUninitialized(Utile);
				FMemory::Memcpy(Sortie.PCM.GetData(), Octets.GetData() + Debut, Utile);
				Sortie.Duree = float(Utile) / float(2 * Sortie.Canaux * Sortie.Frequence);
				return Sortie.Duree > 0.f;
			}
			Pos = Debut + Taille + (Taille & 1);
		}
		return false;
	}

	bool LireOuiNon(const FString& V)
	{
		return V.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || V.Equals(TEXT("1")) || V.Equals(TEXT("True"), ESearchCase::IgnoreCase);
	}

	FString Normaliser(const FString& Nom)
	{
		FString R = Nom.ToLower();
		R.ReplaceInline(TEXT("_"), TEXT(""));
		R.ReplaceInline(TEXT(" "), TEXT(""));
		return R;
	}

	TArray<FString> Liste(const FString& Valeur)
	{
		TArray<FString> Morceaux;
		Valeur.ParseIntoArray(Morceaux, TEXT(";"), true);
		for (FString& M : Morceaux)
		{
			M.TrimStartAndEndInline();
		}
		Morceaux.RemoveAll([](const FString& M) { return M.IsEmpty() || M.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase); });
		return Morceaux;
	}

	// Rires et toux du public (sons deja presents dans le projet : HumanVocalizations).
	const TCHAR* PonctuelsParDefaut[] = {
		TEXT("/Game/HumanVocalizations/HumanFemaleA/Wavs/voice_female_a_laugh_01"),
		TEXT("/Game/HumanVocalizations/HumanFemaleA/Wavs/voice_female_a_laugh_03"),
		TEXT("/Game/HumanVocalizations/HumanFemaleA/Wavs/voice_female_a_laugh_05"),
		TEXT("/Game/HumanVocalizations/HumanFemaleA/Wavs/voice_female_a_laugh_08"),
		TEXT("/Game/HumanVocalizations/HumanFemaleA/Wavs/voice_female_a_laugh_11"),
		TEXT("/Game/HumanVocalizations/HumanFemaleA/Wavs/voice_female_a_cough_short_01"),
		TEXT("/Game/HumanVocalizations/HumanFemaleA/Wavs/voice_female_a_cough_short_03"),
		TEXT("/Game/HumanVocalizations/HumanMaleA/Wavs/voice_male_coughing_02"),
		TEXT("/Game/HumanVocalizations/HumanMaleA/Wavs/voice_male_coughing_05"),
		TEXT("/Game/HumanVocalizations/HumanMaleA/Wavs/voice_male_coughing_09"),
	};
}

ATheatreChelles::ATheatreChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	SetActorHiddenInGame(true);
	SetCanBeDamaged(false);
}

void ATheatreChelles::BeginPlay()
{
	Super::BeginPlay();
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("ChellesTheatre"));
	DossierPlugin = Plugin.IsValid() ? Plugin->GetBaseDir() : FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesTheatre"));

	LireReglages();
	ChargerSons();
	TrouverRepere();
	PreparerAttenuations();
	UE_LOG(LogChellesTheatre, Log, TEXT("[Theatre] Pret a %s (%s) : %d morceaux, %d applaudissements, murmure %s. Console : Chelles.Theatre Info"),
		*Centre.ToString(), *OrigineCentre, Morceaux.Num(), Applaudissements.Num(), Murmure.IsValid() ? TEXT("oui") : TEXT("non"));
}

void ATheatreChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	ArreterTout();
	Super::EndPlay(Raison);
}

// ---------------------------------------------------------------- Reglages et sons

void ATheatreChelles::LireReglages()
{
	Reglages = FReglagesTheatre();
	for (const TCHAR* Chemin : PonctuelsParDefaut)
	{
		Reglages.PonctuelsSons.Add(Chemin);
	}

	TArray<FString> Lignes;
	const FString Fichier = FPaths::Combine(DossierPlugin, TEXT("Theatre.txt"));
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Fichier))
	{
		UE_LOG(LogChellesTheatre, Warning, TEXT("[Theatre] %s introuvable : reglages par defaut."), *Fichier);
		return;
	}
	for (FString Ligne : Lignes)
	{
		Ligne.TrimStartAndEndInline();
		FString Cle, Valeur;
		if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT("#")) || !Ligne.Split(TEXT("="), &Cle, &Valeur))
		{
			continue;
		}
		Cle.TrimStartAndEndInline();
		Valeur.TrimStartAndEndInline();
		const float F = FCString::Atof(*Valeur);
		if (Cle == TEXT("Actif"))                       { Reglages.bActif = LireOuiNon(Valeur); }
		else if (Cle == TEXT("Repere"))                 { Reglages.Repere = Valeur; }
		else if (Cle == TEXT("CacherRepere"))           { Reglages.bCacherRepere = LireOuiNon(Valeur); }
		else if (Cle == TEXT("Position"))
		{
			TArray<FString> P;
			Valeur.Replace(TEXT(";"), TEXT(",")).ParseIntoArray(P, TEXT(","), true);
			if (P.Num() == 3)
			{
				Reglages.Position = FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2]));
			}
		}
		else if (Cle == TEXT("RayonPlein"))             { Reglages.RayonPlein = FMath::Max(1.f, F); }
		else if (Cle == TEXT("Portee"))                 { Reglages.Portee = FMath::Max(2.f, F); }
		else if (Cle == TEXT("Volume"))                 { Reglages.Volume = FMath::Clamp(F, 0.f, 3.f); }
		else if (Cle == TEXT("VolumePublic"))           { Reglages.VolumePublic = FMath::Clamp(F, 0.f, 3.f); }
		else if (Cle == TEXT("VolumeMusique"))          { Reglages.VolumeMusique = FMath::Clamp(F, 0.f, 3.f); }
		else if (Cle == TEXT("VolumeApplaudissements")) { Reglages.VolumeApplaudissements = FMath::Clamp(F, 0.f, 3.f); }
		else if (Cle == TEXT("VolumeCoups"))            { Reglages.VolumeCoups = FMath::Clamp(F, 0.f, 3.f); }
		else if (Cle == TEXT("VolumeRiresToux"))        { Reglages.VolumePonctuels = FMath::Clamp(F, 0.f, 3.f); }
		else if (Cle == TEXT("EntracteMin"))            { Reglages.EntracteMin = FMath::Max(3.f, F); }
		else if (Cle == TEXT("EntracteMax"))            { Reglages.EntracteMax = FMath::Max(3.f, F); }
		else if (Cle == TEXT("MorceauxMin"))            { Reglages.MorceauxMin = FMath::Max(1, FCString::Atoi(*Valeur)); }
		else if (Cle == TEXT("MorceauxMax"))            { Reglages.MorceauxMax = FMath::Max(1, FCString::Atoi(*Valeur)); }
		else if (Cle == TEXT("ChanceRappel"))           { Reglages.ChanceRappel = FMath::Clamp(F, 0.f, 1.f); }
		else if (Cle == TEXT("TroisCoups"))             { Reglages.bTroisCoups = LireOuiNon(Valeur); }
		else if (Cle == TEXT("MorceauMax"))             { Reglages.MorceauMax = FMath::Max(20.f, F); }
		else if (Cle == TEXT("RiresTouxMin"))           { Reglages.PonctuelsMin = FMath::Max(1.f, F); }
		else if (Cle == TEXT("RiresTouxMax"))           { Reglages.PonctuelsMax = FMath::Max(1.f, F); }
		else if (Cle == TEXT("RiresTouxSons"))          { Reglages.PonctuelsSons = Liste(Valeur); }
		else if (Cle == TEXT("MusiqueEnPlus"))          { Reglages.MusiqueEnPlus = Liste(Valeur); }
	}
	Reglages.EntracteMax = FMath::Max(Reglages.EntracteMin, Reglages.EntracteMax);
	Reglages.MorceauxMax = FMath::Max(Reglages.MorceauxMin, Reglages.MorceauxMax);
	Reglages.PonctuelsMax = FMath::Max(Reglages.PonctuelsMin, Reglages.PonctuelsMax);
	Reglages.Portee = FMath::Max(Reglages.Portee, Reglages.RayonPlein + 1.f);
}

TSharedPtr<FSonTheatre> ATheatreChelles::LireFichierWav(const FString& Fichier) const
{
	TArray<uint8> Octets;
	TSharedPtr<FSonTheatre> Son = MakeShared<FSonTheatre>();
	Son->Nom = FPaths::GetBaseFilename(Fichier);
	if (!FFileHelper::LoadFileToArray(Octets, *Fichier, FILEREAD_Silent) || !DecoderWav(Octets, *Son))
	{
		UE_LOG(LogChellesTheatre, Warning, TEXT("[Theatre] Son illisible (il faut un .wav 16 bits) : %s"), *Fichier);
		return nullptr;
	}
	return Son;
}

USoundBase* ATheatreChelles::ChargerSonProjet(const FString& CheminBrut)
{
	FString Chemin = CheminBrut;
	Chemin.TrimStartAndEndInline();
	if (!Chemin.StartsWith(TEXT("/")))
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
		UE_LOG(LogChellesTheatre, Warning, TEXT("[Theatre] Son du projet introuvable : %s (verifiez Theatre.txt)"), *Chemin);
		return nullptr;
	}
	SonsProjet.AddUnique(Son);
	return Son;
}

void ATheatreChelles::ChargerSons()
{
	const FString DossierSons = FPaths::Combine(DossierPlugin, TEXT("Sons"));
	Murmure = LireFichierWav(FPaths::Combine(DossierSons, TEXT("Public_Murmure.wav")));
	TroisCoups = LireFichierWav(FPaths::Combine(DossierSons, TEXT("TroisCoups.wav")));

	Applaudissements.Reset();
	TArray<FString> Fichiers;
	IFileManager::Get().FindFiles(Fichiers, *FPaths::Combine(DossierSons, TEXT("Applaudissements*.wav")), true, false);
	Fichiers.Sort();
	for (const FString& F : Fichiers)
	{
		if (TSharedPtr<FSonTheatre> S = LireFichierWav(FPaths::Combine(DossierSons, F)))
		{
			Applaudissements.Add(S);
		}
	}

	// Musique : tous les .wav du dossier Sons/Musique (ajoutez les votres !) + les sons du projet listes dans Theatre.txt
	Morceaux.Reset();
	FileMorceaux.Reset();
	DernierMorceau = -1;
	Fichiers.Reset();
	const FString DossierMusique = FPaths::Combine(DossierSons, TEXT("Musique"));
	IFileManager::Get().FindFiles(Fichiers, *FPaths::Combine(DossierMusique, TEXT("*.wav")), true, false);
	Fichiers.Sort();
	for (const FString& F : Fichiers)
	{
		if (TSharedPtr<FSonTheatre> S = LireFichierWav(FPaths::Combine(DossierMusique, F)))
		{
			FMorceauTheatre M;
			M.Nom = S->Nom;
			M.Wav = S;
			Morceaux.Add(M);
		}
	}
	for (const FString& Chemin : Reglages.MusiqueEnPlus)
	{
		if (ChargerSonProjet(Chemin))
		{
			FMorceauTheatre M;
			M.Nom = FPaths::GetBaseFilename(Chemin);
			M.CheminProjet = Chemin;
			Morceaux.Add(M);
		}
	}

	SonsPonctuels.Reset();
	for (const FString& Chemin : Reglages.PonctuelsSons)
	{
		if (USoundBase* S = ChargerSonProjet(Chemin))
		{
			SonsPonctuels.Add(S);
		}
	}
}

void ATheatreChelles::TrouverRepere()
{
	Centre = Reglages.Position;
	OrigineCentre = TEXT("Position de Theatre.txt");
	UWorld* Monde = GetWorld();
	if (!Monde || Reglages.Repere.IsEmpty() || Reglages.Repere.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase))
	{
		return;
	}
	const FString Cherche = Normaliser(Reglages.Repere);
	AActor* Trouve = nullptr;
	AActor* PlusProche = nullptr;
	float MeilleureDistance = 500.f;
	for (TActorIterator<AStaticMeshActor> It(Monde); It; ++It)
	{
		AStaticMeshActor* A = *It;
		bool bMemeNom = !Cherche.IsEmpty() && Normaliser(A->GetName()) == Cherche;
#if WITH_EDITOR
		bMemeNom = bMemeNom || (!Cherche.IsEmpty() && Normaliser(A->GetActorLabel()) == Cherche);
#endif
		if (bMemeNom)
		{
			Trouve = A;
			break;
		}
		// Sinon : un tout petit cube tout pres de la position notee dans Theatre.txt
		const UStaticMeshComponent* Mesh = A->GetStaticMeshComponent();
		if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName().Contains(TEXT("Cube"))
			&& A->GetActorScale3D().GetMax() < 0.3f)
		{
			const float D = FVector::Dist(A->GetActorLocation(), Reglages.Position);
			if (D < MeilleureDistance)
			{
				MeilleureDistance = D;
				PlusProche = A;
			}
		}
	}
	if (!Trouve)
	{
		Trouve = PlusProche;
	}
	if (Trouve)
	{
		Centre = Trouve->GetActorLocation();
		OrigineCentre = FString::Printf(TEXT("repere %s"), *Trouve->GetName());
		if (Reglages.bCacherRepere)
		{
			Trouve->SetActorHiddenInGame(true);
			Trouve->SetActorEnableCollision(false);
		}
	}
	else
	{
		UE_LOG(LogChellesTheatre, Warning, TEXT("[Theatre] Repere '%s' introuvable : j'utilise Position=%s de Theatre.txt."),
			*Reglages.Repere, *Reglages.Position.ToString());
	}
}

void ATheatreChelles::PreparerAttenuations()
{
	const float Plein = Reglages.RayonPlein * 100.f;
	const float Chute = (Reglages.Portee - Reglages.RayonPlein) * 100.f;

	// Public et musique : on est "dans" la salle, le son vient de partout ; de loin il est etouffe (comme a travers les murs).
	AttenuationSalle = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& S = AttenuationSalle->Attenuation;
	S.bAttenuate = true;
	S.bSpatialize = false;
	S.AttenuationShape = EAttenuationShape::Sphere;
	S.AttenuationShapeExtents = FVector(Plein, 0.f, 0.f);
	S.FalloffDistance = Chute;
	S.DistanceAlgorithm = EAttenuationDistanceModel::Logarithmic;
	S.bAttenuateWithLPF = true;
	S.LPFRadiusMin = Plein;
	S.LPFRadiusMax = Plein + Chute;
	S.LPFFrequencyAtMin = 20000.f;
	S.LPFFrequencyAtMax = 1200.f;

	// Un spectateur qui rit ou qui tousse : le son vient de sa place.
	AttenuationSpectateur = NewObject<USoundAttenuation>(this);
	AttenuationSpectateur->Attenuation = S;
	AttenuationSpectateur->Attenuation.bSpatialize = true;
	AttenuationSpectateur->Attenuation.AttenuationShapeExtents = FVector(200.f, 0.f, 0.f);
	AttenuationSpectateur->Attenuation.FalloffDistance = Plein + Chute;
}

// ---------------------------------------------------------------- Lecture des sons

UAudioComponent* ATheatreChelles::JouerWav(const FSonTheatre& Son, const FVector& Ou, float Volume, USoundAttenuation* Att, double& Fin)
{
	UWorld* Monde = GetWorld();
	if (!Monde || Son.PCM.Num() == 0)
	{
		return nullptr;
	}
	// Un son "procedural" rempli avec les echantillons du .wav (pas besoin d'importer dans Unreal).
	USoundWaveProcedural* Onde = NewObject<USoundWaveProcedural>(this);
	Onde->SetSampleRate(Son.Frequence);
	Onde->NumChannels = Son.Canaux;
	Onde->Duration = Son.Duree;
	Onde->SoundGroup = SOUNDGROUP_Default;
	Onde->bLooping = false;
	Onde->QueueAudio(Son.PCM.GetData(), Son.PCM.Num());
	UAudioComponent* Audio = UGameplayStatics::SpawnSoundAtLocation(this, Onde, Ou, FRotator::ZeroRotator, Volume, 1.f, 0.f, Att, nullptr, true);
	Fin = Monde->GetAudioTimeSeconds() + Son.Duree + 0.2;
	if (Audio)
	{
		FLectureTheatre L;
		L.Audio = Audio;
		L.Fin = Fin;
		Lectures.Add(L);
	}
	return Audio;
}

UAudioComponent* ATheatreChelles::JouerProjet(USoundBase* Son, const FVector& Ou, float Volume, USoundAttenuation* Att)
{
	if (!Son)
	{
		return nullptr;
	}
	return UGameplayStatics::SpawnSoundAtLocation(this, Son, Ou, FRotator::ZeroRotator, Volume, FMath::FRandRange(0.94f, 1.06f), 0.f, Att, nullptr, true);
}

void ATheatreChelles::EntretenirMurmure()
{
	if (!Murmure.IsValid() || Murmure->PCM.Num() == 0)
	{
		return;
	}
	if (!LecteurMurmure.IsValid() || !OndeMurmure.IsValid())
	{
		USoundWaveProcedural* Onde = NewObject<USoundWaveProcedural>(this);
		Onde->SetSampleRate(Murmure->Frequence);
		Onde->NumChannels = Murmure->Canaux;
		Onde->Duration = INDEFINITELY_LOOPING_DURATION;
		Onde->SoundGroup = SOUNDGROUP_Default;
		Onde->bLooping = false;
		// On commence a un endroit au hasard de la boucle, pour que ce ne soit jamais pareil.
		const int32 Bloc = 2 * Murmure->Canaux;
		int32 Depart = FMath::RandRange(0, Murmure->PCM.Num() / Bloc - 1) * Bloc;
		Onde->QueueAudio(Murmure->PCM.GetData() + Depart, Murmure->PCM.Num() - Depart);
		Onde->QueueAudio(Murmure->PCM.GetData(), Murmure->PCM.Num());
		MurmureActuel = 0.f;
		UAudioComponent* Audio = UGameplayStatics::SpawnSoundAtLocation(this, Onde, Centre, FRotator::ZeroRotator, 0.001f, 1.f, 0.f, AttenuationSalle, nullptr, true);
		LecteurMurmure = Audio;
		OndeMurmure = Onde;
		return;
	}
	// Remet une boucle dans la file quand il reste moins de 5 secondes
	const int32 OctetsParSeconde = 2 * Murmure->Canaux * Murmure->Frequence;
	if (OndeMurmure->GetAvailableAudioByteCount() < 5 * OctetsParSeconde)
	{
		OndeMurmure->QueueAudio(Murmure->PCM.GetData(), Murmure->PCM.Num());
	}
}

void ATheatreChelles::LancerMorceau(double Maintenant)
{
	if (Morceaux.Num() == 0)
	{
		FinMusique = Maintenant + 1.0;
		TitreEnCours = TEXT("(aucune musique)");
		return;
	}
	// Ordre melange, on reprend un nouveau melange quand tout est passe (jamais deux fois le meme a la suite).
	if (FileMorceaux.Num() == 0)
	{
		for (int32 i = 0; i < Morceaux.Num(); ++i)
		{
			FileMorceaux.Add(i);
		}
		for (int32 i = FileMorceaux.Num() - 1; i > 0; --i)
		{
			FileMorceaux.Swap(i, FMath::RandRange(0, i));
		}
		if (FileMorceaux.Num() > 1 && FileMorceaux[0] == DernierMorceau)
		{
			FileMorceaux.Swap(0, FileMorceaux.Num() - 1);
		}
	}
	const int32 Index = FileMorceaux[0];
	FileMorceaux.RemoveAt(0);
	DernierMorceau = Index;
	const FMorceauTheatre& M = Morceaux[Index];
	TitreEnCours = M.Nom;
	MusiqueActuelle = 1.f;

	const float Volume = Reglages.Volume * Reglages.VolumeMusique * VolumeMusiqueMenu;
	if (M.Wav.IsValid())
	{
		double Fin = 0.0;
		LecteurMusique = JouerWav(*M.Wav, Centre, FMath::Max(0.001f, Volume), AttenuationSalle, Fin);
		FinMusique = Fin;
	}
	else
	{
		USoundBase* Son = ChargerSonProjet(M.CheminProjet);
		UAudioComponent* Audio = JouerProjet(Son, Centre, FMath::Max(0.001f, Volume), AttenuationSalle);
		if (Audio)
		{
			Audio->SetPitchMultiplier(1.f); // pas de variation de hauteur pour la musique
		}
		LecteurMusique = Audio;
		float Duree = Son ? Son->GetDuration() : 0.f;
		if (Duree <= 1.f || Duree > Reglages.MorceauMax)
		{
			Duree = Reglages.MorceauMax;
		}
		FinMusique = Maintenant + Duree;
	}
	UE_LOG(LogChellesTheatre, Log, TEXT("[Theatre] Morceau : %s"), *TitreEnCours);
}

void ATheatreChelles::LancerApplaudissements(double Maintenant, bool bLongs)
{
	if (Applaudissements.Num() == 0)
	{
		FinMoment = Maintenant + 1.0;
		return;
	}
	// Les plus longs a la fin d'un acte ; parfois deux groupes qui se chevauchent (salle comble)
	int32 Index = FMath::RandRange(0, Applaudissements.Num() - 1);
	if (bLongs)
	{
		for (int32 i = 0; i < Applaudissements.Num(); ++i)
		{
			if (Applaudissements[i]->Duree > Applaudissements[Index]->Duree && FMath::FRand() < 0.6f)
			{
				Index = i;
			}
		}
	}
	const float Volume = Reglages.Volume * Reglages.VolumeApplaudissements * VolumeAmbianceMenu;
	double Fin = Maintenant;
	JouerWav(*Applaudissements[Index], Centre, FMath::Max(0.001f, Volume), AttenuationSalle, Fin);
	if (bLongs && Applaudissements.Num() > 1 && FMath::FRand() < 0.5f)
	{
		const int32 Autre = (Index + FMath::RandRange(1, Applaudissements.Num() - 1)) % Applaudissements.Num();
		double Fin2 = Maintenant;
		JouerWav(*Applaudissements[Autre], Centre + FVector(FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-300.f, 300.f), 0.f),
			FMath::Max(0.001f, Volume * 0.7f), AttenuationSalle, Fin2);
		Fin = FMath::Max(Fin, Fin2);
	}
	FinMoment = Fin + 0.3;
}

void ATheatreChelles::JouerPonctuel()
{
	if (SonsPonctuels.Num() == 0)
	{
		return;
	}
	const float Rayon = Reglages.RayonPlein * 60.f;
	const FVector Ou = Centre + FVector(FMath::FRandRange(-Rayon, Rayon), FMath::FRandRange(-Rayon, Rayon), FMath::FRandRange(-40.f, 60.f));
	const float Volume = Reglages.Volume * Reglages.VolumePonctuels * VolumeAmbianceMenu * FMath::FRandRange(0.6f, 1.f);
	JouerProjet(SonsPonctuels[FMath::RandRange(0, SonsPonctuels.Num() - 1)], Ou, FMath::Max(0.001f, Volume), AttenuationSpectateur);
}

void ATheatreChelles::ArreterTout()
{
	for (FLectureTheatre& L : Lectures)
	{
		if (UAudioComponent* A = L.Audio.Get())
		{
			A->Stop();
		}
	}
	Lectures.Reset();
	if (UAudioComponent* A = LecteurMurmure.Get())
	{
		A->Stop();
	}
	if (UAudioComponent* A = LecteurMusique.Get())
	{
		A->Stop();
	}
	LecteurMurmure.Reset();
	OndeMurmure.Reset();
	LecteurMusique.Reset();
	bEveille = false;
}

// ---------------------------------------------------------------- Deroulement du spectacle

void ATheatreChelles::Endormir()
{
	ArreterTout();
	UE_LOG(LogChellesTheatre, Verbose, TEXT("[Theatre] Joueur loin : silence."));
}

void ATheatreChelles::Reveiller(double Maintenant)
{
	bEveille = true;
	// En arrivant, on tombe sur un moment au hasard : souvent le public qui attend, parfois un morceau qui commence.
	if (FMath::FRand() < 0.6f)
	{
		Changer(EMomentTheatre::Entracte, Maintenant);
		FinMoment = Maintenant + FMath::FRandRange(8.f, Reglages.EntracteMin);
	}
	else
	{
		MorceauxRestants = FMath::RandRange(Reglages.MorceauxMin, Reglages.MorceauxMax);
		bRappelFait = false;
		Changer(EMomentTheatre::Morceau, Maintenant);
		MurmureActuel = MurmureCible;
	}
	ProchainPonctuel = Maintenant + FMath::FRandRange(3.f, Reglages.PonctuelsMax);
}

void ATheatreChelles::Changer(EMomentTheatre Nouveau, double Maintenant)
{
	Moment = Nouveau;
	switch (Nouveau)
	{
	case EMomentTheatre::Entracte:
		MurmureCible = 1.f;
		FinMoment = Maintenant + FMath::FRandRange(Reglages.EntracteMin, Reglages.EntracteMax);
		MorceauxRestants = FMath::RandRange(Reglages.MorceauxMin, Reglages.MorceauxMax);
		bRappelFait = false;
		TitreEnCours.Reset();
		break;
	case EMomentTheatre::Coups:
		MurmureCible = 0.35f;   // le public baisse la voix
		if (TroisCoups.IsValid())
		{
			double Fin = Maintenant;
			JouerWav(*TroisCoups, Centre, FMath::Max(0.001f, Reglages.Volume * Reglages.VolumeCoups * VolumeAmbianceMenu), AttenuationSalle, Fin);
			FinMoment = Fin + 1.2;
		}
		else
		{
			FinMoment = Maintenant + 2.0;
		}
		break;
	case EMomentTheatre::Morceau:
		MurmureCible = 0.05f;   // silence dans la salle
		LancerMorceau(Maintenant);
		FinMoment = FinMusique;
		break;
	case EMomentTheatre::Applaudissements:
		MurmureCible = 0.25f;
		--MorceauxRestants;
		LancerApplaudissements(Maintenant, MorceauxRestants <= 0);
		break;
	case EMomentTheatre::Pause:
		MurmureCible = 0.3f;
		FinMoment = Maintenant + FMath::FRandRange(3.f, 9.f);
		TitreEnCours.Reset();
		break;
	}
}

float ATheatreChelles::VolumeMenu(const TCHAR* Cle) const
{
	float V = 1.f;
	if (GConfig)
	{
		GConfig->GetFloat(TEXT("ChellesMenu"), Cle, V, GGameUserSettingsIni);
	}
	return FMath::Clamp(V, 0.f, 1.f);
}

bool ATheatreChelles::EcouteurPres(float& DistanceMetres) const
{
	DistanceMetres = 99999.f;
	APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return false;
	}
	DistanceMetres = FVector::Dist(Camera->GetCameraLocation(), Centre) / 100.f;
	// Un peu de marge pour ne pas couper/relancer sans arret au bord
	return DistanceMetres < Reglages.Portee + (bEveille ? 12.f : 5.f);
}

void ATheatreChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* Monde = GetWorld();
	if (!Monde)
	{
		return;
	}
	const double Maintenant = Monde->GetAudioTimeSeconds();

	// Coupe les sons termines (un son procedural ne s'arrete pas tout seul)
	for (int32 i = Lectures.Num() - 1; i >= 0; --i)
	{
		UAudioComponent* A = Lectures[i].Audio.Get();
		if (!A || Maintenant > Lectures[i].Fin)
		{
			if (A)
			{
				A->Stop();
			}
			Lectures.RemoveAtSwap(i);
		}
	}

	if (Maintenant >= ProchainControle)
	{
		ProchainControle = Maintenant + 1.0;
		VolumeAmbianceMenu = VolumeMenu(TEXT("VolumeAmbiance"));
		VolumeMusiqueMenu = VolumeMenu(TEXT("VolumeMusique"));
	}

	float Distance = 0.f;
	const bool bPres = Reglages.bActif && !bCoupe && EcouteurPres(Distance);
	if (!bPres)
	{
		if (bEveille)
		{
			Endormir();
		}
		return;
	}
	if (!bEveille)
	{
		Reveiller(Maintenant);
	}

	// Le public (boucle sans fin, volume qui monte et descend doucement)
	EntretenirMurmure();
	MurmureActuel = FMath::FInterpConstantTo(MurmureActuel, MurmureCible, DeltaSeconds, 0.35f);
	if (UAudioComponent* A = LecteurMurmure.Get())
	{
		A->SetVolumeMultiplier(FMath::Max(0.001f, MurmureActuel * Reglages.Volume * Reglages.VolumePublic * VolumeAmbianceMenu));
	}
	if (UAudioComponent* A = LecteurMusique.Get())
	{
		A->SetVolumeMultiplier(FMath::Max(0.001f, Reglages.Volume * Reglages.VolumeMusique * VolumeMusiqueMenu));
	}

	// Rires et toux de temps en temps (moins pendant la musique, jamais pendant les applaudissements)
	if (Maintenant >= ProchainPonctuel)
	{
		const bool bCalme = (Moment == EMomentTheatre::Morceau || Moment == EMomentTheatre::Pause);
		if (Moment == EMomentTheatre::Entracte || (bCalme && FMath::FRand() < 0.4f))
		{
			JouerPonctuel();
		}
		ProchainPonctuel = Maintenant + FMath::FRandRange(Reglages.PonctuelsMin, Reglages.PonctuelsMax);
	}

	if (Maintenant < FinMoment)
	{
		return;
	}
	switch (Moment)
	{
	case EMomentTheatre::Entracte:
		Changer(Reglages.bTroisCoups && TroisCoups.IsValid() ? EMomentTheatre::Coups : EMomentTheatre::Morceau, Maintenant);
		break;
	case EMomentTheatre::Coups:
		Changer(EMomentTheatre::Morceau, Maintenant);
		break;
	case EMomentTheatre::Morceau:
		if (UAudioComponent* A = LecteurMusique.Get())
		{
			A->FadeOut(1.5f, 0.f);
		}
		LecteurMusique.Reset();
		Changer(EMomentTheatre::Applaudissements, Maintenant);
		break;
	case EMomentTheatre::Applaudissements:
		if (MorceauxRestants > 0)
		{
			Changer(EMomentTheatre::Pause, Maintenant);
		}
		else if (!bRappelFait && FMath::FRand() < Reglages.ChanceRappel)
		{
			// Rappel : le public en redemande, encore un morceau !
			bRappelFait = true;
			MorceauxRestants = 1;
			LancerApplaudissements(Maintenant, true);
			Moment = EMomentTheatre::Pause;
			FinMoment = Maintenant + FMath::FRandRange(3.f, 6.f);
			UE_LOG(LogChellesTheatre, Log, TEXT("[Theatre] Rappel !"));
		}
		else
		{
			Changer(EMomentTheatre::Entracte, Maintenant);
		}
		break;
	case EMomentTheatre::Pause:
		Changer(EMomentTheatre::Morceau, Maintenant);
		break;
	}
}

// ---------------------------------------------------------------- Console

FString ATheatreChelles::NomMoment() const
{
	switch (Moment)
	{
	case EMomentTheatre::Entracte:         return TEXT("Entracte (le public discute)");
	case EMomentTheatre::Coups:            return TEXT("Les trois coups");
	case EMomentTheatre::Morceau:          return FString::Printf(TEXT("Musique : %s"), *TitreEnCours);
	case EMomentTheatre::Applaudissements: return TEXT("Applaudissements");
	case EMomentTheatre::Pause:            return TEXT("Petite pause");
	}
	return FString();
}

void ATheatreChelles::Afficher(const FString& Texte, float Duree) const
{
	UE_LOG(LogChellesTheatre, Log, TEXT("%s"), *Texte);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, Duree, FColor(255, 200, 120), Texte);
	}
}

void ATheatreChelles::Commande(const TArray<FString>& Arguments)
{
	UWorld* Monde = GetWorld();
	const double Maintenant = Monde ? Monde->GetAudioTimeSeconds() : 0.0;
	const FString Ordre = Arguments.Num() > 0 ? Arguments[0] : TEXT("Info");

	if (Ordre == TEXT("0"))
	{
		bCoupe = true;
		ArreterTout();
		Afficher(TEXT("[Theatre] Coupe."));
	}
	else if (Ordre == TEXT("1"))
	{
		bCoupe = false;
		Afficher(TEXT("[Theatre] Remis."));
	}
	else if (Ordre.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		ArreterTout();
		LireReglages();
		ChargerSons();
		TrouverRepere();
		PreparerAttenuations();
		Afficher(FString::Printf(TEXT("[Theatre] Theatre.txt relu : %d morceaux."), Morceaux.Num()));
	}
	else if (Ordre.Equals(TEXT("Ici"), ESearchCase::IgnoreCase))
	{
		if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			ArreterTout();
			Centre = Camera->GetCameraLocation();
			OrigineCentre = TEXT("commande Ici");
			Afficher(FString::Printf(TEXT("[Theatre] Deplace ici. Pour le garder, mettez dans Theatre.txt : Position=%.1f,%.1f,%.1f  et  Repere=Aucun"),
				Centre.X, Centre.Y, Centre.Z), 15.f);
		}
	}
	else if (!bEveille)
	{
		float Distance = 0.f;
		EcouteurPres(Distance);
		Afficher(FString::Printf(TEXT("[Theatre] Vous etes a %.0f m du theatre (on l'entend a moins de %.0f m). Position : %s (%s)."),
			Distance, Reglages.Portee, *Centre.ToString(), *OrigineCentre), 8.f);
	}
	else if (Ordre.Equals(TEXT("Suivant"), ESearchCase::IgnoreCase))
	{
		if (UAudioComponent* A = LecteurMusique.Get())
		{
			A->Stop();
		}
		LecteurMusique.Reset();
		if (MorceauxRestants <= 0)
		{
			MorceauxRestants = 1;
		}
		Changer(EMomentTheatre::Morceau, Maintenant);
		Afficher(FString::Printf(TEXT("[Theatre] %s"), *NomMoment()));
	}
	else if (Ordre.Equals(TEXT("Applaudir"), ESearchCase::IgnoreCase))
	{
		LancerApplaudissements(Maintenant, true);
	}
	else if (Ordre.Equals(TEXT("Coups"), ESearchCase::IgnoreCase))
	{
		if (UAudioComponent* A = LecteurMusique.Get())
		{
			A->FadeOut(1.f, 0.f);
		}
		LecteurMusique.Reset();
		if (MorceauxRestants <= 0)
		{
			MorceauxRestants = 2;
		}
		Changer(EMomentTheatre::Coups, Maintenant);
	}
	else if (Ordre.Equals(TEXT("Entracte"), ESearchCase::IgnoreCase))
	{
		if (UAudioComponent* A = LecteurMusique.Get())
		{
			A->FadeOut(2.f, 0.f);
		}
		LecteurMusique.Reset();
		Changer(EMomentTheatre::Entracte, Maintenant);
	}
	else
	{
		float Distance = 0.f;
		EcouteurPres(Distance);
		Afficher(FString::Printf(TEXT("[Theatre] %s | a %.0f m | %d morceaux | %s"),
			*NomMoment(), Distance, Morceaux.Num(), *OrigineCentre), 8.f);
	}
}
