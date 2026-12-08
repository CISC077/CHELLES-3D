// CHELLES 3D - 07/12/2026 : trottinette pilotable (voir TrottinetteChelles.h).
#include "TrottinetteChelles.h"
#include "RelaisVolVoiture.h"

#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

PRAGMA_DISABLE_DEPRECATION_WARNINGS
#include "VehicleWheel.h"
#include "WheeledVehicleMovementComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogTrottinetteChelles, Log, All);

namespace
{
	struct FReglagesTrottinette
	{
		float DistanceCamera = 420.f;  // cm
		float HauteurCamera = 180.f;   // cm
		float AngleCamera = -32.f;     // degres
		float HauteurPieds = 7.f;      // cm : dessus du plateau
		float Avance = -7.f;           // cm : milieu du plateau (vers l'avant +)
		float Cote = 0.f;              // cm : vers la droite +
		float VitesseMax = 40.f;       // km/h (0 = pas de limite)
		bool bPiloteVisible = true;
		bool bLu = false;
	};

	FReglagesTrottinette& Reglages()
	{
		static FReglagesTrottinette R;
		if (!R.bLu)
		{
			R.bLu = true;
			const FString Chemin = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesVolVoiture"), TEXT("Trottinette.txt"));
			TArray<FString> Lignes;
			if (FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
			{
				for (FString L : Lignes)
				{
					L.TrimStartAndEndInline();
					FString Cle, Valeur;
					if (L.IsEmpty() || L.StartsWith(TEXT("#")) || !L.Split(TEXT("="), &Cle, &Valeur))
					{
						continue;
					}
					Cle.TrimStartAndEndInline();
					Valeur.TrimStartAndEndInline();
					const float N = FCString::Atof(*Valeur.Replace(TEXT(","), TEXT(".")));
					auto Est = [&Cle](const TCHAR* Nom) { return Cle.Equals(Nom, ESearchCase::IgnoreCase); };
					if (Est(TEXT("DistanceCamera")))      { R.DistanceCamera = FMath::Clamp(N, 1.f, 30.f) * 100.f; }
					else if (Est(TEXT("HauteurCamera")))  { R.HauteurCamera = FMath::Clamp(N, 0.f, 10.f) * 100.f; }
					else if (Est(TEXT("AngleCamera")))    { R.AngleCamera = -FMath::Clamp(FMath::Abs(N), 0.f, 80.f); }
					else if (Est(TEXT("HauteurPieds")))   { R.HauteurPieds = FMath::Clamp(N, -100.f, 200.f); }
					else if (Est(TEXT("Avance")))         { R.Avance = FMath::Clamp(N, -200.f, 200.f); }
					else if (Est(TEXT("Cote")))           { R.Cote = FMath::Clamp(N, -200.f, 200.f); }
					else if (Est(TEXT("VitesseMax")))     { R.VitesseMax = FMath::Clamp(N, 0.f, 300.f); }
					else if (Est(TEXT("PiloteVisible")))  { R.bPiloteVisible = !(Valeur.StartsWith(TEXT("N"), ESearchCase::IgnoreCase) || Valeur == TEXT("0")); }
				}
				UE_LOG(LogTrottinetteChelles, Log, TEXT("[Trottinette] Trottinette.txt lu (camera %.0f cm, %.0f deg, vitesse max %.0f km/h)."),
					R.DistanceCamera, R.AngleCamera, R.VitesseMax);
			}
		}
		return R;
	}

	/** Milieu des roues de la Horo, au sol, dans le repere de son mesh (la ou l'habillage pose la trottinette). */
	FVector PlateauHoro(const APawn* V)
	{
		const USkeletalMeshComponent* Mesh = Cast<USkeletalMeshComponent>(V->GetRootComponent());
		const UWheeledVehicleMovementComponent* M = V->FindComponentByClass<UWheeledVehicleMovementComponent>();
		if (!Mesh || !Mesh->SkeletalMesh || !M)
		{
			return FVector::ZeroVector;
		}
		const FReferenceSkeleton& Squelette = Mesh->SkeletalMesh->RefSkeleton;
		FVector Milieu = FVector::ZeroVector;
		float Sol = 0.f;
		int32 N = 0;
		for (int32 i = 0; i < M->WheelSetups.Num(); ++i)
		{
			const int32 Os = Squelette.FindBoneIndex(M->WheelSetups[i].BoneName);
			if (Os == INDEX_NONE)
			{
				continue;
			}
			const FVector Lieu = FAnimationRuntime::GetComponentSpaceTransformRefPose(Squelette, Os).GetLocation();
			float Rayon = 0.f;
			if (M->Wheels.IsValidIndex(i) && M->Wheels[i])
			{
				Rayon = M->Wheels[i]->ShapeRadius;
			}
			else if (UClass* CR = M->WheelSetups[i].WheelClass)
			{
				Rayon = CR->GetDefaultObject<UVehicleWheel>()->ShapeRadius;
			}
			Milieu += Lieu;
			Sol += Lieu.Z - Rayon;
			++N;
		}
		if (N == 0)
		{
			return FVector::ZeroVector;
		}
		Milieu /= N;
		return FVector(Milieu.X, Milieu.Y, Sol / N);
	}

	/** Joueurs poses sur une trottinette par cette machine */
	TArray<TWeakObjectPtr<APawn>>& Poses()
	{
		static TArray<TWeakObjectPtr<APawn>> P;
		return P;
	}
}

bool TrottinetteChelles::Est(const AActor* Vehicule)
{
	return Vehicule && Vehicule->GetClass()->GetName().Contains(TEXT("Trottinette"));
}

float TrottinetteChelles::DistanceCamera() { return Reglages().DistanceCamera; }
float TrottinetteChelles::HauteurCamera()  { return Reglages().HauteurCamera; }
float TrottinetteChelles::AngleCamera()    { return Reglages().AngleCamera; }

void TrottinetteChelles::Lacher(APawn* Pieton)
{
	if (!IsValid(Pieton))
	{
		return;
	}
	Poses().Remove(Pieton);
	AActor* Parent = Pieton->GetAttachParentActor();
	if (Parent && Est(Parent))
	{
		Pieton->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Pieton->SetActorRotation(FRotator(0.f, Pieton->GetActorRotation().Yaw, 0.f));
	}
}

void TrottinetteChelles::Gerer(UWorld* Monde)
{
	if (!Monde)
	{
		return;
	}
	const FReglagesTrottinette& R = Reglages();
	TArray<APawn*> Vus;
	for (TActorIterator<ARelaisVolVoiture> It(Monde); It; ++It)
	{
		APawn* V = It->Voiture;
		ACharacter* Perso = Cast<ACharacter>(It->PietonCache);
		if (!R.bPiloteVisible || !IsValid(V) || !IsValid(Perso) || !Est(V) || !V->GetRootComponent())
		{
			continue;
		}
		Vus.Add(Perso);
		if (Perso->GetAttachParentActor() != V)
		{
			const FVector Plateau = PlateauHoro(V);
			const float DemiHauteur = Perso->GetCapsuleComponent() ? Perso->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.f;
			Perso->AttachToComponent(V->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
			Perso->SetActorRelativeLocation(Plateau + FVector(R.Avance, R.Cote, R.HauteurPieds + DemiHauteur));
			Perso->SetActorRelativeRotation(FRotator::ZeroRotator);
			Poses().AddUnique(Perso);
			UE_LOG(LogTrottinetteChelles, Log, TEXT("[Trottinette] %s debout sur %s."), *Perso->GetName(), *V->GetName());
		}
		// Le pieton est cache pendant la conduite : sur la trottinette on le voit (lui et ce qu'il porte)
		if (Perso->IsHidden())
		{
			Perso->SetActorHiddenInGame(false);
			TArray<AActor*> Attaches;
			Perso->GetAttachedActors(Attaches);
			for (AActor* A : Attaches)
			{
				if (A)
				{
					A->SetActorHiddenInGame(false);
				}
			}
		}
	}
	// Ceux qui ne sont plus en trottinette (descendus, trottinette detruite...) : on les relache
	TArray<TWeakObjectPtr<APawn>> Copie = Poses();
	for (const TWeakObjectPtr<APawn>& P : Copie)
	{
		if (!P.IsValid())
		{
			Poses().Remove(P);
		}
		else if (!Vus.Contains(P.Get()))
		{
			Lacher(P.Get());
		}
	}
}

void TrottinetteChelles::LimiterVitesse(UWorld* Monde)
{
	const float Max = Reglages().VitesseMax;
	if (!Monde || Max <= 0.f)
	{
		return;
	}
	for (TActorIterator<ARelaisVolVoiture> It(Monde); It; ++It)
	{
		APawn* V = It->Voiture;
		if (!IsValid(V) || !Est(V) || !V->IsLocallyControlled())
		{
			continue;
		}
		if (UWheeledVehicleMovementComponent* M = V->FindComponentByClass<UWheeledVehicleMovementComponent>())
		{
			const float KmH = M->GetForwardSpeed() * 0.036f;
			if (KmH > Max)
			{
				M->SetThrottleInput(0.f);
			}
			else if (KmH < -Max * 0.5f)
			{
				M->SetThrottleInput(0.f); // marche arriere plus lente
				M->SetBrakeInput(0.f);
			}
		}
	}
}
