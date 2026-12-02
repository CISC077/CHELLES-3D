// CHELLES 3D - Mode CONSTRUCTION : chef de chantier (outils, apercu, grille, materiaux, solidite, sauvegarde)
#include "ConstructionChelles.h"
#include "SConstruction.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "CollisionQueryParams.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "EngineUtils.h"

// Lu par le menu (ChellesMenu) pour afficher CONSTRUCTION ou ARRETER LA CONSTRUCTION
static int32 GChellesConstructionActive = 0;
static FAutoConsoleVariableRef GVarChellesConstructionActive(
	TEXT("Chelles.ConstructionActive"),
	GChellesConstructionActive,
	TEXT("1 quand le mode CONSTRUCTION est actif (lecture seule, utilise par le menu)."));

namespace ChellesConstructionChef
{
	static const FName Etiquette(TEXT("ChellesConstruction"));

	static int32 Arrondi(float V) { return FMath::RoundToInt(V); }
	static int32 Plancher(float V) { return FMath::FloorToInt(V); }
}

using namespace ChellesConstruction;

// ---------------------------------------------------------------- creation

AConstructionChelles::AConstructionChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);
	StocksDepart = { 300, 200, 100 };
	PVMateriaux = { 150.f, 300.f, 500.f };
	Recoltes = { 12, 10, 6 };
	Stocks = StocksDepart;
	ToucheOutil = EKeys::C;
}

AConstructionChelles* AConstructionChelles::Trouver(UWorld* Monde)
{
	if (!Monde)
	{
		return nullptr;
	}
	for (TActorIterator<AConstructionChelles> It(Monde); It; ++It)
	{
		if (!It->IsPendingKill())
		{
			return *It;
		}
	}
	return nullptr;
}

AConstructionChelles* AConstructionChelles::Activer(UWorld* Monde)
{
	if (!Monde || !Monde->IsGameWorld())
	{
		return nullptr;
	}
	if (AConstructionChelles* Deja = Trouver(Monde))
	{
		if (!Deja->bEnMain)
		{
			Deja->BasculerOutil();
		}
		return Deja;
	}
	if (Monde->GetNetMode() != NM_Standalone)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Yellow, TEXT("CONSTRUCTION : seulement en SOLO pour l'instant (les autres joueurs ne verraient pas tes constructions)."));
		}
		return nullptr;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	return Monde->SpawnActor<AConstructionChelles>(AConstructionChelles::StaticClass(), FTransform::Identity, P);
}

void AConstructionChelles::Arreter(UWorld* Monde)
{
	if (AConstructionChelles* C = Trouver(Monde))
	{
		C->Sauver();
		C->Destroy();
	}
}

void AConstructionChelles::Commande(UWorld* Monde, const TArray<FString>& Arguments)
{
	const FString Ordre = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("1"));
	if (Ordre == TEXT("0"))
	{
		Arreter(Monde);
		return;
	}
	if (Ordre == TEXT("1"))
	{
		Activer(Monde);
		return;
	}
	AConstructionChelles* C = Trouver(Monde);
	if (!C)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Construction] Mode CONSTRUCTION pas actif : Chelles.Construction 1 d'abord."));
		return;
	}
	if (Ordre.Equals(TEXT("Effacer"), ESearchCase::IgnoreCase))
	{
		C->ToutEffacer();
	}
	else if (Ordre.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		C->LireReglages();
		C->Message(TEXT("Réglages Construction.txt relus."));
	}
	else if (Ordre.Equals(TEXT("Stock"), ESearchCase::IgnoreCase))
	{
		const int32 N = Arguments.Num() > 1 ? FCString::Atoi(*Arguments[1]) : C->Maximum;
		for (int32& S : C->Stocks)
		{
			S = FMath::Clamp(N, 0, C->Maximum);
		}
		C->bModifie = true;
		C->Message(FString::Printf(TEXT("Stock mis à %d partout."), FMath::Clamp(N, 0, C->Maximum)));
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("[Construction] %d morceaux, BOIS %d, BRIQUE %d, METAL %d, outil %s, en main %d"),
			C->NombrePieces(), C->GetStock(Bois), C->GetStock(Brique), C->GetStock(Metal), NomOutil(C->Outil), C->bEnMain ? 1 : 0);
	}
}

void AConstructionChelles::BeginPlay()
{
	Super::BeginPlay();
	GChellesConstructionActive = 1;
	LireReglages();
	Stocks = StocksDepart;

	// Morceaux deja poses dans cette partie (mode arrete puis relance) : on les reprend, sinon on charge la sauvegarde
	for (TActorIterator<AMorceauConstruction> It(GetWorld()); It; ++It)
	{
		AMorceauConstruction* M = *It;
		if (IsValid(M) && !M->Cle.IsEmpty())
		{
			M->Chef = this;
			Pieces.Add(M);
			Occupe.Add(M->Cle, M);
		}
	}
	// Stock de la derniere partie, et les morceaux s'il n'y en a pas deja
	Charger(Pieces.Num() == 0);

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	Fantome = GetWorld()->SpawnActor<AMorceauConstruction>(AMorceauConstruction::StaticClass(), FTransform::Identity, P);
	if (Fantome)
	{
		Fantome->Configurer(Mur, 0, Bois, Case, Hauteur, 1.f, true);
		Fantome->SetActorHiddenInGame(true);
		Fantome->SetActorEnableCollision(false);
	}

	if (UGameViewportClient* VueJeu = GetWorld()->GetGameViewport())
	{
		Hud = SNew(SHudConstruction).Chef(this);
		VueJeu->AddViewportWidgetContent(Hud.ToSharedRef(), 41);
	}

	bEnMain = false;
	BasculerOutil();
	UE_LOG(LogTemp, Log, TEXT("[Construction] Mode CONSTRUCTION actif. %d morceaux. Sauvegarde : %s"), Pieces.Num(), *FichierSauvegarde());
}

void AConstructionChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	GChellesConstructionActive = 0;
	// Sauvegarde seulement si on arrete le mode : a la fermeture du jeu les morceaux sont peut-etre deja detruits
	if (Raison == EEndPlayReason::Destroyed && bModifie)
	{
		Sauver();
	}
	Debrancher();
	if (Fantome)
	{
		Fantome->Destroy();
		Fantome = nullptr;
	}
	if (UGameViewportClient* VueJeu = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		if (Hud.IsValid())
		{
			VueJeu->RemoveViewportWidgetContent(Hud.ToSharedRef());
		}
	}
	Hud.Reset();
	Super::EndPlay(Raison);
}

// ---------------------------------------------------------------- reglages

void AConstructionChelles::LireReglages()
{
	// Plugins/ChellesConstruction/Construction.txt : Cle=Valeur, # = commentaire
	const FString Fichier = FPaths::ProjectPluginsDir() / TEXT("ChellesConstruction/Construction.txt");
	TArray<FString> Lignes;
	FFileHelper::LoadFileToStringArray(Lignes, *Fichier);
	for (FString Ligne : Lignes)
	{
		Ligne.TrimStartAndEndInline();
		FString Nom, Valeur;
		if (Ligne.StartsWith(TEXT("#")) || !Ligne.Split(TEXT("="), &Nom, &Valeur))
		{
			continue;
		}
		Nom.TrimStartAndEndInline();
		Valeur.TrimStartAndEndInline();
		if (Valeur.IsEmpty())
		{
			continue;
		}
		const FString Point = Valeur.Replace(TEXT(","), TEXT("."));
		const float F = FCString::Atof(*Point);
		const int32 I = FCString::Atoi(*Valeur);
		const bool bOui = Valeur == TEXT("1") || Valeur.Equals(TEXT("oui"), ESearchCase::IgnoreCase);

		if (Nom == TEXT("Case")) { Case = FMath::Clamp(F, 150.f, 1000.f); }
		else if (Nom == TEXT("Hauteur")) { Hauteur = FMath::Clamp(F, 150.f, 1000.f); }
		else if (Nom == TEXT("Portee")) { Portee = FMath::Clamp(F, 300.f, 5000.f); }
		else if (Nom == TEXT("Cout")) { Cout = FMath::Clamp(I, 0, 999); }
		else if (Nom == TEXT("Remboursement")) { Remboursement = FMath::Clamp(I, 0, 100); }
		else if (Nom == TEXT("Maximum")) { Maximum = FMath::Clamp(I, 10, 99999); }
		else if (Nom == TEXT("DepartBois")) { StocksDepart[Bois] = FMath::Max(I, 0); }
		else if (Nom == TEXT("DepartBrique")) { StocksDepart[Brique] = FMath::Max(I, 0); }
		else if (Nom == TEXT("DepartMetal")) { StocksDepart[Metal] = FMath::Max(I, 0); }
		else if (Nom == TEXT("PVBois")) { PVMateriaux[Bois] = FMath::Max(F, 1.f); }
		else if (Nom == TEXT("PVBrique")) { PVMateriaux[Brique] = FMath::Max(F, 1.f); }
		else if (Nom == TEXT("PVMetal")) { PVMateriaux[Metal] = FMath::Max(F, 1.f); }
		else if (Nom == TEXT("RecolteBois")) { Recoltes[Bois] = FMath::Max(I, 0); }
		else if (Nom == TEXT("RecolteBrique")) { Recoltes[Brique] = FMath::Max(I, 0); }
		else if (Nom == TEXT("RecolteMetal")) { Recoltes[Metal] = FMath::Max(I, 0); }
		else if (Nom == TEXT("DegatsPioche")) { DegatsPioche = FMath::Max(F, 0.f); }
		else if (Nom == TEXT("Infini")) { bInfini = bOui; }
		else if (Nom == TEXT("Sauvegarde")) { bSauvegarde = bOui; }
		else if (Nom == TEXT("AvecAlt")) { bAvecAlt = bOui; }
		else if (Nom == TEXT("ToucheOutil"))
		{
			const FKey K(*Valeur);
			if (K.IsValid())
			{
				ToucheOutil = K;
			}
		}
	}
}

FString AConstructionChelles::NomToucheOutil() const
{
	const FString Nom = ToucheOutil.GetDisplayName().ToString();
	return bAvecAlt ? FString::Printf(TEXT("Alt + %s"), *Nom) : Nom;
}

// ---------------------------------------------------------------- entrees

APlayerController* AConstructionChelles::Joueur() const
{
	return GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
}

bool AConstructionChelles::Maj() const
{
	const APlayerController* PC = Joueur();
	return PC && (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
}

void AConstructionChelles::BrancherEntrees(APlayerController* PC)
{
	if (!PC || PCBranche.Get() == PC)
	{
		return;
	}
	Debrancher();
	if (!EntreesBase)
	{
		EntreesBase = NewObject<UInputComponent>(this, TEXT("EntreesConstruction"));
		EntreesBase->Priority = 62;
		EntreesBase->RegisterComponent();
		const FInputChord Accord(ToucheOutil, false, false, bAvecAlt, false);
		EntreesBase->BindKey(Accord, IE_Pressed, this, &AConstructionChelles::BasculerOutil);
	}
	if (!EntreesOutil)
	{
		// Outils en main : ces touches ne vont plus a l'arme (tir, rechargement, changement d'arme)
		EntreesOutil = NewObject<UInputComponent>(this, TEXT("EntreesOutilConstruction"));
		EntreesOutil->Priority = 63;
		EntreesOutil->RegisterComponent();
		EntreesOutil->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AConstructionChelles::ClicGaucheAppui);
		EntreesOutil->BindKey(EKeys::LeftMouseButton, IE_Released, this, &AConstructionChelles::ClicGaucheLache);
		EntreesOutil->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AConstructionChelles::ClicDroitAppui);
		EntreesOutil->BindKey(EKeys::RightMouseButton, IE_Released, this, &AConstructionChelles::ClicDroitLache);
		EntreesOutil->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AConstructionChelles::MoletteHaut);
		EntreesOutil->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AConstructionChelles::MoletteBas);
		EntreesOutil->BindKey(EKeys::R, IE_Pressed, this, &AConstructionChelles::Tourner);
		// Chiffres : QWERTY (1..5) et AZERTY (& e " ' ()
		EntreesOutil->BindKey(EKeys::One, IE_Pressed, this, &AConstructionChelles::Outil1);
		EntreesOutil->BindKey(EKeys::Two, IE_Pressed, this, &AConstructionChelles::Outil2);
		EntreesOutil->BindKey(EKeys::Three, IE_Pressed, this, &AConstructionChelles::Outil3);
		EntreesOutil->BindKey(EKeys::Four, IE_Pressed, this, &AConstructionChelles::Outil4);
		EntreesOutil->BindKey(EKeys::Five, IE_Pressed, this, &AConstructionChelles::Outil5);
		EntreesOutil->BindKey(EKeys::Ampersand, IE_Pressed, this, &AConstructionChelles::Outil1);
		EntreesOutil->BindKey(EKeys::E_AccentAigu, IE_Pressed, this, &AConstructionChelles::Outil2);
		EntreesOutil->BindKey(EKeys::Quote, IE_Pressed, this, &AConstructionChelles::Outil3);
		EntreesOutil->BindKey(EKeys::Apostrophe, IE_Pressed, this, &AConstructionChelles::Outil4);
		EntreesOutil->BindKey(EKeys::LeftParantheses, IE_Pressed, this, &AConstructionChelles::Outil5);
	}
	PC->PushInputComponent(EntreesBase);
	PCBranche = PC;
	bOutilPousse = false;
	if (bEnMain)
	{
		PC->PushInputComponent(EntreesOutil);
		bOutilPousse = true;
	}
}

void AConstructionChelles::Debrancher()
{
	if (APlayerController* Ancien = PCBranche.Get())
	{
		if (EntreesBase)
		{
			Ancien->PopInputComponent(EntreesBase);
		}
		if (EntreesOutil && bOutilPousse)
		{
			Ancien->PopInputComponent(EntreesOutil);
		}
	}
	bOutilPousse = false;
	bClicGauche = false;
	PCBranche = nullptr;
}

void AConstructionChelles::BasculerOutil()
{
	APlayerController* PC = Joueur();
	if (!PC)
	{
		return;
	}
	BrancherEntrees(PC);
	bEnMain = !bEnMain;
	bClicGauche = false;
	if (bEnMain && !bOutilPousse)
	{
		PC->PushInputComponent(EntreesOutil);
		bOutilPousse = true;
	}
	else if (!bEnMain && bOutilPousse)
	{
		PC->PopInputComponent(EntreesOutil);
		bOutilPousse = false;
	}
	Message(bEnMain
		? FString::Printf(TEXT("Outils de construction en main : %s"), NomOutil(Outil))
		: FString::Printf(TEXT("Outils rangés : tu peux te battre.  %s = les reprendre"), *NomToucheOutil()));
}

void AConstructionChelles::ChoisirOutil(int32 NouvelOutil)
{
	Outil = FMath::Clamp(NouvelOutil, 0, (int32)NombreOutils - 1);
	DerniereCle.Reset();
	Message(FString::Printf(TEXT("Outil : %s"), NomOutil(Outil)));
}

void AConstructionChelles::MoletteHaut()
{
	ChoisirOutil((Outil + NombreOutils - 1) % NombreOutils);
}

void AConstructionChelles::MoletteBas()
{
	ChoisirOutil((Outil + 1) % NombreOutils);
}

void AConstructionChelles::Tourner()
{
	Tour = (Tour + 1) % 4;
	DerniereCle.Reset();
	Message(FString::Printf(TEXT("Rotation : %d°"), Tour * 90));
}

void AConstructionChelles::ClicGaucheAppui()
{
	const APlayerController* PC = Joueur();
	if (!PC || PC->bShowMouseCursor)
	{
		return;
	}
	if (Maj())
	{
		Demonter();
		return;
	}
	bClicGauche = true;
	DerniereCle.Reset();
	DernierCoup = 0.0;
	if (Outil == Pioche)
	{
		Recolter();
	}
	else
	{
		Poser();
	}
}

void AConstructionChelles::ClicGaucheLache()
{
	bClicGauche = false;
}

void AConstructionChelles::ClicDroitAppui()
{
	const APlayerController* PC = Joueur();
	if (!PC || PC->bShowMouseCursor)
	{
		return;
	}
	if (Maj())
	{
		Editer();
		return;
	}
	MateriauChoisi = (MateriauChoisi + 1) % NombreMateriaux;
	Message(FString::Printf(TEXT("Matériau : %s (%d)"), NomMateriau(MateriauChoisi), GetStock(MateriauChoisi)));
}

// ---------------------------------------------------------------- tick

void AConstructionChelles::Tick(float Delta)
{
	Super::Tick(Delta);
	APlayerController* PC = Joueur();
	if (PC && PCBranche.Get() != PC)
	{
		// Nouveau controleur : on rebranche les touches
		BrancherEntrees(PC);
	}

	const double Maintenant = FPlatformTime::Seconds();
	if (bEnMain && bClicGauche && PC && !PC->bShowMouseCursor)
	{
		// Clic maintenu : on continue a construire / recolter
		if (Outil == Pioche)
		{
			if (Maintenant - DernierCoup > 0.35)
			{
				Recolter();
			}
		}
		else if (Maintenant - DernierCoup > 0.12)
		{
			Poser();
		}
	}

	MajFantome();

	if (bSoliditeAVerifier && Maintenant >= HeureSolidite)
	{
		bSoliditeAVerifier = false;
		VerifierSolidite();
	}
	if (bModifie && bSauvegarde && Maintenant - DernierChangement > 3.0)
	{
		Sauver();
	}
}

// ---------------------------------------------------------------- grille et cible

bool AConstructionChelles::Vue(FVector& Lieu, FRotator& Rot) const
{
	const APlayerController* PC = Joueur();
	if (!PC)
	{
		return false;
	}
	PC->GetPlayerViewPoint(Lieu, Rot);
	return true;
}

float AConstructionChelles::SolSous(const FVector& Point, AMorceauConstruction** MorceauSol) const
{
	// Hauteur du sol sous un point (morceau de construction ou decor). Renvoie Point.Z si rien.
	if (MorceauSol)
	{
		*MorceauSol = nullptr;
	}
	FCollisionQueryParams Q(ChellesConstructionChef::Etiquette, false);
	if (const APlayerController* PC = Joueur())
	{
		Q.AddIgnoredActor(PC->GetPawn());
	}
	Q.AddIgnoredActor(Fantome);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0.f, 0.f, 60.f), Point - FVector(0.f, 0.f, Hauteur * 3.f), ECC_Visibility, Q))
	{
		if (MorceauSol)
		{
			*MorceauSol = Cast<AMorceauConstruction>(Hit.GetActor());
		}
		return Hit.ImpactPoint.Z;
	}
	return Point.Z;
}

AMorceauConstruction* AConstructionChelles::MorceauVise(float Distance) const
{
	FVector Lieu;
	FRotator Rot;
	if (!Vue(Lieu, Rot))
	{
		return nullptr;
	}
	FCollisionQueryParams Q(ChellesConstructionChef::Etiquette, false);
	if (const APlayerController* PC = Joueur())
	{
		Q.AddIgnoredActor(PC->GetPawn());
	}
	Q.AddIgnoredActor(Fantome);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Lieu, Lieu + Rot.Vector() * Distance, ECC_Visibility, Q))
	{
		return Cast<AMorceauConstruction>(Hit.GetActor());
	}
	return nullptr;
}

bool AConstructionChelles::Touche(const FBox& B, const AMorceauConstruction* Sauf) const
{
	if (!B.IsValid)
	{
		return false;
	}
	const FBox Large = B.ExpandBy(15.f);
	for (const AMorceauConstruction* M : Pieces)
	{
		if (IsValid(M) && M != Sauf && Large.Intersect(M->Boite()))
		{
			return true;
		}
	}
	return false;
}

void AConstructionChelles::CalculerCible(FCible& C)
{
	using namespace ChellesConstructionChef;
	C = FCible();
	C.Piece = Outil;
	APlayerController* PC = Joueur();
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	FVector Lieu;
	FRotator Rot;
	if (!Pion || !Vue(Lieu, Rot) || Outil == Pioche)
	{
		return;
	}
	const float S = Case;
	const float H = Hauteur;

	// Pieds du joueur
	FVector Pieds = Pion->GetActorLocation();
	if (const ACharacter* Perso = Cast<ACharacter>(Pion))
	{
		if (Perso->GetCapsuleComponent())
		{
			Pieds.Z -= Perso->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
	}
	else
	{
		Pieds.Z -= 90.f;
	}

	// Point vise (ou un point devant soi si on vise le ciel)
	FCollisionQueryParams Q(Etiquette, false);
	Q.AddIgnoredActor(Pion);
	Q.AddIgnoredActor(Fantome);
	const FVector Dir = Rot.Vector();
	FHitResult Hit;
	FVector P;
	AMorceauConstruction* Vise = nullptr;
	const bool bTouche = GetWorld()->LineTraceSingleByChannel(Hit, Lieu, Lieu + Dir * Portee, ECC_Visibility, Q);
	if (bTouche)
	{
		P = Hit.ImpactPoint - Dir * 5.f;
		Vise = Cast<AMorceauConstruction>(Hit.GetActor());
	}
	else
	{
		P = Lieu + Dir * (S * 1.2f);
	}
	// On construit autour de soi : 1 case et demie au plus
	FVector2D Ecart(P.X - Pieds.X, P.Y - Pieds.Y);
	const float Limite = S * 1.6f;
	if (Ecart.Size() > Limite)
	{
		Ecart = Ecart.GetSafeNormal() * Limite;
		P.X = Pieds.X + Ecart.X;
		P.Y = Pieds.Y + Ecart.Y;
	}

	// Niveau 0 de la grille : celui du morceau vise, sinon le sol sous le point vise (le terrain du quartier n'est pas plat)
	bool bDepuisSol = false;
	if (Vise)
	{
		C.Base = Vise->Base;
	}
	else
	{
		AMorceauConstruction* Dessous = nullptr;
		const float Z = SolSous(bTouche ? P : Pieds + FVector(0.f, 0.f, 30.f), &Dessous);
		if (Dessous)
		{
			C.Base = Dessous->Base;
		}
		else
		{
			C.Base = bTouche ? Z : Pieds.Z;
			bDepuisSol = true;
		}
	}

	// Axe principal du regard (+ rotation R)
	bool bAxeX = FMath::Abs(Dir.X) >= FMath::Abs(Dir.Y);
	float Sens = bAxeX ? FMath::Sign(Dir.X) : FMath::Sign(Dir.Y);
	if (Sens == 0.f)
	{
		Sens = 1.f;
	}
	if (Tour % 2 == 1)
	{
		bAxeX = !bAxeX;
		Sens = bAxeX ? FMath::Sign(Dir.X) : FMath::Sign(Dir.Y);
		if (Sens == 0.f)
		{
			Sens = 1.f;
		}
	}
	if (Tour >= 2)
	{
		Sens = -Sens;
	}

	int32 Ix = Plancher(P.X / S);
	int32 Iy = Plancher(P.Y / S);
	const int32 Px = Plancher(Pieds.X / S);
	const int32 Py = Plancher(Pieds.Y / S);
	const bool bMaCase = (Ix == Px && Iy == Py);
	const float Rel = P.Z - C.Base;

	int32 Niveau = 0;
	FVector Centre;
	float Lacet = 0.f;
	FString Axe;
	switch (Outil)
	{
	case Mur:
	{
		Niveau = Plancher((Rel + 15.f) / H);
		if (bAxeX)
		{
			const int32 Ex = bMaCase ? Ix + (Sens > 0.f ? 1 : 0) : (Sens > 0.f ? Ix : Ix + 1);
			Centre = FVector(Ex * S, (Iy + 0.5f) * S, C.Base + Niveau * H + H * 0.5f);
			Lacet = 0.f;
			Axe = FString::Printf(TEXT("%d|%d|X"), Ex, Iy);
		}
		else
		{
			const int32 Ey = bMaCase ? Iy + (Sens > 0.f ? 1 : 0) : (Sens > 0.f ? Iy : Iy + 1);
			Centre = FVector((Ix + 0.5f) * S, Ey * S, C.Base + Niveau * H + H * 0.5f);
			Lacet = 90.f;
			Axe = FString::Printf(TEXT("%d|%d|Y"), Ix, Ey);
		}
		C.Cle = TEXT("M|") + Axe;
		break;
	}
	case Sol:
	{
		Niveau = Arrondi(Rel / H);
		Centre = FVector((Ix + 0.5f) * S, (Iy + 0.5f) * S, C.Base + Niveau * H);
		C.Cle = FString::Printf(TEXT("S|%d|%d"), Ix, Iy);
		break;
	}
	case Rampe:
	{
		Niveau = Plancher((Rel + 15.f) / H);
		if (bMaCase)
		{
			// La rampe part devant soi, pas sous ses pieds
			if (bAxeX) { Ix += Sens > 0.f ? 1 : -1; }
			else { Iy += Sens > 0.f ? 1 : -1; }
		}
		Centre = FVector((Ix + 0.5f) * S, (Iy + 0.5f) * S, C.Base + Niveau * H + H * 0.5f);
		Lacet = bAxeX ? (Sens > 0.f ? 0.f : 180.f) : (Sens > 0.f ? 90.f : -90.f);
		C.Cle = FString::Printf(TEXT("R|%d|%d"), Ix, Iy);
		break;
	}
	case Toit:
	default:
	{
		Niveau = Arrondi(Rel / H);
		Centre = FVector((Ix + 0.5f) * S, (Iy + 0.5f) * S, C.Base + Niveau * H);
		Lacet = bAxeX ? 0.f : 90.f;
		C.Cle = FString::Printf(TEXT("T|%d|%d"), Ix, Iy);
		break;
	}
	}
	// Le niveau fait partie de la cle (en cm : deux chantiers a des hauteurs differentes ne se melangent pas)
	C.Cle += FString::Printf(TEXT("|%d"), Arrondi((C.Base + Niveau * H) / 10.f));
	C.bAncre = bDepuisSol && Niveau == 0;
	C.Transfo = FTransform(FRotator(0.f, Lacet, 0.f), Centre);
	C.bTrouvee = true;

	// Possible ?
	const TWeakObjectPtr<AMorceauConstruction>* Deja = Occupe.Find(C.Cle);
	if (Deja && Deja->IsValid())
	{
		C.Raison = TEXT("Déjà construit ici");
		return;
	}
	if (!bInfini && GetStock(MateriauChoisi) < Cout)
	{
		C.Raison = FString::Printf(TEXT("Pas assez de %s (il faut %d)"), NomMateriau(MateriauChoisi), Cout);
		return;
	}
	C.bPossible = true;
}

void AConstructionChelles::MajFantome()
{
	if (!Fantome)
	{
		return;
	}
	const APlayerController* PC = Joueur();
	const bool bMontrer = bEnMain && Outil != Pioche && PC && !PC->bShowMouseCursor;
	if (!bMontrer)
	{
		Fantome->SetActorHiddenInGame(true);
		CibleActuelle = FCible();
		const AMorceauConstruction* M = bEnMain ? MorceauVise(Portee) : nullptr;
		Cible = M ? FString::Printf(TEXT("%s en %s  -  %d / %d PV"), NomVariante(M->GetPiece(), M->GetVariante()), NomMateriau(M->GetMateriau()),
			FMath::CeilToInt(M->GetPV()), FMath::CeilToInt(M->GetPVMax())) : FString();
		return;
	}
	CalculerCible(CibleActuelle);
	if (!CibleActuelle.bTrouvee)
	{
		Fantome->SetActorHiddenInGame(true);
		Cible.Reset();
		return;
	}
	if (Fantome->GetPiece() != CibleActuelle.Piece)
	{
		Fantome->Configurer(CibleActuelle.Piece, 0, MateriauChoisi, Case, Hauteur, 1.f, true);
	}
	Fantome->SetActorTransform(CibleActuelle.Transfo);
	Fantome->SetActorHiddenInGame(false);

	// Il faut un appui : le sol, ou un morceau deja pose qui touche
	if (CibleActuelle.bPossible && !CibleActuelle.bAncre && !Touche(Fantome->Boite(), nullptr))
	{
		CibleActuelle.bPossible = false;
		CibleActuelle.Raison = TEXT("Rien pour le tenir : construis depuis le sol ou contre un morceau");
	}
	Fantome->Teinter(CibleActuelle.bPossible ? FLinearColor(0.15f, 0.65f, 1.f) : FLinearColor(1.f, 0.08f, 0.05f));
	Cible = CibleActuelle.bPossible
		? FString::Printf(TEXT("%s en %s  -  coût %d"), NomOutil(CibleActuelle.Piece), NomMateriau(MateriauChoisi), Cout)
		: CibleActuelle.Raison;
}

// ---------------------------------------------------------------- actions

AMorceauConstruction* AConstructionChelles::CreerMorceau(int32 Piece, int32 Variante, int32 Materiau, const FTransform& Transfo, float BaseZ, bool bAncreSol, const FString& CleCase, float PVDepart)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	AMorceauConstruction* M = GetWorld()->SpawnActor<AMorceauConstruction>(AMorceauConstruction::StaticClass(), Transfo, P);
	if (!M)
	{
		return nullptr;
	}
	const int32 Mat = FMath::Clamp(Materiau, 0, (int32)NombreMateriaux - 1);
	M->Configurer(Piece, Variante, Mat, Case, Hauteur, PVMateriaux[Mat], false);
	if (PVDepart > 0.f && PVDepart < PVMateriaux[Mat])
	{
		M->Frapper(PVMateriaux[Mat] - PVDepart);
	}
	M->Base = BaseZ;
	M->bAncre = bAncreSol;
	M->Cle = CleCase;
	M->Chef = this;
	M->Tags.Add(ChellesConstructionChef::Etiquette);
	Pieces.Add(M);
	Occupe.Add(CleCase, M);
	bModifie = true;
	DernierChangement = FPlatformTime::Seconds();
	return M;
}

void AConstructionChelles::Poser()
{
	DernierCoup = FPlatformTime::Seconds();
	MajFantome();
	if (!CibleActuelle.bTrouvee)
	{
		return;
	}
	if (!CibleActuelle.bPossible)
	{
		// Clic maintenu : on ne repete pas le meme message a chaque case
		if (DerniereCle != CibleActuelle.Cle)
		{
			Message(CibleActuelle.Raison);
			DerniereCle = CibleActuelle.Cle;
		}
		return;
	}
	if (CreerMorceau(CibleActuelle.Piece, 0, MateriauChoisi, CibleActuelle.Transfo, CibleActuelle.Base, CibleActuelle.bAncre, CibleActuelle.Cle, 0.f))
	{
		if (!bInfini)
		{
			Stocks[MateriauChoisi] -= Cout;
		}
		DerniereCle = CibleActuelle.Cle;
	}
}

void AConstructionChelles::Recolter()
{
	DernierCoup = FPlatformTime::Seconds();
	FVector Lieu;
	FRotator Rot;
	if (!Vue(Lieu, Rot))
	{
		return;
	}
	const APlayerController* PC = Joueur();
	FCollisionQueryParams Q(ChellesConstructionChef::Etiquette, false);
	Q.AddIgnoredActor(PC ? PC->GetPawn() : nullptr);
	Q.AddIgnoredActor(Fantome);
	FHitResult Hit;
	// Portee de la pioche : un peu plus que le bras (camera a la 3e personne comprise)
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Lieu, Lieu + Rot.Vector() * 650.f, ECC_Visibility, Q))
	{
		return;
	}
	AActor* A = Hit.GetActor();
	if (AMorceauConstruction* M = Cast<AMorceauConstruction>(A))
	{
		M->Frapper(DegatsPioche);
		return;
	}
	if (!A || Cast<APawn>(A))
	{
		return;
	}
	// Ce qu'on frappe : nom de l'acteur, du composant et du mesh
	FString Nom = A->GetClass()->GetName() + TEXT(" ") + A->GetName();
	if (const UPrimitiveComponent* Comp = Hit.GetComponent())
	{
		Nom += TEXT(" ") + Comp->GetName();
		if (const UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(Comp))
		{
			if (SM->GetStaticMesh())
			{
				Nom += TEXT(" ") + SM->GetStaticMesh()->GetName();
			}
		}
	}
	Nom = Nom.ToLower();
	if (Nom.Contains(TEXT("landscape")))
	{
		Message(TEXT("Rien à récolter dans le sol : frappe un arbre, un mur, une voiture..."));
		return;
	}
	static const TCHAR* MotsBois[] = { TEXT("tree"), TEXT("arbre"), TEXT("pine"), TEXT("sapin"), TEXT("oak"), TEXT("birch"), TEXT("bush"), TEXT("buisson"),
		TEXT("hedge"), TEXT("haie"), TEXT("foliage"), TEXT("plant"), TEXT("wood"), TEXT("bois"), TEXT("log"), TEXT("branch"), TEXT("trunk"),
		TEXT("palette"), TEXT("pallet"), TEXT("crate"), TEXT("bench"), TEXT("banc"), TEXT("fence"), TEXT("table"), TEXT("chair") };
	static const TCHAR* MotsMetal[] = { TEXT("car"), TEXT("voiture"), TEXT("vehic"), TEXT("bus"), TEXT("truck"), TEXT("camion"), TEXT("metal"),
		TEXT("steel"), TEXT("iron"), TEXT("lamp"), TEXT("lampadaire"), TEXT("pole"), TEXT("poteau"), TEXT("sign"), TEXT("panneau"), TEXT("barrier"),
		TEXT("rail"), TEXT("container"), TEXT("poubelle"), TEXT("bin"), TEXT("moto"), TEXT("feu"), TEXT("traffic") };
	int32 Mat = Brique;
	for (const TCHAR* Mot : MotsBois)
	{
		if (Nom.Contains(Mot))
		{
			Mat = Bois;
			break;
		}
	}
	if (Mat == Brique)
	{
		for (const TCHAR* Mot : MotsMetal)
		{
			if (Nom.Contains(Mot))
			{
				Mat = Metal;
				break;
			}
		}
	}
	Ajouter(Mat, Recoltes[Mat]);
}

void AConstructionChelles::Ajouter(int32 Materiau, int32 Quantite)
{
	if (!Stocks.IsValidIndex(Materiau) || Quantite <= 0)
	{
		return;
	}
	const int32 Avant = Stocks[Materiau];
	Stocks[Materiau] = FMath::Min(Stocks[Materiau] + Quantite, Maximum);
	bModifie = true;
	DernierChangement = FPlatformTime::Seconds();
	Message(Stocks[Materiau] > Avant
		? FString::Printf(TEXT("+%d %s  (%d)"), Stocks[Materiau] - Avant, NomMateriau(Materiau), Stocks[Materiau])
		: FString::Printf(TEXT("%s au maximum (%d)"), NomMateriau(Materiau), Maximum));
}

void AConstructionChelles::Demonter()
{
	AMorceauConstruction* M = MorceauVise(Portee);
	if (!M)
	{
		Message(TEXT("Vise un morceau de construction pour le démonter."));
		return;
	}
	Retirer(M, true);
	bSoliditeAVerifier = true;
	HeureSolidite = FPlatformTime::Seconds() + 0.15;
}

void AConstructionChelles::Editer()
{
	AMorceauConstruction* M = MorceauVise(Portee);
	if (!M)
	{
		Message(TEXT("Vise un mur, un sol, une rampe ou un toit pour le modifier."));
		return;
	}
	M->ChangerVariante(M->GetVariante() + 1);
	bModifie = true;
	DernierChangement = FPlatformTime::Seconds();
	Message(NomVariante(M->GetPiece(), M->GetVariante()));
	// Une porte ou une trappe peut faire tomber ce qui ne tenait que par la
	bSoliditeAVerifier = true;
	HeureSolidite = FPlatformTime::Seconds() + 0.15;
}

void AConstructionChelles::Retirer(AMorceauConstruction* M, bool bRembourser)
{
	if (!IsValid(M))
	{
		return;
	}
	if (bRembourser && !bInfini)
	{
		const int32 Rendu = Cout * Remboursement / 100;
		if (Rendu > 0)
		{
			Ajouter(M->GetMateriau(), Rendu);
		}
	}
	Occupe.Remove(M->Cle);
	Pieces.Remove(M);
	M->Chef = nullptr;
	M->Destroy();
	bModifie = true;
	DernierChangement = FPlatformTime::Seconds();
}

void AConstructionChelles::MorceauDetruit(AMorceauConstruction* M)
{
	Retirer(M, false);
	bSoliditeAVerifier = true;
	HeureSolidite = FPlatformTime::Seconds() + 0.15;
}

void AConstructionChelles::VerifierSolidite()
{
	// Tout ce qui n'est plus relie au sol (par des morceaux qui se touchent) s'effondre
	Pieces.RemoveAll([](const AMorceauConstruction* M) { return !IsValid(M); });
	const int32 N = Pieces.Num();
	if (N == 0)
	{
		return;
	}
	TArray<FBox> Boites;
	Boites.Reserve(N);
	for (const AMorceauConstruction* M : Pieces)
	{
		Boites.Add(M->Boite().ExpandBy(12.f));
	}
	TArray<bool> Tenu;
	Tenu.Init(false, N);
	TArray<int32> AVoir;
	for (int32 i = 0; i < N; ++i)
	{
		if (Pieces[i]->bAncre)
		{
			Tenu[i] = true;
			AVoir.Add(i);
		}
	}
	for (int32 k = 0; k < AVoir.Num(); ++k)
	{
		const int32 i = AVoir[k];
		for (int32 j = 0; j < N; ++j)
		{
			if (!Tenu[j] && Boites[i].Intersect(Boites[j]))
			{
				Tenu[j] = true;
				AVoir.Add(j);
			}
		}
	}
	TArray<AMorceauConstruction*> Tombent;
	for (int32 i = 0; i < N; ++i)
	{
		if (!Tenu[i])
		{
			Tombent.Add(Pieces[i]);
		}
	}
	for (AMorceauConstruction* M : Tombent)
	{
		Retirer(M, false);
	}
	if (Tombent.Num() > 0)
	{
		Message(FString::Printf(TEXT("%d morceau(x) se sont effondrés : plus rien ne les tenait."), Tombent.Num()));
	}
}

// ---------------------------------------------------------------- messages et HUD

void AConstructionChelles::Message(const FString& Texte)
{
	TexteMsg = Texte;
	FinMessage = FPlatformTime::Seconds() + 4.0;
}

FString AConstructionChelles::TexteMessage() const
{
	return FPlatformTime::Seconds() < FinMessage ? TexteMsg : FString();
}

int32 AConstructionChelles::NombrePieces() const
{
	int32 N = 0;
	for (const AMorceauConstruction* M : Pieces)
	{
		N += IsValid(M) ? 1 : 0;
	}
	return N;
}

FString AConstructionChelles::TexteAide() const
{
	if (!bEnMain)
	{
		return FString::Printf(TEXT("%s : sortir les outils de construction"), *NomToucheOutil());
	}
	if (Outil == Pioche)
	{
		return FString::Printf(TEXT("Clic gauche : récolter (arbre = bois, mur = brique, voiture = métal)   1-5 / molette : outil   %s : ranger"), *NomToucheOutil());
	}
	return FString::Printf(TEXT("Clic gauche : construire (maintenir = en série)   Clic droit : matériau   R : tourner\nMaj + clic droit : modifier (porte, fenêtre, trappe...)   Maj + clic gauche : démonter   1-5 / molette : outil   %s : ranger"),
		*NomToucheOutil());
}

// ---------------------------------------------------------------- sauvegarde

FString AConstructionChelles::FichierSauvegarde() const
{
	return FPaths::ProjectSavedDir() / TEXT("Construction/Constructions.txt");
}

void AConstructionChelles::Sauver()
{
	bModifie = false;
	if (!bSauvegarde)
	{
		return;
	}
	TArray<FString> Lignes;
	Lignes.Add(TEXT("# CHELLES 3D - constructions sauvegardees (Chelles.Construction Effacer pour tout effacer)"));
	Lignes.Add(FString::Printf(TEXT("STOCK|%d|%d|%d"), GetStock(Bois), GetStock(Brique), GetStock(Metal)));
	for (const AMorceauConstruction* M : Pieces)
	{
		if (!IsValid(M))
		{
			continue;
		}
		const FVector L = M->GetActorLocation();
		Lignes.Add(FString::Printf(TEXT("M|%d|%d|%d|%.1f|%.1f|%.1f|%.1f|%.1f|%d|%.0f|%s"),
			M->GetPiece(), M->GetVariante(), M->GetMateriau(), L.X, L.Y, L.Z, M->GetActorRotation().Yaw,
			M->Base, M->bAncre ? 1 : 0, M->GetPV(), *M->Cle.Replace(TEXT("|"), TEXT("/"))));
	}
	FFileHelper::SaveStringArrayToFile(Lignes, *FichierSauvegarde());
}

void AConstructionChelles::Charger(bool bAvecMorceaux)
{
	if (!bSauvegarde)
	{
		return;
	}
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *FichierSauvegarde()))
	{
		return;
	}
	for (const FString& Ligne : Lignes)
	{
		TArray<FString> V;
		Ligne.ParseIntoArray(V, TEXT("|"), false);
		if (V.Num() == 4 && V[0] == TEXT("STOCK"))
		{
			for (int32 i = 0; i < NombreMateriaux; ++i)
			{
				Stocks[i] = FMath::Clamp(FCString::Atoi(*V[i + 1]), 0, Maximum);
			}
		}
		else if (bAvecMorceaux && V.Num() == 12 && V[0] == TEXT("M"))
		{
			const FTransform T(FRotator(0.f, FCString::Atof(*V[7]), 0.f), FVector(FCString::Atof(*V[4]), FCString::Atof(*V[5]), FCString::Atof(*V[6])));
			const FString CleCase = V[11].Replace(TEXT("/"), TEXT("|"));
			if (Occupe.Contains(CleCase))
			{
				continue;
			}
			CreerMorceau(FCString::Atoi(*V[1]), FCString::Atoi(*V[2]), FCString::Atoi(*V[3]), T,
				FCString::Atof(*V[8]), FCString::Atoi(*V[9]) != 0, CleCase, FCString::Atof(*V[10]));
		}
	}
	bModifie = false;
	if (Pieces.Num() > 0)
	{
		Message(FString::Printf(TEXT("%d morceaux rechargés depuis ta dernière partie."), Pieces.Num()));
	}
}

void AConstructionChelles::ToutEffacer()
{
	TArray<AMorceauConstruction*> Copie = Pieces;
	for (AMorceauConstruction* M : Copie)
	{
		Retirer(M, false);
	}
	Pieces.Reset();
	Occupe.Reset();
	Stocks = StocksDepart;
	Sauver();
	Message(TEXT("Toutes les constructions sont effacées."));
}
