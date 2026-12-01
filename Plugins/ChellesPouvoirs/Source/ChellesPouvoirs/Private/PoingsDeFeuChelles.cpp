// CHELLES 3D - POINGS DE FEU (VIPER, 01/12/2026) : voir PoingsDeFeuChelles.h
#include "PoingsDeFeuChelles.h"
#include "BouleDeFeuChelles.h"
#include "PouvoirsTypes.h"

#include <initializer_list>

#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"

// Pas d'espace de noms anonyme : le projet compile plusieurs fichiers ensemble (unity build).
namespace ChellesPoingsInterne
{
	/** Flammes du Starter Content (deja utilisees par la boule de feu). */
	static const TCHAR* CheminFlammes = TEXT("/Game/StarterContent/Particles/P_Fire.P_Fire");
	/** Attente entre la boule du poing droit et celle du poing gauche. */
	static constexpr float DelaiPoingGauche = 0.18f;
	/** Portee de la visee (cm) pour savoir ou les boules doivent converger. */
	static constexpr float PorteeVisee = 8000.f;
	/** Au-dela, on ne fait pas bruler les poings (economie). */
	static constexpr float DistanceVue = 6000.f;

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

	static bool CorpsDeFeu(const USkeletalMeshComponent* C)
	{
		if (!C || !C->SkeletalMesh)
		{
			return false;
		}
		// Le serveur VPS n'affiche rien : la visibilite n'y veut rien dire, on regarde seulement le nom du corps
		if (C->GetNetMode() != NM_DedicatedServer && (!C->IsVisible() || C->bHiddenInGame))
		{
			return false;
		}
		const FString Nom = C->SkeletalMesh->GetName();
		for (const FString& Mot : ChellesPouvoirs::Reglages().PoingsDeFeu)
		{
			if (!Mot.IsEmpty() && Nom.Contains(Mot, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}

	static USkeletalMeshComponent* CorpsDe(APawn* Pion)
	{
		if (!Pion || ChellesPouvoirs::Reglages().PoingsDeFeu.Num() == 0)
		{
			return nullptr;
		}
		TArray<USkeletalMeshComponent*> Corps;
		Pion->GetComponents<USkeletalMeshComponent>(Corps);
		for (USkeletalMeshComponent* C : Corps)
		{
			if (CorpsDeFeu(C))
			{
				return C;
			}
		}
		return nullptr;
	}

	/**
	 * Position d'un poing. Sur le serveur VPS les os ne bougent pas (pas d'animation sans ecran) :
	 * on prend alors un point devant l'epaule, a droite ou a gauche.
	 */
	static FVector Poing(APawn* Pion, USkeletalMeshComponent* Corps, bool bGauche, const FVector& Direction)
	{
		if (Corps && Pion->GetNetMode() != NM_DedicatedServer)
		{
			const FName Os = bGauche ? OsQuiFinitPar(Corps, { TEXT("LeftHand"), TEXT("hand_l") })
				: OsQuiFinitPar(Corps, { TEXT("RightHand"), TEXT("hand_r") });
			if (!Os.IsNone())
			{
				const FVector Main = Corps->GetBoneLocation(Os);
				// Os trop loin (pose de reference, corps cache...) : on ne s'y fie pas
				if (FVector::DistSquared(Main, Pion->GetActorLocation()) < FMath::Square(160.f))
				{
					return Main;
				}
			}
		}
		FVector Avant = Direction;
		Avant.Z = 0.f;
		if (!Avant.Normalize())
		{
			Avant = Pion->GetActorForwardVector();
		}
		const FVector Droite = FVector::CrossProduct(FVector::UpVector, Avant).GetSafeNormal();
		return Pion->GetActorLocation() + Avant * 45.f + Droite * (bGauche ? -24.f : 24.f) + FVector(0.f, 0.f, 40.f);
	}

	static void TirerDuPoing(APawn* Pion, bool bGauche, const FVector& Origine, const FVector& Direction, bool bToucherJoueurs)
	{
		UWorld* W = Pion ? Pion->GetWorld() : nullptr;
		if (!W || Pion->IsPendingKill())
		{
			return;
		}
		// Ou vise la camera ? Les deux boules partent des poings et vont vers ce point.
		FCollisionQueryParams Requete(SCENE_QUERY_STAT(PoingsDeFeuVisee), false, Pion);
		TArray<AActor*> Attaches;
		Pion->GetAttachedActors(Attaches);
		Requete.AddIgnoredActors(Attaches);
		FHitResult Impact;
		FVector Cible = Origine + Direction * PorteeVisee;
		if (W->LineTraceSingleByChannel(Impact, Origine, Cible, ECC_Visibility, Requete) && Impact.bBlockingHit)
		{
			Cible = Impact.ImpactPoint;
		}
		const FVector Main = Poing(Pion, CorpsDe(Pion), bGauche, Direction);
		FVector Sens = Cible - Main;
		if (Sens.SizeSquared() < FMath::Square(150.f) || FVector::DotProduct(Sens.GetSafeNormal(), Direction) < 0.2f)
		{
			Sens = Direction; // cible collee au perso ou derriere : tout droit
		}
		Sens.Normalize();

		FActorSpawnParameters Params;
		Params.Owner = Pion;
		Params.Instigator = Pion;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ABouleDeFeuChelles* Boule = W->SpawnActor<ABouleDeFeuChelles>(ABouleDeFeuChelles::StaticClass(),
			Main + Sens * 35.f, Sens.Rotation(), Params))
		{
			Boule->bToucherJoueurs = bToucherJoueurs;
		}
	}

	/** Flammes posees sur les deux poings d'un personnage (chaque machine). */
	struct FPoingsPoses
	{
		TWeakObjectPtr<USkeletalMeshComponent> Corps;
		TArray<TWeakObjectPtr<UParticleSystemComponent>> Flammes;
		TArray<TWeakObjectPtr<UPointLightComponent>> Lueurs;
	};

	static TMap<TWeakObjectPtr<APawn>, FPoingsPoses>& Poses()
	{
		static TMap<TWeakObjectPtr<APawn>, FPoingsPoses> Liste;
		return Liste;
	}

	static void Retirer(FPoingsPoses& P)
	{
		for (auto& F : P.Flammes)
		{
			if (UParticleSystemComponent* C = F.Get())
			{
				C->DestroyComponent();
			}
		}
		for (auto& L : P.Lueurs)
		{
			if (UPointLightComponent* C = L.Get())
			{
				C->DestroyComponent();
			}
		}
		P.Flammes.Reset();
		P.Lueurs.Reset();
	}

	static bool Poser(APawn* Pion, USkeletalMeshComponent* Corps, FPoingsPoses& P)
	{
		P.Corps = Corps;
		UParticleSystem* Feu = LoadObject<UParticleSystem>(nullptr, CheminFlammes, nullptr, LOAD_NoWarn | LOAD_Quiet);
		const FName Os[2] =
		{
			OsQuiFinitPar(Corps, { TEXT("RightHand"), TEXT("hand_r") }),
			OsQuiFinitPar(Corps, { TEXT("LeftHand"), TEXT("hand_l") })
		};
		bool bPose = false;
		for (const FName& Main : Os)
		{
			if (Main.IsNone())
			{
				continue;
			}
			if (Feu)
			{
				if (UParticleSystemComponent* F = UGameplayStatics::SpawnEmitterAttached(Feu, Corps, Main, FVector::ZeroVector,
					FRotator::ZeroRotator, FVector(0.09f), EAttachLocation::SnapToTarget, false))
				{
					F->SetCastShadow(false);
					P.Flammes.Add(F);
				}
			}
			UPointLightComponent* Lueur = NewObject<UPointLightComponent>(Pion);
			Lueur->SetCastShadows(false);
			Lueur->SetIntensity(1800.f);
			Lueur->SetLightColor(FLinearColor(1.f, 0.38f, 0.06f));
			Lueur->SetAttenuationRadius(160.f);
			Lueur->SetupAttachment(Corps, Main);
			Lueur->RegisterComponent();
			P.Lueurs.Add(Lueur);
			bPose = true;
		}
		return bPose;
	}
}

bool FPoingsDeFeuChelles::APoingsDeFeu(APawn* Pion)
{
	return ChellesPoingsInterne::CorpsDe(Pion) != nullptr;
}

bool FPoingsDeFeuChelles::Lancer(APawn* Pion, const FVector& Origine, const FVector& Direction, bool bToucherJoueurs)
{
	using namespace ChellesPoingsInterne;
	UWorld* W = Pion ? Pion->GetWorld() : nullptr;
	if (!W)
	{
		return false;
	}
	TirerDuPoing(Pion, false, Origine, Direction, bToucherJoueurs); // poing droit
	TWeakObjectPtr<APawn> Faible(Pion);
	FTimerHandle Attente;
	FTimerDelegate Gauche = FTimerDelegate::CreateLambda([Faible, Origine, Direction, bToucherJoueurs]()
	{
		if (APawn* P = Faible.Get())
		{
			// Meme visee que le poing droit : les deux boules arrivent au meme endroit
			TirerDuPoing(P, true, Origine, Direction, bToucherJoueurs);
		}
	});
	W->GetTimerManager().SetTimer(Attente, Gauche, DelaiPoingGauche, false);
	return true;
}

void FPoingsDeFeuChelles::SuivrePoings(UWorld* W, float DeltaSeconds)
{
	using namespace ChellesPoingsInterne;
	if (!W || W->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	static TWeakObjectPtr<UWorld> MondeVu;
	static float ProchaineRecherche = 0.f;
	TMap<TWeakObjectPtr<APawn>, FPoingsPoses>& Liste = Poses();
	if (MondeVu.Get() != W)
	{
		for (auto& Paire : Liste)
		{
			Retirer(Paire.Value);
		}
		Liste.Reset();
		MondeVu = W;
		ProchaineRecherche = 0.f;
	}
	const float Heure = W->GetRealTimeSeconds();
	if (Heure < ProchaineRecherche)
	{
		return;
	}
	ProchaineRecherche = Heure + 0.5f;

	FVector Camera = FVector::ZeroVector;
	bool bCamera = false;
	if (APlayerController* PC = W->GetFirstPlayerController())
	{
		FRotator Rot;
		PC->GetPlayerViewPoint(Camera, Rot);
		bCamera = true;
	}

	// Qui a les poings de feu ? (le corps peut changer : lobby, touche K, CAMELEON...)
	TSet<APawn*> Vus;
	if (ChellesPouvoirs::Reglages().PoingsDeFeu.Num() > 0)
	{
		for (TActorIterator<ACharacter> It(W); It; ++It)
		{
			ACharacter* Perso = *It;
			if (!Perso || Perso->IsPendingKill() || Perso->IsHidden())
			{
				continue;
			}
			if (bCamera && FVector::DistSquared(Perso->GetActorLocation(), Camera) > FMath::Square(DistanceVue))
			{
				continue; // trop loin : on eteint
			}
			USkeletalMeshComponent* Corps = CorpsDe(Perso);
			if (!Corps)
			{
				continue;
			}
			Vus.Add(Perso);
			FPoingsPoses* Existant = Liste.Find(Perso);
			if (Existant && Existant->Corps.Get() == Corps)
			{
				continue;
			}
			if (Existant)
			{
				Retirer(*Existant);
				Liste.Remove(Perso);
			}
			FPoingsPoses Nouveau;
			if (Poser(Perso, Corps, Nouveau))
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
