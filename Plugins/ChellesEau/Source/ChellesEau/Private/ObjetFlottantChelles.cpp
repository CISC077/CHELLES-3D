// CHELLES 3D - Eau vivante : objet qui flotte.
#include "ObjetFlottantChelles.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AObjetFlottantChelles::AObjetFlottantChelles()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);
	NetCullDistanceSquared = FMath::Square(30000.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylindre(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Base(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	MeshCube = Cube.Object;
	MeshSphere = Sphere.Object;
	MeshCylindre = Cylindre.Object;
	Materiau = Base.Object;

	Corps = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Corps"));
	RootComponent = Corps;
	Corps->SetStaticMesh(MeshCube);
	Corps->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Corps->SetSimulatePhysics(true);
	Corps->SetLinearDamping(0.1f);
	Corps->SetAngularDamping(0.4f);
	Corps->SetCanEverAffectNavigation(false);
	Corps->SetGenerateOverlapEvents(false);
	Corps->CastShadow = true;
}

void AObjetFlottantChelles::BeginPlay()
{
	Super::BeginPlay();
	Appliquer();
}

void AObjetFlottantChelles::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AObjetFlottantChelles, Sorte);
}

void AObjetFlottantChelles::Choisir(uint8 NouvelleSorte)
{
	Sorte = (uint8)(NouvelleSorte % ChellesSorte::NombreSortes);
	Appliquer();
}

void AObjetFlottantChelles::OnRep_Sorte()
{
	Appliquer();
}

void AObjetFlottantChelles::Appliquer()
{
	if (!Corps)
	{
		return;
	}
	UStaticMesh* Mesh = MeshCube;
	FVector Echelle(0.55f);
	FLinearColor Couleur(0.45f, 0.26f, 0.1f);
	float Kg = 15.f;
	switch (Sorte)
	{
	case ChellesSorte::Ballon:
		Mesh = MeshSphere; Echelle = FVector(0.5f); Couleur = FLinearColor(0.9f, 0.08f, 0.05f); Kg = 1.f;
		break;
	case ChellesSorte::Rondin:
		Mesh = MeshCylindre; Echelle = FVector(0.35f, 0.35f, 1.5f); Couleur = FLinearColor(0.3f, 0.18f, 0.08f); Kg = 25.f;
		break;
	case ChellesSorte::Bouee:
		Mesh = MeshSphere; Echelle = FVector(0.85f, 0.85f, 0.28f); Couleur = FLinearColor(1.f, 0.35f, 0.02f); Kg = 3.f;
		break;
	default:
		break;
	}
	if (Mesh && Corps->GetStaticMesh() != Mesh)
	{
		Corps->SetStaticMesh(Mesh);
	}
	Corps->SetWorldScale3D(Echelle);
	Corps->SetMassOverrideInKg(NAME_None, Kg, true);
	if (Materiau)
	{
		if (UMaterialInstanceDynamic* Mat = Corps->CreateDynamicMaterialInstance(0, Materiau))
		{
			Mat->SetVectorParameterValue(TEXT("Color"), Couleur);
		}
	}
}

uint8 AObjetFlottantChelles::SorteDepuisNom(const FString& Nom)
{
	if (Nom.StartsWith(TEXT("bal"), ESearchCase::IgnoreCase)) return ChellesSorte::Ballon;
	if (Nom.StartsWith(TEXT("ron"), ESearchCase::IgnoreCase) || Nom.StartsWith(TEXT("bois"), ESearchCase::IgnoreCase)) return ChellesSorte::Rondin;
	if (Nom.StartsWith(TEXT("bou"), ESearchCase::IgnoreCase)) return ChellesSorte::Bouee;
	if (Nom.StartsWith(TEXT("cai"), ESearchCase::IgnoreCase)) return ChellesSorte::Caisse;
	return (uint8)FMath::RandRange(0, ChellesSorte::NombreSortes - 1);
}

FString AObjetFlottantChelles::NomSorte(uint8 S)
{
	switch (S)
	{
	case ChellesSorte::Ballon: return TEXT("ballon");
	case ChellesSorte::Rondin: return TEXT("rondin");
	case ChellesSorte::Bouee: return TEXT("bouee");
	default: return TEXT("caisse");
	}
}
