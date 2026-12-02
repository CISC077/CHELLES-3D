// CHELLES 3D - CANON FOUDRE : la chaine d'eclairs vue par tous (02/12/2026, agent Armements) - UE 4.27
#include "EclairChelles.h"
#include "ArmesEffets.h"
#include "ArsenalVisuel.h"
#include "SonArsenalChelles.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

AEclairChelles::AEclairChelles()
{
	bReplicates = true;
	SetReplicatingMovement(false);
	InitialLifeSpan = 0.6f;
	PrimaryActorTick.bCanEverTick = true;
	NetCullDistanceSquared = FMath::Square(15000.f);
	SetActorEnableCollision(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

void AEclairChelles::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEclairChelles, Points);
	DOREPLIFETIME(AEclairChelles, Couleur);
}

void AEclairChelles::Creer(UWorld* Monde, const TArray<FVector>& NouveauxPoints, const FLinearColor& NouvelleCouleur, APawn* Auteur)
{
	if (!Monde || NouveauxPoints.Num() < 2)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.Instigator = Auteur;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.bDeferConstruction = true;
	const FTransform Ici(NouveauxPoints[0]);
	if (AEclairChelles* E = Monde->SpawnActor<AEclairChelles>(AEclairChelles::StaticClass(), Ici, Params))
	{
		for (const FVector& P : NouveauxPoints)
		{
			E->Points.Add(FVector_NetQuantize(P));
		}
		E->Couleur = NouvelleCouleur.ToFColor(true);
		E->FinishSpawning(Ici);
	}
}

void AEclairChelles::BeginPlay()
{
	Super::BeginPlay();
	UWorld* W = GetWorld();
	if (!W || GetNetMode() == NM_DedicatedServer || Points.Num() < 2)
	{
		SetActorTickEnabled(false);
		return;
	}
	Dessiner();
	USonArsenalChelles::Jouer(this, ChellesArsenalSons::Eclair, Points[0], 1.f, FMath::FRandRange(0.9f, 1.1f));
	for (int32 i = 1; i < Points.Num(); ++i)
	{
		ChellesArmesEffets::Bouffee(W, ChellesArmesEffets::Etincelles(), Points[i], 0.8f, 0.4f);
		if (i <= 3)
		{
			USonArsenalChelles::Jouer(this, ChellesArsenalSons::Impact, Points[i], 0.6f, 0.7f);
		}
	}
}

void AEclairChelles::Dessiner()
{
	for (UStaticMeshComponent* M : Morceaux)
	{
		if (M)
		{
			M->DestroyComponent();
		}
	}
	Morceaux.Reset();
	using namespace ChellesArsenalVisuel;
	const FLinearColor C(Couleur);
	const FVector Origine = GetActorLocation();
	for (int32 i = 0; i + 1 < Points.Num(); ++i)
	{
		const FVector A = Points[i];
		const FVector B = Points[i + 1];
		const float Longueur = FVector::Dist(A, B);
		if (Longueur < 1.f)
		{
			continue;
		}
		// Zigzag : le segment est coupe en petits morceaux decales au hasard
		const int32 Nombre = FMath::Clamp(FMath::RoundToInt(Longueur / 120.f), 3, 24);
		const float Ecart = FMath::Clamp(Longueur * 0.06f, 10.f, 70.f);
		FVector Prec = A;
		for (int32 k = 1; k <= Nombre; ++k)
		{
			FVector Suiv = FMath::Lerp(A, B, float(k) / float(Nombre));
			if (k < Nombre)
			{
				Suiv += FMath::VRand() * Ecart;
			}
			const FVector Vers = Suiv - Prec;
			const float L = Vers.Size();
			if (L > 1.f)
			{
				const FVector Milieu = (Prec + Suiv) * 0.5f - Origine;
				if (UStaticMeshComponent* M = Piece(RootComponent, Cylindre, Milieu, FVector(L, 4.f, 4.f), C, true, Vers.Rotation()))
				{
					Morceaux.Add(M);
				}
				if (UStaticMeshComponent* M = Piece(RootComponent, Cylindre, Milieu, FVector(L, 1.5f, 1.5f), FLinearColor::White, true, Vers.Rotation()))
				{
					Morceaux.Add(M);
				}
			}
			Prec = Suiv;
		}
	}
	if (Lueurs.Num() == 0)
	{
		for (int32 i = 0; i < Points.Num() && i < 4; ++i)
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetupAttachment(RootComponent);
			L->SetWorldLocation(Points[i]);
			L->SetLightColor(C);
			L->SetIntensity(9000.f);
			L->SetAttenuationRadius(700.f);
			L->SetCastShadows(false);
			L->RegisterComponent();
			Lueurs.Add(L);
		}
	}
}

void AEclairChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// L'eclair change de forme plusieurs fois (il "crepite") puis s'eteint
	if (Age >= ProchainRedessin && Age < 0.35f)
	{
		ProchainRedessin = Age + 0.1f;
		Dessiner();
	}
	const float K = FMath::Clamp(1.f - Age / 0.55f, 0.f, 1.f);
	for (UPointLightComponent* L : Lueurs)
	{
		if (L)
		{
			L->SetIntensity(9000.f * K * FMath::FRandRange(0.5f, 1.f));
		}
	}
	if (Age > 0.4f)
	{
		for (UStaticMeshComponent* M : Morceaux)
		{
			if (M)
			{
				M->SetVisibility(false);
			}
		}
	}
}
