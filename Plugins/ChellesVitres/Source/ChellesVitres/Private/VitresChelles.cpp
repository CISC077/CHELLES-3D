// CHELLES 3D - Vitres cassables : gestionnaire (detection des tirs, casse, eclats, reparation, reseau)
#include "VitresChelles.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	// Lecture des variables des Blueprints par leur nom (aucun lien de compilation avec FPS_Game / ChellesArmes)
	UObject* VitresLireObjet(UObject* Objet, FName Nom)
	{
		if (!Objet)
		{
			return nullptr;
		}
		FObjectPropertyBase* P = FindFProperty<FObjectPropertyBase>(Objet->GetClass(), Nom);
		return P ? P->GetObjectPropertyValue_InContainer(Objet) : nullptr;
	}

	bool VitresLireEntier(UObject* Objet, FName Nom, int64& Valeur)
	{
		FNumericProperty* P = Objet ? FindFProperty<FNumericProperty>(Objet->GetClass(), Nom) : nullptr;
		if (!P)
		{
			return false;
		}
		const void* Adresse = P->ContainerPtrToValuePtr<void>(Objet);
		Valeur = P->IsFloatingPoint() ? int64(P->GetFloatingPointPropertyValue(Adresse)) : P->GetSignedIntPropertyValue(Adresse);
		return true;
	}

	bool VitresLireBool(UObject* Objet, FName Nom, bool& Valeur)
	{
		FBoolProperty* P = Objet ? FindFProperty<FBoolProperty>(Objet->GetClass(), Nom) : nullptr;
		if (!P)
		{
			return false;
		}
		Valeur = P->GetPropertyValue_InContainer(Objet);
		return true;
	}

	FString VitresCle(const UMeshComponent* C, int32 Slot)
	{
		return FString::Printf(TEXT("%p|%d"), C, Slot);
	}
}

AVitresChelles::AVitresChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	// Pas cache : les eclats et les fissures sont des composants de ce gestionnaire.
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

void AVitresChelles::BeginPlay()
{
	Super::BeginPlay();
	ChargerReglages();
	ChargerRessources();
	if (UWorld* W = GetWorld())
	{
		AbonnementApparition = W->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &AVitresChelles::QuandActeurApparait));
	}
	UE_LOG(LogTemp, Log, TEXT("[Vitres] Pret (%s) : petites vitres cassees au 1er coup (< %.1f m), grandes au %de, vehicules %s. Materiau vitre cassee %s."),
		Reglages.bActif ? TEXT("actif") : TEXT("DESACTIVE"), Reglages.TailleVitreMax, Reglages.CoupsGrandeVitre,
		Reglages.bVehicules ? TEXT("oui") : TEXT("non"), MatBrise ? TEXT("OK") : TEXT("ABSENT (lancez INSTALLER_VITRES_CASSABLES.bat)"));
}

void AVitresChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	if (UWorld* W = GetWorld())
	{
		W->RemoveOnActorSpawnedHandler(AbonnementApparition);
	}
	Reparer(true);
	for (FVitresEclat& E : Eclats)
	{
		if (UStaticMeshComponent* C = E.Comp.Get())
		{
			C->DestroyComponent();
		}
	}
	Eclats.Empty();
	Super::EndPlay(Raison);
}

void AVitresChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	if (GetNetMode() != NM_Client && GetNetMode() != NM_Standalone && Maintenant >= ProchainRelais)
	{
		ProchainRelais = Maintenant + 1.f;
		GererRelais();
	}
	if (!Reglages.bActif)
	{
		return;
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		SuivreTirLocal();
	}
	SuivreProjectiles(DeltaSeconds);

	// Tirs sur les vehicules : traites un peu apres (le plugin des reactions remplace parfois la voiture touchee par une copie)
	for (int32 i = Differes.Num() - 1; i >= 0; --i)
	{
		if (Maintenant - Differes[i].Heure >= 0.12f)
		{
			const FVitresTirDiffere D = Differes[i];
			Differes.RemoveAtSwap(i);
			TraiterTir(D.Debut, D.Fin, D.Tireur.Get(), true);
		}
	}

	// Eclats qui ont fini de tomber
	for (int32 i = Eclats.Num() - 1; i >= 0; --i)
	{
		UStaticMeshComponent* C = Eclats[i].Comp.Get();
		if (!C || Maintenant >= Eclats[i].Fin)
		{
			if (C)
			{
				C->DestroyComponent();
			}
			Eclats.RemoveAtSwap(i);
		}
	}

	if (Maintenant >= ProchaineReparation)
	{
		ProchaineReparation = Maintenant + 5.f;
		Reparer(false);
	}
}

// =====================================================================================================
// Reconnaissance du verre
// =====================================================================================================

bool AVitresChelles::NomContient(const FString& Nom, const TArray<FString>& Mots)
{
	for (const FString& M : Mots)
	{
		if (!M.IsEmpty() && Nom.Contains(M, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

bool AVitresChelles::ClasseContient(const UClass* Classe, const TArray<FString>& Noms)
{
	for (const UClass* K = Classe; K; K = K->GetSuperClass())
	{
		if (NomContient(K->GetName(), Noms))
		{
			return true;
		}
	}
	return false;
}

bool AVitresChelles::EstVerre(UMaterialInterface* M)
{
	if (!M || M == MatBrise || M == MatFissure)
	{
		return false;
	}
	if (const bool* Connu = CacheMateriaux.Find(FObjectKey(M)))
	{
		return *Connu;
	}
	// Le nom du materiau, de ses parents et du materiau de base
	TArray<FString> Noms;
	for (UMaterialInterface* K = M; K && Noms.Num() < 8; )
	{
		Noms.Add(K->GetName());
		UMaterialInstance* MI = Cast<UMaterialInstance>(K);
		K = MI ? MI->Parent : nullptr;
	}
	UMaterial* Base = M->GetMaterial();
	if (Base)
	{
		Noms.Add(Base->GetName());
	}

	bool bExclu = false;
	bool bFort = false;
	bool bFaible = false;
	static const TArray<FString> MotsFaibles = { TEXT("Window"), TEXT("Fenetre"), TEXT("Vitrine") };
	for (const FString& N : Noms)
	{
		bExclu |= NomContient(N, Reglages.MotsExclus);
		bFort |= NomContient(N, Reglages.MotsVitre);
		bFaible |= NomContient(N, MotsFaibles);
	}
	const EBlendMode Melange = M->GetBlendMode();
	const bool bSurface = !Base || Base->MaterialDomain == MD_Surface;
	const bool bTransparent = Melange == BLEND_Translucent || Melange == BLEND_Additive || Melange == BLEND_Modulate;

	bool bVerre = false;
	if (!bExclu && bSurface)
	{
		// "verre / vitre / glass" : toujours. "window / fenetre" : seulement si transparent
		// (sinon ce serait une facade opaque avec des fenetres dessinees dessus).
		bVerre = bFort || (bFaible && bTransparent) || (Reglages.bTranslucides && Melange == BLEND_Translucent);
	}
	CacheMateriaux.Add(FObjectKey(M), bVerre);
	if (bVerre)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[Vitres] Verre reconnu : %s"), *M->GetName());
	}
	return bVerre;
}

bool AVitresChelles::ComposantInterdit(const UPrimitiveComponent* C) const
{
	if (!C || C->IsPendingKill())
	{
		return true;
	}
	const AActor* A = C->GetOwner();
	if (!A || A == this)
	{
		return true;
	}
	// JAMAIS les Sprites (facades photo Paper2D de Rachid), textes, widgets, particules
	static const TArray<FString> ComposantsInterdits = { TEXT("Paper"), TEXT("Sprite"), TEXT("Text"), TEXT("Widget"), TEXT("Particle"), TEXT("Niagara"), TEXT("Decal") };
	if (ClasseContient(C->GetClass(), ComposantsInterdits) || ClasseContient(A->GetClass(), ComposantsInterdits))
	{
		return true;
	}
	// Jamais les personnages (lunettes, visieres...) ni ce qui est exclu
	if (Cast<ACharacter>(A) || ClasseContient(A->GetClass(), Reglages.ClassesExclues))
	{
		return true;
	}
	if (A->ActorHasTag(TEXT("PasDeVitre")) || C->ComponentHasTag(TEXT("PasDeVitre")))
	{
		return true;
	}
	return false;
}

bool AVitresChelles::EstVehicule(const AActor* A) const
{
	return A && Reglages.bVehicules && ClasseContient(A->GetClass(), Reglages.ClassesVehicules);
}

void AVitresChelles::SlotsVerre(UMeshComponent* C, TArray<int32>& Slots)
{
	Slots.Reset();
	if (!C)
	{
		return;
	}
	const int32 Nb = C->GetNumMaterials();
	for (int32 i = 0; i < Nb; ++i)
	{
		if (EstVerre(C->GetMaterial(i)))
		{
			Slots.Add(i);
		}
	}
}

bool AVitresChelles::EstPetite(const UMeshComponent* C) const
{
	if (!C || C->IsA<UInstancedStaticMeshComponent>())
	{
		return false;
	}
	return C->Bounds.BoxExtent.GetMax() * 2.f <= Reglages.TailleVitreMax * 100.f;
}

// =====================================================================================================
// Un tir : on suit le trajet de la balle
// =====================================================================================================

void AVitresChelles::TraiterTir(const FVector& Debut, const FVector& Fin, const APlayerState* Tireur, bool bDiffere, const AActor* Ignorer)
{
	UWorld* W = GetWorld();
	if (!W || !Reglages.bActif)
	{
		return;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VitresTir), true);
	Params.bReturnFaceIndex = true;
	Params.AddIgnoredActor(this);
	if (Ignorer)
	{
		Params.AddIgnoredActor(Ignorer);
	}
	if (Tireur)
	{
		if (APawn* Pion = Tireur->GetPawn())
		{
			Params.AddIgnoredActor(Pion);
			TArray<AActor*> Attaches;
			Pion->GetAttachedActors(Attaches);
			Params.AddIgnoredActors(Attaches);
		}
	}
	TArray<FHitResult> Impacts;
	W->LineTraceMultiByChannel(Impacts, Debut, Fin, ECC_Visibility, Params);
	Impacts.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

	const FVector Direction = (Fin - Debut).GetSafeNormal();
	for (const FHitResult& Impact : Impacts)
	{
		if (ToucherVitre(Impact, Direction, bDiffere, Tireur))
		{
			return; // la balle s'arrete dans la vitre
		}
		if (Impact.bBlockingHit)
		{
			return; // mur, sol, passant... : pas de vitre derriere
		}
	}
}

bool AVitresChelles::ToucherVitre(const FHitResult& Impact, const FVector& Direction, bool bDiffere, const APlayerState* Tireur)
{
	UMeshComponent* C = Cast<UMeshComponent>(Impact.GetComponent());
	if (!C || ComposantInterdit(C))
	{
		return false;
	}
	AActor* Proprio = C->GetOwner();
	UWorld* W = GetWorld();
	const float Maintenant = W ? W->GetTimeSeconds() : 0.f;

	// ---- Vehicule : toutes ses vitres
	AActor* Vehicule = EstVehicule(Proprio) ? Proprio : nullptr;
	if (!Vehicule && Proprio && EstVehicule(Proprio->GetAttachParentActor()))
	{
		Vehicule = Proprio->GetAttachParentActor();
	}
	if (Vehicule)
	{
		// Que la partie haute (les vitres), pas les roues ni les portieres
		FVector Centre, Taille;
		Vehicule->GetActorBounds(true, Centre, Taille);
		if (Impact.ImpactPoint.Z < Centre.Z - Taille.Z * 0.1f)
		{
			return false;
		}
		TArray<UMeshComponent*> Meshes;
		Vehicule->GetComponents<UMeshComponent>(Meshes);
		bool bVerre = false;
		TArray<int32> Slots;
		for (UMeshComponent* M : Meshes)
		{
			SlotsVerre(M, Slots);
			bVerre |= Slots.Num() > 0;
		}
		if (!bVerre)
		{
			return false;
		}
		if (!bDiffere)
		{
			FVitresTirDiffere D;
			D.Debut = Impact.TraceStart;
			D.Fin = Impact.TraceEnd;
			D.Tireur = Tireur;
			D.Heure = Maintenant;
			Differes.Add(D);
			return true;
		}
		ToucherVehicule(Vehicule, Impact.ImpactPoint, Direction);
		return true;
	}

	// ---- Quelle partie du maillage a ete touchee ?
	int32 Slot = INDEX_NONE;
	bool bFaceConnue = false;
	if (Impact.FaceIndex != INDEX_NONE)
	{
		int32 Section = 0;
		if (UMaterialInterface* M = C->GetMaterialFromCollisionFaceIndex(Impact.FaceIndex, Section))
		{
			bFaceConnue = true;
			if (M == MatBrise)
			{
				return false; // deja cassee
			}
			if (EstVerre(M))
			{
				for (int32 i = 0; i < C->GetNumMaterials(); ++i)
				{
					if (C->GetMaterial(i) == M)
					{
						Slot = i;
						break;
					}
				}
			}
		}
	}
	TArray<int32> Slots;
	SlotsVerre(C, Slots);
	if (!bFaceConnue && Slots.Num() > 0 && (Slots.Num() == C->GetNumMaterials() || EstPetite(C)))
	{
		Slot = Slots[0]; // collision simple : on ne sait pas ou, mais c'est une fenetre (ou tout en verre)
	}
	if (Slot == INDEX_NONE)
	{
		return false;
	}

	// Anti-doublon : la meme balle vue deux fois (tir + projectile)
	float& Dernier = DernierCoupComp.FindOrAdd(FObjectKey(C), -100.f);
	if (Maintenant - Dernier < 0.08f)
	{
		return true;
	}
	Dernier = Maintenant;

	const FVector Normale = Impact.ImpactNormal.IsNearlyZero() ? -Direction : FVector(Impact.ImpactNormal);
	const bool bPetite = EstPetite(C);
	const bool bTropGrand = C->IsA<UInstancedStaticMeshComponent>() || C->Bounds.BoxExtent.GetMax() * 2.f > 2500.f;
	if (bPetite)
	{
		// Fenetre, vitrine, porte vitree... : tout le verre de l'objet casse d'un coup
		for (int32 S : Slots)
		{
			BriserSlot(C, S, Impact.ImpactPoint, Direction, S == Slots[0]);
		}
		return true;
	}
	int32& N = Coups.FindOrAdd(VitresCle(C, Slot), 0);
	++N;
	if (!bTropGrand && N >= Reglages.CoupsGrandeVitre)
	{
		BriserSlot(C, Slot, Impact.ImpactPoint, Direction);
	}
	else
	{
		Fissurer(C, Impact.ImpactPoint, Normale);
		if (GetNetMode() != NM_DedicatedServer)
		{
			LancerEclats(C, C->GetMaterial(Slot), Impact.ImpactPoint, Direction, 3);
			JouerSon(SFissure, Impact.ImpactPoint, 0.8f, FMath::FRandRange(0.9f, 1.15f));
		}
	}
	return true;
}

void AVitresChelles::ToucherVehicule(AActor* V, const FVector& Point, const FVector& Direction)
{
	if (!V)
	{
		return;
	}
	TArray<UMeshComponent*> Meshes;
	V->GetComponents<UMeshComponent>(Meshes);
	int32& N = Coups.FindOrAdd(FString::Printf(TEXT("V%p"), V), 0);
	++N;
	if (N < Reglages.CoupsVehicule)
	{
		for (UMeshComponent* M : Meshes)
		{
			if (!ComposantInterdit(M))
			{
				Fissurer(M, Point, -Direction);
				break;
			}
		}
		JouerSon(SFissure, Point, 0.8f);
		return;
	}
	bool bSon = true;
	TArray<int32> Slots;
	for (UMeshComponent* M : Meshes)
	{
		if (ComposantInterdit(M))
		{
			continue;
		}
		SlotsVerre(M, Slots);
		for (int32 S : Slots)
		{
			BriserSlot(M, S, Point, Direction, bSon);
			bSon = false;
		}
	}
}

// =====================================================================================================
// Casse, fissures, eclats
// =====================================================================================================

void AVitresChelles::BriserSlot(UMeshComponent* C, int32 Slot, const FVector& Point, const FVector& Direction, bool bSon)
{
	if (!C || Slot < 0 || Slot >= C->GetNumMaterials())
	{
		return;
	}
	UMaterialInterface* Origine = C->GetMaterial(Slot);
	if (!Origine || Origine == MatBrise)
	{
		return;
	}
	for (const FVitresCassee& V : Cassees)
	{
		if (V.Comp.Get() == C && (V.Slot == Slot || V.Slot == INDEX_NONE))
		{
			return; // deja cassee
		}
	}
	UWorld* W = GetWorld();
	FVitresCassee V;
	V.Comp = C;
	V.Origine = Origine;
	V.Heure = W ? W->GetTimeSeconds() : 0.f;

	TArray<int32> Slots;
	SlotsVerre(C, Slots);
	int32 NbCasses = 0;
	for (int32 i = 0; i < C->GetNumMaterials(); ++i)
	{
		if (C->GetMaterial(i) == MatBrise)
		{
			++NbCasses;
		}
	}
	const bool bToutEnVerre = Slots.Num() + NbCasses >= C->GetNumMaterials();

	if (MatBrise)
	{
		V.Slot = Slot;
		C->SetMaterial(Slot, MatBrise);
	}
	else if (bToutEnVerre)
	{
		V.Slot = INDEX_NONE; // pas de materiau "vitre cassee" : on cache l'objet tout en verre
		C->SetVisibility(false, false);
	}
	else
	{
		// Rien pour cacher ce morceau : au moins des fissures
		Fissurer(C, Point, -Direction);
		return;
	}
	// Tout en verre (plus rien de solide) : on peut passer au travers
	if (bToutEnVerre && Slots.Num() <= 1 && !C->IsA<UInstancedStaticMeshComponent>())
	{
		V.bCollisionCoupee = true;
		V.AncienneCollision = (uint8)C->GetCollisionEnabled();
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Cassees.Add(V);
	Coups.Remove(VitresCle(C, Slot));

	// Les fissures de cette vitre tombent avec elle
	for (int32 i = Fissures.Num() - 1; i >= 0; --i)
	{
		if (Fissures[i].Support.Get() == C)
		{
			if (UStaticMeshComponent* F = Fissures[i].Comp.Get())
			{
				F->DestroyComponent();
			}
			Fissures.RemoveAtSwap(i);
		}
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		LancerEclats(C, Origine, Point, Direction, Reglages.NombreEclats);
		if (bSon && SBrise.Num() > 0)
		{
			JouerSon(SBrise[FMath::RandRange(0, SBrise.Num() - 1)], Point, 1.f, FMath::FRandRange(0.92f, 1.1f));
		}
		if (bSon && PSBrise)
		{
			UGameplayStatics::SpawnEmitterAtLocation(this, PSBrise, Point, Direction.Rotation(), FVector(0.6f));
		}
	}
}

void AVitresChelles::Fissurer(UMeshComponent* C, const FVector& Point, const FVector& Normale)
{
	if (!Reglages.bFissures || !C || !MatFissure || !MeshPlan || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UWorld* W = GetWorld();
	while (Fissures.Num() >= Reglages.MaxFissures && Fissures.Num() > 0)
	{
		if (UStaticMeshComponent* F = Fissures[0].Comp.Get())
		{
			F->DestroyComponent();
		}
		Fissures.RemoveAt(0);
	}
	UStaticMeshComponent* F = NewObject<UStaticMeshComponent>(this);
	F->SetMobility(EComponentMobility::Movable);
	F->SetStaticMesh(MeshPlan);
	F->SetMaterial(0, MatFissure);
	F->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	F->SetGenerateOverlapEvents(false);
	F->SetCastShadow(false);
	F->bReceivesDecals = false;
	const FVector N = Normale.GetSafeNormal();
	const FRotator Rot = FRotationMatrix::MakeFromZX(N, FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f))).Rotator();
	const float Echelle = Reglages.TailleFissure / 100.f * FMath::FRandRange(0.8f, 1.2f);
	F->SetWorldLocationAndRotation(Point + N * 0.6f, Rot);
	F->SetWorldScale3D(FVector(Echelle, Echelle, 1.f));
	F->RegisterComponent();
	F->AttachToComponent(C, FAttachmentTransformRules::KeepWorldTransform);

	FVitresFissure Fi;
	Fi.Comp = F;
	Fi.Support = C;
	Fi.Heure = W ? W->GetTimeSeconds() : 0.f;
	Fissures.Add(Fi);
}

void AVitresChelles::LancerEclats(UMeshComponent* C, UMaterialInterface* Verre, const FVector& Point, const FVector& Direction, int32 Nombre)
{
	UWorld* W = GetWorld();
	if (!Reglages.bEclats || !MeshCube || !W || Nombre <= 0 || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	// Les plus vieux eclats laissent la place
	while (Eclats.Num() + Nombre > Reglages.MaxEclats && Eclats.Num() > 0)
	{
		if (UStaticMeshComponent* E = Eclats[0].Comp.Get())
		{
			E->DestroyComponent();
		}
		Eclats.RemoveAt(0);
	}
	Nombre = FMath::Min(Nombre, Reglages.MaxEclats);

	// Zone de la vitre autour du point touche
	FVector Centre = Point;
	FVector Etendue(60.f);
	if (C)
	{
		const FBox Boite = C->Bounds.GetBox();
		Etendue = Boite.GetExtent().ComponentMin(FVector(80.f));
		Centre = Boite.GetClosestPointTo(Point);
	}
	const FVector Dir = Direction.IsNearlyZero() ? FVector::DownVector : Direction.GetSafeNormal();
	for (int32 i = 0; i < Nombre; ++i)
	{
		FVector Decalage(FMath::FRandRange(-Etendue.X, Etendue.X), FMath::FRandRange(-Etendue.Y, Etendue.Y), FMath::FRandRange(-Etendue.Z, Etendue.Z));
		Decalage -= Dir * FVector::DotProduct(Decalage, Dir); // a plat dans la vitre
		const FVector Position = Centre + Decalage * (i < 3 ? 0.2f : 1.f) + Dir * 4.f;

		UStaticMeshComponent* E = NewObject<UStaticMeshComponent>(this);
		E->SetMobility(EComponentMobility::Movable);
		E->SetStaticMesh(MeshCube);
		if (Verre)
		{
			E->SetMaterial(0, Verre);
		}
		E->SetCastShadow(false);
		E->bReceivesDecals = false;
		E->SetGenerateOverlapEvents(false);
		E->SetWorldLocationAndRotation(Position, FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f)));
		const float Taille = FMath::FRandRange(0.03f, 0.11f);
		E->SetWorldScale3D(FVector(Taille, Taille * FMath::FRandRange(0.5f, 1.3f), 0.006f));
		E->SetCollisionProfileName(TEXT("PhysicsActor"));
		E->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		E->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
		E->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		E->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		E->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
		E->RegisterComponent();
		E->SetSimulatePhysics(true);
		E->SetPhysicsLinearVelocity(Dir * FMath::FRandRange(150.f, 450.f) + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-60.f, 160.f)));
		E->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-720.f, 720.f), FMath::FRandRange(-720.f, 720.f), FMath::FRandRange(-720.f, 720.f)));

		FVitresEclat Ec;
		Ec.Comp = E;
		Ec.Fin = Maintenant + Reglages.DureeEclats * FMath::FRandRange(0.7f, 1.f);
		Eclats.Add(Ec);
	}
}

void AVitresChelles::Exploser(const FVector& Point, float Rayon)
{
	UWorld* W = GetWorld();
	if (!W || Rayon <= 0.f)
	{
		return;
	}
	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_WorldStatic);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	Types.AddObjectTypesToQuery(ECC_Vehicle);
	Types.AddObjectTypesToQuery(ECC_PhysicsBody);
	Types.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VitresExplosion), false, this);
	TArray<FOverlapResult> Touches;
	W->OverlapMultiByObjectType(Touches, Point, FQuat::Identity, Types, FCollisionShape::MakeSphere(Rayon), Params);

	TSet<AActor*> VehiculesFaits;
	TArray<int32> Slots;
	int32 Traites = 0;
	for (const FOverlapResult& O : Touches)
	{
		UMeshComponent* C = Cast<UMeshComponent>(O.GetComponent());
		if (!C || ComposantInterdit(C) || ++Traites > 80)
		{
			continue;
		}
		AActor* A = C->GetOwner();
		const FVector Vers = (C->Bounds.Origin - Point).GetSafeNormal();
		if (EstVehicule(A))
		{
			if (!VehiculesFaits.Contains(A))
			{
				VehiculesFaits.Add(A);
				Coups.FindOrAdd(FString::Printf(TEXT("V%p"), A), 0) = FMath::Max(0, Reglages.CoupsVehicule - 1);
				ToucherVehicule(A, C->Bounds.Origin, Vers);
			}
			continue;
		}
		SlotsVerre(C, Slots);
		if (Slots.Num() == 0)
		{
			continue;
		}
		const FVector Proche = C->Bounds.GetBox().GetClosestPointTo(Point);
		if (EstPetite(C))
		{
			for (int32 S : Slots)
			{
				BriserSlot(C, S, Proche, Vers, S == Slots[0]);
			}
		}
		else if (!C->IsA<UInstancedStaticMeshComponent>() && C->Bounds.BoxExtent.GetMax() * 2.f <= 2500.f)
		{
			// grande vitre tout pres de l'explosion : elle casse aussi
			BriserSlot(C, Slots[0], Proche, Vers);
		}
	}
}

bool AVitresChelles::PresDUnJoueur(const FVector& Point, float Distance) const
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return false;
	}
	const float D2 = FMath::Square(Distance);
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* P = PC ? PC->GetPawn() : nullptr;
		if (P && FVector::DistSquared(P->GetActorLocation(), Point) < D2)
		{
			return true;
		}
	}
	return false;
}

void AVitresChelles::Reparer(bool bTout)
{
	UWorld* W = GetWorld();
	const float Maintenant = W ? W->GetTimeSeconds() : 0.f;
	const float Delai = Reglages.ReparationMinutes * 60.f;
	if (!bTout && Delai <= 0.f)
	{
		return;
	}
	const float Distance = Reglages.DistanceReparation * 100.f;
	for (int32 i = Cassees.Num() - 1; i >= 0; --i)
	{
		FVitresCassee& V = Cassees[i];
		UMeshComponent* C = V.Comp.Get();
		if (!C)
		{
			Cassees.RemoveAtSwap(i);
			continue;
		}
		if (!bTout && (Maintenant - V.Heure < Delai || PresDUnJoueur(C->Bounds.Origin, Distance)))
		{
			continue;
		}
		if (V.Slot == INDEX_NONE)
		{
			C->SetVisibility(true, false);
		}
		else if (C->GetMaterial(V.Slot) == MatBrise && V.Origine.IsValid())
		{
			C->SetMaterial(V.Slot, V.Origine.Get());
		}
		if (V.bCollisionCoupee)
		{
			C->SetCollisionEnabled((ECollisionEnabled::Type)V.AncienneCollision);
		}
		Coups.Remove(VitresCle(C, V.Slot));
		Cassees.RemoveAtSwap(i);
	}
	for (int32 i = Fissures.Num() - 1; i >= 0; --i)
	{
		UStaticMeshComponent* F = Fissures[i].Comp.Get();
		if (!F || bTout || !Fissures[i].Support.IsValid() || (Maintenant - Fissures[i].Heure >= Delai && !PresDUnJoueur(F->GetComponentLocation(), Distance)))
		{
			if (F)
			{
				F->DestroyComponent();
			}
			if (UMeshComponent* S = Fissures[i].Support.Get())
			{
				for (int32 k = 0; k < S->GetNumMaterials(); ++k)
				{
					Coups.Remove(VitresCle(S, k));
				}
			}
			Fissures.RemoveAtSwap(i);
		}
	}
	if (bTout)
	{
		Coups.Empty();
	}
}

// =====================================================================================================
// Reseau
// =====================================================================================================

APlayerController* AVitresChelles::PCLocal() const
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->IsLocalController())
		{
			return PC;
		}
	}
	return nullptr;
}

bool AVitresChelles::EstMonTireur(const APlayerState* Tireur) const
{
	const APlayerController* PC = PCLocal();
	return Tireur && PC && PC->PlayerState == Tireur;
}

ARelaisVitres* AVitresChelles::RelaisDe(const APlayerController* PC) const
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return nullptr;
	}
	ARelaisVitres* Premier = nullptr;
	for (TActorIterator<ARelaisVitres> It(W); It; ++It)
	{
		if (PC && It->GetOwner() == PC)
		{
			return *It;
		}
		if (!Premier)
		{
			Premier = *It;
		}
	}
	return PC ? nullptr : Premier;
}

void AVitresChelles::GererRelais()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	TArray<APlayerController*> Servis;
	TArray<ARelaisVitres*> Relais;
	for (TActorIterator<ARelaisVitres> It(W); It; ++It)
	{
		Relais.Add(*It);
	}
	for (ARelaisVitres* R : Relais)
	{
		APlayerController* PC = Cast<APlayerController>(R->GetOwner());
		if (!PC)
		{
			R->Destroy(); // joueur parti
			continue;
		}
		Servis.Add(PC);
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || Servis.Contains(PC))
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.Owner = PC;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		W->SpawnActor<ARelaisVitres>(ARelaisVitres::StaticClass(), FTransform::Identity, Params);
	}
}

void AVitresChelles::Signaler(const FVector& Debut, const FVector& Fin, APlayerState* Tireur)
{
	// 1) tout de suite chez moi
	TraiterTir(Debut, Fin, Tireur);

	// 2) les autres joueurs
	switch (GetNetMode())
	{
	case NM_Standalone:
		return;
	case NM_Client:
		if (ARelaisVitres* R = RelaisDe(PCLocal()))
		{
			R->ServeurTir(Debut, Fin);
		}
		return;
	default:
		{
			const APlayerController* PCTireur = Tireur ? Cast<APlayerController>(Tireur->GetOwner()) : nullptr;
			ARelaisVitres* R = RelaisDe(PCTireur);
			if (!R)
			{
				R = RelaisDe(nullptr);
			}
			if (R)
			{
				R->MultiTir(Debut, Fin, Tireur);
			}
		}
		return;
	}
}

void AVitresChelles::TirRecuServeur(ARelaisVitres* Relais, const FVector& Debut, const FVector& Fin)
{
	APlayerController* PC = Relais ? Cast<APlayerController>(Relais->GetOwner()) : nullptr;
	if (!PC)
	{
		return;
	}
	// Le serveur ne fait pas confiance au client : tir de 1 km au plus, qui part d'a cote du joueur
	if (FVector::DistSquared(Debut, Fin) > FMath::Square(100000.f))
	{
		return;
	}
	if (const APawn* Pion = PC->GetPawn())
	{
		if (FVector::DistSquared(Pion->GetActorLocation(), Debut) > FMath::Square(2000.f))
		{
			return;
		}
	}
	TraiterTir(Debut, Fin, PC->PlayerState);
	Relais->MultiTir(Debut, Fin, PC->PlayerState);
}

// =====================================================================================================
// Tir du joueur local (armes du kit FPS_Game : les munitions qui baissent) et projectiles (arsenal, roquettes...)
// =====================================================================================================

void AVitresChelles::SuivreTirLocal()
{
	APlayerController* PC = PCLocal();
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	UWorld* W = GetWorld();
	if (!Pion || !W)
	{
		ArmeSuivie.Reset();
		MunitionsVues = -1;
		return;
	}
	AActor* Arme = Cast<AActor>(VitresLireObjet(Pion, TEXT("EquippedWeapon")));
	if (Arme != ArmeSuivie.Get())
	{
		ArmeSuivie = Arme;
		MunitionsVues = -1;
	}
	if (!Arme || Arme->IsHidden())
	{
		return; // pas d'arme, ou arme normale cachee (l'arsenal tire des projectiles, suivis plus bas)
	}
	bool bTir = false;
	bool bInfini = false;
	VitresLireBool(Arme, TEXT("InfiniteAmmo"), bInfini);
	int64 Munitions = 0;
	if (!bInfini && VitresLireEntier(Arme, TEXT("AmmoCurrent"), Munitions))
	{
		bTir = MunitionsVues >= 0 && Munitions < MunitionsVues;
		MunitionsVues = Munitions;
	}
	else
	{
		const float Maintenant = W->GetTimeSeconds();
		bTir = PC->IsInputKeyDown(EKeys::LeftMouseButton) && Maintenant - DernierTirClic >= 0.12f;
		if (bTir)
		{
			DernierTirClic = Maintenant;
		}
	}
	if (!bTir || PC->bShowMouseCursor || W->IsPaused())
	{
		return;
	}
	FVector Camera;
	FRotator Regard;
	PC->GetPlayerViewPoint(Camera, Regard);
	float Portee = Reglages.PorteeTir * 100.f;
	const FString Nom = Arme->GetClass()->GetName();
	if (Nom.Contains(TEXT("Knife")) || Nom.Contains(TEXT("Couteau")) || Nom.Contains(TEXT("Sword")) || Nom.Contains(TEXT("Melee")))
	{
		Portee = 350.f;
	}
	Signaler(Camera, Camera + Regard.Vector() * Portee, PC->PlayerState);
}

void AVitresChelles::QuandActeurApparait(AActor* A)
{
	if (!A || A == this || !Reglages.bActif)
	{
		return;
	}
	static const TArray<FString> Projectile = { TEXT("Projectile"), TEXT("Bullet"), TEXT("Balle"), TEXT("Rocket"), TEXT("Roquette"), TEXT("Missile"), TEXT("Grenade"), TEXT("Fireball"), TEXT("BouleDeFeu") };
	if (!A->FindComponentByClass<UProjectileMovementComponent>() && !ClasseContient(A->GetClass(), Projectile))
	{
		return;
	}
	FVitresProjectile P;
	P.Acteur = A;
	P.Position = A->GetActorLocation();
	P.Vitesse = A->GetVelocity();
	Projectiles.Add(P);
}

void AVitresChelles::SuivreProjectiles(float DeltaSeconds)
{
	for (int32 i = Projectiles.Num() - 1; i >= 0; --i)
	{
		FVitresProjectile& P = Projectiles[i];
		AActor* A = P.Acteur.Get();
		if (A && !A->IsPendingKill())
		{
			// Est-ce qu'il explose en finissant ? (nom de la classe, ou bazooka / grenade de l'arsenal)
			bool bExplosif = ClasseContient(A->GetClass(), Reglages.ProjectilesExplosifs);
			int64 Arme = 0;
			if (!bExplosif && A->GetClass()->GetName().Contains(TEXT("ProjectileArsenal")) && VitresLireEntier(A, TEXT("Arme"), Arme))
			{
				bExplosif = Arme == 2 || Arme == 4; // ChellesArsenal::Bazooka, Grenade
			}
			P.bExplosif = bExplosif;

			const FVector Ici = A->GetActorLocation();
			const FVector V = A->GetVelocity();
			if (FVector::DistSquared(Ici, P.Position) > 1.f)
			{
				const FVector Avance = V.IsNearlyZero() ? (Ici - P.Position).GetSafeNormal() : V.GetSafeNormal();
				TraiterTir(P.Position, Ici + Avance * 60.f, A->GetInstigator() ? A->GetInstigator()->GetPlayerState() : nullptr, false, A);
			}
			P.Position = Ici;
			if (!V.IsNearlyZero())
			{
				P.Vitesse = V;
			}
			continue;
		}
		// Le projectile vient de disparaitre : il a touche quelque chose juste devant
		if (!P.Vitesse.IsNearlyZero())
		{
			TraiterTir(P.Position, P.Position + P.Vitesse.GetSafeNormal() * 150.f, nullptr);
		}
		if (P.bExplosif)
		{
			Exploser(P.Position, Reglages.RayonExplosion * 100.f);
		}
		Projectiles.RemoveAtSwap(i);
	}
}

// =====================================================================================================
// Outils et console
// =====================================================================================================

void AVitresChelles::JouerSon(USoundBase* Son, const FVector& Point, float Volume, float Hauteur)
{
	if (Son && GetNetMode() != NM_DedicatedServer && Reglages.VolumeSons > 0.f)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Son, Point, FRotator::ZeroRotator, Volume * Reglages.VolumeSons, Hauteur, 0.f, Attenuation);
	}
}

void AVitresChelles::Message(const FString& Texte) const
{
	UE_LOG(LogTemp, Log, TEXT("[Vitres] %s"), *Texte);
	if (GEngine && GetNetMode() != NM_DedicatedServer)
	{
		GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Cyan, Texte);
	}
}

void AVitresChelles::Commande(const TArray<FString>& Arguments)
{
	const FString Ordre = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("Info"));
	if (Ordre == TEXT("0") || Ordre == TEXT("1"))
	{
		Reglages.bActif = Ordre == TEXT("1");
		Message(Reglages.bActif ? TEXT("Vitres cassables : ACTIVES") : TEXT("Vitres cassables : COUPEES"));
		return;
	}
	if (Ordre.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		ChargerReglages();
		ChargerRessources();
		CacheMateriaux.Empty();
		Message(TEXT("Vitres.txt relu."));
		return;
	}
	if (Ordre.Equals(TEXT("Reparer"), ESearchCase::IgnoreCase))
	{
		const int32 Nb = Cassees.Num();
		Reparer(true);
		Message(FString::Printf(TEXT("%d vitre(s) reparee(s)."), Nb));
		return;
	}
	if (Ordre.Equals(TEXT("Tester"), ESearchCase::IgnoreCase) || Ordre.Equals(TEXT("Quoi"), ESearchCase::IgnoreCase))
	{
		// Ce que vise le joueur (50 m) : quel materiau, est-ce du verre ? "Tester" le casse en plus.
		APlayerController* PC = PCLocal();
		UWorld* W = GetWorld();
		if (!PC || !W)
		{
			return;
		}
		FVector Camera;
		FRotator Regard;
		PC->GetPlayerViewPoint(Camera, Regard);
		const FVector Fin = Camera + Regard.Vector() * 5000.f;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(VitresTest), true, PC->GetPawn());
		Params.bReturnFaceIndex = true;
		FHitResult Impact;
		if (!W->LineTraceSingleByChannel(Impact, Camera, Fin, ECC_Visibility, Params) || !Impact.GetComponent())
		{
			Message(TEXT("Rien de vise a moins de 50 m."));
			return;
		}
		UPrimitiveComponent* C = Impact.GetComponent();
		int32 Section = 0;
		UMaterialInterface* M = Impact.FaceIndex != INDEX_NONE ? C->GetMaterialFromCollisionFaceIndex(Impact.FaceIndex, Section) : nullptr;
		Message(FString::Printf(TEXT("Vise : %s / %s, materiau %s -> %s"), Impact.GetActor() ? *Impact.GetActor()->GetName() : TEXT("?"),
			*C->GetName(), M ? *M->GetName() : TEXT("(inconnu)"), (M && EstVerre(M)) ? TEXT("VERRE") : TEXT("pas du verre")));
		if (Ordre.Equals(TEXT("Tester"), ESearchCase::IgnoreCase))
		{
			Signaler(Camera, Fin, PC->PlayerState);
		}
		return;
	}
	Message(FString::Printf(TEXT("Vitres %s : %d cassee(s), %d fissure(s), %d eclat(s), %d materiau(x) de verre reconnus. Materiau vitre cassee : %s. Reparation apres %.0f min."),
		Reglages.bActif ? TEXT("actives") : TEXT("COUPEES"), Cassees.Num(), Fissures.Num(), Eclats.Num(),
		[this]() { int32 N = 0; for (const TPair<FObjectKey, bool>& P : CacheMateriaux) { N += P.Value ? 1 : 0; } return N; }(),
		MatBrise ? TEXT("OK") : TEXT("ABSENT"), Reglages.ReparationMinutes));
}
