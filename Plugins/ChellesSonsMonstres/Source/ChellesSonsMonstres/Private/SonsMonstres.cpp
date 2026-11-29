// CHELLES 3D - Sons des monstres (voir SonsMonstres.h)
#include "SonsMonstres.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimationAsset.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

namespace
{
	// Marques posees par les autres plugins Chelles (on les lit, on ne les change pas)
	const FName MarqueZombie(TEXT("ChellesZombie"));
	const FName MarqueZombieHabille(TEXT("ChellesZombieHabille"));
	const FName MarqueBoss(TEXT("ChellesZombieBoss"));
	const FName MarqueLoup(TEXT("ChellesLoupGarou"));
	const FName MarqueEnnemiAuto(TEXT("ChellesEnnemiAuto"));

	const TCHAR* NomsTypes[NombreTypes] = { TEXT("Aucun"), TEXT("Zombie"), TEXT("Boss"), TEXT("LoupGarou"), TEXT("Homme"), TEXT("Femme") };
	const TCHAR* NomsCategories[NombreCategories] = { TEXT("Repos"), TEXT("Alerte"), TEXT("Attaque"), TEXT("Morsure"), TEXT("Blessure"), TEXT("Mort") };

	// Temps minimum entre deux sons de la meme categorie pour un meme monstre (secondes)
	const float Attente[NombreCategories] = { 2.f, 4.f, 0.9f, 0.5f, 0.45f, 0.f };
	// Une voix plus importante coupe une voix moins importante (la mort coupe tout)
	const uint8 Priorite[NombreCategories] = { 1, 2, 3, 0, 4, 5 };

	const TCHAR* HV = TEXT("/Game/HumanVocalizations");
	const TCHAR* Coup = TEXT("/Game/FPS_Game/Sounds/SFX/CharacterRelated/FightMatinee/Impact_Punch_Harder_Cue");
	const TCHAR* Chair = TEXT("/Game/FPS_Game/Sounds/SFX/CharacterRelated/Other/FoleyFlesh_Gib01");

	FString CheminTxt()
	{
		return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesSonsMonstres"), TEXT("SonsMonstres.txt"));
	}

	bool LireOui(const FString& V)
	{
		return V.StartsWith(TEXT("O"), ESearchCase::IgnoreCase) || V.StartsWith(TEXT("Y"), ESearchCase::IgnoreCase)
			|| V.StartsWith(TEXT("1")) || V.StartsWith(TEXT("V"), ESearchCase::IgnoreCase) || V.StartsWith(TEXT("T"), ESearchCase::IgnoreCase);
	}

	float LireNombre(const FString& V, float Defaut)
	{
		FString T = V.TrimStartAndEnd().Replace(TEXT(","), TEXT("."));
		return T.IsNumeric() ? FCString::Atof(*T) : Defaut;
	}

	/** "5-12" -> 5 et 12 ; "0" -> jamais. */
	void LireIntervalle(const FString& V, float& Min, float& Max)
	{
		FString A, B;
		if (V.Split(TEXT("-"), &A, &B))
		{
			Min = FMath::Max(0.f, LireNombre(A, Min));
			Max = FMath::Max(Min, LireNombre(B, Max));
		}
		else
		{
			Min = Max = FMath::Max(0.f, LireNombre(V, Min));
		}
	}

	/** Un chemin du txt -> le chemin complet de l'objet ("/Game/X/Son" -> "/Game/X/Son.Son"). */
	FString CheminObjet(const FString& Chemin)
	{
		FString C = Chemin.TrimStartAndEnd();
		if (C.IsEmpty() || C.Contains(TEXT(".")))
		{
			return C;
		}
		return C + TEXT(".") + FPackageName::GetShortName(C);
	}

	bool PaquetExiste(const FString& CheminObj, TMap<FString, bool>& Cache)
	{
		const FString Paquet = FPackageName::ObjectPathToPackageName(CheminObj);
		if (const bool* Deja = Cache.Find(Paquet))
		{
			return *Deja;
		}
		const bool bExiste = FPackageName::IsValidLongPackageName(Paquet) && FPackageName::DoesPackageExist(Paquet);
		Cache.Add(Paquet, bExiste);
		return bExiste;
	}

	/** Ajoute un son (ou toute une serie "..._##_Cue" = 01, 02, 03...) a la liste. */
	void AjouterSons(FListeSonsMonstre& Liste, const FString& Valeur, TMap<FString, bool>& Cache)
	{
		TArray<FString> Morceaux;
		Valeur.ParseIntoArray(Morceaux, TEXT(","), true);
		for (FString M : Morceaux)
		{
			M.TrimStartAndEndInline();
			if (M.IsEmpty())
			{
				continue;
			}
			if (M.Contains(TEXT("##")))
			{
				for (int32 i = 1; i <= 40; ++i)
				{
					const FString Un = CheminObjet(M.Replace(TEXT("##"), *FString::Printf(TEXT("%02d"), i)));
					if (PaquetExiste(Un, Cache))
					{
						Liste.Chemins.AddUnique(FSoftObjectPath(Un));
					}
				}
			}
			else
			{
				const FString Un = CheminObjet(M);
				if (PaquetExiste(Un, Cache))
				{
					Liste.Chemins.AddUnique(FSoftObjectPath(Un));
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("[SonsMonstres] Son introuvable : %s"), *M);
				}
			}
		}
		Liste.Charges.Reset();
		Liste.Dernier = -1;
	}

	/** Les reglages par defaut (les memes que dans SonsMonstres.txt). */
	void ValeursParDefaut(FReglagesSonsMonstres& R, TArray<FString> (&Sons)[NombreTypes][NombreCategories])
	{
		auto Hv = [](const TCHAR* Dossier, const TCHAR* Nom) { return FString::Printf(TEXT("%s/%s/Cues/%s_##_Cue"), HV, Dossier, Nom); };

		// Zombies (invasion, survie, zombies de feu, dossier Zombie des ennemis)
		Sons[TypeZombie][CatRepos] = { Hv(TEXT("HumanMaleD"), TEXT("voice_male_d_attack_groan")), Hv(TEXT("HumanMaleC"), TEXT("voice_male_c_growl")), Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_breath_wheeze")) };
		Sons[TypeZombie][CatAlerte] = { Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_growl")), Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_growl_effort")) };
		Sons[TypeZombie][CatAttaque] = { Hv(TEXT("HumanMaleC"), TEXT("voice_male_c_attack")), Hv(TEXT("HumanMaleD"), TEXT("voice_male_d_attack_groan")) };
		Sons[TypeZombie][CatMorsure] = { Coup, Chair };
		Sons[TypeZombie][CatBlessure] = { Hv(TEXT("HumanMaleD"), TEXT("voice_male_d_hurt_pain")), Hv(TEXT("HumanMaleD"), TEXT("voice_male_d_hurt_pain_low")) };
		Sons[TypeZombie][CatMort] = { Hv(TEXT("HumanMaleD"), TEXT("voice_male_d_death")), Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_death_low")) };
		R.Types[TypeZombie].Hauteur = 0.78f;
		R.Types[TypeZombie].ReposMin = 5.f;
		R.Types[TypeZombie].ReposMax = 12.f;

		// Boss COLOSSE : memes sons que les zombies (listes vides), beaucoup plus grave et fort
		Sons[TypeBoss][CatAlerte] = { Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_battle_shout_long")) };
		R.Types[TypeBoss].Hauteur = 0.55f;
		R.Types[TypeBoss].Volume = 1.6f;
		R.Types[TypeBoss].Portee = 1.8f;
		R.Types[TypeBoss].ReposMin = 4.f;
		R.Types[TypeBoss].ReposMax = 8.f;

		// Loup-garou (son hurlement fabrique par ChellesLoupGarou reste en plus)
		Sons[TypeLoup][CatRepos] = { Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_growl")) };
		Sons[TypeLoup][CatAlerte] = { Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_growl_effort")), Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_battle_shout_long")) };
		Sons[TypeLoup][CatAttaque] = { Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_attack_set2")), Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_attack_set3")) };
		Sons[TypeLoup][CatMorsure] = { Coup, Chair };
		Sons[TypeLoup][CatBlessure] = { Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_hurt_pain_set_1")) };
		Sons[TypeLoup][CatMort] = { Hv(TEXT("HumanMaleB"), TEXT("voice_male_b_death_torture")) };
		R.Types[TypeLoup].Hauteur = 0.6f;
		R.Types[TypeLoup].Volume = 1.2f;
		R.Types[TypeLoup].Portee = 1.5f;
		R.Types[TypeLoup].ReposMin = 10.f;
		R.Types[TypeLoup].ReposMax = 22.f;

		// Autres ennemis (soldats, bandits... du pack FPS_Game) : voix d'homme
		Sons[TypeHomme][CatAlerte] = { Hv(TEXT("HumanMaleC"), TEXT("voice_male_c_battle_shout")) };
		Sons[TypeHomme][CatAttaque] = { Hv(TEXT("HumanMaleC"), TEXT("voice_male_c_effort_short")) };
		Sons[TypeHomme][CatMorsure] = { Coup };
		Sons[TypeHomme][CatBlessure] = { Hv(TEXT("HumanMaleC"), TEXT("voice_male_c_hurt_pain")) };
		Sons[TypeHomme][CatMort] = { Hv(TEXT("HumanMaleC"), TEXT("voice_male_c_death")) };
		R.Types[TypeHomme].ReposMin = R.Types[TypeHomme].ReposMax = 0.f;

		// ... et voix de femme quand l'ennemi a un corps de femme
		Sons[TypeFemme][CatAlerte] = { Hv(TEXT("HumanFemaleA"), TEXT("voice_female_a_battle_shout")) };
		Sons[TypeFemme][CatAttaque] = { Hv(TEXT("HumanFemaleA"), TEXT("voice_female_a_attack")) };
		Sons[TypeFemme][CatMorsure] = { Coup };
		Sons[TypeFemme][CatBlessure] = { Hv(TEXT("HumanFemaleA"), TEXT("voice_female_a_hurt_pain")) };
		Sons[TypeFemme][CatMort] = { Hv(TEXT("HumanFemaleA"), TEXT("voice_female_a_death")) };
		R.Types[TypeFemme].ReposMin = R.Types[TypeFemme].ReposMax = 0.f;

		R.MotsFemmes = { TEXT("carla"), TEXT("claudia"), TEXT("sophia"), TEXT("female"), TEXT("femme"), TEXT("woman"), TEXT("girl"), TEXT("fille") };
		R.MotsHumains = { TEXT("/Bonus/AI/"), TEXT("Bandit"), TEXT("AI_Soldier") };
	}

	void LireReglages(FReglagesSonsMonstres& R)
	{
		R = FReglagesSonsMonstres();
		TArray<FString> Sons[NombreTypes][NombreCategories];
		ValeursParDefaut(R, Sons);

		bool bRemplace[NombreTypes][NombreCategories] = {};
		TArray<FString> Lignes;
		const FString Chemin = CheminTxt();
		if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
		{
			UE_LOG(LogTemp, Warning, TEXT("[SonsMonstres] %s introuvable : reglages par defaut."), *Chemin);
		}
		for (FString L : Lignes)
		{
			L.TrimStartAndEndInline();
			FString Cle, V;
			if (L.IsEmpty() || L.StartsWith(TEXT("#")) || !L.Split(TEXT("="), &Cle, &V))
			{
				continue;
			}
			Cle.TrimStartAndEndInline();
			V.TrimStartAndEndInline();

			FString Prefixe, Reste;
			if (Cle.Split(TEXT("."), &Prefixe, &Reste))
			{
				if (Prefixe.Equals(TEXT("Volume"), ESearchCase::IgnoreCase))
				{
					for (int32 c = 0; c < NombreCategories; ++c)
					{
						if (Reste.Equals(NomsCategories[c], ESearchCase::IgnoreCase))
						{
							R.Volumes[c] = FMath::Clamp(LireNombre(V, 1.f), 0.f, 4.f);
						}
					}
					continue;
				}
				int32 t = -1;
				for (int32 i = 1; i < NombreTypes; ++i)
				{
					if (Prefixe.Equals(NomsTypes[i], ESearchCase::IgnoreCase) || (i == TypeLoup && Prefixe.Equals(TEXT("Loup"), ESearchCase::IgnoreCase)))
					{
						t = i;
					}
				}
				if (t < 0)
				{
					continue;
				}
				FSonsTypeMonstre& T = R.Types[t];
				if (Reste.Equals(TEXT("Actif"), ESearchCase::IgnoreCase)) T.bActif = LireOui(V);
				else if (Reste.Equals(TEXT("Volume"), ESearchCase::IgnoreCase)) T.Volume = FMath::Clamp(LireNombre(V, 1.f), 0.f, 4.f);
				else if (Reste.Equals(TEXT("Hauteur"), ESearchCase::IgnoreCase)) T.Hauteur = FMath::Clamp(LireNombre(V, 1.f), 0.2f, 3.f);
				else if (Reste.Equals(TEXT("Portee"), ESearchCase::IgnoreCase)) T.Portee = FMath::Clamp(LireNombre(V, 1.f), 0.1f, 5.f);
				else if (Reste.Equals(TEXT("GrognementToutesLes"), ESearchCase::IgnoreCase)) LireIntervalle(V, T.ReposMin, T.ReposMax);
				else if (Reste.StartsWith(TEXT("Sons"), ESearchCase::IgnoreCase))
				{
					const FString NomCat = Reste.Mid(4);
					for (int32 c = 0; c < NombreCategories; ++c)
					{
						if (NomCat.Equals(NomsCategories[c], ESearchCase::IgnoreCase))
						{
							if (!bRemplace[t][c])
							{
								bRemplace[t][c] = true; // la 1re ligne du txt remplace la liste par defaut
								Sons[t][c].Reset();
							}
							if (!V.IsEmpty())
							{
								Sons[t][c].Add(V);
							}
						}
					}
				}
				continue;
			}

			if (Cle.Equals(TEXT("Actif"), ESearchCase::IgnoreCase)) R.bActif = LireOui(V);
			else if (Cle.Equals(TEXT("VolumeGeneral"), ESearchCase::IgnoreCase)) R.VolumeGeneral = FMath::Clamp(LireNombre(V, 1.f), 0.f, 4.f);
			else if (Cle.Equals(TEXT("DistanceMaxMetres"), ESearchCase::IgnoreCase)) R.DistanceMaxMetres = FMath::Clamp(LireNombre(V, 45.f), 5.f, 500.f);
			else if (Cle.Equals(TEXT("PorteeMetres"), ESearchCase::IgnoreCase)) R.PorteeMetres = FMath::Clamp(LireNombre(V, 30.f), 3.f, 500.f);
			else if (Cle.Equals(TEXT("Variation"), ESearchCase::IgnoreCase)) R.Variation = FMath::Clamp(LireNombre(V, 0.08f), 0.f, 0.5f);
			else if (Cle.Equals(TEXT("MaxVoixEnMemeTemps"), ESearchCase::IgnoreCase)) R.MaxVoix = FMath::Clamp((int32)LireNombre(V, 6.f), 1, 32);
			else if (Cle.Equals(TEXT("VitesseCourse"), ESearchCase::IgnoreCase)) R.VitesseCourse = FMath::Max(50.f, LireNombre(V, 280.f));
			else if (Cle.Equals(TEXT("CriToutesLesSecondes"), ESearchCase::IgnoreCase)) R.AlerteToutesLesSecondes = FMath::Max(0.f, LireNombre(V, 10.f));
			else if (Cle.Equals(TEXT("Journal"), ESearchCase::IgnoreCase)) R.bJournal = LireOui(V);
			else if (Cle.Equals(TEXT("MotsFemmes"), ESearchCase::IgnoreCase)) { R.MotsFemmes.Reset(); V.ParseIntoArray(R.MotsFemmes, TEXT(","), true); }
			else if (Cle.Equals(TEXT("MotsEnnemisHumains"), ESearchCase::IgnoreCase)) { R.MotsHumains.Reset(); V.ParseIntoArray(R.MotsHumains, TEXT(","), true); }
		}
		for (FString& M : R.MotsFemmes) M.TrimStartAndEndInline();
		for (FString& M : R.MotsHumains) M.TrimStartAndEndInline();

		// Les chemins -> les vraies listes (seulement les sons qui existent dans le projet)
		TMap<FString, bool> Cache;
		int32 Total = 0;
		for (int32 t = 1; t < NombreTypes; ++t)
		{
			for (int32 c = 0; c < NombreCategories; ++c)
			{
				FListeSonsMonstre& Liste = R.Types[t].Sons[c];
				Liste.Chemins.Reset();
				for (const FString& V : Sons[t][c])
				{
					AjouterSons(Liste, V, Cache);
				}
				Total += Liste.Chemins.Num();
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[SonsMonstres] Reglages lus (%s) : %d sons trouves dans le projet."), R.bActif ? TEXT("actif") : TEXT("ARRETE"), Total);
	}

	bool LireBooleen(UObject* Objet, std::initializer_list<const TCHAR*> Noms, bool& Valeur)
	{
		if (!Objet)
		{
			return false;
		}
		for (const TCHAR* Nom : Noms)
		{
			if (FBoolProperty* P = FindFProperty<FBoolProperty>(Objet->GetClass(), Nom))
			{
				Valeur = P->GetPropertyValue_InContainer(Objet);
				return true;
			}
		}
		return false;
	}

	/** Nom de l'animation que joue le loup-garou (il n'utilise pas d'Anim Blueprint). */
	FName AnimDuLoup(ACharacter* C)
	{
		USkeletalMeshComponent* Corps = C ? C->GetMesh() : nullptr;
		UAnimSingleNodeInstance* Instance = Corps ? Corps->GetSingleNodeInstance() : nullptr;
		UAnimationAsset* A = Instance ? Instance->GetAnimationAsset() : nullptr;
		return A ? A->GetFName() : NAME_None;
	}

	bool MontageEnCours(ACharacter* C)
	{
		USkeletalMeshComponent* Corps = C ? C->GetMesh() : nullptr;
		UAnimInstance* Anim = Corps ? Corps->GetAnimInstance() : nullptr;
		return Anim && Anim->IsAnyMontagePlaying();
	}
}

// ===================================================================================
//  L'acteur
// ===================================================================================

ASonsMonstres::ASonsMonstres(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	NetUpdateFrequency = 1.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

ASonsMonstres* ASonsMonstres::Trouver(UWorld* Monde)
{
	if (!Monde)
	{
		return nullptr;
	}
	for (TActorIterator<ASonsMonstres> It(Monde); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void ASonsMonstres::BeginPlay()
{
	Super::BeginPlay();
	RelireReglages();
	// Un minuteur plutot que Tick : il continue meme si un plugin d'optimisation gele les Tick
	GetWorldTimerManager().SetTimer(Minuteur, this, &ASonsMonstres::Scanner, 0.2f, true, 1.f);
}

void ASonsMonstres::EndPlay(const EEndPlayReason::Type Raison)
{
	GetWorldTimerManager().ClearTimer(Minuteur);
	for (TWeakObjectPtr<UAudioComponent>& A : Voix)
	{
		if (A.IsValid())
		{
			A->Stop();
		}
	}
	Voix.Reset();
	Suivis.Reset();
	Super::EndPlay(Raison);
}

void ASonsMonstres::RelireReglages()
{
	LireReglages(Reglages);
	SonsGardes.Reset();
	Portees.SetNum(NombreTypes);
	for (int32 t = 0; t < NombreTypes; ++t)
	{
		if (!Portees[t])
		{
			Portees[t] = NewObject<USoundAttenuation>(this);
		}
		const float Facteur = FMath::Max(0.1f, Reglages.Types[t].Portee);
		FSoundAttenuationSettings& A = Portees[t]->Attenuation;
		A.bAttenuate = true;
		A.bSpatialize = true;
		A.AttenuationShape = EAttenuationShape::Sphere;
		A.AttenuationShapeExtents = FVector(250.f * Facteur, 0.f, 0.f);
		A.FalloffDistance = Reglages.PorteeMetres * 100.f * Facteur;
	}
}

bool ASonsMonstres::PeutEnvoyer(FSuiviMonstre& S, uint8 Categorie)
{
	const float T = GetWorld()->GetTimeSeconds();
	if (T - S.Envois[Categorie] < FMath::Max(0.3f, Attente[Categorie]))
	{
		return false;
	}
	S.Envois[Categorie] = T;
	return true;
}

// ===================================================================================
//  Qui est un monstre ?
// ===================================================================================

bool ASonsMonstres::EstJoueur(const ACharacter* C) const
{
	if (C->IsPlayerControlled())
	{
		return true;
	}
	const APlayerState* PS = C->GetPlayerState();
	return PS && !PS->IsABot();
}

uint8 ASonsMonstres::Classer(ACharacter* C) const
{
	if (EstJoueur(C))
	{
		return TypeAucun;
	}
	const FString Classe = C->GetClass()->GetName();
	if (C->Tags.Contains(MarqueLoup) || Classe.Contains(TEXT("LoupGarou")))
	{
		return TypeLoup;
	}
	if (C->Tags.Contains(MarqueZombie) || C->Tags.Contains(MarqueZombieHabille) || C->Tags.Contains(MarqueBoss) || Classe.Contains(TEXT("Zombie")))
	{
		return (C->Tags.Contains(MarqueBoss) || C->GetActorScale3D().Z >= 1.8f) ? TypeBoss : TypeZombie;
	}

	bool bEnnemi = C->Tags.Contains(MarqueEnnemiAuto);
	if (!bEnnemi)
	{
		const FString CheminClasse = C->GetClass()->GetPathName();
		for (const FString& Mot : Reglages.MotsHumains)
		{
			if (!Mot.IsEmpty() && CheminClasse.Contains(Mot))
			{
				bEnnemi = true;
				break;
			}
		}
	}
	if (!bEnnemi)
	{
		return TypeAucun;
	}

	// Homme ou femme ? D'apres le corps qu'il porte (les ennemis sont habilles par ChellesEnnemis)
	TArray<USkeletalMeshComponent*> Corps;
	C->GetComponents<USkeletalMeshComponent>(Corps);
	for (USkeletalMeshComponent* K : Corps)
	{
		if (!K || !K->SkeletalMesh || !K->IsVisible())
		{
			continue;
		}
		const FString Nom = K->SkeletalMesh->GetName();
		for (const FString& Mot : Reglages.MotsFemmes)
		{
			if (!Mot.IsEmpty() && Nom.Contains(Mot))
			{
				return TypeFemme;
			}
		}
	}
	return TypeHomme;
}

bool ASonsMonstres::EstMort(ACharacter* C, const FSuiviMonstre& S) const
{
	if (S.Type == TypeLoup && AnimDuLoup(C).ToString().Contains(TEXT("_Mort")))
	{
		return true;
	}
	if (USkeletalMeshComponent* Corps = C->GetMesh())
	{
		if (Corps->BodyInstance.bSimulatePhysics || Corps->IsSimulatingPhysics())
		{
			return true; // poupee de chiffon
		}
	}
	bool bMort = false;
	return LireBooleen(C, { TEXT("IsDead"), TEXT("isDead"), TEXT("bIsDead"), TEXT("Dead"), TEXT("bMort") }, bMort) && bMort;
}

bool ASonsMonstres::LireOreille(FVector& Oreille) const
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return false;
	}
	if (PC->PlayerCameraManager)
	{
		Oreille = PC->PlayerCameraManager->GetCameraLocation();
		return true;
	}
	if (APawn* P = PC->GetPawn())
	{
		Oreille = P->GetActorLocation();
		return true;
	}
	return false;
}

ACharacter* ASonsMonstres::MonstreDe(AActor* Causeur, AController* Auteur) const
{
	auto Verifier = [this](AActor* A) -> ACharacter*
	{
		ACharacter* C = Cast<ACharacter>(A);
		const FSuiviMonstre* S = C ? Suivis.Find(C) : nullptr;
		return (S && S->Type != TypeAucun && !S->bMort) ? C : nullptr;
	};
	if (ACharacter* C = Verifier(Causeur))
	{
		return C;
	}
	if (Causeur)
	{
		if (ACharacter* C = Verifier(Causeur->GetOwner()))
		{
			return C;
		}
		if (ACharacter* C = Verifier(Causeur->GetInstigator()))
		{
			return C;
		}
	}
	return Auteur ? Verifier(Auteur->GetPawn()) : nullptr;
}

// ===================================================================================
//  Toutes les 0,2 s
// ===================================================================================

void ASonsMonstres::Scanner()
{
	UWorld* W = GetWorld();
	if (!W || !Reglages.bActif)
	{
		return;
	}
	const float T = W->GetTimeSeconds();
	const bool bServeur = HasAuthority();
	const bool bEcoute = GetNetMode() != NM_DedicatedServer;

	for (auto It = Suivis.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (bServeur)
	{
		LierJoueurs();
	}

	FVector Oreille = FVector::ZeroVector;
	const bool bOreille = bEcoute && LireOreille(Oreille);

	for (TActorIterator<ACharacter> It(W); It; ++It)
	{
		ACharacter* C = *It;
		if (!IsValid(C) || C->IsPendingKillPending())
		{
			continue;
		}
		FSuiviMonstre& S = Suivis.FindOrAdd(C);

		// Classement (refait de temps en temps : les marques des zombies arrivent apres leur apparition)
		if (S.Type == TypeAucun)
		{
			if (T < S.ProchaineClasse)
			{
				continue;
			}
			S.Type = Classer(C);
			S.ProchaineClasse = T + 3.f;
			if (S.Type == TypeAucun)
			{
				continue;
			}
		}
		else if (S.Type == TypeZombie && (C->Tags.Contains(MarqueBoss) || C->GetActorScale3D().Z >= 1.8f))
		{
			S.Type = TypeBoss;
		}

		if (!S.bVu)
		{
			S.bVu = true;
			S.bMort = EstMort(C, S);
			S.AnimLoup = AnimDuLoup(C);
			const FSonsTypeMonstre& Ty = Reglages.Types[S.Type];
			S.ProchainRepos = T + FMath::FRandRange(1.f, FMath::Max(1.5f, Ty.ReposMax));
			if (bServeur && !S.bLieServeur)
			{
				S.bLieServeur = true;
				C->OnTakeAnyDamage.AddUniqueDynamic(this, &ASonsMonstres::MonstreTouche);
			}
			if (Reglages.bJournal)
			{
				UE_LOG(LogTemp, Log, TEXT("[SonsMonstres] Vu : %s (%s)%s"), *C->GetName(), NomsTypes[S.Type], S.bMort ? TEXT(" deja mort") : TEXT(""));
			}
			continue;
		}
		if (S.bMort)
		{
			continue;
		}

		// --- Mort ---
		if (EstMort(C, S))
		{
			S.bMort = true;
			if (bEcoute)
			{
				Jouer(C, S, CatMort, true);
			}
			continue;
		}
		if (!bEcoute)
		{
			continue; // serveur sans ecran : il ne joue rien lui-meme
		}

		// Loin de ce joueur : on ne joue rien (mais on continue a le suivre)
		const float Echelle = FMath::Max(1.f, C->GetActorScale3D().Z);
		const bool bPres = bOreille && FVector::Dist(Oreille, C->GetActorLocation()) <= Reglages.DistanceMaxMetres * 100.f * Reglages.Types[S.Type].Portee;

		// --- Attaques ---
		if (S.Type == TypeLoup)
		{
			const FName Anim = AnimDuLoup(C);
			if (Anim != S.AnimLoup)
			{
				S.AnimLoup = Anim;
				const FString N = Anim.ToString();
				if (N.Contains(TEXT("_Croc")) || N.Contains(TEXT("_Manger")))
				{
					Jouer(C, S, CatAttaque);
					S.MorsurePrevueA = T + 0.35f;
				}
				else if (N.Contains(TEXT("_Griffe")) || N.Contains(TEXT("_Coup")) || N.Contains(TEXT("_Attaque")))
				{
					Jouer(C, S, CatAttaque);
				}
				else if (N.Contains(TEXT("_Cri")) || N.Contains(TEXT("_Muscles")))
				{
					Jouer(C, S, CatAlerte);
				}
				else if (N.Contains(TEXT("_Touche")))
				{
					Jouer(C, S, CatBlessure);
				}
			}
		}
		else if (S.Type == TypeZombie || S.Type == TypeBoss)
		{
			// (pas pour les soldats : leurs montages sont surtout des tirs)
			const bool bMontage = MontageEnCours(C);
			if (bMontage && !S.bMontage && bPres)
			{
				Jouer(C, S, CatAttaque);
				// Le coup touche un peu apres le debut du geste, si un joueur est assez pres
				APlayerController* PC = W->GetFirstPlayerController();
				APawn* Moi = PC ? PC->GetPawn() : nullptr;
				if (Moi && FVector::Dist(Moi->GetActorLocation(), C->GetActorLocation()) < 260.f * Echelle)
				{
					S.MorsurePrevueA = T + 0.4f;
				}
			}
			S.bMontage = bMontage;
		}
		if (S.MorsurePrevueA > 0.f && T >= S.MorsurePrevueA)
		{
			S.MorsurePrevueA = -1.f;
			Jouer(C, S, CatMorsure);
		}

		// --- Il se met a courir : cri ---
		const bool bCourt = C->GetVelocity().Size2D() > Reglages.VitesseCourse;
		if (bCourt && !S.bCourait && bPres && T - S.Derniers[CatAlerte] >= Reglages.AlerteToutesLesSecondes)
		{
			Jouer(C, S, CatAlerte);
		}
		S.bCourait = bCourt;

		// --- Grognement de temps en temps ---
		const FSonsTypeMonstre& Ty = Reglages.Types[S.Type];
		if (Ty.ReposMax > 0.f && T >= S.ProchainRepos)
		{
			S.ProchainRepos = T + FMath::FRandRange(Ty.ReposMin, Ty.ReposMax);
			if (bPres)
			{
				Jouer(C, S, CatRepos);
			}
		}
	}
}

void ASonsMonstres::LierJoueurs()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		APawn* P = PC ? PC->GetPawn() : nullptr;
		if (P && !JoueursLies.Contains(P))
		{
			JoueursLies.Add(P);
			P->OnTakeAnyDamage.AddUniqueDynamic(this, &ASonsMonstres::JoueurTouche);
		}
	}
	for (auto It = JoueursLies.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

// ===================================================================================
//  Degats (serveur) -> tous les PC
// ===================================================================================

void ASonsMonstres::MonstreTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur)
{
	ACharacter* C = Cast<ACharacter>(Touche);
	FSuiviMonstre* S = C ? Suivis.Find(C) : nullptr;
	if (!S || S->bMort || S->Type == TypeAucun || Degats <= 0.f || Reglages.Types[S->Type].bActif == false)
	{
		return;
	}
	// Une rafale de balles = un seul cri a la fois
	if (!PeutEnvoyer(*S, CatBlessure))
	{
		return;
	}
	if (GetNetMode() == NM_Standalone)
	{
		Jouer(C, *S, CatBlessure);
	}
	else
	{
		MulticastSon(C, CatBlessure);
	}
}

void ASonsMonstres::JoueurTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur)
{
	if (Degats <= 0.f || !Touche)
	{
		return;
	}
	ACharacter* M = MonstreDe(Causeur, Auteur);
	if (!M)
	{
		return;
	}
	// Morsure / coup seulement au corps a corps (pas pour une balle tiree de loin par un soldat)
	const float Echelle = FMath::Max(1.f, M->GetActorScale3D().Z);
	const bool bCorpsACorps = FVector::Dist(M->GetActorLocation(), Touche->GetActorLocation()) < 350.f * Echelle;
	FSuiviMonstre& S = Suivis.FindOrAdd(M);
	if ((S.Type == TypeHomme || S.Type == TypeFemme) && !bCorpsACorps)
	{
		return; // un soldat qui tire : ses tirs font deja du bruit
	}
	const bool bAttaque = PeutEnvoyer(S, CatAttaque);
	const bool bMorsure = bCorpsACorps && PeutEnvoyer(S, CatMorsure);
	if (GetNetMode() == NM_Standalone)
	{
		if (bAttaque) Jouer(M, S, CatAttaque);
		if (bMorsure) Jouer(M, S, CatMorsure);
	}
	else
	{
		if (bAttaque) MulticastSon(M, CatAttaque);
		if (bMorsure) MulticastSon(M, CatMorsure);
	}
}

void ASonsMonstres::MulticastSon_Implementation(AActor* Monstre, uint8 Categorie)
{
	if (GetNetMode() == NM_DedicatedServer || Categorie >= NombreCategories)
	{
		return;
	}
	ACharacter* C = Cast<ACharacter>(Monstre);
	if (!IsValid(C))
	{
		return;
	}
	FSuiviMonstre& S = Suivis.FindOrAdd(C);
	if (S.Type == TypeAucun)
	{
		S.Type = Classer(C);
		if (S.Type == TypeAucun)
		{
			return;
		}
	}
	if (!S.bMort)
	{
		Jouer(C, S, Categorie);
	}
}

// ===================================================================================
//  Jouer un son
// ===================================================================================

int32 ASonsMonstres::VoixActives()
{
	Voix.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& A) { return !A.IsValid() || !A->IsPlaying(); });
	return Voix.Num();
}

USoundBase* ASonsMonstres::Choisir(uint8 Type, uint8 Categorie)
{
	FListeSonsMonstre* Liste = &Reglages.Types[Type].Sons[Categorie];
	// Boss : ce qui n'est pas rempli pour lui vient des zombies
	if (Liste->Chemins.Num() == 0 && Type == TypeBoss)
	{
		Liste = &Reglages.Types[TypeZombie].Sons[Categorie];
	}
	const int32 N = Liste->Chemins.Num();
	if (N == 0)
	{
		return nullptr;
	}
	if (Liste->Charges.Num() != N)
	{
		Liste->Charges.SetNum(N);
	}
	int32 i = FMath::RandRange(0, N - 1);
	if (N > 1 && i == Liste->Dernier)
	{
		i = (i + 1) % N; // pas deux fois de suite le meme
	}
	Liste->Dernier = i;
	USoundBase* Son = Liste->Charges[i].Get();
	if (!Son)
	{
		Son = Cast<USoundBase>(Liste->Chemins[i].TryLoad());
		if (Son)
		{
			Liste->Charges[i] = Son;
			SonsGardes.AddUnique(Son);
		}
		else if (Reglages.bJournal)
		{
			UE_LOG(LogTemp, Warning, TEXT("[SonsMonstres] Impossible de charger %s"), *Liste->Chemins[i].ToString());
		}
	}
	return Son;
}

void ASonsMonstres::Jouer(ACharacter* C, FSuiviMonstre& S, uint8 Categorie, bool bPrioritaire)
{
	if (!IsValid(C) || S.Type == TypeAucun || Categorie >= NombreCategories || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FSonsTypeMonstre& Ty = Reglages.Types[S.Type];
	if (!Reglages.bActif || !Ty.bActif)
	{
		return;
	}
	const float T = GetWorld()->GetTimeSeconds();
	if (T - S.Derniers[Categorie] < Attente[Categorie])
	{
		return;
	}
	FVector Oreille;
	if (!LireOreille(Oreille) || FVector::Dist(Oreille, C->GetActorLocation()) > Reglages.DistanceMaxMetres * 100.f * Ty.Portee)
	{
		return;
	}

	const bool bVoix = Categorie != CatMorsure;
	if (bVoix)
	{
		if (S.Voix.IsValid() && S.Voix->IsPlaying())
		{
			if (Priorite[Categorie] <= S.PrioriteVoix)
			{
				return; // il est deja en train de crier quelque chose d'aussi important
			}
			S.Voix->FadeOut(0.08f, 0.f);
		}
		else if (!bPrioritaire && Categorie <= CatAlerte && VoixActives() >= Reglages.MaxVoix)
		{
			return; // trop de monstres crient deja : on garde le son propre
		}
	}

	USoundBase* Son = Choisir(S.Type, Categorie);
	if (!Son)
	{
		return;
	}
	S.Derniers[Categorie] = T;

	const float Volume = Reglages.VolumeGeneral * Ty.Volume * Reglages.Volumes[Categorie];
	if (Volume <= 0.f)
	{
		return;
	}
	const float Hauteur = (Categorie == CatMorsure ? FMath::Lerp(1.f, Ty.Hauteur, 0.5f) : Ty.Hauteur)
		* FMath::FRandRange(1.f - Reglages.Variation, 1.f + Reglages.Variation);
	const float Echelle = FMath::Max(1.f, C->GetActorScale3D().Z);
	const FVector Bouche(0.f, 0.f, Categorie == CatMorsure ? 30.f : 60.f);

	// Plus loin pour le boss et le loup-garou
	USoundAttenuation* Att = Portees.IsValidIndex(S.Type) ? Portees[S.Type] : nullptr;

	UAudioComponent* A = UGameplayStatics::SpawnSoundAttached(Son, C->GetRootComponent(), NAME_None, Bouche / Echelle,
		EAttachLocation::KeepRelativeOffset, false, Volume, Hauteur, 0.f, Att, nullptr, true);
	if (A && bVoix)
	{
		S.Voix = A;
		S.PrioriteVoix = Priorite[Categorie];
		Voix.Add(A);
	}
	if (Reglages.bJournal)
	{
		UE_LOG(LogTemp, Log, TEXT("[SonsMonstres] %s (%s) : %s -> %s"), *C->GetName(), NomsTypes[S.Type], NomsCategories[Categorie], *Son->GetName());
	}
}

// ===================================================================================
//  Console
// ===================================================================================

void ASonsMonstres::Info() const
{
	int32 Compte[NombreTypes] = {};
	int32 Morts = 0;
	for (const auto& P : Suivis)
	{
		if (P.Key.IsValid())
		{
			++Compte[P.Value.Type];
			Morts += (P.Value.Type != TypeAucun && P.Value.bMort) ? 1 : 0;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[SonsMonstres] %s, volume %.2f, distance %.0f m. Vus : %d zombies, %d boss, %d loups-garous, %d hommes, %d femmes (%d morts). Voix en cours : %d."),
		Reglages.bActif ? TEXT("ACTIF") : TEXT("ARRETE"), Reglages.VolumeGeneral, Reglages.DistanceMaxMetres,
		Compte[TypeZombie], Compte[TypeBoss], Compte[TypeLoup], Compte[TypeHomme], Compte[TypeFemme], Morts, Voix.Num());
	for (int32 t = 1; t < NombreTypes; ++t)
	{
		FString Ligne;
		for (int32 c = 0; c < NombreCategories; ++c)
		{
			Ligne += FString::Printf(TEXT(" %s=%d"), NomsCategories[c], Reglages.Types[t].Sons[c].Chemins.Num());
		}
		UE_LOG(LogTemp, Log, TEXT("[SonsMonstres]   %s (%s, hauteur %.2f) :%s"), NomsTypes[t], Reglages.Types[t].bActif ? TEXT("oui") : TEXT("non"), Reglages.Types[t].Hauteur, *Ligne);
	}
}

void ASonsMonstres::Tester(const FString& NomType)
{
	uint8 Type = TypeZombie;
	for (int32 t = 1; t < NombreTypes; ++t)
	{
		if (NomType.Equals(NomsTypes[t], ESearchCase::IgnoreCase) || (t == TypeLoup && NomType.StartsWith(TEXT("Loup"), ESearchCase::IgnoreCase)))
		{
			Type = (uint8)t;
		}
	}
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Moi = PC ? PC->GetPawn() : nullptr;
	if (!Moi || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("[SonsMonstres] Test %s : repos, cri, attaque, morsure, blessure, mort (toutes les 2 s)."), NomsTypes[Type]);
	const FSonsTypeMonstre& Ty = Reglages.Types[Type];
	const FVector Lieu = Moi->GetActorLocation() + Moi->GetActorForwardVector() * 400.f;
	for (int32 c = 0; c < NombreCategories; ++c)
	{
		USoundBase* Son = Choisir(Type, (uint8)c);
		if (!Son)
		{
			UE_LOG(LogTemp, Warning, TEXT("[SonsMonstres]   %s : aucun son."), NomsCategories[c]);
			continue;
		}
		const float Volume = Reglages.VolumeGeneral * Ty.Volume * Reglages.Volumes[c];
		const float Hauteur = Ty.Hauteur;
		TWeakObjectPtr<ASonsMonstres> Moi2(this);
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Moi2, Son, Lieu, Volume, Hauteur]()
		{
			if (Moi2.IsValid())
			{
				UGameplayStatics::PlaySoundAtLocation(Moi2.Get(), Son, Lieu, Volume, Hauteur, 0.f, nullptr);
			}
		}), 0.1f + 2.f * c, false);
	}
}
