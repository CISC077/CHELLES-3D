// CHELLES 3D - Reactions aux tirs : gestionnaire (detection des coups, reseau)
#include "ReactionsChelles.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	// Lecture des variables des Blueprints par leur nom (aucun lien de compilation avec FPS_Game)
	UObject* ReactionsLireObjet(UObject* Objet, FName Nom)
	{
		if (!Objet)
		{
			return nullptr;
		}
		FObjectPropertyBase* P = FindFProperty<FObjectPropertyBase>(Objet->GetClass(), Nom);
		return P ? P->GetObjectPropertyValue_InContainer(Objet) : nullptr;
	}

	bool ReactionsLireEntier(UObject* Objet, FName Nom, int64& Valeur)
	{
		FNumericProperty* P = Objet ? FindFProperty<FNumericProperty>(Objet->GetClass(), Nom) : nullptr;
		if (!P)
		{
			return false;
		}
		const void* Adresse = P->ContainerPtrToValuePtr<void>(Objet);
		Valeur = P->IsFloatingPoint() ? int64(P->GetFloatingPointPropertyValue(Adresse)) : P->GetSignedIntPropertyValue(Adresse);
		return true;
	}

	bool ReactionsLireBool(UObject* Objet, FName Nom, bool& Valeur)
	{
		FBoolProperty* P = Objet ? FindFProperty<FBoolProperty>(Objet->GetClass(), Nom) : nullptr;
		if (!P)
		{
			return false;
		}
		Valeur = P->GetPropertyValue_InContainer(Objet);
		return true;
	}

	/** Pour le reseau : un acteur qui n'existe que sur cette machine ne peut pas voyager (les autres cherchent au point). */
	FImpactReaction ReactionsPourReseau(const FImpactReaction& Impact)
	{
		FImpactReaction Copie = Impact;
		if (Copie.Cible && !Copie.Cible->GetIsReplicated())
		{
			Copie.Cible = nullptr;
		}
		return Copie;
	}
}

AReactionsChelles::AReactionsChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	SetActorHiddenInGame(true);
}

void AReactionsChelles::BeginPlay()
{
	Super::BeginPlay();
	ChargerReglages();
	if (GetNetMode() != NM_DedicatedServer)
	{
		ChargerRessources(); // un serveur sans ecran n'a besoin ni d'effets ni de sons
	}

	if (UWorld* W = GetWorld())
	{
		AbonnementApparition = W->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &AReactionsChelles::QuandActeurApparait));
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			Surveiller(*It);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Reactions] Pret (%s) : passants %s, vehicules %s (feu au %.0fe coup, explosion au %.0fe). %d cibles deja la."),
		Reglages.bActif ? TEXT("actif") : TEXT("DESACTIVE"), Reglages.bPassants ? TEXT("oui") : TEXT("non"),
		Reglages.bVehicules ? TEXT("oui") : TEXT("non"), Reglages.CoupsFeu, Reglages.CoupsExplosion, Connus.Num());
}

void AReactionsChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	if (UWorld* W = GetWorld())
	{
		W->RemoveOnActorSpawnedHandler(AbonnementApparition);
	}
	// Les voitures cachees reapparaissent
	for (FVoitureCacheeReaction& C : Cachees)
	{
		if (AActor* O = C.Originale.Get())
		{
			O->SetActorHiddenInGame(false);
			O->SetActorEnableCollision(true);
		}
	}
	Cachees.Empty();
	Super::EndPlay(Raison);
}

void AReactionsChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();
	if (GetNetMode() != NM_Client && Maintenant >= ProchainRelais)
	{
		ProchainRelais = Maintenant + 1.f;
		GererRelais();
	}
	if (!Reglages.bActif)
	{
		return;
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		SuivreTirLocal();
		AnimerPassants(Maintenant);
	}
	AnimerVehicules(Maintenant, FMath::Min(DeltaSeconds, 0.5f));
	if (Maintenant >= ProchainMenage)
	{
		ProchainMenage = Maintenant + 1.f;
		GererVoituresCachees(Maintenant);
		Connus.RemoveAll([](const TWeakObjectPtr<AActor>& A) { return !A.IsValid(); });
	}
}

// =====================================================================================================
// Reconnaissance des cibles
// =====================================================================================================

bool AReactionsChelles::ClasseContient(const UClass* Classe, const TArray<FString>& Noms)
{
	for (const UClass* K = Classe; K; K = K->GetSuperClass())
	{
		const FString Nom = K->GetName();
		for (const FString& N : Noms)
		{
			if (!N.IsEmpty() && Nom.Contains(N))
			{
				return true;
			}
		}
	}
	return false;
}

bool AReactionsChelles::EstPassant(const AActor* A) const
{
	const APawn* P = Cast<ACharacter>(A);
	return P && Reglages.bPassants && !P->IsPlayerControlled() && ClasseContient(A->GetClass(), Reglages.ClassesPassants);
}

bool AReactionsChelles::EstVehicule(const AActor* A) const
{
	return A && Reglages.bVehicules && ClasseContient(A->GetClass(), Reglages.ClassesVehicules)
		&& !ClasseContient(A->GetClass(), Reglages.ClassesExclues);
}

bool AReactionsChelles::EstVoitureCirculation(const AActor* A) const
{
	static const TArray<FString> Nom = { TEXT("VehiculeCirculation") };
	return A && ClasseContient(A->GetClass(), Nom);
}

void AReactionsChelles::Surveiller(AActor* A)
{
	if (!A || A->IsPendingKill() || A == this)
	{
		return;
	}
	if (!EstPassant(A) && !EstVehicule(A))
	{
		return;
	}
	A->OnTakeAnyDamage.AddUniqueDynamic(this, &AReactionsChelles::QuandDegats);
	Connus.AddUnique(A);
}

void AReactionsChelles::QuandActeurApparait(AActor* A)
{
	Surveiller(A);
}

void AReactionsChelles::QuandDegats(AActor* Touche, float Degats, const UDamageType* Type, AController* Auteur, AActor* Cause)
{
	if (!Reglages.bActif || !Touche || Degats <= 0.f)
	{
		return;
	}
	const bool bPassant = EstPassant(Touche);
	if (!bPassant && !EstVehicule(Touche))
	{
		return;
	}
	FImpactReaction Impact;
	Impact.Genre = bPassant ? ChellesReactions::GenrePassant : ChellesReactions::GenreVehicule;
	Impact.Origine = ChellesReactions::OrigineDegats;
	Impact.Point = Touche->GetActorLocation();
	const AActor* Source = Cause ? Cause : (Auteur ? Auteur->GetPawn() : nullptr);
	FVector Direction = Source ? (Touche->GetActorLocation() - Source->GetActorLocation()) : Touche->GetActorForwardVector() * -1.f;
	Direction.Z = FMath::Max(Direction.Z, 0.f);
	Impact.Direction = Direction.GetSafeNormal();
	Impact.Poids = FMath::Clamp(Degats / Reglages.DegatsReference, 1.f, 5.f);
	Impact.Cible = Touche;
	Impact.Tireur = Auteur ? Auteur->PlayerState : nullptr;

	if (GetNetMode() == NM_Client)
	{
		AppliquerImpact(Impact); // rare : degats appliques chez un client, on reste chez lui
		return;
	}
	Signaler(Impact);
}

// =====================================================================================================
// Reseau
// =====================================================================================================

APlayerController* AReactionsChelles::PCLocal() const
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->IsLocalController())
		{
			return PC;
		}
	}
	return nullptr;
}

bool AReactionsChelles::EstMonTireur(const APlayerState* Tireur) const
{
	const APlayerController* PC = PCLocal();
	return Tireur && PC && PC->PlayerState == Tireur;
}

ARelaisReactions* AReactionsChelles::RelaisDe(const APlayerController* PC) const
{
	UWorld* W = GetWorld();
	if (!PC || !W)
	{
		return nullptr;
	}
	for (TActorIterator<ARelaisReactions> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

ARelaisReactions* AReactionsChelles::UnRelais() const
{
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<ARelaisReactions> It(W); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void AReactionsChelles::GererRelais()
{
	UWorld* W = GetWorld();
	if (!W || GetNetMode() == NM_Standalone)
	{
		return; // en solo, pas besoin de reseau
	}
	TArray<APlayerController*> Servis;
	TArray<ARelaisReactions*> Relais;
	for (TActorIterator<ARelaisReactions> It(W); It; ++It)
	{
		Relais.Add(*It);
	}
	for (ARelaisReactions* R : Relais)
	{
		APlayerController* PC = Cast<APlayerController>(R->GetOwner());
		if (!PC)
		{
			R->Destroy(); // joueur parti
			continue;
		}
		Servis.Add(PC);
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || Servis.Contains(PC))
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.Owner = PC;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		W->SpawnActor<ARelaisReactions>(ARelaisReactions::StaticClass(), FTransform::Identity, Params);
	}
}

void AReactionsChelles::Signaler(const FImpactReaction& Impact)
{
	// 1) tout de suite chez moi (pas d'attente du reseau)
	AppliquerImpact(Impact);

	// 2) les autres joueurs
	switch (GetNetMode())
	{
	case NM_Standalone:
		return;
	case NM_Client:
		if (ARelaisReactions* R = RelaisDe(PCLocal()))
		{
			R->ServeurImpact(ReactionsPourReseau(Impact));
		}
		return;
	default:
		{
			const APlayerController* PCTireur = Impact.Tireur ? Cast<APlayerController>(Impact.Tireur->GetOwner()) : nullptr;
			Redistribuer(Impact, PCTireur);
		}
		return;
	}
}

void AReactionsChelles::Redistribuer(const FImpactReaction& Impact, const APlayerController* PCTireur)
{
	if (GetNetMode() == NM_Standalone || GetNetMode() == NM_Client)
	{
		return;
	}
	ARelaisReactions* R = RelaisDe(PCTireur);
	if (!R)
	{
		R = UnRelais();
	}
	if (R)
	{
		R->MultiImpact(ReactionsPourReseau(Impact));
	}
}

void AReactionsChelles::ImpactRecuServeur(ARelaisReactions* Relais, const FImpactReaction& Impact)
{
	APlayerController* PC = Relais ? Cast<APlayerController>(Relais->GetOwner()) : nullptr;
	if (!PC)
	{
		return;
	}
	// Le serveur ne fait pas confiance au client pour le tireur, l'origine et la force du coup
	FImpactReaction Verifie = Impact;
	Verifie.Tireur = PC->PlayerState;
	Verifie.Origine = ChellesReactions::OrigineTir;
	Verifie.Poids = FMath::Clamp(Impact.Poids, 1.f, 5.f);
	Verifie.Genre = Impact.Genre == ChellesReactions::GenrePassant ? ChellesReactions::GenrePassant : ChellesReactions::GenreVehicule;
	if (const APawn* Pion = PC->GetPawn())
	{
		// un coup a plus de 1 km du tireur n'est pas un vrai tir
		if (FVector::DistSquared(Pion->GetActorLocation(), Verifie.Point) > FMath::Square(100000.f))
		{
			return;
		}
	}
	AppliquerImpact(Verifie);
	Redistribuer(Verifie, PC);
}

// =====================================================================================================
// Tir du joueur local (armes du kit FPS_Game : on voit les munitions baisser, comme ChellesArmes)
// =====================================================================================================

void AReactionsChelles::SuivreTirLocal()
{
	APlayerController* PC = PCLocal();
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	UWorld* W = GetWorld();
	if (!Pion || !W)
	{
		ArmeSuivie.Reset();
		MunitionsVues = -1;
		return;
	}
	AActor* Arme = Cast<AActor>(ReactionsLireObjet(Pion, TEXT("EquippedWeapon")));
	if (Arme != ArmeSuivie.Get())
	{
		ArmeSuivie = Arme;
		MunitionsVues = -1;
	}
	if (!Arme)
	{
		return;
	}
	bool bTir = false;
	bool bInfini = false;
	ReactionsLireBool(Arme, TEXT("InfiniteAmmo"), bInfini);
	int64 Munitions = 0;
	if (!bInfini && ReactionsLireEntier(Arme, TEXT("AmmoCurrent"), Munitions))
	{
		bTir = MunitionsVues >= 0 && Munitions < MunitionsVues;
		MunitionsVues = Munitions;
	}
	else
	{
		// munitions infinies (ou couteau) : on regarde le clic gauche, 8 coups par seconde au plus
		const float Maintenant = W->GetTimeSeconds();
		bTir = PC->IsInputKeyDown(EKeys::LeftMouseButton) && Maintenant - DernierTirClic >= 0.12f;
		if (bTir)
		{
			DernierTirClic = Maintenant;
		}
	}
	if (bTir && !PC->bShowMouseCursor && !W->IsPaused())
	{
		TirLocal(PC, Pion);
	}
}

void AReactionsChelles::TirLocal(APlayerController* PC, APawn* Pion)
{
	FVector Camera;
	FRotator Regard;
	PC->GetPlayerViewPoint(Camera, Regard);
	const FVector Avant = Regard.Vector();

	float Portee = Reglages.PorteeTir * 100.f;
	if (const AActor* Arme = ArmeSuivie.Get())
	{
		const FString Nom = Arme->GetClass()->GetName();
		if (Nom.Contains(TEXT("Knife")) || Nom.Contains(TEXT("Couteau")) || Nom.Contains(TEXT("Sword")) || Nom.Contains(TEXT("Melee")))
		{
			Portee = 350.f; // arme blanche : il faut etre tout pres (+ distance de la camera)
		}
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ReactionsTir), false, Pion);
	TArray<AActor*> Attaches;
	Pion->GetAttachedActors(Attaches);
	Params.AddIgnoredActors(Attaches);
	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_WorldStatic);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	Types.AddObjectTypesToQuery(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_PhysicsBody);
	Types.AddObjectTypesToQuery(ECC_Vehicle);
	Types.AddObjectTypesToQuery(ECC_Destructible);

	FHitResult Impact;
	if (!GetWorld()->LineTraceSingleByObjectType(Impact, Camera, Camera + Avant * Portee, Types, Params))
	{
		return;
	}
	AActor* Touche = Impact.GetActor();
	const bool bPassant = EstPassant(Touche);
	if (!bPassant && !EstVehicule(Touche))
	{
		return;
	}
	FImpactReaction I;
	I.Genre = bPassant ? ChellesReactions::GenrePassant : ChellesReactions::GenreVehicule;
	I.Origine = ChellesReactions::OrigineTir;
	I.Point = Impact.ImpactPoint;
	I.Direction = Avant;
	I.Poids = 1.f;
	I.Cible = Touche;
	I.Tireur = PC->PlayerState;
	Signaler(I);
}

// =====================================================================================================
// Application d'un coup sur cette machine
// =====================================================================================================

AActor* AReactionsChelles::CibleLocale(const FImpactReaction& Impact) const
{
	const bool bPassant = Impact.Genre == ChellesReactions::GenrePassant;
	AActor* Cible = Impact.Cible;
	if (Cible && !Cible->IsPendingKill() && (bPassant ? EstPassant(Cible) : EstVehicule(Cible)))
	{
		return Cible;
	}
	// La cible n'existe que sur la machine du tireur (passants et circulation ne sont pas partages) :
	// on prend celle d'ici qui est la plus proche du point touche.
	const float Rayon = bPassant ? 300.f : 700.f;
	float Meilleure = FMath::Square(Rayon);
	AActor* Choix = nullptr;
	for (const TWeakObjectPtr<AActor>& Faible : Connus)
	{
		AActor* A = Faible.Get();
		if (!A || A->IsHidden() || (bPassant ? !EstPassant(A) : !EstVehicule(A)))
		{
			continue;
		}
		const float D = FVector::DistSquared(A->GetActorLocation(), Impact.Point);
		if (D < Meilleure)
		{
			Meilleure = D;
			Choix = A;
		}
	}
	return Choix;
}

bool AReactionsChelles::AccepterCoup(float& DernierCoup, uint8& DerniereOrigine, uint8 Origine) const
{
	const UWorld* W = GetWorld();
	const float Maintenant = W ? W->GetTimeSeconds() : 0.f;
	if (Origine != ChellesReactions::OrigineExplosion)
	{
		// Le meme coup de feu peut arriver deux fois : vu par le tireur ET en degats sur le serveur.
		if (DerniereOrigine != 255 && Origine != DerniereOrigine && Maintenant - DernierCoup < 0.4f)
		{
			return false;
		}
		DerniereOrigine = Origine;
	}
	DernierCoup = Maintenant;
	return true;
}

void AReactionsChelles::AppliquerImpact(const FImpactReaction& Impact)
{
	if (!Reglages.bActif)
	{
		return;
	}
	const bool bPassant = Impact.Genre == ChellesReactions::GenrePassant;
	if (bPassant && GetNetMode() == NM_DedicatedServer)
	{
		return; // personne ne regarde les passants du serveur
	}
	AActor* Cible = CibleLocale(Impact);
	if (!Cible)
	{
		return;
	}
	if (bPassant)
	{
		ToucherPassant(Cast<ACharacter>(Cible), Impact);
	}
	else
	{
		ToucherVehicule(Cible, Impact);
	}
}

// =====================================================================================================
// Outils
// =====================================================================================================

void AReactionsChelles::JouerSon(USoundBase* Son, const FVector& Point, float Volume, float Hauteur)
{
	if (Son && GetNetMode() != NM_DedicatedServer && Reglages.VolumeSons > 0.f)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Son, Point, FRotator::ZeroRotator, Volume * Reglages.VolumeSons, Hauteur, 0.f, Attenuation);
	}
}

void AReactionsChelles::Message(const FString& Texte) const
{
	UE_LOG(LogTemp, Log, TEXT("[Reactions] %s"), *Texte);
	if (GEngine && GetNetMode() != NM_DedicatedServer)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Orange, Texte);
	}
}

void AReactionsChelles::Commande(const TArray<FString>& Arguments)
{
	const FString Ordre = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("Info"));
	if (Ordre == TEXT("0") || Ordre == TEXT("1"))
	{
		Reglages.bActif = Ordre == TEXT("1");
		Message(Reglages.bActif ? TEXT("Reactions aux tirs : ACTIVES") : TEXT("Reactions aux tirs : COUPEES"));
		return;
	}
	if (Ordre.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		ChargerReglages();
		if (GetNetMode() != NM_DedicatedServer)
		{
			ChargerRessources();
		}
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AActor> It(W); It; ++It)
			{
				Surveiller(*It);
			}
		}
		Message(FString::Printf(TEXT("Reactions.txt relu : feu au %.0fe coup, explosion au %.0fe."), Reglages.CoupsFeu, Reglages.CoupsExplosion));
		return;
	}
	const bool bPassant = Ordre.Equals(TEXT("Passant"), ESearchCase::IgnoreCase);
	const bool bVoiture = Ordre.Equals(TEXT("Voiture"), ESearchCase::IgnoreCase) || Ordre.Equals(TEXT("Boum"), ESearchCase::IgnoreCase);
	if (bPassant || bVoiture)
	{
		APlayerController* PC = PCLocal();
		const APawn* Pion = PC ? PC->GetPawn() : nullptr;
		if (!Pion)
		{
			return;
		}
		AActor* Choix = nullptr;
		float Meilleure = FMath::Square(3000.f);
		for (const TWeakObjectPtr<AActor>& Faible : Connus)
		{
			AActor* A = Faible.Get();
			if (!A || A->IsHidden() || (bPassant ? !EstPassant(A) : !EstVehicule(A)) || A == Pion)
			{
				continue;
			}
			const float D = FVector::DistSquared(A->GetActorLocation(), Pion->GetActorLocation());
			if (D < Meilleure)
			{
				Meilleure = D;
				Choix = A;
			}
		}
		if (!Choix)
		{
			Message(bPassant ? TEXT("Aucun passant a moins de 30 m.") : TEXT("Aucun vehicule a moins de 30 m."));
			return;
		}
		FImpactReaction I;
		I.Genre = bPassant ? ChellesReactions::GenrePassant : ChellesReactions::GenreVehicule;
		I.Origine = ChellesReactions::OrigineTir;
		I.Point = Choix->GetActorLocation();
		I.Direction = (Choix->GetActorLocation() - Pion->GetActorLocation()).GetSafeNormal();
		I.Poids = Ordre.Equals(TEXT("Boum"), ESearchCase::IgnoreCase) ? 5.f : 1.f;
		I.Cible = Choix;
		I.Tireur = PC->PlayerState;
		Signaler(I);
		Message(FString::Printf(TEXT("Coup sur %s"), *Choix->GetName()));
		return;
	}

	// Info
	int32 NbPassants = 0;
	int32 NbVehicules = 0;
	for (const TWeakObjectPtr<AActor>& Faible : Connus)
	{
		if (const AActor* A = Faible.Get())
		{
			if (EstPassant(A))
			{
				++NbPassants;
			}
			else
			{
				++NbVehicules;
			}
		}
	}
	Message(FString::Printf(TEXT("Reactions %s : %d passants et %d vehicules surveilles, %d passants touches, %d vehicules abimes. Feu au %.0fe coup, explosion au %.0fe."),
		Reglages.bActif ? TEXT("actives") : TEXT("COUPEES"), NbPassants, NbVehicules, Passants.Num(), Vehicules.Num(),
		Reglages.CoupsFeu, Reglages.CoupsExplosion));
}
