// CHELLES 3D - Rythme : relais par joueur et caisse larguee
#include "RythmeChelles.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

// =====================================================================================================
// Relais
// =====================================================================================================

ARelaisRythme::ARelaisRythme()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	bOnlyRelevantToOwner = false;
	NetUpdateFrequency = 1.f;
	SetReplicatingMovement(false);
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = false;
}

void ARelaisRythme::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARelaisRythme, Nom);
	DOREPLIFETIME(ARelaisRythme, Kills);
	DOREPLIFETIME(ARelaisRythme, Morts);
}

ARythmeChelles* ARelaisRythme::Gestionnaire() const
{
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<ARythmeChelles> It(W); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ARelaisRythme::ClientKill_Implementation(bool bZombie, int32 Serie)
{
	if (ARythmeChelles* G = Gestionnaire())
	{
		G->KillLocal(bZombie, Serie);
	}
}

void ARelaisRythme::ClientMort_Implementation(float Delai)
{
	if (ARythmeChelles* G = Gestionnaire())
	{
		G->MortLocale(Delai);
	}
}

void ARelaisRythme::ClientEvenement_Implementation(uint8 Type, float Duree, FVector Lieu, const FString& Texte)
{
	if (ARythmeChelles* G = Gestionnaire())
	{
		G->EvenementLocal(Type, Duree, Lieu, Texte);
	}
}

// =====================================================================================================
// Caisse larguee
// =====================================================================================================

ALargageRythme::ALargageRythme()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(true);
	PrimaryActorTick.bCanEverTick = true;

	Caisse = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Caisse"));
	RootComponent = Caisse;
	Caisse->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Caisse->SetCastShadow(false);
	Caisse->SetRelativeScale3D(FVector(1.1f, 1.1f, 0.9f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Caisse->SetStaticMesh(Cube.Object);
	}

	Lumiere = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lumiere"));
	Lumiere->SetupAttachment(Caisse);
	Lumiere->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	Lumiere->SetIntensity(6000.f);
	Lumiere->SetAttenuationRadius(900.f);
	Lumiere->SetLightColor(FLinearColor(1.f, 0.6f, 0.1f));
	Lumiere->SetCastShadows(false);
}

void ALargageRythme::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALargageRythme, bPose);
	DOREPLIFETIME(ALargageRythme, bOuvert);
}

void ALargageRythme::BeginPlay()
{
	Super::BeginPlay();
	// couleur orange (materiau de base des formes du moteur, parametre "Color")
	if (UMaterialInterface* Base = Caisse->GetMaterial(0))
	{
		if (UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this))
		{
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.45f, 0.05f));
			Caisse->SetMaterial(0, M);
		}
	}
}

void ALargageRythme::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || bPose)
	{
		return;
	}
	// descente : 9 m/s, comme sous un parachute
	FVector Ici = GetActorLocation();
	Ici.Z = FMath::Max(Sol, Ici.Z - 900.f * DeltaSeconds);
	SetActorLocation(Ici);
	if (Ici.Z <= Sol + 1.f)
	{
		bPose = true;
		ForceNetUpdate();
	}
}
