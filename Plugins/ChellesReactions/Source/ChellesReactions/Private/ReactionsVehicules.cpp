// CHELLES 3D - Reactions aux tirs : les VEHICULES (degats -> fumee -> feu au 2e coup -> brule -> EXPLOSION)
#include "ReactionsChelles.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float ReactionsDureeSaut = 0.9f;       // la voiture qui explose saute en l'air
	constexpr float ReactionsHauteurSaut = 170.f;
	constexpr float ReactionsOubliCopie = 120.f;     // une voiture juste abimee (sans feu) disparait apres 2 min loin du joueur
}

AActor* AReactionsChelles::VehiculeReel(AActor* V)
{
	if (!V || !EstVoitureCirculation(V))
	{
		return V;
	}
	// Voiture de la circulation deja remplacee par une copie immobile ?
	for (const FVoitureCacheeReaction& C : Cachees)
	{
		if (C.Originale.Get() == V)
		{
			return C.Copie.Get(); // nullptr si la copie a disparu : la vraie voiture est encore cachee
		}
	}
	return RemplacerVoitureCirculation(V);
}

AActor* AReactionsChelles::RemplacerVoitureCirculation(AActor* Originale)
{
	UWorld* W = GetWorld();
	if (!W || !Originale || Originale->IsHidden())
	{
		return nullptr;
	}
	// La circulation fait rouler ses voitures elle-meme : on pose a la place une copie immobile
	// qui peut bruler et exploser. La vraie voiture continue sa route, cachee, et revient plus tard hors de vue.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVoitureTouchee* Copie = W->SpawnActor<AVoitureTouchee>(AVoitureTouchee::StaticClass(), Originale->GetActorTransform(), Params);
	if (!Copie)
	{
		return Originale;
	}
	if (!Copie->Copier(Originale))
	{
		Copie->Destroy();
		return Originale; // modele introuvable : on abime la voiture elle-meme (elle continue de rouler)
	}
	Originale->SetActorHiddenInGame(true);
	Originale->SetActorEnableCollision(false);
	FVoitureCacheeReaction& C = Cachees.AddDefaulted_GetRef();
	C.Originale = Originale;
	C.Copie = Copie;
	C.AuPlusTot = W->GetTimeSeconds() + 20.f;
	Surveiller(Copie);
	return Copie;
}

FEtatVehiculeReaction* AReactionsChelles::EtatVehicule(AActor* V, bool bCreer)
{
	for (FEtatVehiculeReaction& E : Vehicules)
	{
		if (E.Acteur.Get() == V)
		{
			return &E;
		}
	}
	if (!bCreer || !V)
	{
		return nullptr;
	}
	FEtatVehiculeReaction& Nouveau = Vehicules.AddDefaulted_GetRef();
	Nouveau.Acteur = V;
	// Le feu part du capot : devant, en haut de la voiture
	const FBox Boite = V->CalculateComponentsBoundingBoxInLocalSpace(true);
	if (Boite.IsValid && Boite.GetExtent().X > 10.f)
	{
		const FVector Centre = Boite.GetCenter();
		const FVector Taille = Boite.GetExtent();
		Nouveau.PointFeu = FVector(Centre.X + Taille.X * 0.45f, Centre.Y, Boite.Max.Z - 20.f);
	}
	else
	{
		Nouveau.PointFeu = FVector(120.f, 0.f, 90.f);
	}
	return &Nouveau;
}

bool AReactionsChelles::OccupeParJoueur(const AActor* V) const
{
	const APawn* P = Cast<APawn>(V);
	return P && P->IsPlayerControlled();
}

void AReactionsChelles::ToucherVehicule(AActor* V, const FImpactReaction& Impact)
{
	V = VehiculeReel(V);
	if (!V)
	{
		return;
	}
	FEtatVehiculeReaction* E = EtatVehicule(V, true);
	if (Impact.Origine == ChellesReactions::OrigineExplosion)
	{
		Exploser(*E, true); // le serveur dit que ce vehicule explose
		return;
	}
	if (!AccepterCoup(E->DernierCoup, E->DerniereOrigine, Impact.Origine))
	{
		return;
	}
	AjouterCoups(V, Impact.Poids, Impact.Point);
}

void AReactionsChelles::AjouterCoups(AActor* V, float Poids, const FVector& Point)
{
	V = VehiculeReel(V);
	FEtatVehiculeReaction* E = EtatVehicule(V, true);
	if (!E)
	{
		return;
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		// impact : etincelles sur la carrosserie
		if (PSEtincelles)
		{
			UGameplayStatics::SpawnEmitterAtLocation(this, PSEtincelles, Point, FRotator::ZeroRotator, FVector(0.5f), true);
		}
		JouerSon(SImpact, Point, 0.8f, FMath::FRandRange(0.9f, 1.1f));
	}
	if (E->bExplose)
	{
		return; // deja une epave
	}
	UWorld* W = GetWorld();
	E->Coups += FMath::Max(Poids, 0.f);
	E->DernierTouche = W ? W->GetTimeSeconds() : 0.f;
	MettreAJourVehicule(*E, Point);
}

void AReactionsChelles::MettreAJourVehicule(FEtatVehiculeReaction& E, const FVector& Point)
{
	AActor* V = E.Acteur.Get();
	if (!V || E.bExplose)
	{
		return;
	}
	USceneComponent* Racine = V->GetRootComponent();
	const bool bEcran = GetNetMode() != NM_DedicatedServer;
	const FVector Feu = V->GetActorTransform().TransformPosition(E.PointFeu);

	// 1er coup : il fume
	if (!E.bFumee && E.Coups >= Reglages.CoupsFumee)
	{
		E.bFumee = true;
		if (bEcran && PSFumee && Racine)
		{
			E.Fumee = UGameplayStatics::SpawnEmitterAttached(PSFumee, Racine, NAME_None, Feu, FRotator::ZeroRotator,
				FVector(0.7f), EAttachLocation::KeepWorldPosition, false);
		}
	}
	// 2e coup : il prend feu
	if (!E.bFeu && E.Coups >= Reglages.CoupsFeu)
	{
		E.bFeu = true;
		if (bEcran && PSFeu && Racine)
		{
			E.Feu = UGameplayStatics::SpawnEmitterAttached(PSFeu, Racine, NAME_None, Feu, FRotator::ZeroRotator,
				FVector(0.6f), EAttachLocation::KeepWorldPosition, false);
		}
		if (bEcran && SFeu && Racine && Reglages.VolumeSons > 0.f)
		{
			E.SonFeu = UGameplayStatics::SpawnSoundAttached(SFeu, Racine, NAME_None, Feu, EAttachLocation::KeepWorldPosition,
				true, Reglages.VolumeSons, 1.f, 0.f, Attenuation);
		}
	}
	// Plus on tire, plus ca brule
	const float Avancement = FMath::Clamp((E.Coups - Reglages.CoupsFeu) / FMath::Max(Reglages.CoupsExplosion - Reglages.CoupsFeu, 1.f), 0.f, 1.f);
	if (UParticleSystemComponent* P = E.Feu.Get())
	{
		P->SetRelativeScale3D(FVector(0.6f + 1.6f * Avancement));
	}
	if (UParticleSystemComponent* P = E.Fumee.Get())
	{
		P->SetRelativeScale3D(FVector(0.7f + 1.3f * Avancement));
	}

	// Assez de coups : BOUM (sauf si un joueur est au volant : la voiture brule, elle explosera quand il sortira)
	if (E.Coups >= Reglages.CoupsExplosion)
	{
		if (OccupeParJoueur(V))
		{
			E.bExplosionEnAttente = true;
			E.Coups = Reglages.CoupsExplosion;
		}
		else
		{
			Exploser(E, false);
		}
	}
}

void AReactionsChelles::Carboniser(AActor* V)
{
	if (!V || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UMaterialInterface* Mat = nullptr;
	if (AVoitureTouchee* Copie = Cast<AVoitureTouchee>(V))
	{
		Mat = Copie->MateriauBrule();
	}
	if (!Mat)
	{
		if (!MatBrule)
		{
			if (UMaterialInterface* Base = GetDefault<AVoitureTouchee>()->MateriauBase)
			{
				UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
				M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.018f, 0.016f, 0.014f));
				MatBrule = M;
			}
		}
		Mat = MatBrule;
	}
	if (!Mat)
	{
		return;
	}
	TInlineComponentArray<UMeshComponent*> Maillages;
	V->GetComponents(Maillages);
	for (UMeshComponent* C : Maillages)
	{
		const int32 Nb = C ? C->GetNumMaterials() : 0;
		for (int32 i = 0; i < Nb; ++i)
		{
			C->SetMaterial(i, Mat);
		}
	}
}

void AReactionsChelles::Exploser(FEtatVehiculeReaction& E, bool bDepuisServeur)
{
	AActor* V = E.Acteur.Get();
	UWorld* W = GetWorld();
	if (!V || !W || E.bExplose)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	E.bExplose = true;
	E.bExplosionEnAttente = false;
	E.Explosion = Maintenant;
	E.FinEpave = Maintenant + Reglages.DureeEpave;
	E.ZDepart = V->GetActorLocation().Z;
	E.Coups = FMath::Max(E.Coups, Reglages.CoupsExplosion);
	E.bFumee = true;
	E.bFeu = true;

	FVector Origine, Etendue;
	V->GetActorBounds(true, Origine, Etendue);
	const FVector Centre = Origine;
	USceneComponent* Racine = V->GetRootComponent();
	const FVector Feu = V->GetActorTransform().TransformPosition(E.PointFeu);

	// ---- Effets (chez ceux qui ont un ecran)
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (PSExplosion)
		{
			UGameplayStatics::SpawnEmitterAtLocation(this, PSExplosion, Centre, FRotator::ZeroRotator, FVector(3.f), true);
		}
		JouerSon(SExplosion, Centre, 1.5f, FMath::FRandRange(0.85f, 1.05f));
		if (!E.Feu.IsValid() && PSFeu && Racine)
		{
			E.Feu = UGameplayStatics::SpawnEmitterAttached(PSFeu, Racine, NAME_None, Feu, FRotator::ZeroRotator, FVector(1.f), EAttachLocation::KeepWorldPosition, false);
		}
		if (UParticleSystemComponent* P = E.Feu.Get())
		{
			P->SetRelativeScale3D(FVector(2.4f));
		}
		if (!E.Fumee.IsValid() && PSFumee && Racine)
		{
			E.Fumee = UGameplayStatics::SpawnEmitterAttached(PSFumee, Racine, NAME_None, Feu, FRotator::ZeroRotator, FVector(1.f), EAttachLocation::KeepWorldPosition, false);
		}
		if (UParticleSystemComponent* P = E.Fumee.Get())
		{
			P->SetRelativeScale3D(FVector(2.2f));
		}
	}
	Carboniser(V);

	// ---- Voiture physique (volee, garee, police...) : celui qui la gere la fait sauter
	if (V->HasAuthority())
	{
		if (UPrimitiveComponent* Corps = Cast<UPrimitiveComponent>(Racine))
		{
			if (Corps->IsSimulatingPhysics())
			{
				Corps->AddImpulse(FVector(0.f, 0.f, 650.f), NAME_None, true);
				Corps->AddAngularImpulseInDegrees(FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), 0.f), NAME_None, true);
			}
		}
	}
	// Vehicule partage entre les joueurs : le serveur previent tout le monde et retire l'epave plus tard
	if (V->GetIsReplicated() && GetNetMode() != NM_Client)
	{
		V->SetLifeSpan(Reglages.DureeEpave);
		if (!bDepuisServeur)
		{
			FImpactReaction I;
			I.Genre = ChellesReactions::GenreVehicule;
			I.Origine = ChellesReactions::OrigineExplosion;
			I.Point = Centre;
			I.Poids = 0.f;
			I.Cible = V;
			Redistribuer(I, nullptr);
		}
	}

	// ---- Souffle : les passants proches tombent, les vehicules proches prennent des degats (reaction en chaine)
	const float Rayon = Reglages.RayonExplosion;
	if (Rayon <= 0.f)
	{
		return;
	}
	struct FVoisin { TWeakObjectPtr<AActor> Acteur; float Poids; FVector Direction; };
	TArray<FVoisin> Voisins;
	for (const TWeakObjectPtr<AActor>& Faible : TArray<TWeakObjectPtr<AActor>>(Connus))
	{
		AActor* A = Faible.Get();
		if (!A || A == V || A->IsHidden())
		{
			continue;
		}
		const float Distance = FVector::Dist(A->GetActorLocation(), Centre);
		if (Distance > Rayon)
		{
			continue;
		}
		FVoisin& N = Voisins.AddDefaulted_GetRef();
		N.Acteur = A;
		N.Poids = 1.f + 4.f * (1.f - Distance / Rayon);
		N.Direction = (A->GetActorLocation() - Centre).GetSafeNormal2D() + FVector(0.f, 0.f, 0.3f);
	}
	// objets physiques (poubelles, cartons...) pousses
	TArray<FOverlapResult> Objets;
	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_PhysicsBody);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams ParamsSouffle(SCENE_QUERY_STAT(ReactionsSouffle), false, V);
	W->OverlapMultiByObjectType(Objets, Centre, FQuat::Identity, Types, FCollisionShape::MakeSphere(Rayon), ParamsSouffle);
	for (const FOverlapResult& O : Objets)
	{
		UPrimitiveComponent* C = O.GetComponent();
		if (C && C->IsSimulatingPhysics() && C->GetOwner() && C->GetOwner()->HasAuthority())
		{
			C->AddRadialImpulse(Centre, Rayon, 900.f, ERadialImpulseFalloff::RIF_Linear, true);
		}
	}
	// (E n'est plus utilise apres ce point : les reactions en chaine peuvent agrandir le tableau des vehicules)
	for (const FVoisin& N : Voisins)
	{
		AActor* A = N.Acteur.Get();
		if (!A)
		{
			continue;
		}
		if (EstPassant(A))
		{
			if (GetNetMode() != NM_DedicatedServer)
			{
				FImpactReaction I;
				I.Genre = ChellesReactions::GenrePassant;
				I.Origine = ChellesReactions::OrigineExplosion;
				I.Point = A->GetActorLocation();
				I.Direction = N.Direction.GetSafeNormal();
				I.Poids = N.Poids;
				ToucherPassant(Cast<ACharacter>(A), I);
			}
		}
		else if (EstVehicule(A))
		{
			AjouterCoups(A, N.Poids, A->GetActorLocation());
		}
	}
}

void AReactionsChelles::AnimerVehicules(float Maintenant, float DeltaSeconds)
{
	FVector Joueur = FVector::ZeroVector;
	bool bJoueur = false;
	if (const APlayerController* PC = PCLocal())
	{
		if (const APawn* Pion = PC->GetPawn())
		{
			Joueur = Pion->GetActorLocation();
			bJoueur = true;
		}
	}

	for (int32 i = Vehicules.Num() - 1; i >= 0; --i)
	{
		if (i >= Vehicules.Num())
		{
			continue; // le tableau a change pendant une explosion
		}
		FEtatVehiculeReaction& E = Vehicules[i];
		AActor* V = E.Acteur.Get();
		if (!V || V->IsPendingKill())
		{
			Vehicules.RemoveAtSwap(i);
			continue;
		}
		AVoitureTouchee* Copie = Cast<AVoitureTouchee>(V);

		if (!E.bExplose)
		{
			// le conducteur est sorti : BOUM
			if (E.bExplosionEnAttente && !OccupeParJoueur(V))
			{
				Exploser(E, false);
				continue;
			}
			// une voiture en feu continue de bruler toute seule, jusqu'a exploser
			if (E.bFeu && Reglages.BrulureParSeconde > 0.f && !E.bExplosionEnAttente)
			{
				const float Avant = E.Coups;
				E.Coups += Reglages.BrulureParSeconde * DeltaSeconds;
				if (FMath::FloorToInt(Avant * 4.f) != FMath::FloorToInt(E.Coups * 4.f))
				{
					MettreAJourVehicule(E, V->GetActorLocation()); // peut exploser
					continue;
				}
			}
			// le bruit du feu (s'il ne tourne pas en boucle, on le relance)
			if (E.bFeu && SFeu && GetNetMode() != NM_DedicatedServer && !E.SonFeu.IsValid() && Reglages.VolumeSons > 0.f && V->GetRootComponent())
			{
				E.SonFeu = UGameplayStatics::SpawnSoundAttached(SFeu, V->GetRootComponent(), NAME_None,
					V->GetActorTransform().TransformPosition(E.PointFeu), EAttachLocation::KeepWorldPosition, true, Reglages.VolumeSons, 1.f, 0.f, Attenuation);
			}
			// une copie juste abimee, oubliee loin du joueur : elle disparait (la vraie voiture reviendra)
			if (Copie && !E.bFeu && Maintenant - E.DernierTouche > ReactionsOubliCopie
				&& (!bJoueur || FVector::DistSquared(Joueur, V->GetActorLocation()) > FMath::Square(10000.f)))
			{
				Copie->Destroy();
				Vehicules.RemoveAtSwap(i);
			}
			continue;
		}

		// ---- Epave
		const float Temps = Maintenant - E.Explosion;
		if (Copie && Temps <= ReactionsDureeSaut + 0.1f)
		{
			const float t = FMath::Clamp(Temps / ReactionsDureeSaut, 0.f, 1.f);
			const FVector Position = V->GetActorLocation();
			V->SetActorLocation(FVector(Position.X, Position.Y, E.ZDepart + ReactionsHauteurSaut * FMath::Sin(PI * t)));
			const FRotator Rotation = V->GetActorRotation();
			V->SetActorRotation(FRotator(FMath::Sin(PI * t) * 8.f, Rotation.Yaw, FMath::Sin(PI * t) * 14.f));
		}
		if (E.bFeu && Temps > Reglages.DureeEpave * 0.6f)
		{
			E.bFeu = false; // le feu s'eteint, la fumee reste
			if (UParticleSystemComponent* P = E.Feu.Get())
			{
				P->DeactivateSystem();
			}
			if (UAudioComponent* S = E.SonFeu.Get())
			{
				S->FadeOut(2.f, 0.f);
			}
		}
		if (Maintenant >= E.FinEpave)
		{
			if (Copie)
			{
				Copie->Destroy();
			}
			else if (!V->GetIsReplicated() && V->HasAuthority())
			{
				V->Destroy(); // vehicule qui n'existe que chez moi
			}
			// vehicule partage : le serveur le retire (SetLifeSpan)
			Vehicules.RemoveAtSwap(i);
		}
	}
}

void AReactionsChelles::GererVoituresCachees(float Maintenant)
{
	FVector Camera = FVector::ZeroVector;
	FVector Vue = FVector::ForwardVector;
	bool bCamera = false;
	if (const APlayerController* PC = PCLocal())
	{
		if (PC->PlayerCameraManager)
		{
			Camera = PC->PlayerCameraManager->GetCameraLocation();
			Vue = PC->PlayerCameraManager->GetCameraRotation().Vector();
			bCamera = true;
		}
	}
	for (int32 i = Cachees.Num() - 1; i >= 0; --i)
	{
		FVoitureCacheeReaction& C = Cachees[i];
		AActor* O = C.Originale.Get();
		if (!O)
		{
			Cachees.RemoveAtSwap(i);
			continue;
		}
		if (C.Copie.IsValid() || Maintenant < C.AuPlusTot)
		{
			continue;
		}
		// la copie a disparu : la vraie voiture revient, mais seulement loin ou hors de la vue du joueur
		const FVector Vers = O->GetActorLocation() - Camera;
		const bool bHorsDeVue = !bCamera || Vers.SizeSquared() > FMath::Square(8000.f) || FVector::DotProduct(Vers.GetSafeNormal(), Vue) < 0.2f;
		if (bHorsDeVue)
		{
			O->SetActorHiddenInGame(false);
			O->SetActorEnableCollision(true);
			Cachees.RemoveAtSwap(i);
		}
	}
}
