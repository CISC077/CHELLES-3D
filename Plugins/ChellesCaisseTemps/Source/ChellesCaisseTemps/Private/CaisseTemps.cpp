// CHELLES 3D - Caisse du temps de jeu : la caisse lumineuse posee devant le joueur
#include "CaisseTempsChelles.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

using namespace ChellesCaisseTemps;

ACaisseTemps::ACaisseTemps()
{
	bReplicates = true;
	bOnlyRelevantToOwner = true;   // seul son joueur la voit et peut l'ouvrir
	bAlwaysRelevant = false;
	SetReplicatingMovement(true);  // elle peut revenir devant le joueur
	NetUpdateFrequency = 2.f;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;

	Racine = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	Racine->SetMobility(EComponentMobility::Movable);
	RootComponent = Racine;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylindre(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Modele = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Modele"));
	Modele->SetupAttachment(Racine);
	Modele->SetMobility(EComponentMobility::Movable);
	Modele->SetCollisionEnabled(ECollisionEnabled::NoCollision); // on marche dessus pour l'ouvrir
	Modele->SetCanEverAffectNavigation(false);
	if (Cube.Succeeded())
	{
		Modele->SetStaticMesh(Cube.Object); // remplace par le coffre du pack Viking au demarrage
		Modele->SetRelativeScale3D(FVector(0.9f, 0.6f, 0.55f));
		Modele->SetRelativeLocation(FVector(0.f, 0.f, 27.5f));
	}

	// Colonne de lumiere au-dessus : on la voit de loin
	Colonne = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Colonne"));
	Colonne->SetupAttachment(Racine);
	Colonne->SetMobility(EComponentMobility::Movable);
	Colonne->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Colonne->SetCanEverAffectNavigation(false);
	Colonne->CastShadow = false;
	if (Cylindre.Succeeded())
	{
		Colonne->SetStaticMesh(Cylindre.Object);
		Colonne->SetRelativeScale3D(FVector(0.08f, 0.08f, 30.f));
		Colonne->SetRelativeLocation(FVector(0.f, 0.f, 1550.f));
	}

	Lumiere = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lumiere"));
	Lumiere->SetupAttachment(Racine);
	Lumiere->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Lumiere->SetIntensity(4000.f);
	Lumiere->SetAttenuationRadius(450.f);
	Lumiere->SetCastShadows(false);
	Lumiere->SetMobility(EComponentMobility::Movable);
}

void ACaisseTemps::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACaisseTemps, Rarete);
	DOREPLIFETIME(ACaisseTemps, bOuvert);
}

void ACaisseTemps::BeginPlay()
{
	Super::BeginPlay();
	Habiller();
}

void ACaisseTemps::OnRep_Etat()
{
	Habiller();
}

void ACaisseTemps::Colorer(UStaticMeshComponent* C, const FLinearColor& Couleur)
{
	if (!C)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Deja = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0)))
	{
		Deja->SetVectorParameterValue(TEXT("Color"), Couleur);
		return;
	}
	UMaterialInterface* Forme = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0, Forme ? Forme : C->GetMaterial(0)))
	{
		M->SetVectorParameterValue(TEXT("Color"), Couleur);
	}
}

void ACaisseTemps::Habiller()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FLinearColor Couleur = CouleurCaisse(Rarete);
	Lumiere->SetLightColor(Couleur);
	Lumiere->SetIntensity(bOuvert ? 800.f : (Rarete == Legendaire ? 8000.f : 4000.f));
	Colonne->SetVisibility(!bOuvert);
	if (!bHabille || bHabilleOuvert != bOuvert)
	{
		FReglagesCaisseTemps R;
		ChargerReglagesCaisse(R);
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, bOuvert ? *R.ModeleOuvert : *R.ModeleCaisse, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!M && bOuvert)
		{
			M = LoadObject<UStaticMesh>(nullptr, *R.ModeleCaisse, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (M)
		{
			Modele->SetStaticMesh(M);
			// le plus grand cote fait environ 1,1 m, pose sur le sol
			const FBoxSphereBounds B = M->GetBounds();
			const float Grand = 2.f * FMath::Max(B.BoxExtent.X, B.BoxExtent.Y);
			const float K = Grand > 1.f ? FMath::Clamp(110.f / Grand, 0.05f, 20.f) : 1.f;
			Modele->SetRelativeScale3D(FVector(K));
			Modele->SetRelativeLocation(FVector(-B.Origin.X * K, -B.Origin.Y * K, -(B.Origin.Z - B.BoxExtent.Z) * K));
		}
		else if (!bHabille)
		{
			Colorer(Modele, Couleur * 0.6f); // pack absent : simple boite coloree
		}
		bHabille = true;
		bHabilleOuvert = bOuvert;
	}
	Colorer(Colonne, Couleur);
	if (bOuvert && !bSonJoue)
	{
		bSonJoue = true;
		FReglagesCaisseTemps R;
		ChargerReglagesCaisse(R);
		if (USoundBase* Son = LoadObject<USoundBase>(nullptr, *R.SonOuverture, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Son, Centre(), 1.f, 1.f);
		}
	}
}

void ACaisseTemps::Ouvrir()
{
	if (bOuvert)
	{
		return;
	}
	bOuvert = true;
	ForceNetUpdate();
	Habiller();
	SetLifeSpan(8.f);
}

FVector ACaisseTemps::Centre() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 40.f);
}

void ACaisseTemps::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Temps += DeltaSeconds;
	if (GetNetMode() == NM_DedicatedServer || bOuvert)
	{
		return;
	}
	// la lumiere "respire" doucement
	const float Base = Rarete == Legendaire ? 8000.f : 4000.f;
	Lumiere->SetIntensity(Base * (0.7f + 0.3f * FMath::Sin(Temps * 3.f)));
}
