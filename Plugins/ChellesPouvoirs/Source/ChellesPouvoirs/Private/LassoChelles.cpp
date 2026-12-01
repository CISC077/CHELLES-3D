// CHELLES 3D - Pouvoir LASSO ELECTRIQUE (VENUSIA, 01/12/2026, demande de Rachid :
// "elle a le pouvoir du lasso electrique et paralysant et elle vole")
//
// 1. Touche P : VENUSIA lance une longue corde violette pleine d'electricite la ou elle vise (30 m).
//    Si elle attrape un ennemi, un passant (ou un joueur quand le PVP est actif), la corde fait une
//    boucle autour de lui, des eclairs le traversent et il est PARALYSE 4 secondes (comme le GEL).
// 2. Le reste du temps, elle tient son lasso a la main : la corde pend et traine par terre quand
//    elle marche, et se balance sous elle quand elle vole (Pouvoirs.txt, ligne Lassos=).
// Le serveur VPS ne dessine rien (pas d'ecran) : il choisit la cible et fait les degats, c'est tout.
#include "LassoChelles.h"
#include "PouvoirsTypes.h"

#include <initializer_list>

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"

// Pas d'espace de noms anonyme : le projet compile plusieurs fichiers ensemble (unity build).
namespace ChellesLassoInterne
{
	/** Degats quand le lasso attrape (la paralysie fait le reste). */
	static constexpr float Degats = 20.f;
	/** Portee du lasso rate (cm). La cible, elle, est cherchee a 30 m comme le GEL. */
	static constexpr float PorteeRate = 2500.f;
	/** Temps pour que la corde arrive sur la cible (secondes). */
	static constexpr float TempsLancer = 0.28f;
	/** Morceaux de la corde lancee, de la boucle autour de la cible et des eclairs. */
	static constexpr int32 NbCorde = 16;
	static constexpr int32 NbBoucle = 12;
	static constexpr int32 NbEclairs = 6; // 2 eclairs de 3 morceaux
	/** Lasso tenu a la main : nombre de morceaux de corde. */
	static constexpr int32 NbPorte = 14;
	/** Plus loin que ca de la camera (cm), le lasso tenu a la main ne bouge plus (economie). */
	static constexpr float DistanceAnimee = 5000.f;

	// Couleurs de VENUSIA : violet electrique et eclairs blanc-lilas (pas de lasso dore)
	static const FLinearColor CouleurCorde(0.42f, 0.08f, 1.f);
	static const FLinearColor CouleurEclair(0.85f, 0.8f, 1.f);
	static const FLinearColor CouleurLumiere(0.55f, 0.3f, 1.f);

	static const TCHAR* CheminSonLancer = TEXT("/Game/SuperPowers/Powers/Speedster/SFX/Cue/ThrowLightning_Cue.ThrowLightning_Cue");
	static const TCHAR* CheminSonAttrape = TEXT("/Game/SuperPowers/Powers/Speedster/SFX/Cue/LightningBurst_Cue.LightningBurst_Cue");
	static const TCHAR* CheminSonSecours = TEXT("/Game/SuperPowers/Powers/Speedster/SFX/Cue/RaysProjectile_Cue.RaysProjectile_Cue");
	static const TCHAR* CheminEclairs = TEXT("/Game/SuperPowers/Powers/Speedster/Rays/Particles/P_LightningBurst.P_LightningBurst");
	static const TCHAR* CheminEtincelles = TEXT("/Game/StarterContent/Particles/P_Sparks.P_Sparks");

	static FName OsQuiFinitPar(const USkeletalMeshComponent* C, std::initializer_list<const TCHAR*> Fins)
	{
		if (!C || !C->SkeletalMesh)
		{
			return NAME_None;
		}
		for (const TCHAR* Fin : Fins)
		{
			for (int32 i = 0; i < C->GetNumBones(); ++i)
			{
				const FName Nom = C->GetBoneName(i);
				if (Nom.ToString().EndsWith(Fin, ESearchCase::IgnoreCase))
				{
					return Nom;
				}
			}
		}
		return NAME_None;
	}

	/** Le corps visible du personnage (celui pose par ChellesWraith en priorite) qui a une main droite. */
	static USkeletalMeshComponent* CorpsAvecMain(APawn* Pion, FName& OsMain)
	{
		OsMain = NAME_None;
		if (!Pion)
		{
			return nullptr;
		}
		TArray<USkeletalMeshComponent*> Corps;
		Pion->GetComponents<USkeletalMeshComponent>(Corps);
		USkeletalMeshComponent* Choix = nullptr;
		for (USkeletalMeshComponent* C : Corps)
		{
			if (!C || !C->SkeletalMesh || !C->IsVisible() || C->bHiddenInGame)
			{
				continue;
			}
			const FName Main = OsQuiFinitPar(C, { TEXT("RightHand"), TEXT("hand_r") });
			if (Main.IsNone())
			{
				continue;
			}
			const bool bWraith = C->GetName().Contains(TEXT("ChellesWraithCorps"));
			if (!Choix || bWraith)
			{
				Choix = C;
				OsMain = Main;
				if (bWraith)
				{
					break;
				}
			}
		}
		return Choix;
	}

	static void TailleDe(const APawn* P, float& Rayon, float& DemiHauteur)
	{
		Rayon = 40.f;
		DemiHauteur = 90.f;
		if (const ACharacter* Perso = Cast<ACharacter>(P))
		{
			if (const UCapsuleComponent* Capsule = Perso->GetCapsuleComponent())
			{
				Rayon = Capsule->GetScaledCapsuleRadius();
				DemiHauteur = Capsule->GetScaledCapsuleHalfHeight();
			}
		}
	}

	/** Pose un cylindre de base (100 cm de haut sur Z, 100 cm de diametre, pivot au centre) entre A et B. */
	static void Poser(UStaticMeshComponent* R, const FVector& A, const FVector& B, float Diametre)
	{
		if (!R)
		{
			return;
		}
		const FVector V = B - A;
		const float L = V.Size();
		if (L < 0.5f || Diametre <= 0.01f)
		{
			if (R->IsVisible())
			{
				R->SetVisibility(false);
			}
			return;
		}
		if (!R->IsVisible())
		{
			R->SetVisibility(true);
		}
		R->SetWorldLocationAndRotation((A + B) * 0.5f, FRotationMatrix::MakeFromZ(V / L).Rotator());
		R->SetWorldScale3D(FVector(Diametre / 100.f, Diametre / 100.f, (L + Diametre * 0.5f) / 100.f));
	}

	static void Cacher(UStaticMeshComponent* R)
	{
		if (R && R->IsVisible())
		{
			R->SetVisibility(false);
		}
	}

	/** Un decalage au hasard perpendiculaire a Axe (pour faire gresiller la corde). */
	static FVector Gresillement(const FVector& Axe, float Force)
	{
		FVector D = FMath::VRand();
		D -= Axe * FVector::DotProduct(D, Axe);
		return D * Force;
	}

	static float VolumeEffets()
	{
		float V = 1.f;
		if (GConfig)
		{
			GConfig->GetFloat(TEXT("ChellesMenu"), TEXT("VolumeEffets"), V, GGameUserSettingsIni);
		}
		return FMath::Clamp(V, 0.f, 1.f);
	}

	static void Son(UObject* Contexte, const TCHAR* Chemin, const FVector& Lieu, float Volume)
	{
		USoundBase* S = LoadObject<USoundBase>(nullptr, Chemin, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!S)
		{
			S = LoadObject<USoundBase>(nullptr, CheminSonSecours, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		const float V = VolumeEffets() * Volume;
		if (S && V > 0.f)
		{
			UGameplayStatics::PlaySoundAtLocation(Contexte, S, Lieu, V, 1.05f);
		}
	}

	static UParticleSystem* Eclairs()
	{
		UParticleSystem* P = LoadObject<UParticleSystem>(nullptr, CheminEclairs, nullptr, LOAD_NoWarn | LOAD_Quiet);
		return P ? P : LoadObject<UParticleSystem>(nullptr, CheminEtincelles, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	static UStaticMeshComponent* Morceau(AActor* Proprio, USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Mat, const TCHAR* Nom)
	{
		UStaticMeshComponent* R = NewObject<UStaticMeshComponent>(Proprio, MakeUniqueObjectName(Proprio, UStaticMeshComponent::StaticClass(), Nom));
		R->SetStaticMesh(Mesh);
		if (Mat)
		{
			R->SetMaterial(0, Mat);
		}
		R->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		R->SetGenerateOverlapEvents(false);
		R->SetCanEverAffectNavigation(false);
		R->SetCastShadow(false);
		R->bReceivesDecals = false;
		if (Parent)
		{
			R->SetupAttachment(Parent);
		}
		R->SetUsingAbsoluteLocation(true);
		R->SetUsingAbsoluteRotation(true);
		R->SetUsingAbsoluteScale(true);
		R->RegisterComponent();
		return R;
	}

	// ---------------------------------------------------------------------------------------------
	// Lasso tenu a la main (une corde simulee point par point, qui pend et traine par terre)
	// ---------------------------------------------------------------------------------------------
	struct FLassoPorte
	{
		TWeakObjectPtr<USkeletalMeshComponent> Corps;
		FName OsMain;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> Bouts; // NbPorte morceaux de corde + 1 noeud lumineux
		TArray<FVector> P;
		TArray<FVector> Avant;
		bool bInit = false;
		float ProchainFlash = 0.f;
		float FinFlash = 0.f;
		int32 BoutFlash = INDEX_NONE;
		TWeakObjectPtr<UMaterialInstanceDynamic> Mat;
		TWeakObjectPtr<UMaterialInstanceDynamic> Flash;
	};

	static TMap<TWeakObjectPtr<APawn>, FLassoPorte>& Portes()
	{
		static TMap<TWeakObjectPtr<APawn>, FLassoPorte> M;
		return M;
	}

	static void Retirer(FLassoPorte& L)
	{
		for (const TWeakObjectPtr<UStaticMeshComponent>& B : L.Bouts)
		{
			if (UStaticMeshComponent* C = B.Get())
			{
				C->DestroyComponent();
			}
		}
		L.Bouts.Reset();
	}

	static bool CorpsAvecLasso(const USkeletalMeshComponent* C)
	{
		if (!C || !C->SkeletalMesh || !C->IsVisible() || C->bHiddenInGame)
		{
			return false;
		}
		const FString Nom = C->SkeletalMesh->GetName();
		for (const FString& Mot : ChellesPouvoirs::Reglages().Lassos)
		{
			if (!Mot.IsEmpty() && Nom.Contains(Mot, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}

	static bool Poser(APawn* Pion, USkeletalMeshComponent* Corps, FLassoPorte& L)
	{
		L.OsMain = OsQuiFinitPar(Corps, { TEXT("RightHand"), TEXT("hand_r") });
		UStaticMesh* Cylindre = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (L.OsMain.IsNone() || !Cylindre || !Base)
		{
			return false;
		}
		UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Base, Pion);
		Mat->SetVectorParameterValue(TEXT("Color"), CouleurCorde * 0.75f);
		UMaterialInstanceDynamic* Flash = UMaterialInstanceDynamic::Create(Base, Pion);
		Flash->SetVectorParameterValue(TEXT("Color"), CouleurEclair);
		L.Corps = Corps;
		L.Mat = Mat;
		L.Flash = Flash;
		L.Bouts.Reset();
		for (int32 i = 0; i < NbPorte; ++i)
		{
			L.Bouts.Add(Morceau(Pion, Corps, Cylindre, Mat, TEXT("ChellesLasso")));
		}
		// Le noeud lumineux dans la main (garde aussi la matiere des flashs en vie)
		L.Bouts.Add(Morceau(Pion, Corps, Cylindre, Flash, TEXT("ChellesLassoNoeud")));
		L.bInit = false;
		UE_LOG(LogTemp, Log, TEXT("[Pouvoirs] Lasso electrique pose dans la main de %s (%s)."), *Pion->GetName(), *GetNameSafe(Corps->SkeletalMesh));
		return true;
	}

	static void Simuler(APawn* Pion, FLassoPorte& L, float DeltaSeconds, float Heure, bool bVisible)
	{
		USkeletalMeshComponent* Corps = L.Corps.Get();
		if (!Corps || L.Bouts.Num() != NbPorte + 1)
		{
			return;
		}
		for (const TWeakObjectPtr<UStaticMeshComponent>& B : L.Bouts)
		{
			if (UStaticMeshComponent* C = B.Get())
			{
				if (C->IsVisible() != bVisible)
				{
					C->SetVisibility(bVisible);
				}
			}
		}
		if (!bVisible)
		{
			L.bInit = false; // il repartira bien pendu a la main
			return;
		}
		float Rayon, DemiHauteur;
		TailleDe(Pion, Rayon, DemiHauteur);
		const float Longueur = FMath::Clamp(DemiHauteur * 2.3f, 120.f, 260.f);
		const float Pas = Longueur / NbPorte;
		const FVector Main = Corps->GetBoneLocation(L.OsMain);
		const ACharacter* Perso = Cast<ACharacter>(Pion);
		const UCharacterMovementComponent* Mouv = Perso ? Perso->GetCharacterMovement() : nullptr;
		const bool bAuSol = Mouv && (Mouv->MovementMode == MOVE_Walking || Mouv->MovementMode == MOVE_NavWalking);
		const float Sol = Pion->GetActorLocation().Z - DemiHauteur + 1.2f;

		if (!L.bInit || L.P.Num() != NbPorte + 1 || FVector::DistSquared(L.P[0], Main) > FMath::Square(400.f))
		{
			// Depart : la corde tombe de la main, le reste est pose par terre derriere elle
			L.P.SetNum(NbPorte + 1);
			const FVector Arriere = -Pion->GetActorForwardVector();
			FVector Point = Main;
			for (int32 i = 0; i <= NbPorte; ++i)
			{
				L.P[i] = Point;
				Point = (bAuSol && Point.Z - Pas < Sol) ? FVector(Point.X, Point.Y, Sol) + Arriere * Pas : Point - FVector(0.f, 0.f, Pas);
			}
			L.Avant = L.P;
			L.bInit = true;
		}

		// Physique simple (Verlet) : pesanteur, un peu d'amortissement, frottement au sol
		const float Dt = FMath::Clamp(DeltaSeconds, 1.f / 120.f, 1.f / 30.f);
		const FVector Pesanteur(0.f, 0.f, -980.f * Dt * Dt);
		L.P[0] = Main;
		L.Avant[0] = Main;
		for (int32 i = 1; i <= NbPorte; ++i)
		{
			FVector Vitesse = (L.P[i] - L.Avant[i]) * 0.97f;
			if (bAuSol && L.P[i].Z <= Sol + 0.5f)
			{
				Vitesse.X *= 0.55f; // la corde frotte par terre
				Vitesse.Y *= 0.55f;
			}
			L.Avant[i] = L.P[i];
			L.P[i] += Vitesse + Pesanteur;
		}
		for (int32 Passe = 0; Passe < 6; ++Passe)
		{
			for (int32 i = 0; i < NbPorte; ++i)
			{
				const FVector D = L.P[i + 1] - L.P[i];
				const float Lg = D.Size();
				if (Lg < KINDA_SMALL_NUMBER)
				{
					continue;
				}
				const FVector Corr = D * ((Lg - Pas) / Lg);
				if (i == 0)
				{
					L.P[1] -= Corr; // la main ne bouge pas
				}
				else
				{
					L.P[i] += Corr * 0.5f;
					L.P[i + 1] -= Corr * 0.5f;
				}
			}
			if (bAuSol)
			{
				for (int32 i = 1; i <= NbPorte; ++i)
				{
					L.P[i].Z = FMath::Max(L.P[i].Z, Sol);
				}
			}
		}

		// Un eclair parcourt la corde de temps en temps
		if (Heure >= L.ProchainFlash)
		{
			L.ProchainFlash = Heure + FMath::FRandRange(0.7f, 2.2f);
			L.FinFlash = Heure + 0.07f;
			L.BoutFlash = FMath::RandRange(0, NbPorte - 1);
		}
		const float Epaisseur = FMath::Clamp(DemiHauteur / 90.f, 0.6f, 2.f) * 1.5f;
		for (int32 i = 0; i < NbPorte; ++i)
		{
			UStaticMeshComponent* C = L.Bouts[i].Get();
			if (!C)
			{
				continue;
			}
			const bool bFlash = Heure < L.FinFlash && FMath::Abs(i - L.BoutFlash) <= 1;
			UMaterialInterface* Voulu = bFlash ? static_cast<UMaterialInterface*>(L.Flash.Get()) : static_cast<UMaterialInterface*>(L.Mat.Get());
			if (Voulu && C->GetMaterial(0) != Voulu)
			{
				C->SetMaterial(0, Voulu);
			}
			Poser(C, L.P[i], L.P[i + 1], bFlash ? Epaisseur * 1.6f : Epaisseur);
		}
		// Noeud dans la main
		const FVector Sens = (L.P[1] - L.P[0]).GetSafeNormal();
		Poser(L.Bouts[NbPorte].Get(), Main - Sens * 3.f, Main + Sens * 5.f, Epaisseur * 2.4f);
	}
}

// =================================================================================================
// Lasso lance (pouvoir, touche P)
// =================================================================================================

ALassoChelles::ALassoChelles()
{
	bReplicates = true;
	SetReplicateMovement(false);
	InitialLifeSpan = 5.f;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

void ALassoChelles::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALassoChelles, Tireur);
	DOREPLIFETIME(ALassoChelles, Cible);
	DOREPLIFETIME(ALassoChelles, Fin);
	DOREPLIFETIME(ALassoChelles, Duree);
}

FVector ALassoChelles::MainDe(APawn* Pion)
{
	using namespace ChellesLassoInterne;
	if (!Pion)
	{
		return FVector::ZeroVector;
	}
	FName Os;
	if (USkeletalMeshComponent* Corps = CorpsAvecMain(Pion, Os))
	{
		return Corps->GetBoneLocation(Os);
	}
	return Pion->GetActorLocation() + Pion->GetActorForwardVector() * 30.f + Pion->GetActorRightVector() * 20.f + FVector(0.f, 0.f, 20.f);
}

void ALassoChelles::Lancer(APawn* Pion, APawn* Attrape, const FVector& Origine, const FVector& Direction, float DureeParalysie)
{
	using namespace ChellesLassoInterne;
	UWorld* W = Pion ? Pion->GetWorld() : nullptr;
	if (!W)
	{
		return;
	}
	FVector PointFin;
	if (IsValid(Attrape))
	{
		PointFin = Attrape->GetActorLocation();
		const FVector Sens = (PointFin - Pion->GetActorLocation()).GetSafeNormal();
		FHitResult Coup(Attrape, nullptr, PointFin, -Sens);
		Coup.ImpactPoint = PointFin;
		UGameplayStatics::ApplyPointDamage(Attrape, Degats, Sens, Coup, Pion->GetController(), Pion, UDamageType::StaticClass());
	}
	else
	{
		Attrape = nullptr;
		FCollisionQueryParams Requete(SCENE_QUERY_STAT(LassoTrace), false, Pion);
		TArray<AActor*> Attaches;
		Pion->GetAttachedActors(Attaches);
		Requete.AddIgnoredActors(Attaches);
		PointFin = Origine + Direction * PorteeRate;
		FHitResult Impact;
		if (W->LineTraceSingleByChannel(Impact, Origine, PointFin, ECC_Visibility, Requete))
		{
			PointFin = Impact.ImpactPoint;
		}
	}
	const float Temps = Attrape ? FMath::Max(0.5f, DureeParalysie) : 0.8f;
	ALassoChelles* Acteur = W->SpawnActorDeferred<ALassoChelles>(ALassoChelles::StaticClass(),
		FTransform(PointFin), Pion, Pion, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Acteur)
	{
		Acteur->Tireur = Pion;
		Acteur->Cible = Attrape;
		Acteur->Fin = PointFin;
		Acteur->Duree = Temps;
		Acteur->InitialLifeSpan = Temps + 0.4f;
		UGameplayStatics::FinishSpawningActor(Acteur, FTransform(PointFin));
	}
	UE_LOG(LogTemp, Log, TEXT("[Pouvoirs] LASSO ELECTRIQUE de %s : %s."), *Pion->GetName(),
		Attrape ? *FString::Printf(TEXT("%s paralyse %.0f s"), *Attrape->GetName(), Temps) : TEXT("rate"));
}

void ALassoChelles::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false); // le serveur VPS ne dessine rien
		return;
	}
	Preparer();
}

UStaticMeshComponent* ALassoChelles::NouveauMorceau()
{
	UStaticMesh* Cylindre = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!Cylindre)
	{
		return nullptr;
	}
	UStaticMeshComponent* R = ChellesLassoInterne::Morceau(this, RootComponent, Cylindre, Violet, TEXT("Corde"));
	R->SetVisibility(false);
	Morceaux.Add(R);
	return R;
}

void ALassoChelles::Preparer()
{
	using namespace ChellesLassoInterne;
	if (bPret)
	{
		return;
	}
	bPret = true;
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		Violet = UMaterialInstanceDynamic::Create(Base, this);
		Violet->SetVectorParameterValue(TEXT("Color"), CouleurCorde);
		Blanc = UMaterialInstanceDynamic::Create(Base, this);
		Blanc->SetVectorParameterValue(TEXT("Color"), CouleurEclair);
	}
	for (int32 i = 0; i < NbCorde + NbBoucle + NbEclairs; ++i)
	{
		if (!NouveauMorceau())
		{
			break;
		}
	}
	LumiereMain = NewObject<UPointLightComponent>(this);
	LumiereMain->SetupAttachment(RootComponent);
	LumiereMain->SetUsingAbsoluteLocation(true);
	LumiereMain->SetLightColor(CouleurLumiere);
	LumiereMain->SetIntensity(2500.f);
	LumiereMain->SetAttenuationRadius(200.f);
	LumiereMain->SetCastShadows(false);
	LumiereMain->RegisterComponent();

	LumiereCible = NewObject<UPointLightComponent>(this);
	LumiereCible->SetupAttachment(RootComponent);
	LumiereCible->SetUsingAbsoluteLocation(true);
	LumiereCible->SetLightColor(CouleurLumiere);
	LumiereCible->SetIntensity(0.f);
	LumiereCible->SetAttenuationRadius(420.f);
	LumiereCible->SetCastShadows(false);
	LumiereCible->RegisterComponent();

	Son(this, CheminSonLancer, Tireur ? Tireur->GetActorLocation() : FVector(Fin), 0.7f);
	Placer();
}

void ALassoChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bPret)
	{
		return;
	}
	Age += DeltaSeconds;
	if (Age >= Duree)
	{
		SetActorTickEnabled(false);
		for (UStaticMeshComponent* R : Morceaux)
		{
			ChellesLassoInterne::Cacher(R);
		}
		if (LumiereMain)
		{
			LumiereMain->SetVisibility(false);
		}
		if (LumiereCible)
		{
			LumiereCible->SetVisibility(false);
		}
		return;
	}
	Placer();
}

void ALassoChelles::Placer()
{
	using namespace ChellesLassoInterne;
	if (!Tireur || Morceaux.Num() < NbCorde + NbBoucle + NbEclairs)
	{
		return;
	}
	const FVector Main = MainDe(Tireur);
	const bool bAttrape = IsValid(Cible);
	const FVector Haut = FVector::UpVector;

	float Rayon = 40.f, DemiHauteur = 90.f;
	FVector Centre = Fin;
	FVector VersMain = Main - Centre;
	if (bAttrape)
	{
		TailleDe(Cible, Rayon, DemiHauteur);
		Centre = Cible->GetActorLocation() + Haut * (0.1f * DemiHauteur); // a la taille
		VersMain = Main - Centre;
	}
	VersMain.Z = 0.f;
	if (!VersMain.Normalize())
	{
		VersMain = FVector::ForwardVector;
	}

	// Avancee de la corde : elle part, arrive sur la cible, puis revient a la main a la fin
	const float Avance = FMath::Clamp(Age / TempsLancer, 0.f, 1.f);
	const float Retour = FMath::Clamp((Duree - Age) / 0.25f, 0.f, 1.f);
	const float Sortie = FMath::Min(Avance, Retour);
	const float Serrage = bAttrape ? FMath::Clamp((Age - TempsLancer) / 0.18f, 0.f, 1.f) : 0.f;
	const float RayonBoucle = (Rayon + 6.f) * FMath::Lerp(1.8f, 1.f, Serrage) * FMath::Lerp(1.5f, 1.f, Retour);
	const FVector Accroche = bAttrape ? Centre + VersMain * RayonBoucle : FVector(Fin);
	const float Distance = FVector::Dist(Main, Accroche);
	const FVector Bout = FMath::Lerp(Main, Accroche, Sortie);
	// Pendant le lancer la corde fait un arc ; ensuite elle pend un peu puis se tend
	const float Arc = (Avance < 1.f) ? FMath::Sin(PI * Avance) * 0.12f * Distance : 0.f;
	const float Pend = Distance * Sortie * FMath::Lerp(0.09f, 0.025f, Serrage);
	const FVector Axe = (Bout - Main).GetSafeNormal();
	const float Agitation = bAttrape && Serrage > 0.f ? 2.6f : 1.4f;

	// Nouveaux eclairs et nouvelles couleurs toutes les 0,06 s (gresillement)
	const bool bNouvelEclair = Age >= ProchainEclair;
	if (bNouvelEclair)
	{
		ProchainEclair = Age + 0.06f;
		for (int32 i = 0; i < NbCorde + NbBoucle; ++i)
		{
			UMaterialInterface* Voulu = (FMath::FRand() < 0.16f) ? Blanc : Violet;
			if (Voulu && Morceaux[i] && Morceaux[i]->GetMaterial(0) != Voulu)
			{
				Morceaux[i]->SetMaterial(0, Voulu);
			}
		}
		Zigzags.Reset();
		if (bAttrape)
		{
			for (int32 E = 0; E < NbEclairs / 3; ++E)
			{
				const float Angle = FMath::FRandRange(0.f, 2.f * PI);
				const FVector Depart = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * RayonBoucle;
				const FVector Arrivee = FVector(FMath::FRandRange(-0.5f, 0.5f) * Rayon, FMath::FRandRange(-0.5f, 0.5f) * Rayon,
					FMath::FRandRange(-0.9f, 0.9f) * DemiHauteur);
				Zigzags.Add(Depart);
				Zigzags.Add(FMath::Lerp(Depart, Arrivee, 0.33f) + FMath::VRand() * 14.f);
				Zigzags.Add(FMath::Lerp(Depart, Arrivee, 0.66f) + FMath::VRand() * 14.f);
				Zigzags.Add(Arrivee);
			}
		}
		// Etincelles sur la cible
		if (bAttrape && Serrage > 0.f && Age >= ProchaineEtincelle && Retour > 0.5f)
		{
			ProchaineEtincelle = Age + 0.4f;
			if (UParticleSystem* P = Eclairs())
			{
				const float Angle = FMath::FRandRange(0.f, 2.f * PI);
				UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), P,
					Centre + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * RayonBoucle, FRotator::ZeroRotator, FVector(0.35f));
			}
		}
	}
	if (bAttrape && Serrage > 0.f && !bSonAttrape)
	{
		bSonAttrape = true;
		Son(this, CheminSonAttrape, Centre, 0.8f);
	}

	// 1. La corde, de la main au bout
	FVector Precedent = Main;
	for (int32 i = 1; i <= NbCorde; ++i)
	{
		const float S = float(i) / float(NbCorde);
		FVector Point = FMath::Lerp(Main, Bout, S) + Haut * (Arc * FMath::Sin(PI * S) - Pend * 4.f * S * (1.f - S));
		if (i < NbCorde)
		{
			Point += Gresillement(Axe, Agitation * FMath::Sin(PI * S));
		}
		Poser(Morceaux[i - 1], Precedent, Point, 1.8f);
		Precedent = Point;
	}

	// 2. La boucle autour de la cible
	const bool bBoucle = bAttrape && Avance >= 1.f && Retour > 0.f;
	const float AngleDepart = FMath::Atan2(VersMain.Y, VersMain.X);
	FVector PrecedentBoucle = Accroche;
	for (int32 i = 1; i <= NbBoucle; ++i)
	{
		UStaticMeshComponent* R = Morceaux[NbCorde + i - 1];
		if (!bBoucle)
		{
			Cacher(R);
			continue;
		}
		const float A = AngleDepart + 2.f * PI * float(i) / float(NbBoucle);
		FVector Point = Centre + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * RayonBoucle
			+ Haut * (FMath::Sin(A * 2.f + Age * 9.f) * 2.f) + FMath::VRand() * (0.8f * Serrage);
		if (i == NbBoucle)
		{
			Point = Accroche;
		}
		Poser(R, PrecedentBoucle, Point, 2.f);
		PrecedentBoucle = Point;
	}

	// 3. Les eclairs qui traversent la cible
	for (int32 i = 0; i < NbEclairs; ++i)
	{
		UStaticMeshComponent* R = Morceaux[NbCorde + NbBoucle + i];
		const int32 Bolt = i / 3;
		const int32 Seg = i % 3;
		const int32 Index = Bolt * 4 + Seg;
		if (!bBoucle || Serrage <= 0.f || Retour < 0.3f || Zigzags.Num() <= Index + 1)
		{
			Cacher(R);
			continue;
		}
		if (R->GetMaterial(0) != Blanc && Blanc)
		{
			R->SetMaterial(0, Blanc);
		}
		Poser(R, Centre + Zigzags[Index], Centre + Zigzags[Index + 1], 0.9f);
	}

	// 4. Lumieres violettes (main et cible) qui clignotent
	const float Clignote = 0.6f + 0.4f * FMath::FRand();
	if (LumiereMain)
	{
		LumiereMain->SetWorldLocation(Main);
		LumiereMain->SetIntensity(2500.f * Sortie * Clignote);
	}
	if (LumiereCible)
	{
		LumiereCible->SetWorldLocation(bAttrape ? Centre : Bout);
		LumiereCible->SetIntensity((bAttrape ? 9000.f * Serrage : 3000.f * Sortie) * Retour * Clignote);
	}
}

// =================================================================================================
// Lasso tenu a la main (vu sur chaque machine, jamais sur le serveur VPS)
// =================================================================================================

void ALassoChelles::SuivreLassosPortes(UWorld* W, float DeltaSeconds)
{
	using namespace ChellesLassoInterne;
	if (!W || W->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	static TWeakObjectPtr<UWorld> MondeVu;
	static float ProchaineRecherche = 0.f;
	TMap<TWeakObjectPtr<APawn>, FLassoPorte>& Liste = Portes();
	if (MondeVu.Get() != W)
	{
		// Nouvelle partie (ou nouveau niveau) : on repart de zero
		for (auto& Paire : Liste)
		{
			Retirer(Paire.Value);
		}
		Liste.Reset();
		MondeVu = W;
		ProchaineRecherche = 0.f;
	}
	const float Heure = W->GetRealTimeSeconds();

	// Toutes les 0,5 s : qui tient un lasso ? (le corps peut changer : touche K, lobby, CAMELEON...)
	if (Heure >= ProchaineRecherche)
	{
		ProchaineRecherche = Heure + 0.5f;
		TSet<APawn*> Vus;
		if (ChellesPouvoirs::Reglages().Lassos.Num() > 0)
		{
			for (TActorIterator<ACharacter> It(W); It; ++It)
			{
				ACharacter* Perso = *It;
				if (!Perso || Perso->IsPendingKill())
				{
					continue;
				}
				TArray<USkeletalMeshComponent*> Corps;
				Perso->GetComponents<USkeletalMeshComponent>(Corps);
				USkeletalMeshComponent* Trouve = nullptr;
				for (USkeletalMeshComponent* C : Corps)
				{
					if (CorpsAvecLasso(C))
					{
						Trouve = C;
						break;
					}
				}
				if (!Trouve)
				{
					continue;
				}
				Vus.Add(Perso);
				FLassoPorte* Existant = Liste.Find(Perso);
				if (Existant && Existant->Corps.Get() == Trouve)
				{
					continue;
				}
				if (Existant)
				{
					Retirer(*Existant);
					Liste.Remove(Perso);
				}
				FLassoPorte Nouveau;
				if (Poser(Perso, Trouve, Nouveau))
				{
					Liste.Add(Perso, Nouveau);
				}
			}
		}
		for (auto It = Liste.CreateIterator(); It; ++It)
		{
			APawn* Pion = It.Key().Get();
			if (!Pion || !Vus.Contains(Pion))
			{
				Retirer(It.Value());
				It.RemoveCurrent();
			}
		}
	}
	if (Liste.Num() == 0)
	{
		return;
	}

	// Pendant le pouvoir, la corde est lancee : celle de la main est cachee
	TSet<APawn*> EnTrainDeLancer;
	for (TActorIterator<ALassoChelles> It(W); It; ++It)
	{
		if (It->Tireur && It->IsActorTickEnabled())
		{
			EnTrainDeLancer.Add(It->Tireur);
		}
	}
	FVector Camera = FVector::ZeroVector;
	bool bCamera = false;
	if (APlayerController* PC = W->GetFirstPlayerController())
	{
		FRotator Rot;
		PC->GetPlayerViewPoint(Camera, Rot);
		bCamera = true;
	}
	for (auto It = Liste.CreateIterator(); It; ++It)
	{
		APawn* Pion = It.Key().Get();
		if (!Pion)
		{
			continue;
		}
		USkeletalMeshComponent* Corps = It.Value().Corps.Get();
		const bool bVisible = Corps && Corps->IsVisible() && !Corps->bHiddenInGame && !Pion->IsHidden()
			&& !EnTrainDeLancer.Contains(Pion);
		if (bVisible && bCamera && FVector::DistSquared(Pion->GetActorLocation(), Camera) > FMath::Square(DistanceAnimee))
		{
			continue; // trop loin : on ne recalcule pas
		}
		Simuler(Pion, It.Value(), DeltaSeconds, Heure, bVisible);
	}
}
