// CHELLES 3D - Caisse du temps de jeu : compteur, caisse posee par le serveur, recompenses
#include "CaisseTempsChelles.h"

#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/Parse.h"
#include "Sound/SoundBase.h"
#include "UObject/UnrealType.h"

using namespace ChellesCaisseTemps;

namespace
{
	const FLinearColor CyanCaisse(0.35f, 0.9f, 1.f);
	const FLinearColor GrisCaisse(0.7f, 0.7f, 0.75f);
	const FLinearColor OrCaisse(1.f, 0.82f, 0.28f);

	FNumericProperty* CaisseNombre(const UObject* Objet, std::initializer_list<const TCHAR*> Noms)
	{
		if (!Objet)
		{
			return nullptr;
		}
		for (const TCHAR* Nom : Noms)
		{
			if (FNumericProperty* P = FindFProperty<FNumericProperty>(Objet->GetClass(), Nom))
			{
				return P;
			}
		}
		return nullptr;
	}

	double CaisseLire(FNumericProperty* P, const UObject* Objet)
	{
		const void* Valeur = P->ContainerPtrToValuePtr<void>(Objet);
		return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(Valeur) : double(P->GetSignedIntPropertyValue(Valeur));
	}

	void CaisseEcrire(FNumericProperty* P, UObject* Objet, double Nouveau)
	{
		void* Valeur = P->ContainerPtrToValuePtr<void>(Objet);
		if (P->IsFloatingPoint())
		{
			P->SetFloatingPointPropertyValue(Valeur, Nouveau);
		}
		else
		{
			P->SetIntPropertyValue(Valeur, int64(FMath::RoundToDouble(Nouveau)));
		}
	}

	FString CaisseMinutes(float Secondes)
	{
		const int32 S = FMath::Max(0, FMath::CeilToInt(Secondes));
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	}
}

ACaisseTempsChelles::ACaisseTempsChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	SetActorHiddenInGame(true);
}

void ACaisseTempsChelles::BeginPlay()
{
	Super::BeginPlay();
	ChargerReglagesCaisse(Reglages);
	if (GetNetMode() != NM_DedicatedServer)
	{
		Charger();
		CreerEcran();
	}
	UE_LOG(LogTemp, Log, TEXT("[CaisseTemps] Pret : une caisse toutes les %.0f min (%s)%s"), Reglages.Intervalle / 60.f,
		Reglages.bActif ? TEXT("active") : TEXT("DESACTIVEE"),
		Sauvegarde ? *FString::Printf(TEXT(", prochaine dans %s, %d caisses gagnees"), *CaisseMinutes(Reglages.Intervalle - Sauvegarde->Secondes), Sauvegarde->Caisses) : TEXT(""));
}

void ACaisseTempsChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	if (Sauvegarde)
	{
		Sauver();
	}
	RetirerEcran();
	Super::EndPlay(Raison);
}

void ACaisseTempsChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 1.f); // une saccade ne compte pas double
	const float Maintenant = W->GetTimeSeconds();
	if (GetNetMode() != NM_Client)
	{
		if (Maintenant >= ProchainRelais)
		{
			ProchainRelais = Maintenant + 1.f;
			GererRelais();
		}
		if (Maintenant >= ProchainControle)
		{
			ProchainControle = Maintenant + 0.2f;
			GererCaisses(0.2f);
		}
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		JoueurLocal(Dt);
	}
}

// =====================================================================================================
// Reseau
// =====================================================================================================

APlayerController* ACaisseTempsChelles::PCLocal() const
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

ARelaisCaisseTemps* ACaisseTempsChelles::RelaisDe(APlayerController* PC) const
{
	UWorld* W = GetWorld();
	if (!PC || !W)
	{
		return nullptr;
	}
	for (TActorIterator<ARelaisCaisseTemps> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

void ACaisseTempsChelles::GererRelais()
{
	UWorld* W = GetWorld();
	TArray<APlayerController*> Servis;
	TArray<ARelaisCaisseTemps*> Relais;
	for (TActorIterator<ARelaisCaisseTemps> It(W); It; ++It)
	{
		Relais.Add(*It);
	}
	for (ARelaisCaisseTemps* R : Relais)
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
		W->SpawnActor<ARelaisCaisseTemps>(ARelaisCaisseTemps::StaticClass(), FTransform::Identity, Params);
	}
	// caisses dont le joueur est parti : il la retrouvera a sa prochaine partie (elle est gardee chez lui)
	TArray<ACaisseTemps*> Orphelines;
	for (TActorIterator<ACaisseTemps> It(W); It; ++It)
	{
		if (!Cast<APlayerController>(It->GetOwner()))
		{
			Orphelines.Add(*It);
		}
	}
	for (ACaisseTemps* C : Orphelines)
	{
		C->Destroy();
	}
}

// =====================================================================================================
// Serveur
// =====================================================================================================

void ACaisseTempsChelles::DemanderCaisseServeur(ARelaisCaisseTemps* R, int32 Numero, bool bTest)
{
	UWorld* W = GetWorld();
	if (!R || !W || !Reglages.bActif)
	{
		return;
	}
	APlayerController* PC = Cast<APlayerController>(R->GetOwner());
	if (!PC)
	{
		return;
	}
	if (bTest && !PC->IsLocalController())
	{
		bTest = false; // la commande de test ne marche que pour le joueur qui heberge (ou en solo)
	}
	Numero = FMath::Clamp(Numero, 1, 1000000);
	const float Maintenant = W->GetTimeSeconds();

	// deja une caisse posee : on le redit au joueur
	if (ACaisseTemps* Deja = R->Caisse.Get())
	{
		if (!Deja->bOuvert)
		{
			R->ClientCaisseArrivee(Deja->Rarete, true);
			return;
		}
	}
	if (!bTest)
	{
		if (R->DernierNumero > 0 && Numero <= R->DernierNumero)
		{
			return; // cette caisse a deja ete donnee
		}
		if (R->DerniereCaisse >= 0.f && Maintenant - R->DerniereCaisse < Reglages.Intervalle * 0.5f)
		{
			UE_LOG(LogTemp, Warning, TEXT("[CaisseTemps] %s demande une caisse trop tot (%.0f s apres la derniere) : refuse."),
				*PC->GetName(), Maintenant - R->DerniereCaisse);
			return;
		}
	}

	uint8 Rarete = Commune;
	if (Reglages.LegendaireToutesLes > 0 && Numero % Reglages.LegendaireToutesLes == 0)
	{
		Rarete = Legendaire;
	}
	else
	{
		const int32 De = FMath::RandRange(1, 100);
		if (De <= Reglages.ChanceLegendaire)
		{
			Rarete = Legendaire;
		}
		else if (De <= Reglages.ChanceLegendaire + Reglages.ChanceRare)
		{
			Rarete = Rare;
		}
	}

	FActorSpawnParameters Params;
	Params.Owner = PC;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.bDeferConstruction = true;
	ACaisseTemps* C = W->SpawnActor<ACaisseTemps>(ACaisseTemps::StaticClass(), FTransform::Identity, Params);
	if (!C)
	{
		return;
	}
	C->Rarete = Rarete;
	C->FinishSpawning(FTransform::Identity);
	if (!PoserCaisse(R, C))
	{
		C->Destroy(); // pas de personnage pour l'instant : le joueur redemandera
		return;
	}
	R->Caisse = C;
	R->DernierNumero = FMath::Max(R->DernierNumero, Numero);
	R->ClientCaisseArrivee(Rarete, false);
	UE_LOG(LogTemp, Log, TEXT("[CaisseTemps] %s : caisse n%d (%s) posee."), *PC->GetName(), Numero, NomCaisse(Rarete));
}

bool ACaisseTempsChelles::PoserCaisse(ARelaisCaisseTemps* R, ACaisseTemps* C)
{
	UWorld* W = GetWorld();
	APlayerController* PC = R ? Cast<APlayerController>(R->GetOwner()) : nullptr;
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	if (!W || !Pion || !C)
	{
		return false;
	}
	FRotator Vue = Pion->GetActorRotation();
	Vue.Pitch = 0.f;
	Vue.Roll = 0.f;
	const FVector Depart = Pion->GetActorLocation();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CaisseTemps), false, Pion);
	Q.AddIgnoredActor(C);

	// devant le joueur (3,5 m), sinon un peu a cote, sinon a ses pieds
	const float Distances[] = { 350.f, 250.f, 350.f, 350.f, 150.f };
	const float Angles[] = { 0.f, 0.f, 35.f, -35.f, 0.f };
	FVector Lieu = Depart - FVector(0.f, 0.f, Pion->GetSimpleCollisionHalfHeight());
	for (int32 i = 0; i < UE_ARRAY_COUNT(Distances); ++i)
	{
		const FVector Dir = (Vue + FRotator(0.f, Angles[i], 0.f)).Vector();
		const FVector Point = Depart + Dir * Distances[i];
		FHitResult Mur;
		if (W->LineTraceSingleByChannel(Mur, Depart, Point + FVector(0.f, 0.f, 30.f), ECC_Visibility, Q))
		{
			continue; // un mur entre le joueur et la caisse
		}
		FHitResult Sol;
		if (W->LineTraceSingleByChannel(Sol, Point + FVector(0.f, 0.f, 200.f), Point - FVector(0.f, 0.f, 1500.f), ECC_Visibility, Q))
		{
			Lieu = Sol.ImpactPoint;
			break;
		}
	}
	C->SetActorLocationAndRotation(Lieu, FRotator(0.f, Vue.Yaw + 180.f, 0.f)); // face au joueur
	C->TempsLoin = 0.f;
	C->ForceNetUpdate();
	return true;
}

void ACaisseTempsChelles::GererCaisses(float Dt)
{
	UWorld* W = GetWorld();
	for (TActorIterator<ARelaisCaisseTemps> It(W); It; ++It)
	{
		ARelaisCaisseTemps* R = *It;
		ACaisseTemps* C = R->Caisse.Get();
		if (!C || C->bOuvert)
		{
			continue;
		}
		APlayerController* PC = Cast<APlayerController>(R->GetOwner());
		APawn* Pion = PC ? PC->GetPawn() : nullptr;
		if (!Pion)
		{
			continue;
		}
		const FVector P = Pion->GetActorLocation();
		const FVector Ce = C->Centre();
		if (FVector::Dist2D(P, Ce) <= Reglages.Distance && FMath::Abs(P.Z - Ce.Z) <= 300.f)
		{
			OuvrirCaisse(R, C);
		}
		else if (FVector::Dist(P, Ce) > Reglages.Suivre)
		{
			// le joueur est parti loin (voiture, jetpack...) : la caisse revient devant lui apres 20 s
			C->TempsLoin += Dt;
			if (C->TempsLoin >= 20.f && PoserCaisse(R, C))
			{
				R->ClientCaisseArrivee(C->Rarete, true);
			}
		}
		else
		{
			C->TempsLoin = 0.f;
		}
	}
}

void ACaisseTempsChelles::OuvrirCaisse(ARelaisCaisseTemps* R, ACaisseTemps* C)
{
	UWorld* W = GetWorld();
	APlayerController* PC = Cast<APlayerController>(R->GetOwner());
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	if (!W || !PC || !C)
	{
		return;
	}
	const uint8 Rarete = FMath::Min<uint8>(C->Rarete, Legendaire);
	const FLotCaisse& L = Reglages.Lots[Rarete];
	TArray<FString> Gains;
	const int32 Pieces = FMath::RandRange(L.PiecesMin, FMath::Max(L.PiecesMin, L.PiecesMax));
	if (Pieces > 0)
	{
		Gains.Add(FString::Printf(TEXT("+%d PIÈCES"), Pieces));
	}
	if (L.XP > 0)
	{
		Gains.Add(FString::Printf(TEXT("+%d XP"), L.XP));
	}
	if (L.bVie && Soigner(Pion))
	{
		Gains.Add(TEXT("VIE AU MAX"));
	}
	if (L.Mitrailleuse > 0 && AjouterMunitions(PC, TEXT("ChargeMitrailleuse"), L.Mitrailleuse) > 0)
	{
		Gains.Add(FString::Printf(TEXT("MITRAILLEUSE +%d"), L.Mitrailleuse));
	}
	if (L.Flammes > 0 && AjouterMunitions(PC, TEXT("ChargeFlammes"), L.Flammes) > 0)
	{
		Gains.Add(FString::Printf(TEXT("LANCE-FLAMMES +%d"), L.Flammes));
	}
	C->Ouvrir();
	R->Caisse = nullptr;
	R->DerniereCaisse = W->GetTimeSeconds();
	R->ClientRecompense(Rarete, Pieces, L.XP, FString::Join(Gains, TEXT("    ")));
	UE_LOG(LogTemp, Log, TEXT("[CaisseTemps] %s ouvre sa %s : %s"), *PC->GetName(), NomCaisse(Rarete), *FString::Join(Gains, TEXT(", ")));
}

bool ACaisseTempsChelles::Soigner(APawn* Pion) const
{
	FNumericProperty* Vie = CaisseNombre(Pion, { TEXT("Health"), TEXT("CurrentHealth"), TEXT("Vie"), TEXT("HP"), TEXT("health"), TEXT("HealthCurrent") });
	if (!Vie)
	{
		return false;
	}
	FNumericProperty* Max = CaisseNombre(Pion, { TEXT("MaxHealth"), TEXT("Max Health"), TEXT("HealthMax"), TEXT("MaxHP"), TEXT("DefaultHealth"), TEXT("VieMax") });
	const double Actuelle = CaisseLire(Vie, Pion);
	const double Plein = Max ? CaisseLire(Max, Pion) : FMath::Max(100.0, Actuelle);
	if (Actuelle <= 0.0 || Actuelle >= Plein - 0.5)
	{
		return false; // mort ou deja plein
	}
	CaisseEcrire(Vie, Pion, Plein);
	Pion->ForceNetUpdate();
	return true;
}

int32 ACaisseTempsChelles::AjouterMunitions(APlayerController* PC, const TCHAR* Propriete, int32 Quantite) const
{
	// munitions des armes lourdes du plugin ChellesArmes (AArsenalRelais), lues par leur nom
	UWorld* W = GetWorld();
	if (!PC || !W || Quantite <= 0)
	{
		return 0;
	}
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		if (It->GetOwner() != PC || It->GetClass()->GetName() != TEXT("ArsenalRelais"))
		{
			continue;
		}
		if (FIntProperty* P = FindFProperty<FIntProperty>(It->GetClass(), Propriete))
		{
			P->SetPropertyValue_InContainer(*It, P->GetPropertyValue_InContainer(*It) + Quantite);
			It->ForceNetUpdate();
			return Quantite;
		}
		return 0;
	}
	return 0;
}

// =====================================================================================================
// Joueur local
// =====================================================================================================

bool ACaisseTempsChelles::EnJeu(APlayerController* PC) const
{
	if (!PC || !PC->GetPawn() || PC->IsPaused())
	{
		return false;
	}
	// souris visible = menu, chat, boutique ou options ouverts : on ne compte pas (comme l'XP de ChellesPouvoirs)
	return !PC->bShowMouseCursor;
}

bool ACaisseTempsChelles::Absent(APlayerController* PC, float Maintenant)
{
	APawn* P = PC ? PC->GetPawn() : nullptr;
	if (!P || Reglages.Absence <= 0.f)
	{
		return false;
	}
	const FVector Lieu = P->GetActorLocation();
	const FRotator Vue = PC->GetControlRotation();
	if (FVector::DistSquared(Lieu, DernierLieu) > FMath::Square(50.f) || !Vue.Equals(DerniereVue, 2.f))
	{
		DernierLieu = Lieu;
		DerniereVue = Vue;
		DerniereActivite = Maintenant;
	}
	return Maintenant - DerniereActivite > Reglages.Absence;
}

void ACaisseTempsChelles::JoueurLocal(float Dt)
{
	UWorld* W = GetWorld();
	AgeAnn += Dt;
	if (!W || !Sauvegarde || !Reglages.bActif)
	{
		return;
	}
	const float Reel = W->GetRealTimeSeconds();
	if (AttenteDepart > 0.f)
	{
		AttenteDepart -= Dt; // laisse le temps au personnage et au reseau d'arriver
		DerniereActivite = Reel;
		return;
	}
	APlayerController* PC = PCLocal();
	if (!PC)
	{
		return;
	}
	bEnJeu = EnJeu(PC);
	bAbsent = Absent(PC, Reel);

	if (Sauvegarde->bCaisseEnAttente)
	{
		// caisse gagnee : on la demande au serveur jusqu'a ce qu'il confirme qu'elle est posee
		if (!bCaisseVue && Reel >= ProchaineDemande && PC->GetPawn())
		{
			if (ARelaisCaisseTemps* R = RelaisDe(PC))
			{
				R->ServeurDemanderCaisse(FMath::Max(1, Sauvegarde->Caisses), bTestDemande);
				ProchaineDemande = Reel + 20.f;
			}
			else
			{
				ProchaineDemande = Reel + 2.f;
			}
		}
	}
	else if (bEnJeu && !bAbsent)
	{
		Sauvegarde->Secondes += Dt;
		Sauvegarde->SecondesTotal += Dt;
		bModifie = true;
		if (Sauvegarde->Secondes >= Reglages.Intervalle)
		{
			Sauvegarde->Secondes = FMath::Clamp(Sauvegarde->Secondes - Reglages.Intervalle, 0.f, Reglages.Intervalle);
			Sauvegarde->Caisses++;
			Sauvegarde->bCaisseEnAttente = true;
			bCaisseVue = false;
			ProchaineDemande = 0.f;
			Sauver();
		}
	}

	ProchaineSauvegarde -= Dt;
	if (ProchaineSauvegarde <= 0.f)
	{
		ProchaineSauvegarde = 30.f;
		if (bModifie)
		{
			Sauver();
		}
	}
}

void ACaisseTempsChelles::CaisseArriveeLocale(uint8 Rarete, bool bRappel)
{
	if (!Sauvegarde)
	{
		return;
	}
	const bool bDejaVue = bCaisseVue;
	bCaisseVue = true;
	bTestDemande = false;
	if (!Sauvegarde->bCaisseEnAttente)
	{
		Sauvegarde->bCaisseEnAttente = true; // caisse posee par le test console de l'hote
		bModifie = true;
	}
	if (!bDejaVue)
	{
		const int32 Minutes = FMath::RoundToInt(Reglages.Intervalle / 60.f);
		Annoncer(FString::Printf(TEXT("%s !"), NomCaisse(Rarete)),
			FString::Printf(TEXT("Merci pour tes %d minutes de jeu : elle est devant toi, passe dessus pour l'ouvrir"), Minutes),
			CouleurCaisse(Rarete));
		Son(Reglages.SonArrivee, 0.9f);
	}
	else if (bRappel)
	{
		Annoncer(TEXT("TA CAISSE T'A SUIVI"), TEXT("Elle est revenue devant toi"), CouleurCaisse(Rarete));
	}
}

void ACaisseTempsChelles::RecompenseLocale(uint8 Rarete, int32 Pieces, int32 XP, const FString& Texte)
{
	if (!Sauvegarde)
	{
		return;
	}
	Sauvegarde->bCaisseEnAttente = false;
	Sauvegarde->TotalPieces += FMath::Max(0, Pieces);
	Sauvegarde->TotalXP += FMath::Max(0, XP);
	bCaisseVue = false;
	DonnerPiecesLocales(Pieces);
	DonnerXPLocale(XP);
	FString Tout = Texte;
	if (Rarete >= Reglages.MeubleDes && DonnerMeubleLocal())
	{
		Tout += TEXT("    + UN MEUBLE POUR TON APPARTEMENT");
	}
	Annoncer(FString::Printf(TEXT("%s OUVERTE !"), NomCaisse(Rarete)), Tout, CouleurCaisse(Rarete));
	Sauver();
}

void ACaisseTempsChelles::DonnerPiecesLocales(int32 Quantite)
{
	if (Quantite <= 0)
	{
		return;
	}
	// les pieces sont tenues par le plugin ChellesCommerces sur la machine du joueur : on passe par sa commande
	IConsoleObject* Objet = IConsoleManager::Get().FindConsoleObject(TEXT("Chelles.Commerces"));
	IConsoleCommand* Cmd = Objet ? Objet->AsCommand() : nullptr;
	if (!Cmd)
	{
		UE_LOG(LogTemp, Log, TEXT("[CaisseTemps] +%d pieces : plugin ChellesCommerces absent, pieces non comptees."), Quantite);
		return;
	}
	TArray<FString> Arguments;
	Arguments.Add(TEXT("Pieces"));
	Arguments.Add(FString::FromInt(Quantite));
	Arguments.Add(TEXT("caisse"));
	FOutputDeviceNull Rien;
	Cmd->Execute(Arguments, GetWorld(), Rien);
}

void ACaisseTempsChelles::DonnerXPLocale(int32 Quantite)
{
	// l'XP est tenue et sauvegardee par le plugin ChellesPouvoirs sur la machine du joueur : on l'appelle par son nom
	UWorld* W = GetWorld();
	if (!W || Quantite <= 0)
	{
		return;
	}
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		if (It->GetClass()->GetName() != TEXT("PouvoirsChelles"))
		{
			continue;
		}
		UFunction* F = It->FindFunction(TEXT("GagnerXPBonus"));
		if (!F || F->ParmsSize <= 0)
		{
			break;
		}
		uint8* Params = (uint8*)FMemory_Alloca(F->ParmsSize);
		FMemory::Memzero(Params, F->ParmsSize);
		for (TFieldIterator<FProperty> P(F); P && P->HasAnyPropertyFlags(CPF_Parm); ++P)
		{
			P->InitializeValue_InContainer(Params);
		}
		if (FIntProperty* PQ = CastField<FIntProperty>(F->FindPropertyByName(TEXT("Quantite"))))
		{
			PQ->SetPropertyValue_InContainer(Params, Quantite);
		}
		if (FStrProperty* PR = CastField<FStrProperty>(F->FindPropertyByName(TEXT("Raison"))))
		{
			PR->SetPropertyValue_InContainer(Params, FString(TEXT("caisse du temps de jeu")));
		}
		It->ProcessEvent(F, Params);
		for (TFieldIterator<FProperty> P(F); P && P->HasAnyPropertyFlags(CPF_Parm); ++P)
		{
			P->DestroyValue_InContainer(Params);
		}
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("[CaisseTemps] +%d XP : plugin ChellesPouvoirs absent, XP non comptee."), Quantite);
}

bool ACaisseTempsChelles::DonnerMeubleLocal()
{
	// meubles tenus par le plugin ChellesAppartement sur la machine du joueur : on passe par sa commande
	IConsoleObject* Objet = IConsoleManager::Get().FindConsoleObject(TEXT("Chelles.Appartement"));
	IConsoleCommand* Cmd = Objet ? Objet->AsCommand() : nullptr;
	if (!Cmd)
	{
		return false; // plugin ChellesAppartement absent
	}
	TArray<FString> Arguments;
	Arguments.Add(TEXT("Meuble"));
	Arguments.Add(TEXT("Hasard"));
	Arguments.Add(TEXT("CAISSE"));
	Arguments.Add(TEXT("DU"));
	Arguments.Add(TEXT("TEMPS"));
	Arguments.Add(TEXT("DE"));
	Arguments.Add(TEXT("JEU"));
	FOutputDeviceNull Rien;
	Cmd->Execute(Arguments, GetWorld(), Rien);
	return true;
}

ACaisseTemps* ACaisseTempsChelles::MaCaisse() const
{
	UWorld* W = GetWorld();
	APlayerController* PC = PCLocal();
	if (!W || !PC)
	{
		return nullptr;
	}
	for (TActorIterator<ACaisseTemps> It(W); It; ++It)
	{
		if (!It->bOuvert && It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

FString ACaisseTempsChelles::NomSauvegarde() const
{
	FString Nom = TEXT("ChellesCaisseTemps");
	FString Joueur;
	if (FParse::Value(FCommandLine::Get(), TEXT("Joueur="), Joueur) && !Joueur.IsEmpty())
	{
		Nom += TEXT("_") + Joueur;
	}
	else if (GPlayInEditorID > 0)
	{
		Nom += FString::Printf(TEXT("_PIE%d"), GPlayInEditorID + 1); // 2e fenetre du Play dans l'editeur
	}
	return Nom;
}

void ACaisseTempsChelles::Charger()
{
	const FString Nom = NomSauvegarde();
	if (UGameplayStatics::DoesSaveGameExist(Nom, 0))
	{
		Sauvegarde = Cast<UCaisseTempsSauvegarde>(UGameplayStatics::LoadGameFromSlot(Nom, 0));
	}
	if (!Sauvegarde)
	{
		Sauvegarde = Cast<UCaisseTempsSauvegarde>(UGameplayStatics::CreateSaveGameObject(UCaisseTempsSauvegarde::StaticClass()));
		bModifie = true;
	}
	if (Sauvegarde)
	{
		Sauvegarde->Secondes = FMath::Clamp(Sauvegarde->Secondes, 0.f, Reglages.Intervalle);
	}
}

void ACaisseTempsChelles::Sauver()
{
	if (!Sauvegarde)
	{
		return;
	}
	UGameplayStatics::SaveGameToSlot(Sauvegarde, NomSauvegarde(), 0);
	bModifie = false;
}

void ACaisseTempsChelles::Son(const FString& Chemin, float Volume) const
{
	if (Chemin.IsEmpty())
	{
		return;
	}
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Chemin, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UGameplayStatics::PlaySound2D(this, S, Volume);
	}
}

void ACaisseTempsChelles::Annoncer(const FString& Titre, const FString& Texte, const FLinearColor& Couleur)
{
	Annonce = Titre;
	Detail = Texte;
	CouleurAnn = Couleur;
	AgeAnn = 0.f;
	UE_LOG(LogTemp, Log, TEXT("[CaisseTemps] %s %s"), *Titre, *Texte);
}

// =====================================================================================================
// Ecran
// =====================================================================================================

bool ACaisseTempsChelles::EcranVisible() const
{
	if (!Reglages.bActif || !Reglages.bAfficher || !Sauvegarde)
	{
		return false;
	}
	APlayerController* PC = PCLocal();
	return PC && PC->GetPawn();
}

FString ACaisseTempsChelles::TexteCompteur() const
{
	if (!Sauvegarde)
	{
		return FString();
	}
	if (Sauvegarde->bCaisseEnAttente)
	{
		if (ACaisseTemps* C = MaCaisse())
		{
			APlayerController* PC = PCLocal();
			APawn* Pion = PC ? PC->GetPawn() : nullptr;
			const int32 Metres = Pion ? FMath::RoundToInt(FVector::Dist(Pion->GetActorLocation(), C->Centre()) / 100.f) : 0;
			return FString::Printf(TEXT("TA CAISSE T'ATTEND !  %d m"), Metres);
		}
		return TEXT("CAISSE EN ROUTE...");
	}
	const FString Reste = CaisseMinutes(Reglages.Intervalle - Sauvegarde->Secondes);
	if (bAbsent)
	{
		return FString::Printf(TEXT("CAISSE DANS %s  (en pause : tu ne bouges plus)"), *Reste);
	}
	if (!bEnJeu)
	{
		return FString::Printf(TEXT("CAISSE DANS %s  (en pause)"), *Reste);
	}
	return FString::Printf(TEXT("CAISSE DANS %s"), *Reste);
}

FLinearColor ACaisseTempsChelles::CouleurCompteur() const
{
	if (Sauvegarde && Sauvegarde->bCaisseEnAttente)
	{
		const UWorld* W = GetWorld();
		const float T = W ? W->GetRealTimeSeconds() : 0.f;
		return FMath::Lerp(OrCaisse, FLinearColor::White, 0.5f + 0.5f * FMath::Sin(T * 5.f));
	}
	return (bAbsent || !bEnJeu) ? GrisCaisse : CyanCaisse;
}

float ACaisseTempsChelles::Progression() const
{
	if (!Sauvegarde)
	{
		return 0.f;
	}
	if (Sauvegarde->bCaisseEnAttente)
	{
		return 1.f;
	}
	return FMath::Clamp(Sauvegarde->Secondes / FMath::Max(1.f, Reglages.Intervalle), 0.f, 1.f);
}

// =====================================================================================================
// Console
// =====================================================================================================

void ACaisseTempsChelles::Commande(const TArray<FString>& Arguments)
{
	const FString Quoi = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("Info"));
	if (Quoi.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		ChargerReglagesCaisse(Reglages);
		Annoncer(TEXT("CaisseTemps.txt relu"), FString::Printf(TEXT("Une caisse toutes les %.0f minutes"), Reglages.Intervalle / 60.f), CyanCaisse);
		return;
	}
	if (!Sauvegarde)
	{
		UE_LOG(LogTemp, Log, TEXT("[CaisseTemps] Serveur : %.0f min par caisse."), Reglages.Intervalle / 60.f);
		return;
	}
	if (Quoi.Equals(TEXT("Caisse"), ESearchCase::IgnoreCase))
	{
		// test : la caisse arrive tout de suite (en solo ou pour l'hote)
		if (!Sauvegarde->bCaisseEnAttente)
		{
			Sauvegarde->Secondes = 0.f;
			Sauvegarde->Caisses++;
			Sauvegarde->bCaisseEnAttente = true;
			Sauver();
		}
		bCaisseVue = false;
		ProchaineDemande = 0.f;
		bTestDemande = true;
		AttenteDepart = 0.f;
	}
	else if (Quoi.Equals(TEXT("Temps"), ESearchCase::IgnoreCase))
	{
		const float Minutes = Arguments.Num() > 1 ? FCString::Atof(*Arguments[1].Replace(TEXT(","), TEXT("."))) : 29.f;
		Sauvegarde->Secondes = FMath::Clamp(Minutes * 60.f, 0.f, Reglages.Intervalle);
		Sauver();
		Annoncer(TEXT("Compteur réglé"), FString::Printf(TEXT("Prochaine caisse dans %s"), *CaisseMinutes(Reglages.Intervalle - Sauvegarde->Secondes)), CyanCaisse);
	}
	else
	{
		const FString T = FString::Printf(TEXT("Prochaine caisse dans %s | %d caisses gagnées | %d pièces et %d XP gagnées | %.1f h de jeu comptées%s"),
			*CaisseMinutes(Reglages.Intervalle - Sauvegarde->Secondes), Sauvegarde->Caisses, Sauvegarde->TotalPieces, Sauvegarde->TotalXP,
			Sauvegarde->SecondesTotal / 3600.0, Sauvegarde->bCaisseEnAttente ? TEXT(" | une caisse t'attend") : TEXT(""));
		Annoncer(TEXT("CAISSE DU TEMPS DE JEU"), T, CyanCaisse);
	}
}
