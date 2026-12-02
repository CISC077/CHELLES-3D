// CHELLES 3D - Tourelle de cite : repere le joueur, se tourne, tire ; 3 coups = explosion en flammes
#include "TourellesCites.h"

#include <initializer_list>

#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

static const FName MarqueTourelleCite(TEXT("ChellesTourelleCite"));
static const FName MarqueJoueurHorsJeuCite(TEXT("ChellesHorsJeu"));

#define CITE_MATIERE TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")

namespace
{
	bool CiteLireNombre(UObject* Objet, std::initializer_list<const TCHAR*> Noms, float& Valeur)
	{
		if (!Objet)
		{
			return false;
		}
		for (const TCHAR* Nom : Noms)
		{
			if (FNumericProperty* P = FindFProperty<FNumericProperty>(Objet->GetClass(), Nom))
			{
				const void* Adresse = P->ContainerPtrToValuePtr<void>(Objet);
				Valeur = P->IsFloatingPoint() ? (float)P->GetFloatingPointPropertyValue(Adresse) : (float)P->GetSignedIntPropertyValue(Adresse);
				return true;
			}
		}
		return false;
	}

	bool CiteLireBool(UObject* Objet, std::initializer_list<const TCHAR*> Noms, bool& Valeur)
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

	/** Un morceau de la tourelle en forme simple, qui bloque les balles mais ne gene pas la NavMesh. */
	UStaticMeshComponent* CiteMorceau(AActor* Proprio, USceneComponent* Parent, const TCHAR* Nom, UStaticMesh* Forme, bool bCollision)
	{
		UStaticMeshComponent* C = Proprio->CreateDefaultSubobject<UStaticMeshComponent>(Nom);
		C->SetupAttachment(Parent);
		C->SetStaticMesh(Forme);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(false); // fluidite : pas d'ombre dynamique
		C->bCastDynamicShadow = false;
		C->SetGenerateOverlapEvents(false);
		C->SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAllDynamic_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		C->LDMaxDrawDistance = 25000.f; // invisible au-dela de 250 m
		C->CachedMaxDrawDistance = 25000.f;
		return C;
	}
}

ATourelleCite::ATourelleCite()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	bReplicates = true;
	SetReplicateMovement(false);
	SetCanBeDamaged(true);
	NetUpdateFrequency = 6.f;
	NetCullDistanceSquared = FMath::Square(30000.f);
	Tags.Add(MarqueTourelleCite);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> FCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FCylindre(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FSphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	Racine = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	RootComponent = Racine;

	// Les formes de base font 100 cm et sont centrees.
	// Socle large et bas (120 x 30 cm)
	Socle = CiteMorceau(this, Racine, TEXT("Socle"), FCylindre.Object, true);
	Socle->SetRelativeLocation(FVector(0.f, 0.f, 15.f));
	Socle->SetRelativeScale3D(FVector(1.2f, 1.2f, 0.3f));

	// Colonne (45 cm de large, de 30 a 145 cm)
	Colonne = CiteMorceau(this, Racine, TEXT("Colonne"), FCylindre.Object, true);
	Colonne->SetRelativeLocation(FVector(0.f, 0.f, 87.f));
	Colonne->SetRelativeScale3D(FVector(0.45f, 0.45f, 1.15f));

	// Tete qui tourne (pivot a 170 cm)
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(Racine);
	Pivot->SetRelativeLocation(FVector(0.f, 0.f, 170.f));

	Tete = CiteMorceau(this, Pivot, TEXT("Tete"), FCube.Object, true);
	Tete->SetRelativeScale3D(FVector(0.95f, 0.8f, 0.5f));

	// Deux canons vers l'avant (cylindres couches)
	CanonGauche = CiteMorceau(this, Pivot, TEXT("CanonGauche"), FCylindre.Object, false);
	CanonGauche->SetRelativeLocation(FVector(85.f, -22.f, -5.f));
	CanonGauche->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	CanonGauche->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.85f));

	CanonDroit = CiteMorceau(this, Pivot, TEXT("CanonDroit"), FCylindre.Object, false);
	CanonDroit->SetRelativeLocation(FVector(85.f, 22.f, -5.f));
	CanonDroit->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	CanonDroit->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.85f));

	// Oeil (rouge quand elle t'a repere)
	Oeil = CiteMorceau(this, Pivot, TEXT("Oeil"), FSphere.Object, false);
	Oeil->SetRelativeLocation(FVector(46.f, 0.f, 10.f));
	Oeil->SetRelativeScale3D(FVector(0.2f));

	// Bande de couleur sur le dessus (signature CHELLES 3D)
	Bande = CiteMorceau(this, Pivot, TEXT("Bande"), FCube.Object, false);
	Bande->SetRelativeLocation(FVector(0.f, 0.f, 26.f));
	Bande->SetRelativeScale3D(FVector(0.97f, 0.18f, 0.04f));
}

void ATourelleCite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATourelleCite, Cible);
	DOREPLIFETIME(ATourelleCite, Coups);
	DOREPLIFETIME(ATourelleCite, bDetruite);
}

void ATourelleCite::BeginPlay()
{
	Super::BeginPlay();
	const FReglagesTourellesCites& R = ReglagesTourellesCites();
	SetActorScale3D(FVector(R.Echelle));
	Cap = 0.f;
	UWorld* W = GetWorld();
	NaissanceLocale = W ? W->GetTimeSeconds() : 0.f;

	if (GetNetMode() != NM_DedicatedServer)
	{
		PreparerApparence();
		PSExplosion = Cast<UParticleSystem>(ChargerObjetTourellesCites(R.EffetExplosion, UParticleSystem::StaticClass()));
		PSFeu = Cast<UParticleSystem>(ChargerObjetTourellesCites(R.EffetFeu, UParticleSystem::StaticClass()));
		PSFumee = Cast<UParticleSystem>(ChargerObjetTourellesCites(R.EffetFumee, UParticleSystem::StaticClass()));
		PSEtincelles = Cast<UParticleSystem>(ChargerObjetTourellesCites(R.EffetEtincelles, UParticleSystem::StaticClass()));
		SExplosion = Cast<USoundBase>(ChargerObjetTourellesCites(R.SonExplosion, USoundBase::StaticClass()));
		FormeCylindre = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

		Attenuation = NewObject<USoundAttenuation>(this);
		Attenuation->Attenuation.bAttenuate = true;
		Attenuation->Attenuation.bSpatialize = true;
		Attenuation->Attenuation.AttenuationShapeExtents = FVector(300.f);
		Attenuation->Attenuation.FalloffDistance = 6000.f;
	}
	if (HasAuthority())
	{
		ProchainChoix = NaissanceLocale + FMath::FRandRange(0.f, 0.5f); // pas toutes en meme temps
	}
	// Tourelle arrivee deja abimee chez un joueur qui rejoint : on applique son etat, sans explosion
	CoupsVus = 0;
	bDetruiteVue = false;
	MettreAJourVisuel(false);
	UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %s"), *Resume());
}

void ATourelleCite::EndPlay(const EEndPlayReason::Type Raison)
{
	ArreterBoucle(BoucleFeu);
	ArreterBoucle(BoucleFumee);
	Super::EndPlay(Raison);
}

void ATourelleCite::PreparerApparence()
{
	const FReglagesTourellesCites& R = ReglagesTourellesCites();
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, CITE_MATIERE);
	if (Base)
	{
		MatCorps = UMaterialInstanceDynamic::Create(Base, this);
		MatAccent = UMaterialInstanceDynamic::Create(Base, this);
		MatOeil = UMaterialInstanceDynamic::Create(Base, this);
		MatTraceur = UMaterialInstanceDynamic::Create(Base, this);
		MatTraceur->SetVectorParameterValue(TEXT("Color"), R.CouleurTraceur * 6.f);
		for (UStaticMeshComponent* C : { Socle, Colonne, Tete, CanonGauche, CanonDroit })
		{
			C->SetMaterial(0, MatCorps);
		}
		Bande->SetMaterial(0, MatAccent);
		Oeil->SetMaterial(0, MatOeil);
		Teinter(R.CouleurCorps, R.CouleurAccent);
		MatOeil->SetVectorParameterValue(TEXT("Color"), R.CouleurOeilRepos * 4.f);
	}

	// Modele 3D au choix (Modele= dans Tourelles.txt) a la place de la tete en formes simples
	if (!R.Modele.IsEmpty())
	{
		if (UStaticMesh* Modele = Cast<UStaticMesh>(ChargerObjetTourellesCites(R.Modele, UStaticMesh::StaticClass())))
		{
			Tete->SetStaticMesh(Modele);
			Tete->SetRelativeScale3D(FVector(1.f));
			Tete->SetRelativeLocation(FVector(0.f, 0.f, -170.f)); // le modele est pose au sol
			for (int32 i = 0; i < Tete->GetNumMaterials(); ++i)
			{
				Tete->SetMaterial(i, nullptr);
			}
			for (UStaticMeshComponent* C : { Socle, Colonne, CanonGauche, CanonDroit, Bande, Oeil })
			{
				C->SetVisibility(false);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
	}
}

void ATourelleCite::Teinter(const FLinearColor& Corps, const FLinearColor& Accent)
{
	if (MatCorps)
	{
		MatCorps->SetVectorParameterValue(TEXT("Color"), Corps);
	}
	if (MatAccent)
	{
		MatAccent->SetVectorParameterValue(TEXT("Color"), Accent * 3.f);
	}
}

FString ATourelleCite::Resume() const
{
	const FVector P = GetActorLocation();
	return FString::Printf(TEXT("%s a X=%.0f Y=%.0f Z=%.0f : %s, %d coup(s), cible %s"), *GetName(), P.X, P.Y, P.Z,
		bDetruite ? TEXT("DETRUITE") : TEXT("en service"), (int32)Coups, *GetNameSafe(Cible));
}

FVector ATourelleCite::Centre() const
{
	return Pivot->GetComponentLocation();
}

FVector ATourelleCite::BoutDuCanon(bool bGauche) const
{
	const UStaticMeshComponent* C = bGauche ? CanonGauche : CanonDroit;
	return C->GetComponentLocation() + Pivot->GetForwardVector() * 45.f * GetActorScale3D().X;
}

bool ATourelleCite::EffetsPermis() const
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return true;
	}
	return FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation())
		<= FMath::Square(ReglagesTourellesCites().DistanceEffets);
}

// ---------------------------------------------------------------------- Chaque image

void ATourelleCite::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	Temps += DeltaSeconds;
	AdapterCadence(Maintenant);

	if (HasAuthority())
	{
		TickServeur(Maintenant);
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!bDetruite)
	{
		Viser(DeltaSeconds);
		// L'oeil clignote en rouge quand elle a quelqu'un en vue
		if (MatOeil)
		{
			const FReglagesTourellesCites& R = ReglagesTourellesCites();
			const bool bAlerte = IsValid(Cible);
			const float Pulse = bAlerte ? (FMath::Sin(Temps * 14.f) > 0.f ? 6.f : 2.f) : 3.f;
			MatOeil->SetVectorParameterValue(TEXT("Color"), (bAlerte ? R.CouleurOeilAlerte : R.CouleurOeilRepos) * Pulse);
		}
	}
	// Balles tracantes tres courtes
	for (int32 i = Traceurs.Num() - 1; i >= 0; --i)
	{
		FTraceur& T = Traceurs[i];
		T.Age += DeltaSeconds;
		UStaticMeshComponent* Forme = T.Forme.Get();
		if (!Forme || T.Age > 0.07f)
		{
			if (Forme)
			{
				Forme->DestroyComponent();
			}
			Traceurs.RemoveAtSwap(i);
		}
	}
	// Fin des flammes / de la fumee
	if (BoucleFeu && FinFlammes > 0.f && Maintenant >= FinFlammes)
	{
		ArreterBoucle(BoucleFeu);
	}
	if (BoucleFumee && FinFumee > 0.f && Maintenant >= FinFumee)
	{
		ArreterBoucle(BoucleFumee);
	}
}

void ATourelleCite::AdapterCadence(float Maintenant)
{
	if (Maintenant < ProchaineCadence)
	{
		return;
	}
	ProchaineCadence = Maintenant + 1.f;
	// Personne a moins de 90 m : elle "dort" (2 fois par seconde). Sinon chaque image (rotation fluide).
	const float Reveil = FMath::Square(FMath::Max(9000.f, (ReglagesTourellesCites().PorteeMetres + ReglagesTourellesCites().AlerteMetres) * 150.f));
	bool bQuelquUn = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* Pion = PC ? PC->GetPawn() : nullptr;
		if (Pion && FVector::DistSquared(Pion->GetActorLocation(), GetActorLocation()) < Reveil)
		{
			bQuelquUn = true;
			break;
		}
	}
	const bool bVisuel = GetNetMode() != NM_DedicatedServer;
	const float Voulu = bQuelquUn ? (bVisuel ? 0.f : 0.1f) : 0.5f;
	if (!FMath::IsNearlyEqual(GetActorTickInterval(), Voulu))
	{
		SetActorTickInterval(Voulu);
	}
}

void ATourelleCite::Viser(float DeltaSeconds)
{
	float CapVoulu;
	float HausseVoulue = 0.f;
	if (IsValid(Cible))
	{
		const FVector Vers = Cible->GetActorLocation() + FVector(0.f, 0.f, 30.f) - Pivot->GetComponentLocation();
		const FRotator Locale = GetActorTransform().InverseTransformVectorNoScale(Vers).Rotation();
		CapVoulu = Locale.Yaw;
		HausseVoulue = FMath::Clamp(Locale.Pitch, -30.f, 45.f);
	}
	else
	{
		CapVoulu = 50.f * FMath::Sin(Temps * 0.3f); // elle surveille en balayant doucement
	}
	const FRotator Nouveau = FMath::RInterpTo(FRotator(Hausse, Cap, 0.f), FRotator(HausseVoulue, CapVoulu, 0.f),
		FMath::Min(DeltaSeconds, 0.5f), ReglagesTourellesCites().VitesseRotation);
	Cap = FRotator::NormalizeAxis(Nouveau.Yaw);
	Hausse = Nouveau.Pitch;
	Pivot->SetRelativeRotation(FRotator(Hausse, Cap, 0.f));
}

// ---------------------------------------------------------------------- Serveur : cible et tirs

bool ATourelleCite::JoueurVivant(APawn* Pion) const
{
	if (!IsValid(Pion) || Pion->IsPendingKillPending() || !Pion->IsPlayerControlled() || Pion->Tags.Contains(MarqueJoueurHorsJeuCite))
	{
		return false;
	}
	if (!Pion->IsA(ACharacter::StaticClass()))
	{
		return false; // en voiture / a cheval : on laisse passer
	}
	bool bMort = false;
	if (CiteLireBool(Pion, { TEXT("IsDead"), TEXT("isDead"), TEXT("bIsDead"), TEXT("Dead") }, bMort) && bMort)
	{
		return false;
	}
	float Vie = 1.f;
	if (CiteLireNombre(Pion, { TEXT("HealthCurrent"), TEXT("Health") }, Vie) && Vie <= 0.f)
	{
		return false;
	}
	return true;
}

bool ATourelleCite::PointVise(APawn* Pion, FVector& Point) const
{
	ACharacter* Perso = Cast<ACharacter>(Pion);
	if (!Perso)
	{
		return false;
	}
	USkeletalMeshComponent* Mesh = Perso->GetMesh();
	for (const TCHAR* Os : { TEXT("spine_03"), TEXT("spine_02"), TEXT("pelvis") })
	{
		if (Mesh && Mesh->DoesSocketExist(Os))
		{
			Point = Mesh->GetSocketLocation(Os);
			return true;
		}
	}
	const float Demi = Perso->GetCapsuleComponent() ? Perso->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.f;
	Point = Perso->GetActorLocation() + FVector(0.f, 0.f, Demi * 0.3f);
	return true;
}

bool ATourelleCite::EstVisible(APawn* Pion, const FVector& Point) const
{
	const FVector Depart = Pivot->GetComponentLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VueTourelleCite), false, this);
	FHitResult Impact;
	if (!GetWorld()->LineTraceSingleByChannel(Impact, Depart, Point, ECC_Visibility, Params))
	{
		return true;
	}
	const AActor* Touche = Impact.GetActor();
	if (Touche == Pion || (Touche && (Touche->GetAttachParentActor() == Pion || Touche->GetOwner() == Pion)))
	{
		return true;
	}
	return Impact.Distance >= (Point - Depart).Size() - 60.f;
}

APawn* ATourelleCite::ChoisirCible(float PorteeCm) const
{
	const FVector Ici = Pivot->GetComponentLocation();
	APawn* Meilleur = nullptr;
	float MeilleureDistance = FMath::Square(PorteeCm);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		APawn* Pion = PC ? PC->GetPawn() : nullptr;
		if (!JoueurVivant(Pion))
		{
			continue;
		}
		float D = FVector::DistSquared(Pion->GetActorLocation(), Ici);
		if (Pion == Cible)
		{
			D *= 0.6f; // garde sa cible
		}
		if (D >= MeilleureDistance)
		{
			continue;
		}
		FVector Point;
		if (PointVise(Pion, Point) && EstVisible(Pion, Point))
		{
			MeilleureDistance = D;
			Meilleur = Pion;
		}
	}
	return Meilleur;
}

void ATourelleCite::TickServeur(float Maintenant)
{
	const FReglagesTourellesCites& R = ReglagesTourellesCites();
	if (bDetruite)
	{
		if (R.ReapparitionMinutes > 0.f && Maintenant >= MomentReapparition)
		{
			Reparer();
		}
		return;
	}
	if (!R.bActif)
	{
		if (Cible)
		{
			Cible = nullptr;
			OnRep_Cible();
		}
		return;
	}
	const float Portee = R.PorteeMetres * 100.f;
	// Si on lui tire dessus de loin, elle riposte un peu plus loin que d'habitude
	const float PorteeTir = Maintenant < RiposteJusqua ? Portee * 1.6f : Portee;
	if (Maintenant >= ProchainChoix || (Cible && !JoueurVivant(Cible)))
	{
		ProchainChoix = Maintenant + 0.4f;
		APawn* Nouvelle = ChoisirCible(FMath::Max(PorteeTir, Portee + R.AlerteMetres * 100.f));
		if (Nouvelle != Cible)
		{
			Cible = Nouvelle;
			MomentRepere = Maintenant;
			OnRep_Cible();
		}
	}
	if (!Cible || Maintenant < ProchainTir || Maintenant < MomentRepere + R.DelaiAvantTir)
	{
		return;
	}
	FVector Point;
	if (!PointVise(Cible, Point) || FVector::Dist(Point, Pivot->GetComponentLocation()) > PorteeTir)
	{
		return; // repere mais encore trop loin : elle le suit des yeux
	}
	ProchainTir = Maintenant + 1.f / R.TirsParSeconde;
	bCanonGauche = !bCanonGauche;
	const FVector Depart = BoutDuCanon(bCanonGauche);
	const FVector Direction = (Point - Depart).GetSafeNormal();
	const bool bTouche = FMath::FRand() < R.Precision;
	FVector Fin = Point;
	if (bTouche && R.Degats > 0.f)
	{
		FHitResult Coup(Cible, nullptr, Point, -Direction);
		Coup.bBlockingHit = true;
		Coup.TraceStart = Depart;
		Coup.TraceEnd = Point;
		Coup.Distance = FVector::Dist(Depart, Point);
		if (ACharacter* Perso = Cast<ACharacter>(Cible))
		{
			Coup.Component = Perso->GetMesh();
		}
		UGameplayStatics::ApplyPointDamage(Cible, R.Degats, Direction, Coup, nullptr, this, UDamageType::StaticClass());
	}
	else
	{
		// Rate : la balle passe a cote et s'arrete sur le decor
		const FVector Ecart = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-0.6f, 0.4f)).GetSafeNormal()
			* FMath::FRandRange(60.f, 160.f);
		const FVector Loin = Depart + ((Point + Ecart) - Depart).GetSafeNormal() * (PorteeTir + 1500.f);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TirRateTourelleCite), false, this);
		Params.AddIgnoredActor(Cible);
		FHitResult Impact;
		Fin = GetWorld()->LineTraceSingleByChannel(Impact, Depart, Loin, ECC_Visibility, Params) ? Impact.ImpactPoint : Loin;
	}
	MulticastTir(Fin, bTouche);
}

void ATourelleCite::MulticastTir_Implementation(FVector_NetQuantize Fin, bool bTouche)
{
	if (GetNetMode() == NM_DedicatedServer || bDetruite)
	{
		return;
	}
	if (!HasAuthority())
	{
		bCanonGauche = !bCanonGauche;
	}
	const FVector Debut = BoutDuCanon(bCanonGauche);
	const FVector Trajet = (FVector)Fin - Debut;
	const float Longueur = Trajet.Size();
	if (FormeCylindre && Longueur > 1.f)
	{
		UStaticMeshComponent* Rayon = NewObject<UStaticMeshComponent>(this);
		Rayon->SetStaticMesh(FormeCylindre);
		Rayon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rayon->SetCastShadow(false);
		Rayon->SetCanEverAffectNavigation(false);
		Rayon->SetAbsolute(true, true, true);
		Rayon->SetupAttachment(Racine);
		Rayon->SetWorldLocationAndRotation(Debut + Trajet * 0.5f, FRotationMatrix::MakeFromZ(Trajet / Longueur).Rotator());
		Rayon->SetWorldScale3D(FVector(0.03f, 0.03f, Longueur / 100.f));
		if (MatTraceur)
		{
			Rayon->SetMaterial(0, MatTraceur);
		}
		Rayon->RegisterComponent();
		FTraceur Nouveau;
		Nouveau.Forme = Rayon;
		Traceurs.Add(Nouveau);
	}
	if (!bTouche && PSEtincelles && EffetsPermis())
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), PSEtincelles, (FVector)Fin, (-Trajet).Rotation(), FVector(0.5f), true);
	}
	JouerSon(0, ReglagesTourellesCites().VolumeTir, Debut);
}

void ATourelleCite::OnRep_Cible()
{
	// Nouveau joueur repere : deux bips graves
	if (IsValid(Cible) && GetNetMode() != NM_DedicatedServer)
	{
		JouerSon(1, FMath::Max(0.3f, ReglagesTourellesCites().VolumeTir), Centre());
	}
}

// ---------------------------------------------------------------------- Coups recus / destruction

float ATourelleCite::TakeDamage(float Degats, FDamageEvent const& Evenement, AController* Auteur, AActor* Causeur)
{
	const float Resultat = Super::TakeDamage(Degats, Evenement, Auteur, Causeur);
	if (!HasAuthority() || bDetruite || Degats <= 0.f)
	{
		return Resultat;
	}
	if (Causeur && Causeur->IsA(ATourelleCite::StaticClass()))
	{
		return Resultat; // les tourelles ne se detruisent pas entre elles
	}
	APawn* Tireur = Auteur ? Auteur->GetPawn() : nullptr;
	const bool bJoueur = Auteur && Auteur->IsA(APlayerController::StaticClass());
	if (!bJoueur && Auteur && !ReglagesTourellesCites().bCoupsDesEnnemis)
	{
		return Resultat; // un ennemi qui la touche par hasard
	}
	const float Poids = FMath::Clamp(Degats / ReglagesTourellesCites().DegatsReference, 1.f, 3.f);
	RecevoirCoup(Poids, 0, Tireur);
	return Resultat;
}

void ATourelleCite::RecevoirCoup(float Poids, uint8 Origine, APawn* Tireur)
{
	UWorld* W = GetWorld();
	if (!HasAuthority() || bDetruite || !W)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	// Le meme coup de feu peut arriver deux fois (degats de l'arme ET tir vu par le joueur) : on n'en garde qu'un
	if (DerniereOrigine != 255 && Origine != DerniereOrigine && Maintenant - DernierCoup < 0.4f)
	{
		return;
	}
	DerniereOrigine = Origine;
	DernierCoup = Maintenant;

	const FReglagesTourellesCites& R = ReglagesTourellesCites();
	CoupsRecus += Poids;
	// Elle se retourne contre celui qui l'attaque
	if (JoueurVivant(Tireur))
	{
		RiposteJusqua = Maintenant + 8.f;
		if (Cible != Tireur)
		{
			Cible = Tireur;
			MomentRepere = Maintenant - R.DelaiAvantTir * 0.5f;
			OnRep_Cible();
		}
	}
	if (CoupsRecus >= R.CoupsPourDetruire)
	{
		Detruire();
		return;
	}
	Coups = (uint8)FMath::Clamp(FMath::FloorToInt(CoupsRecus), 0, 250);
	OnRep_Etat();
	UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %s touchee (%.1f / %.0f)"), *GetName(), CoupsRecus, R.CoupsPourDetruire);
}

void ATourelleCite::Detruire()
{
	if (!HasAuthority() || bDetruite)
	{
		return;
	}
	const FReglagesTourellesCites& R = ReglagesTourellesCites();
	bDetruite = true;
	Coups = (uint8)FMath::Clamp(FMath::CeilToInt(R.CoupsPourDetruire), 0, 250);
	Cible = nullptr;
	MomentReapparition = GetWorld()->GetTimeSeconds() + R.ReapparitionMinutes * 60.f;
	ForceNetUpdate();
	OnRep_Etat();
	UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %s DETRUITE (reapparition dans %.0f min)"), *GetName(), R.ReapparitionMinutes);
}

void ATourelleCite::Reparer()
{
	if (!HasAuthority())
	{
		return;
	}
	bDetruite = false;
	Coups = 0;
	CoupsRecus = 0.f;
	Cible = nullptr;
	DerniereOrigine = 255;
	ForceNetUpdate();
	OnRep_Etat();
}

void ATourelleCite::OnRep_Etat()
{
	MettreAJourVisuel(true);
}

void ATourelleCite::ArreterBoucle(UParticleSystemComponent*& Boucle)
{
	if (Boucle)
	{
		Boucle->DeactivateSystem();
		UParticleSystemComponent* AFinir = Boucle;
		Boucle = nullptr;
		// on laisse 3 s aux dernieres particules pour s'eteindre
		FTimerHandle Minuteur;
		TWeakObjectPtr<UParticleSystemComponent> Faible(AFinir);
		GetWorldTimerManager().SetTimer(Minuteur, FTimerDelegate::CreateLambda([Faible]()
		{
			if (Faible.IsValid())
			{
				Faible->DestroyComponent();
			}
		}), 3.f, false);
	}
}

void ATourelleCite::MettreAJourVisuel(bool bAvecExplosion)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		CoupsVus = Coups;
		bDetruiteVue = bDetruite;
		return;
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const FReglagesTourellesCites& R = ReglagesTourellesCites();
	const float Maintenant = W->GetTimeSeconds();
	const bool bEffets = EffetsPermis();
	const FVector Haut = Centre();

	// ---- Remise a neuf
	if (!bDetruite && bDetruiteVue)
	{
		ArreterBoucle(BoucleFeu);
		ArreterBoucle(BoucleFumee);
		Pivot->SetRelativeLocation(FVector(0.f, 0.f, 170.f));
		Pivot->SetRelativeRotation(FRotator::ZeroRotator);
		for (UStaticMeshComponent* C : { CanonGauche, CanonDroit, Oeil, Bande })
		{
			C->SetVisibility(R.Modele.IsEmpty());
		}
		Tete->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
		Teinter(R.CouleurCorps, R.CouleurAccent);
		Cap = 0.f;
		Hausse = 0.f;
	}
	// ---- Abimee : etincelles au 1er coup, fumee ensuite
	if (!bDetruite && Coups > CoupsVus)
	{
		if (bEffets && PSEtincelles)
		{
			UGameplayStatics::SpawnEmitterAtLocation(W, PSEtincelles, Haut, FRotator(90.f, 0.f, 0.f), FVector(1.f), true);
		}
		if (bEffets && PSFumee && !BoucleFumee)
		{
			BoucleFumee = UGameplayStatics::SpawnEmitterAttached(PSFumee, Racine, NAME_None, FVector(0.f, 0.f, 190.f), FRotator::ZeroRotator,
				FVector(0.5f), EAttachLocation::KeepRelativeOffset, false);
			FinFumee = 0.f; // tant qu'elle est abimee
		}
		// teinte plus sombre a chaque coup
		const float Usure = FMath::Clamp((float)Coups / FMath::Max(1.f, R.CoupsPourDetruire), 0.f, 1.f);
		Teinter(R.CouleurCorps * (1.f - Usure) + FLinearColor(0.01f, 0.01f, 0.01f) * Usure, R.CouleurAccent * (1.f - 0.6f * Usure));
	}
	// ---- Detruite : EXPLOSION puis flammes
	if (bDetruite && !bDetruiteVue)
	{
		// Pas d'explosion pour un joueur qui arrive et trouve une epave (ou une tourelle a peine creee chez lui)
		const bool bBoum = bAvecExplosion && Maintenant - NaissanceLocale > 0.5f;
		if (bBoum && bEffets && PSExplosion)
		{
			UGameplayStatics::SpawnEmitterAtLocation(W, PSExplosion, Haut, FRotator::ZeroRotator, FVector(1.2f), true);
		}
		if (bBoum && SExplosion && R.VolumeExplosion > 0.f)
		{
			UGameplayStatics::PlaySoundAtLocation(this, SExplosion, Haut, FRotator::ZeroRotator, R.VolumeExplosion, 1.f, 0.f, Attenuation);
		}
		if (bEffets && PSFeu && R.DureeFlammes > 0.f && !BoucleFeu)
		{
			BoucleFeu = UGameplayStatics::SpawnEmitterAttached(PSFeu, Racine, NAME_None, FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator,
				FVector(1.f), EAttachLocation::KeepRelativeOffset, false);
		}
		FinFlammes = Maintenant + R.DureeFlammes;
		if (BoucleFumee)
		{
			FinFumee = Maintenant + R.DureeFlammes + 8.f;
		}
		// La tete tombe sur le cote, carbonisee ; les canons sont arraches
		Pivot->SetRelativeLocation(FVector(25.f, 15.f, 120.f));
		Pivot->SetRelativeRotation(FRotator(-35.f, Cap + 20.f, 25.f));
		for (UStaticMeshComponent* C : { CanonGauche, CanonDroit, Oeil, Bande })
		{
			C->SetVisibility(false);
		}
		Tete->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Teinter(FLinearColor(0.008f, 0.008f, 0.008f), FLinearColor(0.02f, 0.01f, 0.f));
		for (FTraceur& T : Traceurs)
		{
			if (T.Forme.IsValid())
			{
				T.Forme->DestroyComponent();
			}
		}
		Traceurs.Reset();
	}
	CoupsVus = Coups;
	bDetruiteVue = bDetruite;
}

void ATourelleCite::JouerSon(int32 Genre, float Volume, const FVector& Ou)
{
	if (GetNetMode() == NM_DedicatedServer || Volume <= 0.f || !GetWorld())
	{
		return;
	}
	USonTourelleCite* Son = NewObject<USonTourelleCite>(this);
	Son->Genre = Genre;
	UAudioComponent* Lecteur = UGameplayStatics::SpawnSoundAtLocation(this, Son, Ou, FRotator::ZeroRotator, Volume,
		FMath::FRandRange(0.94f, 1.06f), 0.f, Attenuation, nullptr, true);
	if (!Lecteur)
	{
		return;
	}
	TWeakObjectPtr<UAudioComponent> Faible(Lecteur);
	FTimerHandle Minuteur;
	GetWorldTimerManager().SetTimer(Minuteur, FTimerDelegate::CreateLambda([Faible]()
	{
		if (Faible.IsValid())
		{
			Faible->Stop();
		}
	}), Genre == 0 ? 0.25f : 0.4f, false);
}
