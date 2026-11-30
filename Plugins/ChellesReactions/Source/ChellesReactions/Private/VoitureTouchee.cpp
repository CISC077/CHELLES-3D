// CHELLES 3D - Reactions aux tirs : copie immobile d'une voiture de la circulation touchee
#include "ReactionsChelles.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AVoitureTouchee::AVoitureTouchee()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false; // comme la circulation : chaque machine a ses propres voitures

	Racine = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	Racine->SetMobility(EComponentMobility::Movable);
	RootComponent = Racine;

	Caisse = CreateDefaultSubobject<UBoxComponent>(TEXT("Caisse"));
	Caisse->SetupAttachment(Racine);
	// Type "Pawn" : les voitures de la circulation la voient comme un obstacle et s'arretent derriere.
	// Bloque tout : le joueur ne la traverse pas et les balles la touchent.
	Caisse->SetCollisionObjectType(ECC_Pawn);
	Caisse->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Caisse->SetCollisionResponseToAllChannels(ECR_Block);
	Caisse->SetGenerateOverlapEvents(false);
	Caisse->SetCanEverAffectNavigation(false);
	Caisse->InitBoxExtent(FVector(225.f, 90.f, 70.f));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Base(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Base.Succeeded())
	{
		MateriauBase = Base.Object;
	}
}

bool AVoitureTouchee::Copier(AActor* Origine)
{
	if (!Origine)
	{
		return false;
	}
	Originale = Origine;
	SetActorTransform(Origine->GetActorTransform());

	bool bBoite = false;
	bool bMesh = false;
	TInlineComponentArray<UPrimitiveComponent*> Composants;
	Origine->GetComponents(Composants);
	for (UPrimitiveComponent* C : Composants)
	{
		if (!C)
		{
			continue;
		}
		if (UBoxComponent* B = Cast<UBoxComponent>(C))
		{
			if (!bBoite)
			{
				Caisse->SetBoxExtent(B->GetUnscaledBoxExtent());
				Caisse->SetWorldTransform(B->GetComponentTransform());
				bBoite = true;
			}
			continue;
		}
		if (!C->IsVisible() || C->bHiddenInGame || Cast<UInstancedStaticMeshComponent>(C))
		{
			continue;
		}
		UMeshComponent* Nouveau = nullptr;
		if (UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C))
		{
			if (!S->GetStaticMesh())
			{
				continue;
			}
			UStaticMeshComponent* N = NewObject<UStaticMeshComponent>(this);
			N->SetMobility(EComponentMobility::Movable);
			N->SetStaticMesh(S->GetStaticMesh());
			Nouveau = N;
		}
		else if (USkeletalMeshComponent* K = Cast<USkeletalMeshComponent>(C))
		{
			if (!K->SkeletalMesh)
			{
				continue;
			}
			USkeletalMeshComponent* N = NewObject<USkeletalMeshComponent>(this);
			N->SetSkeletalMesh(K->SkeletalMesh);
			N->bEnableUpdateRateOptimizations = true;
			N->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
			Nouveau = N;
		}
		if (!Nouveau)
		{
			continue;
		}
		Nouveau->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Nouveau->SetGenerateOverlapEvents(false);
		Nouveau->SetCanEverAffectNavigation(false);
		Nouveau->SetCastShadow(C->CastShadow);
		Nouveau->SetCullDistance(C->LDMaxDrawDistance);
		const int32 NbMat = C->GetNumMaterials();
		for (int32 i = 0; i < NbMat; ++i)
		{
			Nouveau->SetMaterial(i, C->GetMaterial(i)); // memes couleurs que la voiture d'origine
		}
		Nouveau->SetWorldTransform(C->GetComponentTransform());
		Nouveau->AttachToComponent(Racine, FAttachmentTransformRules::KeepWorldTransform);
		Nouveau->RegisterComponent();
		AddInstanceComponent(Nouveau);
		bMesh = true;
	}

	if (!bBoite && bMesh)
	{
		// Pas de boite sur l'original : on l'ajuste au modele
		const FBox Boite = CalculateComponentsBoundingBoxInLocalSpace(true);
		if (Boite.IsValid)
		{
			Caisse->SetRelativeLocation(Boite.GetCenter());
			Caisse->SetBoxExtent(Boite.GetExtent());
		}
	}
	return bMesh;
}

UMaterialInterface* AVoitureTouchee::MateriauBrule()
{
	if (!Brule && MateriauBase)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MateriauBase, this);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.018f, 0.016f, 0.014f));
		Brule = M;
	}
	return Brule ? Brule : MateriauBase;
}
