// CHELLES 3D - Equipements de survie et de mobilite (02/12/2026, agent Armements) - UE 4.27
#include "EquipementsChelles.h"
#include "ArsenalChelles.h"
#include "ArsenalRelais.h"
#include "ArsenalVisuel.h"
#include "EffetArsenal.h"
#include "SonArsenalChelles.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "UObject/UnrealType.h"

using namespace ChellesEquipements;

namespace
{
	// ---- Vie des personnages FPS_Game (BP_CharacterBase : HealthCurrent / HealthMax / IsDead), lue par son nom ----
	FProperty* EquipVariable(const UObject* Objet, std::initializer_list<const TCHAR*> Noms)
	{
		if (!Objet)
		{
			return nullptr;
		}
		for (const TCHAR* Nom : Noms)
		{
			for (TFieldIterator<FProperty> It(Objet->GetClass()); It; ++It)
			{
				if (It->GetName().Equals(Nom, ESearchCase::IgnoreCase))
				{
					return *It;
				}
			}
		}
		return nullptr;
	}

	bool EquipLire(const UObject* Objet, std::initializer_list<const TCHAR*> Noms, float& Valeur)
	{
		FNumericProperty* P = CastField<FNumericProperty>(EquipVariable(Objet, Noms));
		if (!P)
		{
			return false;
		}
		const void* Adresse = P->ContainerPtrToValuePtr<void>(Objet);
		Valeur = P->IsFloatingPoint() ? (float)P->GetFloatingPointPropertyValue(Adresse) : (float)P->GetSignedIntPropertyValue(Adresse);
		return true;
	}

	void EquipEcrire(UObject* Objet, std::initializer_list<const TCHAR*> Noms, float Valeur)
	{
		FNumericProperty* P = CastField<FNumericProperty>(EquipVariable(Objet, Noms));
		if (!P)
		{
			return;
		}
		void* Adresse = P->ContainerPtrToValuePtr<void>(Objet);
		if (P->IsFloatingPoint())
		{
			P->SetFloatingPointPropertyValue(Adresse, (double)Valeur);
		}
		else
		{
			P->SetIntPropertyValue(Adresse, (int64)FMath::RoundToInt(Valeur));
		}
	}

	bool EquipAUneVie(const UObject* Pion)
	{
		return EquipVariable(Pion, { TEXT("HealthCurrent"), TEXT("Health") }) != nullptr;
	}

	float EquipVie(const UObject* Pion)
	{
		float V = 1.f;
		EquipLire(Pion, { TEXT("HealthCurrent"), TEXT("Health") }, V);
		return V;
	}

	float EquipVieMax(const UObject* Pion)
	{
		float V = 100.f;
		EquipLire(Pion, { TEXT("HealthMax"), TEXT("MaxHealth") }, V);
		return V > 0.f ? V : 100.f;
	}

	bool EquipEstMort(const APawn* Pion)
	{
		if (!IsValid(Pion))
		{
			return true;
		}
		if (FBoolProperty* P = CastField<FBoolProperty>(EquipVariable(Pion, { TEXT("IsDead"), TEXT("bIsDead"), TEXT("Dead") })))
		{
			if (P->GetPropertyValue_InContainer(Pion))
			{
				return true;
			}
		}
		return EquipAUneVie(Pion) && EquipVie(Pion) <= 0.f;
	}

	bool EquipEstOui(const FString& T)
	{
		return T.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || T.Equals(TEXT("1")) || T.Equals(TEXT("true"), ESearchCase::IgnoreCase)
			|| T.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
	}

	void EquipCouleur(const FString& Texte, FLinearColor& Couleur)
	{
		TArray<FString> M;
		Texte.ParseIntoArray(M, TEXT(","), true);
		if (M.Num() >= 3)
		{
			Couleur = FLinearColor(FMath::Clamp(FCString::Atof(*M[0]) / 255.f, 0.f, 1.f), FMath::Clamp(FCString::Atof(*M[1]) / 255.f, 0.f, 1.f),
				FMath::Clamp(FCString::Atof(*M[2]) / 255.f, 0.f, 1.f));
		}
	}

	FString EquipNomDuJoueur(APlayerController* PC)
	{
		if (PC && PC->PlayerState)
		{
			return PC->PlayerState->GetPlayerName();
		}
		return TEXT("Joueur");
	}
}

// =====================================================================================
//  Reglages
// =====================================================================================

void FReglagesEquipements::Lire()
{
	*this = FReglagesEquipements();
	const FString Chemin = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesArmes"), TEXT("Equipements.txt"));
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
	{
		UE_LOG(LogTemp, Log, TEXT("[Equipements] %s absent : reglages par defaut."), *Chemin);
		return;
	}
	for (const FString& Brute : Lignes)
	{
		FString Ligne = Brute.TrimStartAndEnd();
		FString Cle, Valeur;
		if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT("#")) || !Ligne.Split(TEXT("="), &Cle, &Valeur))
		{
			continue;
		}
		Cle.TrimStartAndEndInline();
		Valeur.TrimStartAndEndInline();
		const float N = FCString::Atof(*Valeur);
		auto Est = [&Cle](const TCHAR* Nom) { return Cle.Equals(Nom, ESearchCase::IgnoreCase); };
		if (Est(TEXT("Aile"))) bAile = EquipEstOui(Valeur);
		else if (Est(TEXT("Aile.Vitesse"))) AileVitesse = FMath::Clamp(N, 200.f, 6000.f);
		else if (Est(TEXT("Aile.Chute"))) AileChute = FMath::Clamp(N, 0.f, 3000.f);
		else if (Est(TEXT("Aile.HauteurMin"))) AileHauteurMin = FMath::Clamp(N, 50.f, 5000.f);
		else if (Est(TEXT("Aile.Decollage"))) AileDecollage = FMath::Clamp(N, 0.f, 8000.f);
		else if (Est(TEXT("Aile.AttenteDecollage"))) AileAttenteDecollage = FMath::Clamp(N, 0.f, 600.f);
		else if (Est(TEXT("Aile.Couleur"))) EquipCouleur(Valeur, AileCouleur);
		else if (Est(TEXT("Reanimateur"))) bReanimateur = EquipEstOui(Valeur);
		else if (Est(TEXT("Reanimateur.Depart"))) ReanimateurDepart = FMath::Clamp(FMath::RoundToInt(N), 0, 20);
		else if (Est(TEXT("Reanimateur.Max"))) ReanimateurMax = FMath::Clamp(FMath::RoundToInt(N), 0, 20);
		else if (Est(TEXT("Reanimateur.RechargeMinutes"))) ReanimateurRecharge = FMath::Clamp(N, 0.f, 600.f) * 60.f;
		else if (Est(TEXT("Fourgon"))) bFourgon = EquipEstOui(Valeur);
		else if (Est(TEXT("Fourgon.Touche"))) ToucheFourgon = Valeur;
		else if (Est(TEXT("Fourgon.Attente"))) FourgonAttente = FMath::Clamp(N, 0.f, 3600.f);
		else if (Est(TEXT("Fourgon.DureeMinutes"))) FourgonDuree = FMath::Clamp(N, 0.f, 600.f) * 60.f;
		else if (Est(TEXT("Fourgon.ForcerReapparition"))) ForcerReapparition = FMath::Clamp(N, 0.f, 120.f);
	}
	UE_LOG(LogTemp, Log, TEXT("[Equipements] Reglages lus (%s)."), *Chemin);
}

// =====================================================================================
//  Les ailes (vues par tous)
// =====================================================================================

AAilesChelles::AAilesChelles()
{
	bReplicates = true;
	SetReplicatingMovement(false);
	PrimaryActorTick.bCanEverTick = false;
	SetActorEnableCollision(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

void AAilesChelles::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAilesChelles, Couleur);
}

void AAilesChelles::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	using namespace ChellesArsenalVisuel;
	const FLinearColor C(Couleur);
	const FLinearColor Noir(0.03f, 0.03f, 0.035f);
	// Le personnage reste debout : toile tendue entre chaque bras et la jambe (dans le dos), toile entre les jambes,
	// liseres lumineux sur les bords
	for (int32 Cote = -1; Cote <= 1; Cote += 2)
	{
		Piece(RootComponent, Cube, FVector(-14.f, 48.f * Cote, 5.f), FVector(1.2f, 66.f, 115.f), C, false, FRotator(0.f, 0.f, -10.f * Cote));
		Piece(RootComponent, Cube, FVector(-14.f, 82.f * Cote, 5.f), FVector(3.f, 3.f, 112.f), Noir, false, FRotator(0.f, 0.f, -10.f * Cote));
		Piece(RootComponent, Cube, FVector(-14.f, 48.f * Cote, 62.f), FVector(2.f, 66.f, 2.f), C, true);
	}
	Piece(RootComponent, Cube, FVector(-14.f, 0.f, -55.f), FVector(1.2f, 36.f, 60.f), C, false);
	Piece(RootComponent, Cube, FVector(-14.f, 0.f, -86.f), FVector(2.f, 36.f, 2.f), C, true);
}

// =====================================================================================
//  Le fourgon de releve (vu par tous)
// =====================================================================================

AFourgonChelles::AFourgonChelles()
{
	bReplicates = true;
	SetReplicatingMovement(true);
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = true;
	Boite = CreateDefaultSubobject<UBoxComponent>(TEXT("Boite"));
	Boite->SetBoxExtent(FVector(250.f, 105.f, 115.f));
	Boite->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Boite->SetCanEverAffectNavigation(false);
	RootComponent = Boite;
}

void AFourgonChelles::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFourgonChelles, NomProprietaire);
}

void AFourgonChelles::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	using namespace ChellesArsenalVisuel;
	USceneComponent* R = RootComponent;
	const FLinearColor Blanc(0.85f, 0.86f, 0.88f);
	const FLinearColor Bleu(0.05f, 0.18f, 0.55f);
	const FLinearColor Noir(0.02f, 0.02f, 0.025f);
	const FLinearColor Vitre(0.08f, 0.12f, 0.16f);
	const FLinearColor Vert(0.1f, 1.f, 0.35f);
	// Caisse (arriere) et cabine (avant, vers +X), bande bleue, vitres
	Piece(R, Cube, FVector(-50.f, 0.f, 10.f), FVector(380.f, 200.f, 200.f), Blanc, false);
	Piece(R, Cube, FVector(185.f, 0.f, -20.f), FVector(110.f, 196.f, 140.f), Blanc, false);
	Piece(R, Cube, FVector(200.f, 0.f, 25.f), FVector(70.f, 190.f, 60.f), Vitre, false, FRotator(-20.f, 0.f, 0.f));
	Piece(R, Cube, FVector(0.f, 0.f, -40.f), FVector(500.f, 204.f, 22.f), Bleu, false);
	Piece(R, Cube, FVector(242.f, 0.f, -60.f), FVector(8.f, 196.f, 30.f), Noir, false);
	// Roues
	for (int32 X = -1; X <= 1; X += 2)
	{
		for (int32 Y = -1; Y <= 1; Y += 2)
		{
			Piece(R, Cylindre, FVector(X > 0 ? 170.f : -150.f, 100.f * Y, -90.f), FVector(70.f, 70.f, 26.f), Noir, false, FRotator(0.f, 0.f, 90.f), false);
		}
	}
	// Croix verte de chaque cote et a l'arriere (lumineuse)
	for (int32 Y = -1; Y <= 1; Y += 2)
	{
		Piece(R, Cube, FVector(-50.f, 101.f * Y, 30.f), FVector(80.f, 2.f, 24.f), Vert, true);
		Piece(R, Cube, FVector(-50.f, 101.f * Y, 30.f), FVector(24.f, 2.f, 80.f), Vert, true);
	}
	Piece(R, Cube, FVector(-241.f, 0.f, 30.f), FVector(2.f, 60.f, 18.f), Vert, true);
	Piece(R, Cube, FVector(-241.f, 0.f, 30.f), FVector(2.f, 18.f, 60.f), Vert, true);
	// Gyrophares
	for (int32 Y = -1; Y <= 1; Y += 2)
	{
		if (UStaticMeshComponent* G = Piece(R, Cube, FVector(150.f, 60.f * Y, 62.f), FVector(30.f, 40.f, 14.f), FLinearColor(0.1f, 0.4f, 1.f), true))
		{
			Gyrophares.Add(G);
		}
	}
	// Panneau
	Panneau = NewObject<UTextRenderComponent>(this);
	Panneau->SetupAttachment(R);
	Panneau->SetRelativeLocationAndRotation(FVector(-50.f, 0.f, 140.f), FRotator(0.f, 90.f, 0.f));
	Panneau->SetHorizontalAlignment(EHTA_Center);
	Panneau->SetWorldSize(34.f);
	Panneau->SetTextRenderColor(FColor(80, 255, 120));
	Panneau->SetText(FText::FromString(NomProprietaire.IsEmpty() ? FString(TEXT("FOURGON DE RELEVE"))
		: FString::Printf(TEXT("FOURGON DE RELEVE\n%s"), *NomProprietaire)));
	Panneau->RegisterComponent();
	USonArsenalChelles::Jouer(this, ChellesArsenalSons::Elan, GetActorLocation(), 1.f, 0.6f);
}

void AFourgonChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// Gyrophares qui clignotent chacun leur tour, panneau tourne vers le joueur
	const bool bGauche = FMath::Fmod(Age, 0.8f) < 0.4f;
	for (int32 i = 0; i < Gyrophares.Num(); ++i)
	{
		if (Gyrophares[i])
		{
			Gyrophares[i]->SetVisibility((i == 0) == bGauche);
		}
	}
	if (Panneau)
	{
		if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			FVector Ou;
			FRotator Regard;
			PC->GetPlayerViewPoint(Ou, Regard);
			FRotator Vers = (Ou - Panneau->GetComponentLocation()).Rotation();
			Panneau->SetWorldRotation(FRotator(0.f, Vers.Yaw, 0.f));
		}
	}
}

FVector AFourgonChelles::PointDeReapparition(int32 Numero) const
{
	// Tour du fourgon : derriere, a gauche, a droite...
	static const FVector Places[] = {
		FVector(-330.f, 0.f, 0.f), FVector(-50.f, 200.f, 0.f), FVector(-50.f, -200.f, 0.f), FVector(-330.f, 120.f, 0.f), FVector(-330.f, -120.f, 0.f),
		FVector(150.f, 200.f, 0.f), FVector(150.f, -200.f, 0.f) };
	const FVector Local = Places[Numero % UE_ARRAY_COUNT(Places)];
	return GetActorLocation() + GetActorRotation().RotateVector(Local) + FVector(0.f, 0.f, 20.f);
}

// =====================================================================================
//  Gestionnaire
// =====================================================================================

AEquipementsChelles::AEquipementsChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	SetReplicates(false);
}

void AEquipementsChelles::BeginPlay()
{
	Super::BeginPlay();
	Reglages.Lire();
}

void AEquipementsChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	if (SonVent.IsValid())
	{
		SonVent->Stop();
	}
	Super::EndPlay(Raison);
}

APlayerController* AEquipementsChelles::GetPC() const
{
	UWorld* W = GetWorld();
	return W ? W->GetFirstPlayerController() : nullptr;
}

AArsenalRelais* AEquipementsChelles::RelaisDe(APlayerController* PC) const
{
	UWorld* W = GetWorld();
	if (!W || !PC)
	{
		return nullptr;
	}
	for (TActorIterator<AArsenalRelais> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

AArsenalRelais* AEquipementsChelles::MonRelais() const
{
	return RelaisDe(GetPC());
}

void AEquipementsChelles::Avis(const FString& Texte) const
{
	UE_LOG(LogTemp, Log, TEXT("[Equipements] %s"), *Texte);
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AArsenalChelles> It(W); It; ++It)
		{
			It->AvisLocal(Texte);
			return;
		}
	}
}

float AEquipementsChelles::HauteurSol(const APawn* Pion) const
{
	UWorld* W = GetWorld();
	if (!W || !Pion)
	{
		return 0.f;
	}
	const ACharacter* Perso = Cast<ACharacter>(Pion);
	const float Pieds = Perso ? Perso->GetSimpleCollisionHalfHeight() : 90.f;
	const FVector Depart = Pion->GetActorLocation() - FVector(0.f, 0.f, Pieds);
	FHitResult Sol;
	FCollisionQueryParams Requete(SCENE_QUERY_STAT(EquipementsSol), false, Pion);
	if (W->LineTraceSingleByChannel(Sol, Depart, Depart - FVector(0.f, 0.f, 20000.f), ECC_Visibility, Requete))
	{
		return Sol.Distance;
	}
	return 20000.f;
}

// =====================================================================================
//  Joueur de cette machine : clavier, aile
// =====================================================================================

void AEquipementsChelles::LierClavier()
{
	if (bLie || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	APlayerController* PC = GetPC();
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	EnableInput(PC);
	if (!InputComponent)
	{
		return;
	}
	FInputKeyBinding& B = InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AEquipementsChelles::Espace);
	B.bConsumeInput = false; // le saut normal du jeu continue de marcher
	FKey Touche(*Reglages.ToucheFourgon);
	if (!Touche.IsValid())
	{
		Touche = EKeys::F9;
	}
	FInputKeyBinding& F = InputComponent->BindKey(Touche, IE_Pressed, this, &AEquipementsChelles::ToucheFourgon);
	F.bConsumeInput = false;
	bLie = true;
	UE_LOG(LogTemp, Log, TEXT("[Equipements] Pret : ESPACE en l'air = aile, %s = fourgon de releve."), *Touche.ToString());
}

void AEquipementsChelles::Espace()
{
	APlayerController* PC = GetPC();
	ACharacter* Perso = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UWorld* W = GetWorld();
	if (!Reglages.bAile || !Perso || !W || PC->bShowMouseCursor || !Perso->GetCharacterMovement())
	{
		return;
	}
	if (Perso->GetCharacterMovement()->MovementMode != MOVE_Falling)
	{
		return; // au sol : saut normal ; en vol (jetpack, pouvoir) : rien
	}
	if (bPlaneLocal)
	{
		Fermer(true);
		return;
	}
	const float Hauteur = HauteurSol(Perso);
	if (Hauteur >= Reglages.AileHauteurMin)
	{
		Ouvrir();
		return;
	}
	// Pres du sol (juste apres un saut) : decollage
	const float Maintenant = W->GetTimeSeconds();
	if (Reglages.AileDecollage <= 0.f)
	{
		return;
	}
	if (Maintenant < ProchainDecollage)
	{
		Avis(FString::Printf(TEXT("AILE DE CHELLES : decollage pret dans %d s"), FMath::CeilToInt(ProchainDecollage - Maintenant)));
		return;
	}
	ProchainDecollage = Maintenant + Reglages.AileAttenteDecollage;
	const FVector Avant = FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector();
	Perso->LaunchCharacter(Avant * 500.f + FVector(0.f, 0.f, Reglages.AileDecollage), false, true);
	bOuvrirEnRetombant = true;
	if (AArsenalRelais* R = MonRelais())
	{
		R->ServeurEquipement(Decoller, Perso->GetActorLocation(), PC->GetControlRotation());
	}
	USonArsenalChelles::Jouer(this, ChellesArsenalSons::Elan, Perso->GetActorLocation(), 1.f, 0.8f);
	Avis(TEXT("AILE DE CHELLES : decollage ! L'aile s'ouvre quand tu redescends (ESPACE pour la fermer)"));
}

void AEquipementsChelles::Ouvrir()
{
	APlayerController* PC = GetPC();
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	UWorld* W = GetWorld();
	if (!Pion || !W)
	{
		return;
	}
	bPlaneLocal = true;
	bOuvrirEnRetombant = false;
	DebutPlane = W->GetTimeSeconds();
	if (AArsenalRelais* R = MonRelais())
	{
		R->ServeurEquipement(OuvrirAile, Pion->GetActorLocation(), PC->GetControlRotation());
	}
	if (!SonVent.IsValid())
	{
		SonVent = USonArsenalChelles::Jouer(this, ChellesArsenalSons::Vent, Pion->GetActorLocation(), 0.5f, 1.f, Pion->GetRootComponent());
	}
	Avis(TEXT("AILE DE CHELLES : regarde vers le bas pour piquer, vers le haut pour freiner (ESPACE = fermer)"));
}

void AEquipementsChelles::Fermer(bool bAvecMessage)
{
	if (!bPlaneLocal)
	{
		return;
	}
	bPlaneLocal = false;
	bOuvrirEnRetombant = false;
	APlayerController* PC = GetPC();
	if (AArsenalRelais* R = MonRelais())
	{
		R->ServeurEquipement(FermerAile, FVector::ZeroVector, PC ? PC->GetControlRotation() : FRotator::ZeroRotator);
	}
	if (SonVent.IsValid())
	{
		SonVent->FadeOut(0.4f, 0.f);
		SonVent.Reset();
	}
	if (bAvecMessage)
	{
		Avis(TEXT("AILE DE CHELLES fermee"));
	}
}

void AEquipementsChelles::Planer(ACharacter* Perso, float Dt)
{
	UCharacterMovementComponent* M = Perso ? Perso->GetCharacterMovement() : nullptr;
	APlayerController* PC = GetPC();
	if (!M || !PC)
	{
		return;
	}
	const FRotator Regard = PC->GetControlRotation();
	const float Tangage = FRotator::NormalizeAxis(Regard.Pitch); // negatif = regarde vers le bas
	const float Pique = FMath::Clamp(-Tangage / 60.f, 0.f, 1.f);
	const float Frein = FMath::Clamp(Tangage / 40.f, 0.f, 1.f);
	const float VitesseH = Reglages.AileVitesse * (1.f + 0.7f * Pique) * (1.f - 0.45f * Frein);
	const float Descente = -Reglages.AileChute * (1.f + 2.5f * Pique) * (1.f - 0.35f * Frein);
	const FVector Cap = FRotator(0.f, Regard.Yaw, 0.f).Vector() * VitesseH;
	FVector V = M->Velocity;
	V.X = FMath::FInterpTo(V.X, Cap.X, Dt, 2.5f);
	V.Y = FMath::FInterpTo(V.Y, Cap.Y, Dt, 2.5f);
	V.Z = FMath::FInterpTo(V.Z, Descente, Dt, 3.f);
	M->Velocity = V;
	if (SonVent.IsValid())
	{
		SonVent->SetVolumeMultiplier(0.35f + 0.5f * FMath::Clamp(V.Size() / 3000.f, 0.f, 1.f));
	}
}

void AEquipementsChelles::ToucheFourgon()
{
	APlayerController* PC = GetPC();
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	if (!Pion || PC->bShowMouseCursor)
	{
		return;
	}
	if (!Reglages.bFourgon)
	{
		Avis(TEXT("Fourgon de releve coupe (Fourgon=Non dans Plugins\\ChellesArmes\\Equipements.txt)."));
		return;
	}
	if (AArsenalRelais* R = MonRelais())
	{
		R->ServeurEquipement(PoserFourgon, Pion->GetActorLocation(), PC->GetControlRotation());
	}
}

// =====================================================================================
//  Image par image
// =====================================================================================

void AEquipementsChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	if (GetNetMode() != NM_Client)
	{
		TickServeur(Maintenant);
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	LierClavier();
	APlayerController* PC = GetPC();
	ACharacter* Perso = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UCharacterMovementComponent* M = Perso ? Perso->GetCharacterMovement() : nullptr;
	if (!M)
	{
		if (bPlaneLocal)
		{
			Fermer(false);
		}
		bOuvrirEnRetombant = false;
		return;
	}
	const bool bEnChute = M->MovementMode == MOVE_Falling;
	if (bOuvrirEnRetombant)
	{
		if (!bEnChute && Maintenant > ProchainDecollage - Reglages.AileAttenteDecollage + 0.5f)
		{
			bOuvrirEnRetombant = false; // retombe sur un toit avant de redescendre
		}
		else if (bEnChute && M->Velocity.Z < 0.f && HauteurSol(Perso) >= Reglages.AileHauteurMin)
		{
			Ouvrir();
		}
	}
	if (bPlaneLocal)
	{
		if (!bEnChute || (Maintenant - DebutPlane > 0.3f && HauteurSol(Perso) < 120.f))
		{
			Fermer(false); // pose au sol (ou jetpack, vehicule...)
		}
		else
		{
			Planer(Perso, DeltaSeconds);
		}
	}
}

// =====================================================================================
//  Serveur
// =====================================================================================

void AEquipementsChelles::CouperCorrections(APawn* Pion, bool bCouper)
{
	// Pendant le vol plane, c'est la machine du joueur qui calcule sa trajectoire : le serveur ne la corrige pas
	ACharacter* Perso = Cast<ACharacter>(Pion);
	UCharacterMovementComponent* M = Perso ? Perso->GetCharacterMovement() : nullptr;
	if (!M || Perso->IsLocallyControlled())
	{
		return;
	}
	M->bIgnoreClientMovementErrorChecksAndCorrection = bCouper;
	M->bServerAcceptClientAuthoritativePosition = bCouper;
}

void AEquipementsChelles::OrdreServeur(AArsenalRelais* Relais, uint8 Ordre, FVector Point, FRotator Regard)
{
	UWorld* W = GetWorld();
	APlayerController* PC = Relais ? Cast<APlayerController>(Relais->GetOwner()) : nullptr;
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	if (!W || !PC || !Pion)
	{
		return;
	}
	FEtatEquipements& E = Etats.FindOrAdd(PC);
	const float Maintenant = W->GetTimeSeconds();
	switch (Ordre)
	{
	case OuvrirAile:
	{
		if (!Reglages.bAile)
		{
			return;
		}
		E.bPlane = true;
		if (!E.bCorrectionsCoupees)
		{
			CouperCorrections(Pion, true);
			E.bCorrectionsCoupees = true;
		}
		TWeakObjectPtr<AAilesChelles>& Faible = Ailes.FindOrAdd(PC);
		if (!Faible.IsValid())
		{
			FActorSpawnParameters Params;
			Params.Owner = Pion;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Params.bDeferConstruction = true;
			const FTransform Ici(Pion->GetActorRotation(), Pion->GetActorLocation());
			if (AAilesChelles* A = W->SpawnActor<AAilesChelles>(AAilesChelles::StaticClass(), Ici, Params))
			{
				A->Couleur = Reglages.AileCouleur.ToFColor(true);
				A->FinishSpawning(Ici);
				A->AttachToActor(Pion, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
				Faible = A;
			}
		}
		break;
	}
	case FermerAile:
		RangerAile(PC);
		break;
	case Decoller:
		if (!Reglages.bAile || Maintenant - E.HeureDecollage < Reglages.AileAttenteDecollage * 0.8f)
		{
			return;
		}
		E.HeureDecollage = Maintenant;
		if (!E.bCorrectionsCoupees)
		{
			CouperCorrections(Pion, true);
			E.bCorrectionsCoupees = true;
		}
		if (ACharacter* Perso = Cast<ACharacter>(Pion))
		{
			if (Perso->IsLocallyControlled() == false)
			{
				// La machine du joueur a deja lance le personnage ; le serveur fait le meme saut
				Perso->LaunchCharacter(FRotator(0.f, Regard.Yaw, 0.f).Vector() * 500.f + FVector(0.f, 0.f, Reglages.AileDecollage), false, true);
			}
		}
		break;
	case PoserFourgon:
	{
		if (!Reglages.bFourgon)
		{
			return;
		}
		const float Reste = Reglages.FourgonAttente - (Maintenant - E.DernierFourgon);
		if (Reste > 0.f)
		{
			Relais->ClientAvis(FString::Printf(TEXT("FOURGON DE RELEVE : de nouveau disponible dans %d s"), FMath::CeilToInt(Reste)));
			return;
		}
		// Devant le joueur, pose au sol
		const FVector Avant = FRotator(0.f, Regard.Yaw, 0.f).Vector();
		const FVector Haut = Pion->GetActorLocation() + Avant * 600.f + FVector(0.f, 0.f, 300.f);
		FHitResult Sol;
		FCollisionQueryParams Requete(SCENE_QUERY_STAT(FourgonSol), false, Pion);
		if (!W->LineTraceSingleByChannel(Sol, Haut, Haut - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Requete))
		{
			Relais->ClientAvis(TEXT("FOURGON DE RELEVE : pas de sol ici, essaie ailleurs"));
			return;
		}
		E.DernierFourgon = Maintenant;
		if (TWeakObjectPtr<AFourgonChelles>* Ancien = Fourgons.Find(PC))
		{
			if (Ancien->IsValid())
			{
				(*Ancien)->Destroy(); // un seul fourgon par joueur : l'ancien repart
			}
		}
		const FRotator Cap(0.f, Regard.Yaw + 90.f, 0.f);
		const FVector Ou = Sol.ImpactPoint + FVector(0.f, 0.f, 116.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		Params.bDeferConstruction = true;
		const FTransform Ici(Cap, Ou);
		if (AFourgonChelles* F = W->SpawnActor<AFourgonChelles>(AFourgonChelles::StaticClass(), Ici, Params))
		{
			F->NomProprietaire = EquipNomDuJoueur(PC);
			F->Proprietaire = PC;
			F->FinishSpawning(Ici);
			if (Reglages.FourgonDuree > 0.f)
			{
				F->SetLifeSpan(Reglages.FourgonDuree); // apres FinishSpawning (BeginPlay remet la duree de vie a zero)
			}
			Fourgons.Add(PC, F);
			Relais->ClientAvis(TEXT("FOURGON DE RELEVE depose : si tu tombes, tu reviens a cote (tes amis aussi)"));
			UE_LOG(LogTemp, Log, TEXT("[Equipements] Fourgon de %s pose en %s."), *F->NomProprietaire, *Ou.ToString());
		}
		break;
	}
	default:
		break;
	}
}

void AEquipementsChelles::RangerAile(APlayerController* PC)
{
	if (FEtatEquipements* E = Etats.Find(PC))
	{
		E->bPlane = false;
	}
	if (TWeakObjectPtr<AAilesChelles>* A = Ailes.Find(PC))
	{
		if (A->IsValid())
		{
			(*A)->Destroy();
		}
		Ailes.Remove(PC);
	}
}

AFourgonChelles* AEquipementsChelles::FourgonLePlusProche(const FVector& Ou) const
{
	AFourgonChelles* Meilleur = nullptr;
	float Plus = TNumericLimits<float>::Max();
	for (TActorIterator<AFourgonChelles> It(GetWorld()); It; ++It)
	{
		if (It->IsPendingKill())
		{
			continue;
		}
		const float D = FVector::DistSquared(It->GetActorLocation(), Ou);
		if (D < Plus)
		{
			Plus = D;
			Meilleur = *It;
		}
	}
	return Meilleur;
}

void AEquipementsChelles::Brancher(APawn* Pion)
{
	if (!IsValid(Pion) || Branches.Contains(Pion))
	{
		return;
	}
	Branches.Add(Pion);
	Pion->OnTakePointDamage.AddUniqueDynamic(this, &AEquipementsChelles::DegatsPoint);
	Pion->OnTakeRadialDamage.AddUniqueDynamic(this, &AEquipementsChelles::DegatsZone);
	Pion->OnTakeAnyDamage.AddUniqueDynamic(this, &AEquipementsChelles::DegatsTout);
}

void AEquipementsChelles::TickServeur(float Maintenant)
{
	UWorld* W = GetWorld();
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}
		FEtatEquipements& E = Etats.FindOrAdd(PC);
		AArsenalRelais* Relais = RelaisDe(PC);
		APawn* Pion = PC->GetPawn();

		// Charges du reanimateur : au depart, puis une de plus toutes les N minutes
		if (Relais && Reglages.bReanimateur)
		{
			if (!E.bChargesDonnees)
			{
				E.bChargesDonnees = true;
				Relais->Reanimations = Reglages.ReanimateurDepart;
				E.ProchaineRecharge = Maintenant + Reglages.ReanimateurRecharge;
			}
			if (Relais->Reanimations >= Reglages.ReanimateurMax)
			{
				E.ProchaineRecharge = Maintenant + Reglages.ReanimateurRecharge;
			}
			else if (Reglages.ReanimateurRecharge > 0.f && Maintenant >= E.ProchaineRecharge)
			{
				++Relais->Reanimations;
				E.ProchaineRecharge = Maintenant + Reglages.ReanimateurRecharge;
				Relais->ClientAvis(FString::Printf(TEXT("REANIMATEUR DE POCHE recharge (%d)"), Relais->Reanimations));
			}
		}

		// Un nouveau personnage apres une mort = reapparition : sur place (reanimateur) ou pres d'un fourgon
		if (Pion != E.Pion.Get())
		{
			if (Pion && E.bMort)
			{
				const int32 Numero = NumeroReapparition++;
				if (E.bReaEnAttente)
				{
					Pion->TeleportTo(E.LieuMort + FVector(0.f, 0.f, 60.f), Pion->GetActorRotation());
					Releve(Pion, PC, TEXT("sur place"));
				}
				else if (AFourgonChelles* F = FourgonLePlusProche(E.LieuMort))
				{
					Pion->TeleportTo(F->PointDeReapparition(Numero), F->GetActorRotation());
					if (Relais)
					{
						Relais->ClientAvis(FString::Printf(TEXT("Tu reviens au FOURGON DE RELEVE de %s"), *F->NomProprietaire));
					}
					UE_LOG(LogTemp, Log, TEXT("[Equipements] %s reapparait au fourgon de %s."), *EquipNomDuJoueur(PC), *F->NomProprietaire);
				}
				E.bMort = false;
				E.bReaEnAttente = false;
			}
			E.Pion = Pion;
			if (!Pion)
			{
				continue;
			}
		}
		if (!Pion)
		{
			continue;
		}
		Brancher(Pion);

		// Mort ?
		const bool bMortMaintenant = EquipEstMort(Pion);
		if (!bMortMaintenant)
		{
			E.DernierLieuVivant = Pion->GetActorLocation();
			if (E.bMort)
			{
				E.bMort = false; // releve par un ami (kit de survie...)
			}
		}
		else if (!E.bMort)
		{
			E.bMort = true;
			E.HeureMort = Maintenant;
			E.LieuMort = E.DernierLieuVivant.IsZero() ? Pion->GetActorLocation() : E.DernierLieuVivant;
			if (Reglages.bReanimateur && Relais && Relais->Reanimations > 0)
			{
				--Relais->Reanimations;
				E.bReaEnAttente = true; // il reviendra sur place
			}
			if (E.bPlane)
			{
				RangerAile(PC);
			}
		}

		// Mort depuis longtemps et rien ne se passe : on force la reapparition (s'il a un reanimateur ou un fourgon)
		if (E.bMort && Reglages.ForcerReapparition > 0.f && Maintenant - E.HeureMort > Reglages.ForcerReapparition
			&& (E.bReaEnAttente || FourgonLePlusProche(E.LieuMort)))
		{
			if (AGameModeBase* Jeu = W->GetAuthGameMode())
			{
				UE_LOG(LogTemp, Log, TEXT("[Equipements] %s : reapparition forcee."), *EquipNomDuJoueur(PC));
				E.HeureMort = Maintenant + 30.f; // pas deux fois de suite
				PC->UnPossess();
				Jeu->RestartPlayer(PC);
			}
		}

		// A terre (PvP) avec un reanimateur : on pose un kit de survie invisible a ses pieds (le plugin PvP le releve)
		static const FName TagHorsJeu(TEXT("ChellesHorsJeu"));
		if (!E.bMort && Pion->Tags.Contains(TagHorsJeu) && Reglages.bReanimateur && Relais && Relais->Reanimations > 0 && Maintenant >= E.ProchainKit)
		{
			E.ProchainKit = Maintenant + 3.f;
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Params.bDeferConstruction = true;
			const FTransform Ici(Pion->GetActorLocation());
			if (AEffetArsenal* Kit = W->SpawnActor<AEffetArsenal>(AEffetArsenal::StaticClass(), Ici, Params))
			{
				Kit->Genre = 1; // etincelles
				Kit->Couleur = FColor(80, 255, 120);
				Kit->Tags.Add(FName(TEXT("ChellesKitSurvie")));
				Kit->FinishSpawning(Ici);
				Kit->SetLifeSpan(2.f);
				--Relais->Reanimations;
				Relais->ClientAvis(FString::Printf(TEXT("REANIMATEUR DE POCHE : tu te releves ! (%d restant)"), Relais->Reanimations));
			}
		}

		// Apres une reanimation : la vie ne depasse pas le maximum
		if (E.SoinJusqua > 0.f)
		{
			const float Max = EquipVieMax(Pion);
			if (EquipVie(Pion) > Max)
			{
				EquipEcrire(Pion, { TEXT("HealthCurrent"), TEXT("Health") }, Max);
			}
			if (Maintenant > E.SoinJusqua)
			{
				E.SoinJusqua = -1.f;
			}
		}

		// Aile : posee au sol = fermee, et le serveur reprend la main sur les deplacements
		ACharacter* Perso = Cast<ACharacter>(Pion);
		UCharacterMovementComponent* M = Perso ? Perso->GetCharacterMovement() : nullptr;
		if (M && M->MovementMode != MOVE_Falling)
		{
			if (E.bPlane && Maintenant - E.HeureDecollage > 1.f)
			{
				RangerAile(PC);
			}
			if (E.bCorrectionsCoupees && !E.bPlane && Maintenant - E.HeureDecollage > 1.f)
			{
				CouperCorrections(Pion, false);
				E.bCorrectionsCoupees = false;
			}
		}
	}
}

// =====================================================================================
//  Reanimateur de poche : le coup qui aurait tue est rattrape avant que FPS_Game retire la vie
// =====================================================================================

bool AEquipementsChelles::EssayerRelever(APawn* Pion, float Degats, AController* Auteur)
{
	if (!Reglages.bReanimateur || !IsValid(Pion) || GetNetMode() == NM_Client || !EquipAUneVie(Pion) || EquipEstMort(Pion))
	{
		return false;
	}
	APlayerController* PC = Cast<APlayerController>(Pion->GetController());
	AArsenalRelais* Relais = RelaisDe(PC);
	if (!Relais || Relais->Reanimations <= 0)
	{
		return false;
	}
	// Coup d'un autre joueur pendant le PvP : c'est le plugin PvP qui decide (a terre, kit de survie...)
	if (Auteur && Cast<APlayerController>(Auteur) && Auteur != PC)
	{
		return false;
	}
	if (EquipVie(Pion) - Degats > 0.f)
	{
		return false;
	}
	--Relais->Reanimations;
	// Le jeu va retirer Degats juste apres : on remet la vie au maximum + Degats
	EquipEcrire(Pion, { TEXT("HealthCurrent"), TEXT("Health") }, EquipVieMax(Pion) + Degats);
	Releve(Pion, PC, TEXT("coup fatal rattrape"));
	return true;
}

void AEquipementsChelles::Releve(APawn* Pion, APlayerController* PC, const TCHAR* Comment)
{
	UWorld* W = GetWorld();
	if (!W || !Pion)
	{
		return;
	}
	FEtatEquipements& E = Etats.FindOrAdd(PC);
	E.SoinJusqua = W->GetTimeSeconds() + 1.5f;
	AEffetArsenal::Creer(W, 1, Pion->GetActorLocation(), FLinearColor(0.3f, 1.f, 0.45f), Pion);
	AEffetArsenal::Creer(W, 1, Pion->GetActorLocation() + FVector(0.f, 0.f, 80.f), FLinearColor(0.3f, 1.f, 0.45f), Pion);
	if (AArsenalRelais* Relais = RelaisDe(PC))
	{
		Relais->ClientAvis(FString::Printf(TEXT("REANIMATEUR DE POCHE : tu es releve ! (%d restant)"), Relais->Reanimations));
	}
	UE_LOG(LogTemp, Log, TEXT("[Equipements] %s releve par le reanimateur (%s)."), *EquipNomDuJoueur(PC), Comment);
}

void AEquipementsChelles::DegatsPoint(AActor* Victime, float Degats, AController* Auteur, FVector Lieu, UPrimitiveComponent* Composant, FName Os,
	FVector Direction, const UDamageType* Type, AActor* Cause)
{
	EssayerRelever(Cast<APawn>(Victime), Degats, Auteur);
}

void AEquipementsChelles::DegatsZone(AActor* Victime, float Degats, const UDamageType* Type, FVector Origine, FHitResult Impact, AController* Auteur, AActor* Cause)
{
	EssayerRelever(Cast<APawn>(Victime), Degats, Auteur);
}

void AEquipementsChelles::DegatsTout(AActor* Victime, float Degats, const UDamageType* Type, AController* Auteur, AActor* Cause)
{
	// Degats simples (sans point ni zone) : deja retires par le jeu. Rien a faire ici : si le joueur meurt,
	// TickServeur le voit et le fait revenir sur place grace au reanimateur.
}

// =====================================================================================
//  Console : Chelles.Equipements
// =====================================================================================

void AEquipementsChelles::Commande(const TArray<FString>& Arguments)
{
	const FString Ordre = Arguments.Num() > 0 ? Arguments[0] : TEXT("Etat");
	if (Ordre.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		Reglages.Lire();
		Avis(TEXT("Equipements.txt relu."));
		return;
	}
	if (Ordre.Equals(TEXT("Fourgon"), ESearchCase::IgnoreCase))
	{
		ToucheFourgon();
		return;
	}
	if (Ordre.Equals(TEXT("Aile"), ESearchCase::IgnoreCase))
	{
		APlayerController* PC = GetPC();
		if (ACharacter* Perso = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr)
		{
			Perso->LaunchCharacter(FVector(0.f, 0.f, FMath::Max(Reglages.AileDecollage, 1500.f)), false, true);
			bOuvrirEnRetombant = true;
			if (UWorld* W = GetWorld())
			{
				ProchainDecollage = W->GetTimeSeconds() + Reglages.AileAttenteDecollage;
			}
		}
		return;
	}
	const AArsenalRelais* R = MonRelais();
	Avis(FString::Printf(TEXT("AILE %s (ESPACE en l'air) - REANIMATEUR %s : %d charge(s) - FOURGON %s (touche %s)"),
		Reglages.bAile ? TEXT("oui") : TEXT("non"), Reglages.bReanimateur ? TEXT("oui") : TEXT("non"), R ? R->Reanimations : 0,
		Reglages.bFourgon ? TEXT("oui") : TEXT("non"), *Reglages.ToucheFourgon));
}
