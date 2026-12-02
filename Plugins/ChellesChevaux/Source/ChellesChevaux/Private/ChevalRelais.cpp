// CHELLES 3D - Chevaux : un relais par joueur (touche E, vitesse du cheval monte)
#include "ChevauxChelles.h"

#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

AChevalRelais::AChevalRelais()
{
	bReplicates = true;
	bOnlyRelevantToOwner = true; // seul son joueur le recoit
	NetUpdateFrequency = 2.f;
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

AChevauxChef* AChevalRelais::Chef() const
{
	for (TActorIterator<AChevauxChef> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

APlayerController* AChevalRelais::PCLocal() const
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	return (PC && PC->IsLocalController()) ? PC : nullptr;
}

void AChevalRelais::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = PCLocal();
	if (!PC)
	{
		return; // relais d'un autre joueur (sur le serveur) : rien a faire ici
	}
	if (!bClavierLie)
	{
		bClavierLie = true;
		UE_LOG(LogTemp, Log, TEXT("[Chevaux] Touche E prete pour %s (monter / descendre)."), *PC->GetName());
	}
	// 02/12 : la touche E est lue directement (avant, une autre fonction du jeu pouvait "manger" le E
	// et le cheval ne recevait jamais l'appui). Marche aussi si E est deja utilise ailleurs.
	if (PC->WasInputKeyJustPressed(EKeys::E))
	{
		ToucheE();
	}
	AChevauxChef* C = Chef();
	if (!C)
	{
		return;
	}
	APawn* Pion = PC->GetPawn();
	const FChevalEtat* Etat = C->EtatDe(Pion);
	APawn* Avant = ChevalVu.Get();
	if (Etat)
	{
		if (Avant != Pion)
		{
			ChevalVu = Pion;
			DerniereVitesseEcrite = -1.f;
			DerniereVitesseEnvoyee = -1.f;
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(0x43484556, 5.f, FColor::Yellow,
					FString::Printf(TEXT("Cheval %s : touches de deplacement pour avancer et tourner, Maj = galop, E = descendre"), *Etat->Robe.Nom));
			}
		}
		RetirerToucheDuPack(Pion);
		SuivreVitesse(Pion, *Etat);
		return;
	}

	if (Avant)
	{
		ChevalVu.Reset();
	}

	// A pied pres d'un cheval libre : petit conseil a l'ecran
	const float T = GetWorld()->GetTimeSeconds();
	if (Pion && T >= ProchainConseil)
	{
		ProchainConseil = T + 0.5f;
		if (APawn* Cheval = C->ChevalLibreProche(Pion->GetActorLocation(), C->DistanceMonter() * 1.5f))
		{
			const FChevalEtat* E = C->EtatDe(Cheval);
			if (GEngine && E)
			{
				GEngine->AddOnScreenDebugMessage(0x43484556, 0.7f, FColor::Yellow, FString::Printf(TEXT("E : monter sur le cheval %s"), *E->Robe.Nom));
			}
		}
	}
}

void AChevalRelais::ToucheE()
{
	const float T = GetWorld()->GetTimeSeconds();
	if (T - DernierAppui < 0.6f)
	{
		return;
	}
	APlayerController* PC = PCLocal();
	AChevauxChef* C = Chef();
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	if (!C || !Pion)
	{
		return;
	}
	DernierAppui = T;
	// Loin de tout cheval : petit message, on ne derange pas le serveur
	if (!C->EtatDe(Pion) && !C->ChevalLibreProche(Pion->GetActorLocation(), C->DistanceMonter() * 1.5f))
	{
		if (APawn* Plus = C->ChevalLibreProche(Pion->GetActorLocation(), 1000000.f))
		{
			const float M = FVector::Dist(Plus->GetActorLocation(), Pion->GetActorLocation()) / 100.f;
			if (M < 60.f)
			{
				ClientAvis_Implementation(FString::Printf(TEXT("Cheval trop loin (%.0f m) : approche-toi a moins de %.0f m."), M, C->DistanceMonter() / 100.f));
			}
		}
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] Touche E : demande pour %s."), C->EtatDe(Pion) ? TEXT("descendre") : TEXT("monter"));
	ServeurMonterOuDescendre();
}

void AChevalRelais::ServeurMonterOuDescendre_Implementation()
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	AChevauxChef* C = Chef();
	if (!PC || !C)
	{
		return;
	}
	if (C->EtatDe(PC->GetPawn()))
	{
		C->Descendre(PC);
	}
	else
	{
		C->Monter(PC);
	}
}

void AChevalRelais::ServeurVitesse_Implementation(float Vitesse)
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (AChevauxChef* C = Chef())
	{
		C->VitesseCavalier(PC, Vitesse);
	}
}

void AChevalRelais::ClientAvis_Implementation(const FString& Texte)
{
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] %s"), *Texte);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Yellow, Texte);
	}
}

void AChevalRelais::SuivreVitesse(APawn* Cheval, const FChevalEtat& Etat)
{
	ACharacter* Ch = Cast<ACharacter>(Cheval);
	UCharacterMovementComponent* M = Ch ? Ch->GetCharacterMovement() : nullptr;
	if (!M)
	{
		return;
	}
	// Le pack change MaxWalkSpeed (pas, trot, galop) : on reprend sa valeur et on la multiplie (FEU = x2)
	const float Actuelle = M->MaxWalkSpeed;
	if (FMath::Abs(Actuelle - DerniereVitesseEcrite) > 1.f)
	{
		VitesseDuPack = Actuelle;
		DerniereVitesseEcrite = VitesseDuPack * Etat.Robe.Vitesse;
		M->MaxWalkSpeed = DerniereVitesseEcrite;
	}
	// Le serveur doit connaitre la meme vitesse (sinon le cheval est ramene en arriere)
	if (FMath::Abs(DerniereVitesseEcrite - DerniereVitesseEnvoyee) > 1.f)
	{
		DerniereVitesseEnvoyee = DerniereVitesseEcrite;
		ServeurVitesse(DerniereVitesseEcrite);
	}
}

void AChevalRelais::RetirerToucheDuPack(APawn* Cheval)
{
	// Le Blueprint du cheval utilise "Use" (E) pour descendre a sa facon : c'est ce plugin qui s'en charge
	UInputComponent* IC = Cheval ? Cheval->InputComponent : nullptr;
	if (!IC)
	{
		return;
	}
	for (int32 i = IC->GetNumActionBindings() - 1; i >= 0; --i)
	{
		if (IC->GetActionBinding(i).GetActionName() == FName(TEXT("Use")))
		{
			IC->RemoveActionBinding(i);
		}
	}
}
