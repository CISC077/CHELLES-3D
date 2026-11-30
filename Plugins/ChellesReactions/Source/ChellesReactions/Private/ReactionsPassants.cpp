// CHELLES 3D - Reactions aux tirs : les PASSANTS (blesse -> tombe -> se releve en colere, jamais mort)
#include "ReactionsChelles.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "PhysicsEngine/PhysicsAsset.h"

namespace
{
	constexpr float ReactionsDureeBascule = 0.35f; // chute "animee" quand le personnage n'a pas de physique
	constexpr float ReactionsDureeRelever = 0.9f;
	constexpr float ReactionsDureeRegard = 1.5f;   // il fixe le tireur avant de repartir

	const FString& ReactionsHasard(const TArray<FString>& Liste, const FString& Defaut)
	{
		return Liste.Num() > 0 ? Liste[FMath::RandRange(0, Liste.Num() - 1)] : Defaut;
	}

	/** Position d'un os parmi plusieurs noms possibles (les packs ne nomment pas leurs os pareil). */
	bool ReactionsOs(const USkeletalMeshComponent* M, std::initializer_list<const TCHAR*> Noms, FVector& Sortie)
	{
		for (const TCHAR* Nom : Noms)
		{
			if (M->GetBoneIndex(FName(Nom)) != INDEX_NONE)
			{
				Sortie = M->GetBoneLocation(FName(Nom));
				return true;
			}
		}
		return false;
	}

	/** Le corps pivote autour des pieds (origine du maillage) : 0 = debout, -90 = sur le ventre, +90 = sur le dos. */
	void ReactionsIncliner(USkeletalMeshComponent* M, const FTransform& Base, float Angle)
	{
		M->SetRelativeLocationAndRotation(Base.GetLocation(), FQuat(FRotator(Angle, 0.f, 0.f)) * Base.GetRotation());
	}
}

FEtatPassantReaction* AReactionsChelles::EtatPassant(ACharacter* Perso, bool bCreer)
{
	for (FEtatPassantReaction& E : Passants)
	{
		if (E.Perso.Get() == Perso)
		{
			return &E;
		}
	}
	if (!bCreer || !Perso)
	{
		return nullptr;
	}
	FEtatPassantReaction& Nouveau = Passants.AddDefaulted_GetRef();
	Nouveau.Perso = Perso;
	return &Nouveau;
}

void AReactionsChelles::ToucherPassant(ACharacter* Perso, const FImpactReaction& Impact)
{
	if (!Perso || !Perso->GetMesh())
	{
		return;
	}
	FEtatPassantReaction* E = EtatPassant(Perso, true);
	if (!AccepterCoup(E->DernierCoup, E->DerniereOrigine, Impact.Origine))
	{
		return;
	}
	const APawn* PionTireur = Impact.Tireur ? Impact.Tireur->GetPawn() : nullptr;
	E->PositionTireur = PionTireur ? PionTireur->GetActorLocation() : FVector(Impact.Point) - FVector(Impact.Direction) * 1000.f;

	const float Force = Reglages.ForceChute * (Impact.Origine == ChellesReactions::OrigineExplosion ? 2.f : FMath::Min(Impact.Poids, 3.f));
	const FVector Direction = FVector(Impact.Direction).GetSafeNormal();

	if (E->Phase == 1)
	{
		// deja par terre : il reste au sol un peu plus longtemps (mais il ne meurt jamais)
		UWorld* W = GetWorld();
		const float Maintenant = W ? W->GetTimeSeconds() : 0.f;
		E->FinSol = FMath::Min(E->FinSol + 0.6f, Maintenant + Reglages.TempsAuSol + 1.5f);
		if (E->bRagdoll)
		{
			Perso->GetMesh()->SetAllPhysicsLinearVelocity(Direction * Force * 0.4f, true);
		}
		MettreTexte(*E, ReactionsHasard(Reglages.PhrasesDouleur, TEXT("AIE !")), FColor(255, 150, 40));
		return;
	}
	FaireTomber(*E, Impact.Point, Direction, Force);
}

void AReactionsChelles::FaireTomber(FEtatPassantReaction& E, const FVector& Point, const FVector& Direction, float Force)
{
	ACharacter* Perso = E.Perso.Get();
	UWorld* W = GetWorld();
	if (!Perso || !W)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	USkeletalMeshComponent* M = Perso->GetMesh();
	UCapsuleComponent* Capsule = Perso->GetCapsuleComponent();
	UCharacterMovementComponent* Mouvement = Perso->GetCharacterMovement();

	if (E.Phase == 0)
	{
		// on retient l'etat d'origine pour tout remettre en place apres
		E.MeshRelatif = M->GetRelativeTransform();
		E.ProfilMesh = M->GetCollisionProfileName();
		E.CollisionMesh = (uint8)M->GetCollisionEnabled();
		E.TickAnim = (uint8)M->VisibilityBasedAnimTickOption;
		E.CollisionCapsule = Capsule ? (uint8)Capsule->GetCollisionEnabled() : (uint8)ECollisionEnabled::QueryAndPhysics;
	}

	// Sa petite IA de promenade s'arrete (elle reprendra quand il se relevera)
	if (AController* C = Perso->GetController())
	{
		E.Controleur = C;
		C->StopMovement();
		C->UnPossess();
	}
	E.bRepossede = false;
	if (Mouvement)
	{
		if (E.bVitesseChangee)
		{
			Mouvement->MaxWalkSpeed = E.VitesseOrigine;
			E.bVitesseChangee = false;
		}
		Mouvement->StopMovementImmediately();
		Mouvement->DisableMovement();
	}

	// Corps en "poupee de chiffon" si le personnage a une physique, sinon il bascule
	ReactionsIncliner(M, E.MeshRelatif, 0.f);
	bool bPhysique = Reglages.bRagdoll && M->SkeletalMesh && M->GetPhysicsAsset() && M->IsVisible();
	if (bPhysique)
	{
		M->SetCollisionProfileName(TEXT("Ragdoll"));
		M->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		if (M->Bodies.Num() == 0)
		{
			M->RecreatePhysicsState(); // le corps n'avait pas de collision : on cree sa physique maintenant
		}
		if (M->Bodies.Num() == 0)
		{
			// pas de corps physique utilisable : il basculera simplement
			M->SetCollisionProfileName(E.ProfilMesh);
			M->SetCollisionEnabled((ECollisionEnabled::Type)E.CollisionMesh);
			bPhysique = false;
		}
	}
	if (bPhysique)
	{
		M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		M->SetAllBodiesSimulatePhysics(true);
		M->SetSimulatePhysics(true);
		M->WakeAllRigidBodies();
		FVector Elan = Direction.GetSafeNormal2D();
		if (Elan.IsNearlyZero())
		{
			Elan = -Perso->GetActorForwardVector();
		}
		M->SetAllPhysicsLinearVelocity(Elan * Force + FVector(0.f, 0.f, Force * 0.2f), true);
		if (Capsule)
		{
			Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision); // le corps n'est plus dans la capsule
		}
	}
	else
	{
		// pousse vers l'avant -> tombe sur le ventre ; pousse vers l'arriere -> sur le dos
		E.AngleSol = (FVector::DotProduct(Direction, Perso->GetActorForwardVector()) >= 0.f) ? -90.f : 90.f;
	}
	E.bRagdoll = bPhysique;
	E.Phase = 1;
	E.DebutPhase = Maintenant;
	E.FinSol = Maintenant + (bPhysique ? 0.f : ReactionsDureeBascule) + Reglages.TempsAuSol;

	MettreTexte(E, ReactionsHasard(Reglages.PhrasesDouleur, TEXT("AIE !")), FColor(255, 150, 40));
	JouerSon(SDouleur, Perso->GetActorLocation());
}

void AReactionsChelles::Relever(FEtatPassantReaction& E)
{
	ACharacter* Perso = E.Perso.Get();
	UWorld* W = GetWorld();
	if (!Perso || !W)
	{
		return;
	}
	USkeletalMeshComponent* M = Perso->GetMesh();
	UCapsuleComponent* Capsule = Perso->GetCapsuleComponent();

	if (E.bRagdoll)
	{
		// Ou est le corps ? (bassin -> tete = sens dans lequel il est couche)
		FVector Bassin = M->Bounds.Origin;
		ReactionsOs(M, { TEXT("pelvis"), TEXT("Pelvis"), TEXT("hips"), TEXT("Hips"), TEXT("mixamorig:Hips"), TEXT("Bip01-Pelvis"), TEXT("Bip001-Pelvis") }, Bassin);
		FVector Tete = Bassin + Perso->GetActorForwardVector() * 50.f;
		ReactionsOs(M, { TEXT("head"), TEXT("Head"), TEXT("HEAD"), TEXT("mixamorig:Head"), TEXT("Bip01-Head"), TEXT("Bip001-Head") }, Tete);
		FVector Axe = (Tete - Bassin).GetSafeNormal2D();
		if (Axe.IsNearlyZero())
		{
			Axe = Perso->GetActorForwardVector();
		}

		M->SetAllBodiesSimulatePhysics(false);
		M->SetSimulatePhysics(false);
		M->SetCollisionProfileName(E.ProfilMesh);
		M->SetCollisionEnabled((ECollisionEnabled::Type)E.CollisionMesh);
		M->VisibilityBasedAnimTickOption = (EVisibilityBasedAnimTickOption)E.TickAnim;
		if (Capsule)
		{
			M->AttachToComponent(Capsule, FAttachmentTransformRules::KeepRelativeTransform);
		}
		M->SetRelativeTransform(E.MeshRelatif);

		// La capsule revient sous le corps, posee sur le sol
		const float DemiHauteur = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 88.f;
		float Z = Bassin.Z + DemiHauteur * 0.5f;
		FHitResult Sol;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ReactionsSol), false, Perso);
		FCollisionObjectQueryParams Types;
		Types.AddObjectTypesToQuery(ECC_WorldStatic);
		Types.AddObjectTypesToQuery(ECC_WorldDynamic);
		if (W->LineTraceSingleByObjectType(Sol, Bassin + FVector(0.f, 0.f, 120.f), Bassin - FVector(0.f, 0.f, 400.f), Types, Params))
		{
			Z = Sol.ImpactPoint.Z + DemiHauteur + 2.f;
		}
		Perso->SetActorLocationAndRotation(FVector(Bassin.X, Bassin.Y, Z), FRotator(0.f, Axe.Rotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (Capsule)
		{
			Capsule->SetCollisionEnabled((ECollisionEnabled::Type)E.CollisionCapsule);
		}
		// il se releve depuis "couche sur le ventre, la tete devant"
		E.AngleSol = -90.f;
		E.bRagdoll = false;
	}
	ReactionsIncliner(M, E.MeshRelatif, E.AngleSol);
	E.Phase = 2;
	E.DebutPhase = W->GetTimeSeconds();
	MettreTexte(E, ReactionsHasard(Reglages.PhrasesColere, TEXT("HE ! T'ES MALADE ?!")), FColor(255, 40, 30));
	JouerSon(SColere, Perso->GetActorLocation());
}

void AReactionsChelles::FinirColere(FEtatPassantReaction& E)
{
	ACharacter* Perso = E.Perso.Get();
	if (!Perso)
	{
		return;
	}
	if (UCharacterMovementComponent* Mouvement = Perso->GetCharacterMovement())
	{
		if (Mouvement->MovementMode == MOVE_None)
		{
			Mouvement->SetMovementMode(MOVE_Walking);
		}
		if (E.bVitesseChangee)
		{
			Mouvement->MaxWalkSpeed = E.VitesseOrigine;
			E.bVitesseChangee = false;
		}
	}
	if (!Perso->GetController())
	{
		if (AController* C = E.Controleur.Get())
		{
			C->Possess(Perso);
		}
	}
	if (UTextRenderComponent* T = E.Texte.Get())
	{
		T->DestroyComponent();
	}
	E.Texte.Reset();
	E.Phase = 0;
}

void AReactionsChelles::MettreTexte(FEtatPassantReaction& E, const FString& Texte, const FColor& Couleur)
{
	ACharacter* Perso = E.Perso.Get();
	if (!Perso || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UTextRenderComponent* T = E.Texte.Get();
	if (!T)
	{
		T = NewObject<UTextRenderComponent>(Perso, MakeUniqueObjectName(Perso, UTextRenderComponent::StaticClass(), TEXT("ReactionTexte")));
		T->SetupAttachment(Perso->GetRootComponent());
		T->SetRelativeLocation(FVector(0.f, 0.f, 115.f));
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetWorldSize(26.f);
		T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		T->SetCastShadow(false);
		T->SetGenerateOverlapEvents(false);
		T->RegisterComponent();
		Perso->AddInstanceComponent(T);
		E.Texte = T;
	}
	T->SetText(FText::FromString(Texte));
	T->SetTextRenderColor(Couleur);
	T->SetVisibility(true);
}

void AReactionsChelles::AnimerPassants(float Maintenant)
{
	FVector Camera = FVector::ZeroVector;
	bool bCamera = false;
	if (const APlayerController* PC = PCLocal())
	{
		if (PC->PlayerCameraManager)
		{
			Camera = PC->PlayerCameraManager->GetCameraLocation();
			bCamera = true;
		}
	}

	for (int32 i = Passants.Num() - 1; i >= 0; --i)
	{
		FEtatPassantReaction& E = Passants[i];
		ACharacter* Perso = E.Perso.Get();
		if (!Perso || Perso->IsPendingKill())
		{
			Passants.RemoveAtSwap(i);
			continue;
		}
		USkeletalMeshComponent* M = Perso->GetMesh();
		const float Temps = Maintenant - E.DebutPhase;

		switch (E.Phase)
		{
		case 1: // au sol
			if (!E.bRagdoll)
			{
				const float t = FMath::Clamp(Temps / ReactionsDureeBascule, 0.f, 1.f);
				ReactionsIncliner(M, E.MeshRelatif, E.AngleSol * t * t); // accelere en tombant
			}
			if (Maintenant >= E.FinSol)
			{
				Relever(E);
			}
			break;

		case 2: // il se releve
		{
			const float t = FMath::Clamp(Temps / ReactionsDureeRelever, 0.f, 1.f);
			const float Doux = 1.f - FMath::Square(1.f - t);
			ReactionsIncliner(M, E.MeshRelatif, E.AngleSol * (1.f - Doux));
			if (t >= 1.f)
			{
				M->SetRelativeTransform(E.MeshRelatif);
				E.Phase = 3;
				E.DebutPhase = Maintenant;
			}
			break;
		}

		case 3: // en colere : il fixe le tireur, puis repart d'un pas rageur
			if (Temps < ReactionsDureeRegard)
			{
				const FVector Vers = (E.PositionTireur - Perso->GetActorLocation()).GetSafeNormal2D();
				if (!Vers.IsNearlyZero())
				{
					const FRotator Actuelle = Perso->GetActorRotation();
					const FRotator Voulue(0.f, Vers.Rotation().Yaw, 0.f);
					Perso->SetActorRotation(FMath::RInterpTo(Actuelle, Voulue, 0.05f, 12.f));
				}
			}
			else if (!E.bRepossede)
			{
				E.bRepossede = true;
				if (UCharacterMovementComponent* Mouvement = Perso->GetCharacterMovement())
				{
					Mouvement->SetMovementMode(MOVE_Walking);
					E.VitesseOrigine = Mouvement->MaxWalkSpeed;
					Mouvement->MaxWalkSpeed = E.VitesseOrigine * Reglages.VitesseColere;
					E.bVitesseChangee = true;
				}
				if (!Perso->GetController())
				{
					if (AController* C = E.Controleur.Get())
					{
						C->Possess(Perso);
					}
				}
			}
			if (Temps >= FMath::Max(Reglages.TempsColere, ReactionsDureeRegard + 0.1f))
			{
				FinirColere(E);
				Passants.RemoveAtSwap(i);
				continue;
			}
			break;

		default:
			break;
		}

		// La bulle de texte suit le corps et regarde la camera
		if (UTextRenderComponent* T = E.Texte.Get())
		{
			if (E.Phase == 1 && E.bRagdoll)
			{
				T->SetWorldLocation(M->Bounds.Origin + FVector(0.f, 0.f, 80.f));
			}
			else if (E.Phase == 3 && Temps > 4.f)
			{
				T->SetVisibility(false); // assez crie
			}
			if (bCamera)
			{
				const FVector Vers = Camera - T->GetComponentLocation();
				T->SetWorldRotation(FRotator(0.f, Vers.Rotation().Yaw, 0.f));
			}
		}
	}
}
