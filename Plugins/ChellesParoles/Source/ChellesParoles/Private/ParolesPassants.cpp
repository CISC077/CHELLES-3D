#include "ParolesPassants.h"

#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Interfaces/IPluginManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "SBullesParoles.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformTime.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"

DEFINE_LOG_CATEGORY_STATIC(LogChellesParoles, Log, All);

namespace
{
	FString DossierDuPlugin()
	{
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("ChellesParoles"));
		return Plugin.IsValid() ? Plugin->GetBaseDir() : FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesParoles"));
	}

	bool ContientUnMot(const FString& Nom, const TCHAR* const* Mots, int32 NbMots)
	{
		for (int32 i = 0; i < NbMots; ++i)
		{
			if (Nom.Contains(Mots[i]))
			{
				return true;
			}
		}
		return false;
	}

	/** Lit un .wav PCM 16 bits (format ecrit par la synthese vocale de Windows). */
	bool LireWav(const TArray<uint8>& Octets, FSonCharge& Sortie)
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
			if (Taille < 0 || Debut + Taille > Octets.Num() + 1)
			{
				return false;
			}
			if (FMemory::Memcmp(Octets.GetData() + Pos, "fmt ", 4) == 0 && Taille >= 16)
			{
				const int32 Format = Lire16(Debut);
				Sortie.Canaux = Lire16(Debut + 2);
				Sortie.Frequence = Lire32(Debut + 4);
				const int32 Bits = Lire16(Debut + 14);
				bFormatOk = ((Format == 1 || Format == 0xFFFE) && Bits == 16 && Sortie.Canaux > 0 && Sortie.Frequence > 0);
			}
			else if (FMemory::Memcmp(Octets.GetData() + Pos, "data", 4) == 0)
			{
				if (!bFormatOk)
				{
					return false;
				}
				const int32 Utile = FMath::Min(Taille, Octets.Num() - Debut);
				Sortie.PCM.SetNumUninitialized(Utile);
				FMemory::Memcpy(Sortie.PCM.GetData(), Octets.GetData() + Debut, Utile);
				Sortie.Duree = float(Utile) / float(2 * Sortie.Canaux * Sortie.Frequence);
				return Sortie.Duree > 0.f;
			}
			Pos = Debut + Taille + (Taille & 1);
		}
		return false;
	}

	/** Console (touche ²) : Chelles.Discussion = deux passants proches discutent tout de suite. */
	void CommandeDiscussion(const TArray<FString>& Arguments, UWorld* Monde)
	{
		if (!Monde)
		{
			return;
		}
		for (TActorIterator<AParolesPassants> It(Monde); It; ++It)
		{
			const bool bOk = It->LancerDiscussion(true);
			const FString Texte = bOk ? TEXT("[Paroles] Discussion lancee entre deux passants.")
				: TEXT("[Paroles] Aucun couple de passants assez proche (approchez-vous de deux passants).");
			UE_LOG(LogChellesParoles, Log, TEXT("%s"), *Texte);
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor(120, 220, 120), Texte);
			}
			return;
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GCommandeDiscussion(
		TEXT("Chelles.Discussion"),
		TEXT("Deux passants proches du joueur discutent tout de suite."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CommandeDiscussion));
}

AParolesPassants::AParolesPassants()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f; // 10 fois par seconde suffit
	SetActorHiddenInGame(true);
}

void AParolesPassants::BeginPlay()
{
	Super::BeginPlay();

	ChargerRepliques();

	// Phrases IA du serveur : reglages facultatifs dans DefaultGame.ini, section [ChellesParoles].
	if (GConfig)
	{
		GConfig->GetBool(TEXT("ChellesParoles"), TEXT("IA"), bUtiliserIA, GGameIni);
		GConfig->GetString(TEXT("ChellesParoles"), TEXT("AdresseIA"), AdresseIA, GGameIni);
		GConfig->GetFloat(TEXT("ChellesParoles"), TEXT("ChanceIA"), ChanceIA, GGameIni);
		GConfig->GetBool(TEXT("ChellesParoles"), TEXT("Discussions"), bDiscussions, GGameIni);
		GConfig->GetFloat(TEXT("ChellesParoles"), TEXT("DiscussionIntervalleMin"), DiscussionIntervalleMin, GGameIni);
		GConfig->GetFloat(TEXT("ChellesParoles"), TEXT("DiscussionIntervalleMax"), DiscussionIntervalleMax, GGameIni);
	}
	DiscussionIntervalleMin = FMath::Max(3.f, DiscussionIntervalleMin);
	DiscussionIntervalleMax = FMath::Max(DiscussionIntervalleMin, DiscussionIntervalleMax);
	if (!Textes.Contains(TEXT("Discussion")) || !Textes.Contains(TEXT("Reponse")))
	{
		UE_LOG(LogChellesParoles, Warning, TEXT("Pas de categories [Discussion] / [Reponse] dans Repliques.txt : les passants ne discuteront pas entre eux."));
		bDiscussions = false;
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		bDiscussions = false; // personne n'ecoute sur le serveur
	}
	ProchaineDiscussion = 8.0 + FMath::FRandRange(0.f, DiscussionIntervalleMin);
	if (GetNetMode() == NM_DedicatedServer)
	{
		bUtiliserIA = false; // le serveur de jeu n'affiche rien : inutile
	}
	if (bUtiliserIA && !AdresseIA.IsEmpty())
	{
		static const TCHAR* const Categories[] = { TEXT("Salut"), TEXT("Bousculade"), TEXT("Vehicule"), TEXT("Remarque") };
		for (const TCHAR* Categorie : Categories)
		{
			DemanderPhrasesIA(Categorie, true);
			DemanderPhrasesIA(Categorie, false);
		}
	}

	// Le son vient de la bouche du passant et baisse avec la distance.
	Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation.bAttenuate = true;
	Attenuation->Attenuation.bSpatialize = true;
	Attenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(300.f, 0.f, 0.f);
	Attenuation->Attenuation.FalloffDistance = FMath::Max(100.f, PorteeDeLaVoix - 300.f);
	Attenuation->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;

	// Calque transparent sur l'ecran ou sont dessinees les bulles des passants.
	if (bAfficherLesBulles)
	{
		if (UGameViewportClient* Vue = GetWorld()->GetGameViewport())
		{
			Bulles = SNew(SBullesParoles);
			Bulles->Monde = GetWorld();
			Bulles->DistanceMax = PorteeDesBulles;
			Bulles->TaillePolice = TaillePoliceBulles;
			Vue->AddViewportWidgetContent(Bulles.ToSharedRef(), 5);
		}
	}
}

void AParolesPassants::EndPlay(const EEndPlayReason::Type Raison)
{
	if (Bulles.IsValid())
	{
		if (UWorld* Monde = GetWorld())
		{
			if (UGameViewportClient* Vue = Monde->GetGameViewport())
			{
				Vue->RemoveViewportWidgetContent(Bulles.ToSharedRef());
			}
		}
		Bulles.Reset();
	}
	Super::EndPlay(Raison);
}

void AParolesPassants::ChargerRepliques()
{
	const FString Dossier = DossierDuPlugin();

	// 1) Repliques.txt : [Categorie] puis une phrase par ligne.
	TArray<FString> Lignes;
	if (FFileHelper::LoadFileToStringArray(Lignes, *FPaths::Combine(Dossier, TEXT("Repliques.txt"))))
	{
		FString Categorie = TEXT("Salut");
		for (FString Ligne : Lignes)
		{
			Ligne.TrimStartAndEndInline();
			if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT("#")))
			{
				continue;
			}
			if (Ligne.StartsWith(TEXT("[")) && Ligne.EndsWith(TEXT("]")))
			{
				Categorie = Ligne.Mid(1, Ligne.Len() - 2).TrimStartAndEnd();
				continue;
			}
			Textes.FindOrAdd(Categorie).Add(Ligne);
		}
	}
	else
	{
		UE_LOG(LogChellesParoles, Warning, TEXT("Repliques.txt introuvable dans %s"), *Dossier);
	}

	// 2) Voix/index.txt : Categorie|F ou M|numero de voix|fichier.wav|texte
	Lignes.Reset();
	const FString DossierVoix = FPaths::Combine(Dossier, TEXT("Voix"));
	if (FFileHelper::LoadFileToStringArray(Lignes, *FPaths::Combine(DossierVoix, TEXT("index.txt"))))
	{
		for (const FString& Ligne : Lignes)
		{
			TArray<FString> Morceaux;
			Ligne.ParseIntoArray(Morceaux, TEXT("|"), false);
			if (Morceaux.Num() < 5)
			{
				continue;
			}
			FRepliqueVoix R;
			R.Categorie = Morceaux[0].TrimStartAndEnd();
			R.bFeminin = Morceaux[1].TrimStartAndEnd().Equals(TEXT("F"), ESearchCase::IgnoreCase);
			R.Voix = FCString::Atoi(*Morceaux[2]);
			R.Fichier = FPaths::Combine(DossierVoix, Morceaux[3].TrimStartAndEnd());
			// le texte peut contenir des | : on recolle la fin
			R.Texte = Morceaux[4];
			for (int32 i = 5; i < Morceaux.Num(); ++i)
			{
				R.Texte += TEXT("|") + Morceaux[i];
			}
			R.Texte.TrimStartAndEndInline();
			if (!FPaths::FileExists(R.Fichier))
			{
				continue;
			}
			TArray<int32>& Liste = R.bFeminin ? VoixFeminines : VoixMasculines;
			Liste.AddUnique(R.Voix);
			Voix.Add(MoveTemp(R));
		}
	}

	int32 NbTextes = 0;
	for (const TPair<FString, TArray<FString>>& Paire : Textes)
	{
		NbTextes += Paire.Value.Num();
	}
	UE_LOG(LogChellesParoles, Log, TEXT("Paroles des passants : %d phrases, %d enregistrements (%d voix feminines, %d masculines)."),
		NbTextes, Voix.Num(), VoixFeminines.Num(), VoixMasculines.Num());
	if (Voix.Num() == 0)
	{
		UE_LOG(LogChellesParoles, Warning, TEXT("Aucune voix : lancez Plugins/ChellesParoles/Generer_les_voix.bat (les phrases s'afficheront en texte en attendant)."));
	}
}

bool AParolesPassants::EstUnPassant(const ACharacter* Personnage) const
{
	return Personnage && !Personnage->IsPlayerControlled() && Personnage->GetClass()->GetName().Contains(MotCleClasse);
}

void AParolesPassants::PreparerPassant(ACharacter* Passant, FEtatPassant& Etat)
{
	Etat.bInitialise = true;

	// Homme ou femme ? On devine d'apres le nom du personnage 3D.
	FString Nom;
	if (const USkeletalMeshComponent* Mesh = Passant->GetMesh())
	{
		if (Mesh->SkeletalMesh)
		{
			Nom = Mesh->SkeletalMesh->GetPathName();
		}
	}
	static const TCHAR* const MotsFeminins[] = { TEXT("female"), TEXT("Female"), TEXT("FEMALE"), TEXT("girl"), TEXT("Girl"), TEXT("woman"), TEXT("Woman"),
		TEXT("women"), TEXT("Women"), TEXT("femme"), TEXT("Femme"), TEXT("fille"), TEXT("Fille"), TEXT("lady"), TEXT("Lady"), TEXT("_F_"), TEXT("Feminin") };
	static const TCHAR* const MotsMasculins[] = { TEXT("male"), TEXT("Male"), TEXT("MALE"), TEXT("man"), TEXT("Man"), TEXT("homme"), TEXT("Homme"),
		TEXT("guy"), TEXT("Guy"), TEXT("boy"), TEXT("Boy"), TEXT("Bandit"), TEXT("bandit"), TEXT("Spider"), TEXT("Soldier"), TEXT("_M_") };

	// Tirage au sort stable : le meme passant garde toujours la meme voix.
	FRandomStream Hasard(int32(GetTypeHash(Passant->GetName())));
	if (ContientUnMot(Nom, MotsFeminins, UE_ARRAY_COUNT(MotsFeminins)))
	{
		Etat.bFeminin = true; // a tester en premier : "female" contient "male"
	}
	else if (ContientUnMot(Nom, MotsMasculins, UE_ARRAY_COUNT(MotsMasculins)))
	{
		Etat.bFeminin = false;
	}
	else
	{
		Etat.bFeminin = Hasard.FRand() < 0.5f;
	}

	const TArray<int32>& Bonnes = Etat.bFeminin ? VoixFeminines : VoixMasculines;
	const TArray<int32>& Autres = Etat.bFeminin ? VoixMasculines : VoixFeminines;
	if (Bonnes.Num() > 0)
	{
		Etat.Voix = Bonnes[Hasard.RandRange(0, Bonnes.Num() - 1)];
		Etat.Hauteur = Hasard.FRandRange(0.94f, 1.07f);
	}
	else if (Autres.Num() > 0)
	{
		// Pas de voix du bon genre installee : on change la hauteur de l'autre voix.
		Etat.Voix = Autres[Hasard.RandRange(0, Autres.Num() - 1)];
		Etat.Hauteur = Etat.bFeminin ? Hasard.FRandRange(1.18f, 1.28f) : Hasard.FRandRange(0.74f, 0.82f);
	}
}

const FSonCharge* AParolesPassants::ChargerSon(const FString& Fichier)
{
	if (const FSonCharge* Deja = Sons.Find(Fichier))
	{
		return Deja->Duree > 0.f ? Deja : nullptr;
	}
	FSonCharge& Son = Sons.Add(Fichier);
	TArray<uint8> Octets;
	if (!FFileHelper::LoadFileToArray(Octets, *Fichier) || !LireWav(Octets, Son))
	{
		UE_LOG(LogChellesParoles, Warning, TEXT("Son illisible : %s"), *Fichier);
		Son.Duree = 0.f;
		return nullptr;
	}
	return &Son;
}

void AParolesPassants::DemanderPhrasesIA(const FString& Categorie, bool bFeminin)
{
	const FString Cle = Categorie + (bFeminin ? TEXT("|F") : TEXT("|M"));
	const double Maintenant = FPlatformTime::Seconds();
	const double* Prochaine = ProchaineDemandeIA.Find(Cle);
	if (DemandesIAEnCours.Contains(Cle) || (Prochaine && Maintenant < *Prochaine))
	{
		return;
	}
	DemandesIAEnCours.Add(Cle);
	ProchaineDemandeIA.Add(Cle, Maintenant + 30.0);

	const FString Url = FString::Printf(TEXT("%s?categorie=%s&genre=%s&nb=12"), *AdresseIA,
		*FGenericPlatformHttp::UrlEncode(Categorie), bFeminin ? TEXT("F") : TEXT("M"));
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Requete = FHttpModule::Get().CreateRequest();
	Requete->SetURL(Url);
	Requete->SetVerb(TEXT("GET"));
	Requete->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Requete->SetTimeout(12.f);

	TWeakObjectPtr<AParolesPassants> Moi(this);
	Requete->OnProcessRequestComplete().BindLambda([Moi, Cle](FHttpRequestPtr, FHttpResponsePtr Reponse, bool bReussi)
	{
		AParolesPassants* Acteur = Moi.Get();
		if (!Acteur)
		{
			return;
		}
		Acteur->DemandesIAEnCours.Remove(Cle);
		int32 Recues = 0;
		if (bReussi && Reponse.IsValid() && Reponse->GetResponseCode() == 200)
		{
			TSharedPtr<FJsonObject> Objet;
			const TSharedRef<TJsonReader<>> Lecteur = TJsonReaderFactory<>::Create(Reponse->GetContentAsString());
			const TArray<TSharedPtr<FJsonValue>>* Liste = nullptr;
			if (FJsonSerializer::Deserialize(Lecteur, Objet) && Objet.IsValid() && Objet->TryGetArrayField(TEXT("repliques"), Liste))
			{
				TArray<FString>& Reserve = Acteur->PhrasesIA.FindOrAdd(Cle);
				for (const TSharedPtr<FJsonValue>& Valeur : *Liste)
				{
					FString Phrase = Valeur.IsValid() ? Valeur->AsString() : FString();
					Phrase.TrimStartAndEndInline();
					if (!Phrase.IsEmpty() && Phrase.Len() <= 120 && !Reserve.Contains(Phrase) && Reserve.Num() < 40)
					{
						Reserve.Add(Phrase);
						++Recues;
					}
				}
			}
		}
		if (Recues == 0)
		{
			// Serveur absent ou sans IA : on reessaie dans 5 minutes, les phrases fixes prennent le relais.
			Acteur->ProchaineDemandeIA.Add(Cle, FPlatformTime::Seconds() + 300.0);
		}
		UE_LOG(LogChellesParoles, Log, TEXT("Phrases IA %s : %d recues."), *Cle, Recues);
	});
	Requete->ProcessRequest();
}

bool AParolesPassants::PrendrePhraseIA(const FString& Categorie, bool bFeminin, FString& Sortie)
{
	const FString Cle = Categorie + (bFeminin ? TEXT("|F") : TEXT("|M"));
	TArray<FString>* Reserve = PhrasesIA.Find(Cle);
	if (!Reserve || Reserve->Num() < 4)
	{
		DemanderPhrasesIA(Categorie, bFeminin); // on refait le plein en arriere-plan
	}
	if (!Reserve || Reserve->Num() == 0)
	{
		return false;
	}
	const int32 i = FMath::RandRange(0, Reserve->Num() - 1);
	Sortie = (*Reserve)[i];
	Reserve->RemoveAtSwap(i); // une phrase IA n'est dite qu'une fois
	return true;
}

float AParolesPassants::Parler(ACharacter* Passant, FEtatPassant& Etat, const FString& Categorie, bool bPrioritaire, bool bAutoriserIA)
{
	UWorld* Monde = GetWorld();
	const double Maintenant = Monde->GetTimeSeconds();

	if (!bPrioritaire)
	{
		if (Maintenant - DerniereParoleGlobale < AttenteEntrePassants || Maintenant - Etat.DerniereParole < AttenteParPassant)
		{
			return -1.f;
		}
		if (Etat.Audio.IsValid() && Etat.Audio->IsPlaying())
		{
			return -1.f;
		}
	}

	// Choix de la phrase : d'abord celles dites avec la voix de ce passant.
	const FString* Derniere = DernierePhrase.Find(Categorie);
	TArray<const FRepliqueVoix*> Choix;
	for (int32 Passe = 0; Passe < 3 && Choix.Num() == 0; ++Passe)
	{
		for (const FRepliqueVoix& R : Voix)
		{
			if (R.Categorie != Categorie)
			{
				continue;
			}
			if (Passe == 0 && R.Voix != Etat.Voix)
			{
				continue;
			}
			if (Passe == 1 && R.bFeminin != Etat.bFeminin)
			{
				continue;
			}
			if (Derniere && R.Texte == *Derniere)
			{
				continue;
			}
			Choix.Add(&R);
		}
	}

	FString Texte;
	float Duree = 0.f;

	// Phrase inventee par l'IA du serveur (texte dans la bulle, sans voix enregistree).
	const bool bPhraseIA = bAutoriserIA && bUtiliserIA && FMath::FRand() < ChanceIA && PrendrePhraseIA(Categorie, Etat.bFeminin, Texte);

	if (bPhraseIA)
	{
		// rien d'autre : la bulle s'affiche plus bas
	}
	else if (Choix.Num() > 0)
	{
		const FRepliqueVoix* R = Choix[FMath::RandRange(0, Choix.Num() - 1)];
		Texte = R->Texte;
		if (const FSonCharge* Son = ChargerSon(R->Fichier))
		{
			// Un son "procedural" est rempli avec les echantillons du .wav (pas besoin d'importer dans Unreal).
			USoundWaveProcedural* Onde = NewObject<USoundWaveProcedural>(this);
			Onde->SetSampleRate(Son->Frequence);
			Onde->NumChannels = Son->Canaux;
			Onde->Duration = Son->Duree;
			Onde->SoundGroup = SOUNDGROUP_Voice;
			Onde->bLooping = false;
			Onde->QueueAudio(Son->PCM.GetData(), Son->PCM.Num());

			if (Etat.Audio.IsValid())
			{
				Etat.Audio->Stop();
			}
			UAudioComponent* Audio = UGameplayStatics::SpawnSoundAttached(Onde, Passant->GetRootComponent(), NAME_None,
				FVector(0.f, 0.f, 70.f), EAttachLocation::KeepRelativeOffset, true, Volume, Etat.Hauteur, 0.f, Attenuation);
			Etat.Audio = Audio;
			Duree = Son->Duree / FMath::Max(0.1f, Etat.Hauteur);
		}
	}
	else if (const TArray<FString>* Liste = Textes.Find(Categorie))
	{
		if (Liste->Num() > 0)
		{
			Texte = (*Liste)[FMath::RandRange(0, Liste->Num() - 1)];
			if (Derniere && Texte == *Derniere && Liste->Num() > 1)
			{
				Texte = (*Liste)[FMath::RandRange(0, Liste->Num() - 1)];
			}
		}
	}

	if (Texte.IsEmpty())
	{
		return -1.f;
	}

	// Bulle noire au-dessus de la tete, le temps de lire la phrase (ou d'entendre la voix).
	if (Bulles.IsValid() && (bToujoursAfficherLeTexte || (Duree <= 0.f && bTexteSiPasDeVoix)))
	{
		const float Affichage = FMath::Max3(2.5f, Texte.Len() * 0.07f, Duree + 0.8f);
		const float Hauteur = Passant->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 30.f;
		Bulles->Ajouter(Passant, Texte, Hauteur, Maintenant, Affichage);
	}

	DernierePhrase.Add(Categorie, Texte);
	Etat.DerniereParole = Maintenant;
	Etat.FinParole = Maintenant + (Duree > 0.f ? Duree + 0.15f : 0.0);
	DerniereParoleGlobale = Maintenant;

	// Temps de parole : la voix, sinon le temps de lire la bulle.
	return Duree > 0.f ? Duree : FMath::Max(2.f, Texte.Len() * 0.065f);
}

FEtatPassant& AParolesPassants::EtatDe(ACharacter* Passant)
{
	FEtatPassant& Etat = Etats.FindOrAdd(Passant);
	if (!Etat.bInitialise)
	{
		PreparerPassant(Passant, Etat);
	}
	return Etat;
}

bool AParolesPassants::LancerDiscussion(bool bForcer)
{
	UWorld* Monde = GetWorld();
	APawn* Joueur = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Monde || !Joueur || (!bDiscussions && !bForcer))
	{
		return false;
	}
	const double Maintenant = Monde->GetTimeSeconds();
	const FVector PosJoueur = Joueur->GetActorLocation();
	const float PorteeJoueur = bForcer ? DistanceDiscussionJoueur * 2.f : DistanceDiscussionJoueur;

	// 1) Les passants assez pres du joueur, qui ne sont pas deja en train de parler.
	TArray<ACharacter*> Proches;
	for (TActorIterator<ACharacter> It(Monde); It; ++It)
	{
		ACharacter* P = *It;
		if (P == Joueur || !EstUnPassant(P) || P->IsPendingKill())
		{
			continue;
		}
		const FVector Pos = P->GetActorLocation();
		if (FVector::Dist2D(Pos, PosJoueur) > PorteeJoueur || FMath::Abs(Pos.Z - PosJoueur.Z) > 600.f)
		{
			continue;
		}
		if (const FEtatPassant* E = Etats.Find(P))
		{
			if ((E->Audio.IsValid() && E->Audio->IsPlaying()) || (!bForcer && Maintenant - E->DerniereParole < 6.0))
			{
				continue;
			}
		}
		Proches.Add(P);
	}

	// 2) Les couples de passants proches l'un de l'autre.
	const float Ecart = bForcer ? DistanceEntrePassants * 2.f : DistanceEntrePassants;
	TArray<TPair<ACharacter*, ACharacter*>> Couples;
	for (int32 i = 0; i < Proches.Num(); ++i)
	{
		for (int32 j = i + 1; j < Proches.Num(); ++j)
		{
			const FVector Pi = Proches[i]->GetActorLocation();
			const FVector Pj = Proches[j]->GetActorLocation();
			if (FVector::Dist2D(Pi, Pj) < Ecart && FMath::Abs(Pi.Z - Pj.Z) < 200.f)
			{
				Couples.Emplace(Proches[i], Proches[j]);
			}
		}
	}
	if (Couples.Num() == 0)
	{
		return false;
	}

	const TPair<ACharacter*, ACharacter*>& Choix = Couples[FMath::RandRange(0, Couples.Num() - 1)];
	const bool bInverse = FMath::RandBool();
	Discussion = FDiscussionPassants();
	Discussion.A = bInverse ? Choix.Value : Choix.Key;
	Discussion.B = bInverse ? Choix.Key : Choix.Value;
	Discussion.Total = (Textes.Contains(TEXT("Relance")) && FMath::RandBool()) ? 4 : 2;
	Discussion.Prochaine = Maintenant;
	bDiscussionEnCours = true;
	UE_LOG(LogChellesParoles, Log, TEXT("Discussion : %s et %s (%d repliques)."),
		*Discussion.A->GetName(), *Discussion.B->GetName(), Discussion.Total);
	return true;
}

void AParolesPassants::AvancerDiscussion(double Maintenant)
{
	if (Maintenant < Discussion.Prochaine)
	{
		return;
	}
	ACharacter* A = Discussion.A.Get();
	ACharacter* B = Discussion.B.Get();
	const bool bFini = Discussion.Etape >= Discussion.Total;
	// Un des deux a disparu ou s'est trop eloigne : la discussion s'arrete.
	if (bFini || !A || !B || A->IsPendingKill() || B->IsPendingKill()
		|| FVector::Dist2D(A->GetActorLocation(), B->GetActorLocation()) > DistanceEntrePassants * 2.5f)
	{
		bDiscussionEnCours = false;
		ProchaineDiscussion = Maintenant + FMath::FRandRange(DiscussionIntervalleMin, DiscussionIntervalleMax);
		return;
	}

	// A et B parlent chacun leur tour : sujet, reponse, relance, reponse.
	const bool bTourDeA = (Discussion.Etape % 2) == 0;
	ACharacter* Parleur = bTourDeA ? A : B;
	ACharacter* Ecouteur = bTourDeA ? B : A;
	const TCHAR* Categorie = Discussion.Etape == 0 ? TEXT("Discussion") : (bTourDeA ? TEXT("Relance") : TEXT("Reponse"));

	// S'ils sont arretes, ils se tournent l'un vers l'autre.
	for (ACharacter* P : { Parleur, Ecouteur })
	{
		ACharacter* Autre = (P == Parleur) ? Ecouteur : Parleur;
		if (P->GetVelocity().Size2D() < 40.f)
		{
			FVector Direction = Autre->GetActorLocation() - P->GetActorLocation();
			Direction.Z = 0.f;
			if (!Direction.IsNearlyZero())
			{
				P->SetActorRotation(FRotator(0.f, Direction.Rotation().Yaw, 0.f));
			}
		}
	}

	const float Temps = Parler(Parleur, EtatDe(Parleur), Categorie, true, false);
	++Discussion.Etape;
	// Petite pause naturelle avant la replique suivante.
	Discussion.Prochaine = Maintenant + FMath::Max(1.2f, Temps) + FMath::FRandRange(0.4f, 1.1f);
}

void AParolesPassants::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* Monde = GetWorld();
	APawn* Joueur = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Monde || !Joueur)
	{
		return;
	}

	const double Maintenant = Monde->GetTimeSeconds();
	if (Bulles.IsValid())
	{
		Bulles->Joueur = Cast<APlayerController>(Joueur->GetController());
		if (!Bulles->Joueur.IsValid())
		{
			Bulles->Joueur = UGameplayStatics::GetPlayerController(this, 0);
		}
		Bulles->Nettoyer(Maintenant);
	}
	const FVector PosJoueur = Joueur->GetActorLocation();
	const float VitesseJoueur = Joueur->GetVelocity().Size2D();
	const float RayonJoueur = FMath::Min(Joueur->GetSimpleCollisionRadius(), 300.f);
	const float Portee = FMath::Max3(DistanceSalut, DistanceVehicule, 400.f);

	for (TActorIterator<ACharacter> It(Monde); It; ++It)
	{
		ACharacter* Passant = *It;
		if (Passant == Joueur || !EstUnPassant(Passant))
		{
			continue;
		}

		const FVector PosPassant = Passant->GetActorLocation();
		const float Distance = FVector::Dist2D(PosPassant, PosJoueur);
		FEtatPassant* EtatTrouve = Etats.Find(Passant);

		// Trop loin, ou joueur en vol au-dessus des toits : rien a dire.
		if (Distance > Portee || FMath::Abs(PosPassant.Z - PosJoueur.Z) > 300.f)
		{
			if (EtatTrouve)
			{
				EtatTrouve->bEtaitProche = false;
				EtatTrouve->TempsAFixer = 0.f;
			}
			continue;
		}

		FEtatPassant& Etat = EtatTrouve ? *EtatTrouve : Etats.Add(Passant);
		if (!Etat.bInitialise)
		{
			PreparerPassant(Passant, Etat);
		}

		const float Contact = Passant->GetCapsuleComponent()->GetScaledCapsuleRadius() + RayonJoueur + 25.f;
		const bool bProche = Distance < DistanceSalut;

		if (Distance < Contact && VitesseJoueur > VitesseBousculade && Maintenant - Etat.DerniereBousculade > 2.5)
		{
			// Bousculade (ou renverse par un vehicule) : il reagit tout de suite.
			Etat.DerniereBousculade = Maintenant;
			if (bPousserQuandBouscule)
			{
				FVector Direction = PosPassant - PosJoueur;
				Direction.Z = 0.f;
				Direction = Direction.GetSafeNormal();
				Passant->LaunchCharacter(Direction * FMath::Clamp(VitesseJoueur * 0.6f, 150.f, 600.f) + FVector(0.f, 0.f, 80.f), true, false);
			}
			Parler(Passant, Etat, VitesseJoueur > VitesseVehicule ? TEXT("Vehicule") : TEXT("Bousculade"), true);
		}
		else if (VitesseJoueur > VitesseVehicule && Distance < DistanceVehicule)
		{
			Parler(Passant, Etat, TEXT("Vehicule"), false);
		}
		else if (bProche && !Etat.bEtaitProche && FMath::FRand() < ChanceSalut)
		{
			Parler(Passant, Etat, TEXT("Salut"), false);
		}

		// Le joueur reste plante devant lui sans bouger.
		if (Distance < 220.f && VitesseJoueur < 30.f)
		{
			Etat.TempsAFixer += DeltaSeconds;
			if (Etat.TempsAFixer > TempsAvantRemarque)
			{
				Etat.TempsAFixer = -2.f * TempsAvantRemarque; // ne repete pas tout de suite
				Parler(Passant, Etat, TEXT("Remarque"), false);
			}
		}
		else if (Etat.TempsAFixer > 0.f)
		{
			Etat.TempsAFixer = 0.f;
		}

		Etat.bEtaitProche = bProche;
	}

	// De temps en temps, deux passants proches discutent entre eux.
	if (bDiscussions)
	{
		if (bDiscussionEnCours)
		{
			AvancerDiscussion(Maintenant);
		}
		else if (Maintenant >= ProchaineDiscussion)
		{
			// Personne d'assez pres : on reessaie un peu plus tard.
			ProchaineDiscussion = Maintenant + (LancerDiscussion(false) ? 0.0 : 6.0);
		}
	}
	else if (bDiscussionEnCours)
	{
		AvancerDiscussion(Maintenant); // discussion lancee a la main (console)
	}

	// Coupe les voix terminees (un son procedural ne s'arrete pas tout seul).
	for (TPair<TWeakObjectPtr<ACharacter>, FEtatPassant>& Paire : Etats)
	{
		FEtatPassant& Etat = Paire.Value;
		if (Etat.Audio.IsValid() && Etat.FinParole > 0.0 && Maintenant > Etat.FinParole)
		{
			Etat.Audio->Stop();
			Etat.Audio.Reset();
			Etat.FinParole = 0.0;
		}
	}

	// De temps en temps, on oublie les passants qui ont disparu.
	TempsAvantNettoyage -= DeltaSeconds;
	if (TempsAvantNettoyage <= 0.f)
	{
		TempsAvantNettoyage = 10.f;
		for (auto Iter = Etats.CreateIterator(); Iter; ++Iter)
		{
			if (!Iter->Key.IsValid())
			{
				Iter.RemoveCurrent();
			}
		}
	}
}
