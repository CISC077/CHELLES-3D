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
		EnableInput(PC);
		if (InputComponent)
		{
			// E ne bloque pas les autres usages de E dans le jeu
			FInputKeyBinding& Touche = InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AChevalRelais::ToucheE);
			Touche.bConsumeInput = false;
			bClavierLie = true;
		}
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
			if (Avant)
			{
				RemoveTickPrerequisiteActor(Avant);
			}
			// Ordre : Blueprint du cheval -> ce relais -> mouvement (la vitesse x2 n'est pas ecrasee)
			AddTickPrerequisiteActor(Pion);
			if (ACharacter* Ch = Cast<ACharacter>(Pion))
			{
				if (Ch->GetCharacterMovement())
				{
					Ch->GetCharacterMovement()->AddTickPrerequisiteActor(this);
				}
			}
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
		RemoveTickPrerequisiteActor(Avant);
		if (ACharacter* Ch = Cast<ACharacter>(Avant))
		{
			if (Ch->GetCharacterMovement())
			{
				Ch->GetCharacterMovement()->RemoveTickPrerequisiteActor(this);
			}
		}
		ChevalVu.Reset();
	}

	// A pied pres d'un cheval libre : petit conseil a l'ecran
	const float T = GetWorld()->GetTimeSeconds();
	if (Pion && T >= ProchainConseil)
	{
		ProchainConseil = T + 0.5f;
		if (APawn* Cheval = C->ChevalLibreProche(Pion->GetActorLocation(), C->DistanceMonter()))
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
	// On ne derange le serveur que si c'est utile : sur un cheval, ou pres d'un cheval libre
	if (!C->EtatDe(Pion) && !C->ChevalLibreProche(Pion->GetActorLocation(), C->DistanceMonter() * 1.2f))
	{
		return;
	}
	DernierAppui = T;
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
