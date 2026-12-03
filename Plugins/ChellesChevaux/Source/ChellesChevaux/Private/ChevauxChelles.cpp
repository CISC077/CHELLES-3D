// CHELLES 3D - Six chevaux en liberte dans les parcs et les forets (30/11/2026)
// Voir ChevauxChelles.h et Plugins\ChellesChevaux\LISEZMOI.md
#include "ChevauxChelles.h"

#include "Animation/AnimInstance.h"
#include "Components/InputComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"

static const FName MarqueCheval(TEXT("ChellesCheval"));
static const FName NomCavalier(TEXT("Horse_Rider"));

// ===================================================================================
//  Petits outils
// ===================================================================================
namespace
{
	FString CheminReglages()
	{
		return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesChevaux"), TEXT("Chevaux.txt"));
	}

	bool EstOui(const FString& Texte)
	{
		return Texte.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || Texte.Equals(TEXT("1")) || Texte.Equals(TEXT("true"), ESearchCase::IgnoreCase)
			|| Texte.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
	}

	TArray<FString> Liste(const FString& Texte)
	{
		TArray<FString> Morceaux;
		Texte.ParseIntoArray(Morceaux, TEXT(","), true);
		for (FString& M : Morceaux)
		{
			M.TrimStartAndEndInline();
			M = M.ToLower();
		}
		Morceaux.RemoveAll([](const FString& M) { return M.IsEmpty(); });
		return Morceaux;
	}

	bool ContientUnMot(const FString& NomMinuscule, const TArray<FString>& Mots)
	{
		for (const FString& M : Mots)
		{
			if (NomMinuscule.Contains(M))
			{
				return true;
			}
		}
		return false;
	}

	float Nombre(const FString& Texte)
	{
		return FCString::Atof(*Texte.Replace(TEXT(","), TEXT(".")));
	}

	/** "255,120,20" -> couleur (valeurs 0..255 comme dans Paint) */
	FLinearColor Couleur(const FString& Texte, const FLinearColor& ParDefaut)
	{
		TArray<FString> P;
		Texte.ParseIntoArray(P, TEXT(","), true);
		if (P.Num() < 3)
		{
			return ParDefaut;
		}
		const FColor C((uint8)FMath::Clamp(FCString::Atoi(*P[0]), 0, 255), (uint8)FMath::Clamp(FCString::Atoi(*P[1]), 0, 255),
			(uint8)FMath::Clamp(FCString::Atoi(*P[2]), 0, 255));
		return FLinearColor::FromSRGBColor(C);
	}

	FString CheminTexture(const FString& Court)
	{
		if (Court.Contains(TEXT("/")))
		{
			return Court;
		}
		const FString Nom = Court.StartsWith(TEXT("Horse_")) ? Court : TEXT("Horse_Color_") + Court;
		return FString::Printf(TEXT("/Game/HorseStarterKit/Texture/%s.%s"), *Nom, *Nom);
	}

	FString CheminCriniere(const FString& Court)
	{
		if (Court.IsEmpty() || Court.Equals(TEXT("Pack"), ESearchCase::IgnoreCase) || Court.Contains(TEXT("/")))
		{
			return Court.Equals(TEXT("Pack"), ESearchCase::IgnoreCase) ? FString() : Court;
		}
		const FString Nom = FString::Printf(TEXT("Horse_Mane_%s_MAT"), *Court);
		return FString::Printf(TEXT("/Game/HorseStarterKit/Materials/%s.%s"), *Nom, *Nom);
	}

	FRobeCheval Robe(const TCHAR* Nom, const TCHAR* Texture, const TCHAR* Criniere, float Gris, float Contraste, FColor Teinte, float Lumiere,
		float Taches = 0.f, float Vitesse = 1.f)
	{
		FRobeCheval R;
		R.Nom = Nom;
		R.Texture = CheminTexture(Texture);
		R.Criniere = CheminCriniere(Criniere);
		R.Desaturer = Gris;
		R.Contraste = Contraste;
		R.Teinte = FLinearColor::FromSRGBColor(Teinte);
		R.Luminosite = Lumiere;
		R.Taches = Taches;
		R.CouleurTaches = FLinearColor(0.008f, 0.007f, 0.006f);
		R.TachesEchelle = 9.f;
		R.TachesSeuil = 0.6f;
		R.Vitesse = Vitesse;
		return R;
	}

	TArray<FRobeCheval> RobesParDefaut()
	{
		TArray<FRobeCheval> R;
		R.Add(Robe(TEXT("BLANC"), TEXT("Light_Brown"), TEXT("White"), 1.f, 0.f, FColor(255, 255, 255), 2.6f));
		R.Add(Robe(TEXT("NOIR"), TEXT("Dark_Brown"), TEXT("Black"), 1.f, 0.f, FColor(255, 255, 255), 0.12f));
		R.Add(Robe(TEXT("MARRON"), TEXT("Dark_Brown"), TEXT("Black"), 0.f, 0.f, FColor(255, 255, 255), 1.f));
		R.Add(Robe(TEXT("MARRON-BLANC"), TEXT("WhiteSpot"), TEXT(""), 0.f, 0.f, FColor(255, 255, 255), 1.f));
		R.Add(Robe(TEXT("NOIR-BLANC"), TEXT("WhiteSpot"), TEXT("Black"), 1.f, 1.f, FColor(255, 255, 255), 1.15f));
		R.Add(Robe(TEXT("FEU"), TEXT("Light_Brown"), TEXT("Black"), 1.f, 0.f, FColor(255, 120, 20), 2.2f, 1.f, 2.f));
		return R;
	}

	/** Une ligne "Cheval=FEU | texture=Light_Brown | gris=1 | ..." */
	bool LireCheval(const FString& Valeur, FRobeCheval& R)
	{
		TArray<FString> Champs;
		Valeur.ParseIntoArray(Champs, TEXT("|"), true);
		if (Champs.Num() == 0)
		{
			return false;
		}
		R = FRobeCheval();
		R.Nom = Champs[0].TrimStartAndEnd();
		R.Texture = CheminTexture(TEXT("Light_Brown"));
		R.CouleurTaches = FLinearColor(0.008f, 0.007f, 0.006f);
		for (int32 i = 1; i < Champs.Num(); ++i)
		{
			FString Cle, V;
			if (!Champs[i].Split(TEXT("="), &Cle, &V))
			{
				continue;
			}
			Cle = Cle.TrimStartAndEnd().ToLower();
			V.TrimStartAndEndInline();
			if (Cle == TEXT("texture")) R.Texture = CheminTexture(V);
			else if (Cle == TEXT("criniere")) R.Criniere = CheminCriniere(V);
			else if (Cle == TEXT("gris")) R.Desaturer = FMath::Clamp(Nombre(V), 0.f, 1.f);
			else if (Cle == TEXT("contraste")) R.Contraste = FMath::Clamp(Nombre(V), 0.f, 1.f);
			else if (Cle == TEXT("teinte")) R.Teinte = Couleur(V, FLinearColor::White);
			else if (Cle == TEXT("lumiere")) R.Luminosite = FMath::Clamp(Nombre(V), 0.f, 20.f);
			else if (Cle == TEXT("taches")) R.Taches = FMath::Clamp(Nombre(V), 0.f, 1.f);
			else if (Cle == TEXT("couleurtaches")) R.CouleurTaches = Couleur(V, FLinearColor::Black);
			else if (Cle == TEXT("tachestaille")) R.TachesEchelle = FMath::Clamp(Nombre(V), 0.1f, 200.f);
			else if (Cle == TEXT("tachesquantite")) R.TachesSeuil = 1.f - FMath::Clamp(Nombre(V), 0.f, 1.f);
			else if (Cle == TEXT("vitesse")) R.Vitesse = FMath::Clamp(Nombre(V), 0.2f, 5.f);
		}
		return !R.Nom.IsEmpty();
	}

	FString Signature(const FRobeCheval& R)
	{
		return FString::Printf(TEXT("%s|%s|%s|%.3f|%.3f|%s|%.3f|%.3f|%s|%.3f|%.3f|%.3f"), *R.Nom, *R.Texture, *R.Criniere, R.Desaturer, R.Contraste,
			*R.Teinte.ToString(), R.Luminosite, R.Taches, *R.CouleurTaches.ToString(), R.TachesEchelle, R.TachesSeuil, R.Vitesse);
	}

	void LireFichierReglages(FReglagesChevaux& R)
	{
		R = FReglagesChevaux();
		R.Robes = RobesParDefaut();
		R.MotsArbres = Liste(TEXT("tree,arbre,pine,sapin,oak,chene,birch,bouleau,forest,foret,spruce,maple,erable,beech,hetre,conifer,fir,willow,saule,poplar,peuplier,bush,buisson,hedge,haie,shrub"));
		R.MotsSolVert = Liste(TEXT("grass,herbe,gazon,pelouse,lawn,parc,park,forest,foret,field,champ,prairie,meadow,ground,dirt,terre"));
		R.MotsInterdits = Liste(TEXT("road,route,asphalt,trottoir,sidewalk,pavement,parking,water,_eau,eau_,riviere,river,rail,building,batiment,roof,toit,pont,bridge"));

		TArray<FString> Lignes;
		const FString Chemin = CheminReglages();
		if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
		{
			UE_LOG(LogTemp, Log, TEXT("[Chevaux] %s absent : reglages par defaut."), *Chemin);
			return;
		}
		TArray<FRobeCheval> Lues;
		for (FString Ligne : Lignes)
		{
			Ligne.TrimStartAndEndInline();
			if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT("#")) || Ligne.StartsWith(TEXT(";")))
			{
				continue;
			}
			FString Cle, Valeur;
			if (!Ligne.Split(TEXT("="), &Cle, &Valeur))
			{
				continue;
			}
			Cle.TrimStartAndEndInline();
			Valeur.TrimStartAndEndInline();
			const float N = Nombre(Valeur);

			if (Cle == TEXT("Actif")) R.bActif = EstOui(Valeur);
			else if (Cle == TEXT("Cheval"))
			{
				FRobeCheval Robe;
				if (LireCheval(Valeur, Robe))
				{
					Lues.Add(Robe);
				}
			}
			else if (Cle == TEXT("ClasseCheval") && !Valeur.IsEmpty()) R.ClasseCheval = Valeur;
			else if (Cle == TEXT("Materiau") && !Valeur.IsEmpty()) R.Materiau = Valeur;
			else if (Cle == TEXT("ChevauxParZone")) R.ChevauxParZone = FMath::Clamp((int32)N, 1, 6);
			else if (Cle == TEXT("CelluleMetres")) R.CelluleMetres = FMath::Clamp(N, 4.f, 50.f);
			else if (Cle == TEXT("RayonArbresMetres")) R.RayonArbresMetres = FMath::Clamp(N, 0.f, 200.f);
			else if (Cle == TEXT("ArbresMin")) R.ArbresMin = FMath::Clamp((int32)N, 0, 500);
			else if (Cle == TEXT("TailleMinZoneM2")) R.TailleMinZoneM2 = FMath::Clamp(N, 50.f, 1000000.f);
			else if (Cle == TEXT("PenteMaxDegres")) R.PenteMax = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(N, 5.f, 60.f)));
			else if (Cle == TEXT("MotsArbres")) R.MotsArbres = Liste(Valeur);
			else if (Cle == TEXT("MotsSolVert")) R.MotsSolVert = Liste(Valeur);
			else if (Cle == TEXT("MotsInterdits")) R.MotsInterdits = Liste(Valeur);
			else if (Cle == TEXT("Zone"))
			{
				TArray<FString> P;
				Valeur.ParseIntoArray(P, TEXT(";"), true);
				if (P.Num() >= 3)
				{
					R.ZonesManuelles.Add(FVector(Nombre(P[0]) * 100.f, Nombre(P[1]) * 100.f, FMath::Max(10.f, Nombre(P[2])) * 100.f));
				}
			}
			else if (Cle == TEXT("PresDeLaMairie")) R.bPresMairie = EstOui(Valeur);
			else if (Cle == TEXT("RayonMairieMetres")) R.RayonMairie = FMath::Clamp(N, 20.f, 1000.f) * 100.f;
			else if (Cle == TEXT("MotMairie") && !Valeur.IsEmpty()) R.MotMairie = Valeur.ToLower();
			else if (Cle == TEXT("VitesseBalade")) R.VitesseBalade = FMath::Clamp(N, 30.f, 2000.f);
			else if (Cle == TEXT("VitesseTrot")) R.VitesseTrot = FMath::Clamp(N, 30.f, 3000.f);
			else if (Cle == TEXT("ChanceTrot")) R.ChanceTrot = FMath::Clamp(N, 0.f, 1.f);
			else if (Cle == TEXT("PauseMinSecondes")) R.PauseMin = FMath::Clamp(N, 0.f, 600.f);
			else if (Cle == TEXT("PauseMaxSecondes")) R.PauseMax = FMath::Clamp(N, 0.f, 600.f);
			else if (Cle == TEXT("DistanceMonterMetres")) R.DistanceMonter = FMath::Clamp(N, 1.f, 30.f) * 100.f;
			else if (Cle == TEXT("SelleSeulementMonte")) R.bSelleSeulementMonte = EstOui(Valeur);
		}
		if (Lues.Num() > 0)
		{
			R.Robes = Lues;
		}
		if (R.Robes.Num() > 12)
		{
			R.Robes.SetNum(12); // garde le serveur VPS tranquille
		}
		R.PauseMax = FMath::Max(R.PauseMax, R.PauseMin);
	}

	FString NomMinuscule(const UObject* O)
	{
		return O ? O->GetName().ToLower() : FString();
	}

	void MettreBoolAnim(USkeletalMeshComponent* C, const TCHAR* Nom, bool bValeur)
	{
		UAnimInstance* Anim = C ? C->GetAnimInstance() : nullptr;
		if (FBoolProperty* P = Anim ? FindFProperty<FBoolProperty>(Anim->GetClass(), FName(Nom)) : nullptr)
		{
			P->SetPropertyValue_InContainer(Anim, bValeur);
		}
	}

	bool EstSelle(UPrimitiveComponent* C)
	{
		static const TArray<FString> Mots = { TEXT("saddle"), TEXT("selle"), TEXT("rein"), TEXT("strap"), TEXT("headgear"), TEXT("bridle"), TEXT("bride") };
		FString Nom = NomMinuscule(C);
		if (USkeletalMeshComponent* S = Cast<USkeletalMeshComponent>(C))
		{
			Nom += TEXT(" ") + NomMinuscule(S->SkeletalMesh);
		}
		else if (UStaticMeshComponent* M = Cast<UStaticMeshComponent>(C))
		{
			Nom += TEXT(" ") + NomMinuscule(M->GetStaticMesh());
		}
		return ContientUnMot(Nom, Mots);
	}
}

// ===================================================================================
//  Le chef des chevaux
// ===================================================================================
AChevauxChef::AChevauxChef()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	NetUpdateFrequency = 2.f;
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void AChevauxChef::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AChevauxChef, Chevaux);
	DOREPLIFETIME(AChevauxChef, DistanceMonterRep);
	DOREPLIFETIME(AChevauxChef, bSelleSeulementMonte);
}

void AChevauxChef::BeginPlay()
{
	Super::BeginPlay();
	if (!EstServeur())
	{
		return;
	}
	LireFichierReglages(Reglages);
	DistanceMonterRep = Reglages.DistanceMonter;
	bSelleSeulementMonte = Reglages.bSelleSeulementMonte;
	if (!Reglages.bActif)
	{
		UE_LOG(LogTemp, Log, TEXT("[Chevaux] Actif=Non dans Chevaux.txt : pas de chevaux."));
		Etape = EEtapeChevaux::Pret;
		return;
	}
	Etape = EEtapeChevaux::Attente;
	AttenteDepart = 2.f; // on laisse la carte finir de se charger
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] %d chevaux a placer, recherche des parcs et forets dans 2 s."), Reglages.Robes.Num());
}

void AChevauxChef::EndPlay(const EEndPlayReason::Type Raison)
{
	Super::EndPlay(Raison);
}

void AChevauxChef::Relire()
{
	if (!EstServeur())
	{
		return;
	}
	LireFichierReglages(Reglages);
	DistanceMonterRep = Reglages.DistanceMonter;
	bSelleSeulementMonte = Reglages.bSelleSeulementMonte;
	for (int32 i = 0; i < Chevaux.Num() && i < Reglages.Robes.Num(); ++i)
	{
		Chevaux[i].Robe = Reglages.Robes[i];
	}
	ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] Chevaux.txt relu (couleurs et vitesses mises a jour)."));
}

// -----------------------------------------------------------------------------------
//  Tick
// -----------------------------------------------------------------------------------
void AChevauxChef::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float T = W->GetTimeSeconds();

	if (EstServeur())
	{
		switch (Etape)
		{
		case EEtapeChevaux::Attente:
			AttenteDepart -= DeltaSeconds;
			if (AttenteDepart <= 0.f)
			{
				PreparerRecherche();
				Etape = EEtapeChevaux::Arbres;
			}
			break;
		case EEtapeChevaux::Arbres:
			CompterArbres();
			Etape = EEtapeChevaux::Traces;
			break;
		case EEtapeChevaux::Traces:
			TracerUnPeu(2500);
			if (Prochaine >= NbX * NbY)
			{
				Etape = EEtapeChevaux::Zones;
			}
			break;
		case EEtapeChevaux::Zones:
			FormerZones();
			FaireApparaitre();
			Etape = EEtapeChevaux::Pret;
			break;
		case EEtapeChevaux::Pret:
		default:
			break;
		}

		if (Etape == EEtapeChevaux::Pret && Reglages.bActif)
		{
			VerifierCavaliers();
			for (int32 i = 0; i < Serveur.Num(); ++i)
			{
				FChevalServeur& S = Serveur[i];
				APawn* P = S.Cheval.Get();
				if (!IsValid(P))
				{
					// Cheval detruit (par un autre plugin, une explosion...) : il revient un peu plus tard
					if (T >= ProchaineReapparition && Zones.Num() > 0)
					{
						ProchaineReapparition = T + 10.f;
						FaireApparaitreUn(i);
					}
					continue;
				}
				// Une IA du pack (ou d'un autre plugin) a pris le cheval : on la renvoie, sinon il ne bouge plus
				if (P->Controller && !P->Controller->IsA<APlayerController>())
				{
					UE_LOG(LogTemp, Warning, TEXT("[Chevaux] IA %s retiree du cheval %s."), *P->Controller->GetName(), *Chevaux[i].Robe.Nom);
					AController* IA = P->Controller;
					IA->UnPossess();
					IA->Destroy();
				}
				// ChellesOptimisation gele les PNJ loin du joueur : les chevaux doivent continuer a marcher
				if (!P->IsActorTickEnabled())
				{
					P->SetActorTickEnabled(true);
				}
				if (ACharacter* C = Cast<ACharacter>(P))
				{
					UCharacterMovementComponent* M = C->GetCharacterMovement();
					if (M && !M->IsComponentTickEnabled())
					{
						M->SetComponentTickEnabled(true);
					}
					if (M && C->Controller && C->Controller->IsA<APlayerController>() && S.VitesseMonte > 0.f)
					{
						M->MaxWalkSpeed = S.VitesseMonte; // vitesse choisie par le cavalier (x2 pour FEU)
					}
				}
				Promener(S, DeltaSeconds);
			}
			if (T >= ProchainRelais)
			{
				ProchainRelais = T + 1.f;
				GererRelais();
			}
		}
	}

	if (GetNetMode() != NM_DedicatedServer && T >= ProchaineApparence)
	{
		ProchaineApparence = T + 0.4f;
		MettreApparence();
	}
}

// -----------------------------------------------------------------------------------
//  Recherche des zones vertes
// -----------------------------------------------------------------------------------
FIntPoint AChevauxChef::CelluleDe(const FVector& P) const
{
	return FIntPoint(FMath::FloorToInt((P.X - Limites.Min.X) / Cellule), FMath::FloorToInt((P.Y - Limites.Min.Y) / Cellule));
}

FVector AChevauxChef::CentreCellule(const FIntPoint& C) const
{
	return FVector(Limites.Min.X + (C.X + 0.5f) * Cellule, Limites.Min.Y + (C.Y + 0.5f) * Cellule, 0.f);
}

FVector AChevauxChef::PointSol(const FIntPoint& C) const
{
	FVector P = CentreCellule(C);
	if (const float* Z = SolTout.Find(C))
	{
		P.Z = *Z;
	}
	return P;
}

void AChevauxChef::PreparerRecherche()
{
	UWorld* W = GetWorld();
	Limites = FBox(ForceInit);
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		AActor* A = *It;
		const FString Classe = A->GetClass()->GetName();
		const FString Nom = A->GetName().ToLower();
		if (Classe.Contains(TEXT("Landscape")) || Nom.Contains(TEXT("tile_ground")))
		{
			const FBox B = A->GetComponentsBoundingBox(true);
			if (B.IsValid)
			{
				Limites += B;
			}
		}
	}
	if (!Limites.IsValid)
	{
		FVector Centre = FVector::ZeroVector;
		for (TActorIterator<APlayerStart> It(W); It; ++It)
		{
			Centre = It->GetActorLocation();
			break;
		}
		Limites = FBox(Centre - FVector(150000.f, 150000.f, 20000.f), Centre + FVector(150000.f, 150000.f, 20000.f));
		UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Pas de Landscape trouve : recherche sur 3 km autour du depart."));
	}
	// Pas plus de 8 km de cote (serveur tranquille)
	const FVector Centre = Limites.GetCenter();
	FVector Demi = Limites.GetExtent();
	Demi.X = FMath::Min(Demi.X, 400000.f);
	Demi.Y = FMath::Min(Demi.Y, 400000.f);
	Limites = FBox(Centre - Demi, Centre + Demi);

	Cellule = Reglages.CelluleMetres * 100.f;
	NbX = FMath::Max(1, FMath::CeilToInt(Limites.GetSize().X / Cellule));
	NbY = FMath::Max(1, FMath::CeilToInt(Limites.GetSize().Y / Cellule));
	while ((int64)NbX * NbY > 300000)
	{
		Cellule *= 1.25f;
		NbX = FMath::Max(1, FMath::CeilToInt(Limites.GetSize().X / Cellule));
		NbY = FMath::Max(1, FMath::CeilToInt(Limites.GetSize().Y / Cellule));
	}
	Prochaine = 0;
	ArbresProches.Reset();
	SolTout.Reset();
	SolHerbe.Reset();
	SolVert.Reset();
	Zones.Reset();
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] Carte %.0f x %.0f m, cases de %.0f m (%d traces)."), Limites.GetSize().X / 100.f, Limites.GetSize().Y / 100.f,
		Cellule / 100.f, NbX * NbY);
}

void AChevauxChef::CompterArbres()
{
	const int32 R = FMath::CeilToInt(Reglages.RayonArbresMetres * 100.f / Cellule);
	int64 Marques = 0;
	int32 Arbres = 0;
	auto Marquer = [&](const FVector& P)
	{
		const FIntPoint C = CelluleDe(P);
		if (C.X < -R || C.Y < -R || C.X > NbX + R || C.Y > NbY + R || Marques > 4000000)
		{
			return;
		}
		++Arbres;
		for (int32 dx = -R; dx <= R; ++dx)
		{
			for (int32 dy = -R; dy <= R; ++dy)
			{
				if (dx * dx + dy * dy > R * R)
				{
					continue;
				}
				uint16& N = ArbresProches.FindOrAdd(FIntPoint(C.X + dx, C.Y + dy));
				if (N < 65535)
				{
					++N;
				}
				++Marques;
			}
		}
	};

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (A->Tags.Contains(MarqueCheval))
		{
			continue;
		}
		const FString NomActeur = A->GetName().ToLower();
		TArray<UStaticMeshComponent*> Comps;
		A->GetComponents(Comps);
		for (UStaticMeshComponent* C : Comps)
		{
			UStaticMesh* M = C ? C->GetStaticMesh() : nullptr;
			if (!M)
			{
				continue;
			}
			const FString Nom = NomMinuscule(M);
			if (Nom.Contains(TEXT("grass")) || Nom.Contains(TEXT("herbe")))
			{
				continue; // l'herbe est partout : ce n'est pas un arbre
			}
			if (!ContientUnMot(Nom, Reglages.MotsArbres) && !ContientUnMot(NomActeur, Reglages.MotsArbres))
			{
				continue;
			}
			if (UInstancedStaticMeshComponent* ISM = Cast<UInstancedStaticMeshComponent>(C))
			{
				const int32 N = ISM->GetInstanceCount();
				for (int32 i = 0; i < N; ++i)
				{
					FTransform Tr;
					if (ISM->GetInstanceTransform(i, Tr, true))
					{
						Marquer(Tr.GetLocation());
					}
				}
			}
			else
			{
				Marquer(C->GetComponentLocation());
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] %d arbres / buissons reperes."), Arbres);
}

void AChevauxChef::TracerUnPeu(int32 Combien)
{
	UWorld* W = GetWorld();
	FCollisionObjectQueryParams Objets;
	Objets.AddObjectTypesToQuery(ECC_WorldStatic);
	Objets.AddObjectTypesToQuery(ECC_WorldDynamic);
	const float Haut = Limites.Max.Z + 5000.f;
	const float Bas = Limites.Min.Z - 5000.f;

	const int32 Total = NbX * NbY;
	const int32 Fin = FMath::Min(Total, Prochaine + Combien);
	for (; Prochaine < Fin; ++Prochaine)
	{
		const FIntPoint C(Prochaine % NbX, Prochaine / NbX);
		const FVector XY = CentreCellule(C);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ChellesChevaux), false);
		FHitResult Hit;
		bool bTrouve = false;
		for (int32 Essai = 0; Essai < 5; ++Essai)
		{
			if (!W->LineTraceSingleByObjectType(Hit, FVector(XY.X, XY.Y, Haut), FVector(XY.X, XY.Y, Bas), Objets, Params))
			{
				break;
			}
			UPrimitiveComponent* Comp = Hit.GetComponent();
			AActor* A = Hit.GetActor();
			if (A && (A->IsHidden() || A->Tags.Contains(MarqueCheval) || Cast<APawn>(A)))
			{
				Params.AddIgnoredActor(A); // cache, cheval, personnage : on regarde dessous
				continue;
			}
			// Feuillage d'un arbre, buisson : on regarde dessous
			FString NomMesh;
			if (UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(Comp))
			{
				NomMesh = NomMinuscule(SM->GetStaticMesh());
			}
			const bool bFeuillage = Comp && Comp->GetClass()->GetName().Contains(TEXT("Foliage")) && !ContientUnMot(NomMesh, Reglages.MotsInterdits);
			if (Comp && (ContientUnMot(NomMesh, Reglages.MotsArbres) || bFeuillage))
			{
				Params.AddIgnoredComponent(Comp);
				continue;
			}
			bTrouve = true;
			break;
		}
		if (!bTrouve)
		{
			continue;
		}
		UPrimitiveComponent* Comp = Hit.GetComponent();
		AActor* A = Hit.GetActor();
		FString Nom = NomMinuscule(A) + TEXT(" ") + NomMinuscule(Comp);
		if (UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(Comp))
		{
			Nom += TEXT(" ") + NomMinuscule(SM->GetStaticMesh());
		}
		if (Comp && Comp->GetNumMaterials() > 0)
		{
			Nom += TEXT(" ") + NomMinuscule(Comp->GetMaterial(0));
		}
		if (ContientUnMot(Nom, Reglages.MotsInterdits))
		{
			continue;
		}
		SolTout.Add(C, Hit.ImpactPoint.Z);
		const bool bLandscape = A && A->GetClass()->GetName().Contains(TEXT("Landscape"));
		if (!(bLandscape || ContientUnMot(Nom, Reglages.MotsSolVert)) || Hit.ImpactNormal.Z < Reglages.PenteMax)
		{
			continue;
		}
		SolHerbe.Add(C, Hit.ImpactPoint.Z);
		const uint16* N = ArbresProches.Find(C);
		if ((N ? (int32)*N : 0) >= Reglages.ArbresMin)
		{
			SolVert.Add(C, Hit.ImpactPoint.Z);
		}
	}
}

void AChevauxChef::ZonesDepuis(const TMap<FIntPoint, float>& Sol, int32 Minimum)
{
	TSet<FIntPoint> Vu;
	Vu.Reserve(Sol.Num());
	for (const TPair<FIntPoint, float>& Paire : Sol)
	{
		if (Vu.Contains(Paire.Key))
		{
			continue;
		}
		FZoneVerte Z;
		TArray<FIntPoint> Pile;
		Pile.Add(Paire.Key);
		Vu.Add(Paire.Key);
		while (Pile.Num() > 0)
		{
			const FIntPoint C = Pile.Pop(false);
			Z.Cellules.Add(C);
			const FIntPoint Voisins[4] = { FIntPoint(C.X + 1, C.Y), FIntPoint(C.X - 1, C.Y), FIntPoint(C.X, C.Y + 1), FIntPoint(C.X, C.Y - 1) };
			for (const FIntPoint& V : Voisins)
			{
				if (Sol.Contains(V) && !Vu.Contains(V))
				{
					Vu.Add(V);
					Pile.Add(V);
				}
			}
		}
		if (Z.Cellules.Num() < Minimum)
		{
			continue;
		}
		FVector Somme = FVector::ZeroVector;
		for (const FIntPoint& C : Z.Cellules)
		{
			Z.Ensemble.Add(C);
			Somme += PointSol(C);
		}
		Z.Centre = Somme / Z.Cellules.Num();
		Zones.Add(MoveTemp(Z));
	}
	Zones.Sort([](const FZoneVerte& A, const FZoneVerte& B) { return A.Cellules.Num() > B.Cellules.Num(); });
}

void AChevauxChef::FormerZones()
{
	Zones.Reset();
	// Taille minimale : TailleMinZoneM2 (par defaut 2500 m2) -> nombre de cases
	const int32 Minimum = FMath::Max(4, FMath::CeilToInt(Reglages.TailleMinZoneM2 / ((Cellule / 100.f) * (Cellule / 100.f))));

	if (Reglages.bPresMairie && ZoneMairie())
	{
		// les chevaux vivent tous dans le parc de la mairie
	}
	else if (Reglages.ZonesManuelles.Num() > 0)
	{
		for (const FVector& ZM : Reglages.ZonesManuelles)
		{
			FZoneVerte Z;
			for (const TPair<FIntPoint, float>& Paire : SolTout)
			{
				if (FVector::Dist2D(CentreCellule(Paire.Key), FVector(ZM.X, ZM.Y, 0.f)) <= ZM.Z)
				{
					Z.Cellules.Add(Paire.Key);
					Z.Ensemble.Add(Paire.Key);
				}
			}
			if (Z.Cellules.Num() > 0)
			{
				Z.Centre = PointSol(Z.Cellules[0]);
				Zones.Add(MoveTemp(Z));
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[Chevaux] %d zone(s) ecrite(s) a la main dans Chevaux.txt."), Zones.Num());
	}
	if (Zones.Num() == 0)
	{
		ZonesDepuis(SolVert, Minimum);
		UE_LOG(LogTemp, Log, TEXT("[Chevaux] %d parc(s) / foret(s) trouve(s) (%d cases vertes pres des arbres)."), Zones.Num(), SolVert.Num());
	}
	if (Zones.Num() == 0)
	{
		ZonesDepuis(SolHerbe, Minimum);
		UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Pas de foret trouvee : on prend les grandes pelouses (%d zone(s))."), Zones.Num());
	}
	if (Zones.Num() == 0 && SolTout.Num() > 0)
	{
		// Dernier recours : autour du point de depart des joueurs
		FVector Depart = Limites.GetCenter();
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			Depart = It->GetActorLocation();
			break;
		}
		FZoneVerte Z;
		for (const TPair<FIntPoint, float>& Paire : SolTout)
		{
			if (FVector::Dist2D(CentreCellule(Paire.Key), Depart) <= 6000.f)
			{
				Z.Cellules.Add(Paire.Key);
				Z.Ensemble.Add(Paire.Key);
			}
		}
		if (Z.Cellules.Num() > 0)
		{
			Z.Centre = PointSol(Z.Cellules[0]);
			Zones.Add(MoveTemp(Z));
		}
		UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Aucune verdure trouvee : chevaux autour du point de depart."));
	}
	for (int32 i = 0; i < Zones.Num() && i < 12; ++i)
	{
		UE_LOG(LogTemp, Log, TEXT("[Chevaux]   zone %d : %d m2, centre X=%.0f Y=%.0f (metres)"), i + 1,
			FMath::RoundToInt(Zones[i].Cellules.Num() * (Cellule / 100.f) * (Cellule / 100.f)), Zones[i].Centre.X / 100.f, Zones[i].Centre.Y / 100.f);
	}
	ArbresProches.Empty(); // plus besoin : on rend la memoire
}

bool AChevauxChef::TrouverMairie(FVector& Centre, FBox& Boite) const
{
	// La mairie de Chelles : les objets dont le modele est range dans un dossier "Mairie" (ex. /Game/Chelles/Mairie3)
	Boite = FBox(ForceInit);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		TArray<UStaticMeshComponent*> Comps;
		A->GetComponents(Comps);
		for (UStaticMeshComponent* C : Comps)
		{
			UStaticMesh* M = C ? C->GetStaticMesh() : nullptr;
			if (!M || Cast<UInstancedStaticMeshComponent>(C))
			{
				continue;
			}
			const FString Chemin = M->GetPathName().ToLower() + TEXT(" ") + A->GetName().ToLower();
			if (Chemin.Contains(Reglages.MotMairie))
			{
				Boite += C->Bounds.GetBox();
			}
		}
	}
	if (!Boite.IsValid || Boite.GetExtent().Size2D() > 30000.f)
	{
		return false;
	}
	Centre = Boite.GetCenter();
	return true;
}

bool AChevauxChef::ZoneMairie()
{
	FVector Mairie;
	FBox Boite;
	if (TrouverMairie(Mairie, Boite))
	{
		UE_LOG(LogTemp, Log, TEXT("[Chevaux] Mairie trouvee : X=%.0f Y=%.0f m (%.0f x %.0f m)."), Mairie.X / 100.f, Mairie.Y / 100.f,
			Boite.GetSize().X / 100.f, Boite.GetSize().Y / 100.f);
	}
	else
	{
		// Position de la mairie d'apres OpenStreetMap (meme repere que le decor)
		Mairie = FVector(-7800.f, -19300.f, 0.f);
		Boite = FBox(Mairie - FVector(5000.f, 3700.f, 10000.f), Mairie + FVector(5000.f, 3700.f, 10000.f));
		UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Modele de la mairie non trouve : position OpenStreetMap X=-78 Y=-193 m."));
	}
	const FBox Interdit = Boite.ExpandBy(FVector(300.f, 300.f, 0.f));
	auto Autour = [&](const TMap<FIntPoint, float>& Sol)
	{
		TMap<FIntPoint, float> Pres;
		for (const TPair<FIntPoint, float>& Paire : Sol)
		{
			const FVector P = CentreCellule(Paire.Key);
			if (FVector::Dist2D(P, Mairie) <= Reglages.RayonMairie && !Interdit.IsInsideXY(P))
			{
				Pres.Add(Paire.Key, Paire.Value);
			}
		}
		return Pres;
	};
	// Le parc : la plus grande pelouse d'un seul tenant autour de la mairie
	ZonesDepuis(Autour(SolHerbe), 4);
	if (Zones.Num() == 0)
	{
		ZonesDepuis(Autour(SolTout), 4);
	}
	if (Zones.Num() > 1)
	{
		Zones.SetNum(1);
	}
	if (Zones.Num() == 1)
	{
		UE_LOG(LogTemp, Log, TEXT("[Chevaux] Parc de la mairie : %d m2, centre X=%.0f Y=%.0f m. Tous les chevaux y vivent."),
			FMath::RoundToInt(Zones[0].Cellules.Num() * (Cellule / 100.f) * (Cellule / 100.f)), Zones[0].Centre.X / 100.f, Zones[0].Centre.Y / 100.f);
		return true;
	}
	UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Pas de pelouse autour de la mairie : on garde les parcs trouves automatiquement."));
	return false;
}

// -----------------------------------------------------------------------------------
//  Apparition
// -----------------------------------------------------------------------------------
void AChevauxChef::FaireApparaitre()
{
	Chevaux.Reset();
	Serveur.Reset();
	if (Zones.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Aucun endroit pour les chevaux : rien n'apparait."));
		return;
	}
	Chevaux.SetNum(Reglages.Robes.Num());
	Serveur.SetNum(Reglages.Robes.Num());
	int32 Places = 0;
	for (int32 i = 0; i < Reglages.Robes.Num(); ++i)
	{
		Chevaux[i].Robe = Reglages.Robes[i];
		// 2 chevaux par zone (reglable), en commencant par les plus grandes zones
		Serveur[i].Zone = (i / FMath::Max(1, Reglages.ChevauxParZone)) % Zones.Num();
		if (FaireApparaitreUn(i))
		{
			++Places;
		}
	}
	ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] %d / %d chevaux en liberte. Touche E pres d'un cheval = monter / descendre."), Places, Reglages.Robes.Num());
}

APawn* AChevauxChef::FaireApparaitreUn(int32 Index)
{
	if (!Serveur.IsValidIndex(Index) || !Chevaux.IsValidIndex(Index) || Zones.Num() == 0)
	{
		return nullptr;
	}
	UClass* Classe = LoadClass<APawn>(nullptr, *Reglages.ClasseCheval);
	if (!Classe)
	{
		UE_LOG(LogTemp, Error, TEXT("[Chevaux] Cheval introuvable : %s (pack HorseStarterKit ?)"), *Reglages.ClasseCheval);
		return nullptr;
	}
	FChevalServeur& S = Serveur[Index];
	if (!Zones.IsValidIndex(S.Zone))
	{
		S.Zone = 0;
	}
	const FZoneVerte& Z = Zones[S.Zone];
	const FIntPoint C = Z.Cellules[FMath::RandRange(0, Z.Cellules.Num() - 1)];
	const FVector Lieu = PointSol(C) + FVector(0.f, 0.f, 160.f);
	const FTransform T(FRotator(0.f, FMath::FRandRange(-180.f, 180.f), 0.f), Lieu);

	APawn* P = GetWorld()->SpawnActorDeferred<APawn>(Classe, T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!P)
	{
		return nullptr;
	}
	// Surtout pas : le cheval ne doit pas prendre la main du joueur 1, ni appeler une IA du pack
	P->AutoPossessPlayer = EAutoReceiveInput::Disabled;
	P->AutoPossessAI = EAutoPossessAI::Disabled;
	P->Tags.AddUnique(MarqueCheval);
	P->FinishSpawning(T);
	if (!IsValid(P))
	{
		return nullptr;
	}
	P->SetReplicates(true);
	P->SetReplicateMovement(true);
	if (P->Controller && !P->Controller->IsA<APlayerController>())
	{
		AController* IA = P->Controller;
		IA->UnPossess();
		IA->Destroy();
	}

	const FRobeCheval& Robe = Chevaux[Index].Robe;
	S.Cheval = P;
	S.Cavalier.Reset();
	S.Joueur.Reset();
	S.ActeursCaches.Reset();
	S.Chemin.Reset();
	S.Etape = 0;
	S.Pause = FMath::FRandRange(1.f, 5.f);
	S.VitesseMonte = 0.f;
	S.DernierePos = P->GetActorLocation();
	S.TempsBloque = 0.f;
	S.Blocages = 0;
	S.LoinDepuis = 0.f;
	if (ACharacter* Ch = Cast<ACharacter>(P))
	{
		if (UCharacterMovementComponent* M = Ch->GetCharacterMovement())
		{
			M->bRunPhysicsWithNoController = true; // marche sans controleur (pas d'IA, pas de NavMesh)
			S.VitesseBase = M->MaxWalkSpeed;
			S.AccelBase = M->MaxAcceleration;
			M->MaxAcceleration = S.AccelBase * Robe.Vitesse;
			M->MaxWalkSpeed = Reglages.VitesseBalade * Robe.Vitesse;
			// 02/12 : plus de "prerequis de tick" (ils formaient une boucle avec le Blueprint du cheval)
		}
	}
	// 02/12 : retire (AddTickPrerequisiteActor(P)) : creait une boucle de tick avec le mouvement du cheval
	// (des milliers d'alertes par seconde dans le journal). Le chef regle deja la vitesse avant le mouvement.
	Chevaux[Index].Cheval = P;
	Chevaux[Index].bMonte = false;
	ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] Cheval %s dans la zone %d (X=%.0f Y=%.0f m)%s."), *Robe.Nom, S.Zone + 1, Lieu.X / 100.f, Lieu.Y / 100.f,
		Robe.Vitesse > 1.01f ? *FString::Printf(TEXT(", vitesse x%.1f"), Robe.Vitesse) : TEXT(""));
	return P;
}

// -----------------------------------------------------------------------------------
//  Promenade (serveur)
// -----------------------------------------------------------------------------------
FIntPoint AChevauxChef::CelluleProcheDansZone(const FZoneVerte& Z, const FVector& P, float& DistanceCm) const
{
	const FIntPoint Ici = CelluleDe(P);
	if (Z.Ensemble.Contains(Ici))
	{
		DistanceCm = 0.f;
		return Ici;
	}
	FIntPoint Mieux = Z.Cellules.Num() > 0 ? Z.Cellules[0] : Ici;
	float Meilleure = MAX_flt;
	for (const FIntPoint& C : Z.Cellules)
	{
		const float D = FVector::DistSquared2D(CentreCellule(C), P);
		if (D < Meilleure)
		{
			Meilleure = D;
			Mieux = C;
		}
	}
	DistanceCm = FMath::Sqrt(Meilleure);
	return Mieux;
}

bool AChevauxChef::CheminVers(const FZoneVerte& Z, const FIntPoint& De, const FIntPoint& A, TArray<FVector>& Sortie) const
{
	Sortie.Reset();
	if (!Z.Ensemble.Contains(De) || !Z.Ensemble.Contains(A))
	{
		return false;
	}
	TMap<FIntPoint, FIntPoint> Parent;
	TArray<FIntPoint> File;
	File.Add(De);
	Parent.Add(De, De);
	int32 Tete = 0;
	bool bArrive = false;
	while (Tete < File.Num() && File.Num() < 8000)
	{
		const FIntPoint C = File[Tete++];
		if (C == A)
		{
			bArrive = true;
			break;
		}
		const FIntPoint Voisins[8] = { FIntPoint(C.X + 1, C.Y), FIntPoint(C.X - 1, C.Y), FIntPoint(C.X, C.Y + 1), FIntPoint(C.X, C.Y - 1),
			FIntPoint(C.X + 1, C.Y + 1), FIntPoint(C.X - 1, C.Y - 1), FIntPoint(C.X - 1, C.Y + 1), FIntPoint(C.X + 1, C.Y - 1) };
		for (int32 v = 0; v < 8; ++v)
		{
			const FIntPoint& V = Voisins[v];
			if (!Z.Ensemble.Contains(V) || Parent.Contains(V))
			{
				continue;
			}
			// En diagonale, les deux cases d'a cote doivent etre vertes aussi (pas de coupe par la route)
			if (v >= 4 && (!Z.Ensemble.Contains(FIntPoint(V.X, C.Y)) || !Z.Ensemble.Contains(FIntPoint(C.X, V.Y))))
			{
				continue;
			}
			Parent.Add(V, C);
			File.Add(V);
		}
	}
	if (!bArrive)
	{
		return false;
	}
	TArray<FIntPoint> Inverse;
	for (FIntPoint C = A; C != De; C = Parent[C])
	{
		Inverse.Add(C);
	}
	for (int32 i = Inverse.Num() - 1; i >= 0; --i)
	{
		// une case sur deux suffit (le dernier point est toujours garde)
		if (i == 0 || (i % 2) == 0)
		{
			Sortie.Add(PointSol(Inverse[i]));
		}
	}
	return Sortie.Num() > 0;
}

void AChevauxChef::NouveauBut(FChevalServeur& S)
{
	APawn* P = S.Cheval.Get();
	if (!P || !Zones.IsValidIndex(S.Zone))
	{
		return;
	}
	const FZoneVerte& Z = Zones[S.Zone];
	float Dist = 0.f;
	const FIntPoint Depart = CelluleProcheDansZone(Z, P->GetActorLocation(), Dist);
	FIntPoint But = Depart;
	for (int32 Essai = 0; Essai < 12; ++Essai)
	{
		const FIntPoint C = Z.Cellules[FMath::RandRange(0, Z.Cellules.Num() - 1)];
		const float D = FVector::Dist2D(CentreCellule(C), CentreCellule(Depart));
		But = C;
		if (D >= 1500.f && D <= 15000.f)
		{
			break;
		}
	}
	if (!CheminVers(Z, Depart, But, S.Chemin))
	{
		S.Chemin.Reset();
		S.Chemin.Add(PointSol(But));
	}
	S.Etape = 0;
	S.Blocages = 0;
	const float Mult = Chevaux.IsValidIndex(IndexDe(P)) ? Chevaux[IndexDe(P)].Robe.Vitesse : 1.f;
	S.VitesseBalade = (FMath::FRand() < Reglages.ChanceTrot ? Reglages.VitesseTrot : Reglages.VitesseBalade) * Mult;
}

void AChevauxChef::Promener(FChevalServeur& S, float Dt)
{
	ACharacter* C = Cast<ACharacter>(S.Cheval.Get());
	if (!C || !Zones.IsValidIndex(S.Zone))
	{
		return;
	}
	if (C->Controller)
	{
		return; // un joueur le monte
	}
	UCharacterMovementComponent* M = C->GetCharacterMovement();
	if (!M)
	{
		return;
	}
	const FVector Ici = C->GetActorLocation();
	const FZoneVerte& Z = Zones[S.Zone];

	// Sorti de sa zone (un joueur l'a laisse en ville) : il rentre a pied, ou d'un coup s'il est tres loin et que personne ne regarde
	float Dist = 0.f;
	const FIntPoint Proche = CelluleProcheDansZone(Z, Ici, Dist);
	if (Dist > 3000.f)
	{
		S.LoinDepuis += Dt;
		bool bPersonne = true;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APawn* J = It->Get() ? It->Get()->GetPawn() : nullptr;
			if (J && FVector::Dist(J->GetActorLocation(), Ici) < 12000.f)
			{
				bPersonne = false;
			}
		}
		if (S.LoinDepuis > 20.f && (Dist > 25000.f || S.LoinDepuis > 120.f) && bPersonne)
		{
			const FIntPoint Cible = Z.Cellules[FMath::RandRange(0, Z.Cellules.Num() - 1)];
			C->TeleportTo(PointSol(Cible) + FVector(0.f, 0.f, 160.f), FRotator(0.f, C->GetActorRotation().Yaw, 0.f));
			S.LoinDepuis = 0.f;
			S.Chemin.Reset();
			S.Pause = 3.f;
			return;
		}
		if (S.Chemin.Num() == 0 || S.Pause > 0.f)
		{
			S.Pause = 0.f;
			S.Chemin.Reset();
			S.Chemin.Add(PointSol(Proche));
			S.Etape = 0;
			S.VitesseBalade = Reglages.VitesseBalade;
		}
	}
	else
	{
		S.LoinDepuis = 0.f;
	}

	if (S.Pause > 0.f)
	{
		S.Pause -= Dt;
		if (S.Pause <= 0.f)
		{
			NouveauBut(S);
		}
		return;
	}
	if (!S.Chemin.IsValidIndex(S.Etape))
	{
		S.Chemin.Reset();
		S.Pause = FMath::FRandRange(Reglages.PauseMin, Reglages.PauseMax);
		return;
	}

	FVector Dir = S.Chemin[S.Etape] - Ici;
	Dir.Z = 0.f;
	if (Dir.Size() < 220.f)
	{
		++S.Etape;
		return;
	}
	Dir.Normalize();
	M->MaxWalkSpeed = S.VitesseBalade;
	C->AddMovementInput(Dir, 1.f);
	FRotator Voulu = Dir.Rotation();
	Voulu.Pitch = 0.f;
	Voulu.Roll = 0.f;
	C->SetActorRotation(FMath::RInterpTo(C->GetActorRotation(), Voulu, Dt, 2.5f));

	// Coince (barriere, arbre, voiture...) : on saute l'etape, puis on change de but
	S.TempsBloque += Dt;
	if (S.TempsBloque >= 1.5f)
	{
		const float Bouge = FVector::Dist2D(Ici, S.DernierePos);
		S.DernierePos = Ici;
		S.TempsBloque = 0.f;
		if (Bouge < 60.f)
		{
			++S.Blocages;
			++S.Etape;
			if (S.Blocages >= 3)
			{
				S.Chemin.Reset();
				S.Pause = 2.f;
				S.Blocages = 0;
			}
		}
		else
		{
			S.Blocages = 0;
		}
	}
}

// -----------------------------------------------------------------------------------
//  Monter / descendre (serveur)
// -----------------------------------------------------------------------------------
int32 AChevauxChef::IndexDe(const APawn* Cheval) const
{
	if (!Cheval)
	{
		return INDEX_NONE;
	}
	for (int32 i = 0; i < Chevaux.Num(); ++i)
	{
		if (Chevaux[i].Cheval == Cheval)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

FChevalServeur* AChevauxChef::ServeurDe(const APawn* Cheval)
{
	const int32 i = IndexDe(Cheval);
	return Serveur.IsValidIndex(i) ? &Serveur[i] : nullptr;
}

const FChevalEtat* AChevauxChef::EtatDe(const APawn* Pion) const
{
	const int32 i = IndexDe(Pion);
	return Chevaux.IsValidIndex(i) ? &Chevaux[i] : nullptr;
}

APawn* AChevauxChef::ChevalLibreProche(const FVector& Lieu, float Distance) const
{
	APawn* Mieux = nullptr;
	float Meilleure = Distance;
	for (const FChevalEtat& E : Chevaux)
	{
		if (!IsValid(E.Cheval) || E.bMonte)
		{
			continue;
		}
		const float D = FVector::Dist(E.Cheval->GetActorLocation(), Lieu);
		if (D < Meilleure)
		{
			Meilleure = D;
			Mieux = E.Cheval;
		}
	}
	return Mieux;
}

void AChevauxChef::Monter(APlayerController* PC)
{
	if (!EstServeur() || !PC)
	{
		return;
	}
	APawn* Pieton = PC->GetPawn();
	AChevalRelais* Relais = nullptr;
	for (TActorIterator<AChevalRelais> It(GetWorld()); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			Relais = *It;
			break;
		}
	}
	auto Avis = [Relais](const FString& Texte)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Chevaux] %s"), *Texte);
		if (Relais)
		{
			Relais->ClientAvis(Texte);
		}
	};
	if (!Pieton)
	{
		Avis(TEXT("Monter : pas de personnage joueur."));
		return;
	}
	if (IndexDe(Pieton) != INDEX_NONE)
	{
		return;
	}
	APawn* Cheval = ChevalLibreProche(Pieton->GetActorLocation(), Reglages.DistanceMonter * 1.5f);
	FChevalServeur* S = ServeurDe(Cheval);
	if (!Cheval || !S)
	{
		APawn* Plus = ChevalLibreProche(Pieton->GetActorLocation(), 1000000.f);
		Avis(Plus ? FString::Printf(TEXT("Approche-toi encore : le cheval le plus proche est a %.0f m."),
			FVector::Dist(Plus->GetActorLocation(), Pieton->GetActorLocation()) / 100.f) : FString(TEXT("Aucun cheval libre.")));
		return;
	}
	if (Cheval->Controller && !Cheval->Controller->IsA<APlayerController>())
	{
		// Une IA du pack tient le cheval : on la renvoie
		UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Le cheval avait une IA (%s) : retiree pour pouvoir monter."), *Cheval->Controller->GetName());
		AController* IA = Cheval->Controller;
		IA->UnPossess();
		IA->Destroy();
	}
	if (Cheval->Controller)
	{
		Avis(TEXT("Ce cheval est deja monte."));
		return;
	}
	if (PC->GetPawn() != Pieton)
	{
		return;
	}

	// Le personnage du joueur est cache et suit le cheval (il garde sa vie et ses armes)
	S->ActeursCaches.Reset();
	TArray<AActor*> Attaches;
	Pieton->GetAttachedActors(Attaches);
	for (AActor* A : Attaches)
	{
		if (A && !A->IsHidden())
		{
			A->SetActorHiddenInGame(true);
			S->ActeursCaches.Add(A);
		}
	}
	Pieton->SetActorHiddenInGame(true);
	Pieton->SetActorEnableCollision(false);
	if (ACharacter* Perso = Cast<ACharacter>(Pieton))
	{
		if (UCharacterMovementComponent* M = Perso->GetCharacterMovement())
		{
			M->StopMovementImmediately();
			M->DisableMovement();
		}
	}
	Pieton->AttachToActor(Cheval, FAttachmentTransformRules::KeepWorldTransform);

	const FRotator Rot(0.f, Cheval->GetActorRotation().Yaw, 0.f);
	PC->Possess(Cheval);
	if (PC->GetPawn() != Cheval)
	{
		// Le jeu a refuse : on remet le personnage comme avant
		Pieton->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Pieton->SetActorHiddenInGame(false);
		Pieton->SetActorEnableCollision(true);
		for (const TWeakObjectPtr<AActor>& A : S->ActeursCaches)
		{
			if (A.IsValid())
			{
				A->SetActorHiddenInGame(false);
			}
		}
		S->ActeursCaches.Reset();
		if (ACharacter* Perso = Cast<ACharacter>(Pieton))
		{
			if (Perso->GetCharacterMovement())
			{
				Perso->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			}
		}
		PC->Possess(Pieton);
		Avis(TEXT("Impossible de prendre le controle du cheval (voir le journal)."));
		return;
	}
	PC->SetControlRotation(Rot);
	PC->ClientSetRotation(Rot);

	S->Cavalier = Pieton;
	S->Joueur = PC;
	S->Chemin.Reset();
	S->Pause = 0.f;
	S->VitesseMonte = 0.f;
	const int32 i = IndexDe(Cheval);
	if (ACharacter* Ch = Cast<ACharacter>(Cheval))
	{
		if (UCharacterMovementComponent* M = Ch->GetCharacterMovement())
		{
			M->MaxWalkSpeed = S->VitesseBase * Chevaux[i].Robe.Vitesse;
		}
	}
	Chevaux[i].bMonte = true;
	ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] %s monte sur le cheval %s."), *PC->GetName(), *Chevaux[i].Robe.Nom);
}

void AChevauxChef::RemettreCavalier(FChevalServeur& S, bool bPossederPC)
{
	APawn* Cheval = S.Cheval.Get();
	APawn* Cav = S.Cavalier.Get();
	APlayerController* PC = S.Joueur.Get();
	if (Cav)
	{
		Cav->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		FVector Lieu = Cav->GetActorLocation();
		FRotator Rot(0.f, Cav->GetActorRotation().Yaw, 0.f);
		if (Cheval)
		{
			Rot = FRotator(0.f, Cheval->GetActorRotation().Yaw, 0.f);
			Lieu = Cheval->GetActorLocation() - Cheval->GetActorRightVector() * 170.f + FVector(0.f, 0.f, 40.f);
		}
		Cav->SetActorEnableCollision(true);
		Cav->TeleportTo(Lieu, Rot);
		Cav->SetActorHiddenInGame(false);
		for (const TWeakObjectPtr<AActor>& A : S.ActeursCaches)
		{
			if (A.IsValid())
			{
				A->SetActorHiddenInGame(false);
			}
		}
		if (ACharacter* Perso = Cast<ACharacter>(Cav))
		{
			if (UCharacterMovementComponent* M = Perso->GetCharacterMovement())
			{
				M->SetComponentTickEnabled(true);
				M->SetMovementMode(MOVE_Falling);
			}
		}
		if (bPossederPC && PC)
		{
			PC->Possess(Cav);
			PC->SetControlRotation(Rot);
			PC->ClientSetRotation(Rot);
		}
	}
	S.Cavalier.Reset();
	S.Joueur.Reset();
	S.ActeursCaches.Reset();
	S.VitesseMonte = 0.f;
	S.Chemin.Reset();
	S.Pause = FMath::FRandRange(3.f, 6.f);
	if (ACharacter* Ch = Cast<ACharacter>(Cheval))
	{
		if (UCharacterMovementComponent* M = Ch->GetCharacterMovement())
		{
			M->MaxWalkSpeed = Reglages.VitesseBalade;
		}
	}
	const int32 i = IndexDe(Cheval);
	if (Chevaux.IsValidIndex(i))
	{
		Chevaux[i].bMonte = false;
	}
	ForceNetUpdate();
}

void AChevauxChef::Descendre(APlayerController* PC)
{
	if (!EstServeur() || !PC)
	{
		return;
	}
	APawn* Cheval = PC->GetPawn();
	FChevalServeur* S = ServeurDe(Cheval);
	if (!S)
	{
		return;
	}
	const bool bAvaitCavalier = S->Cavalier.IsValid();
	S->Joueur = PC;
	RemettreCavalier(*S, true);
	if (!bAvaitCavalier)
	{
		// Le personnage a disparu entre-temps : on en refait un (personnage par defaut du jeu)
		PC->UnPossess();
		if (AGameModeBase* Jeu = GetWorld()->GetAuthGameMode())
		{
			UClass* Classe = Jeu->GetDefaultPawnClassForController(PC);
			const FVector Lieu = Cheval->GetActorLocation() - Cheval->GetActorRightVector() * 170.f + FVector(0.f, 0.f, 60.f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			if (APawn* Nouveau = Classe ? GetWorld()->SpawnActor<APawn>(Classe, Lieu, FRotator(0.f, Cheval->GetActorRotation().Yaw, 0.f), Params) : nullptr)
			{
				PC->Possess(Nouveau);
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] %s descend de cheval."), *PC->GetName());
}

void AChevauxChef::VitesseCavalier(APlayerController* PC, float Vitesse)
{
	FChevalServeur* S = PC ? ServeurDe(PC->GetPawn()) : nullptr;
	if (S)
	{
		S->VitesseMonte = FMath::Clamp(Vitesse, 50.f, 8000.f);
	}
}

void AChevauxChef::VerifierCavaliers()
{
	for (int32 i = 0; i < Serveur.Num() && i < Chevaux.Num(); ++i)
	{
		FChevalServeur& S = Serveur[i];
		APawn* P = S.Cheval.Get();
		const bool bJoueur = P && P->Controller && P->Controller->IsA<APlayerController>();
		if (Chevaux[i].bMonte != bJoueur && !S.Cavalier.IsValid())
		{
			Chevaux[i].bMonte = bJoueur;
			ForceNetUpdate();
		}
		if (!S.Cavalier.IsValid() || bJoueur)
		{
			continue;
		}
		// Le joueur a quitte le cheval sans E (deconnexion, autre mode, cheval detruit...)
		APlayerController* PC = S.Joueur.Get();
		if (!PC)
		{
			APawn* Cav = S.Cavalier.Get();
			for (const TWeakObjectPtr<AActor>& A : S.ActeursCaches)
			{
				if (A.IsValid())
				{
					A->Destroy();
				}
			}
			if (Cav)
			{
				Cav->Destroy();
			}
			S.Cavalier.Reset();
			S.ActeursCaches.Reset();
			Chevaux[i].bMonte = false;
			S.VitesseMonte = 0.f;
			ForceNetUpdate();
			UE_LOG(LogTemp, Log, TEXT("[Chevaux] Le cavalier du cheval %s est parti : le cheval est libre."), *Chevaux[i].Robe.Nom);
		}
		else
		{
			RemettreCavalier(S, false);
			UE_LOG(LogTemp, Log, TEXT("[Chevaux] %s a quitte le cheval %s sans la touche E : son personnage revient a cote."), *PC->GetName(), *Chevaux[i].Robe.Nom);
		}
	}
}

void AChevauxChef::GererRelais()
{
	UWorld* W = GetWorld();
	TArray<APlayerController*> Servis;
	for (TActorIterator<AChevalRelais> It(W); It; ++It)
	{
		APlayerController* PC = Cast<APlayerController>(It->GetOwner());
		if (!PC)
		{
			It->Destroy();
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
		W->SpawnActor<AChevalRelais>(AChevalRelais::StaticClass(), FTransform::Identity, Params);
	}
}

// -----------------------------------------------------------------------------------
//  Apparence : robes, cavalier, selle (chaque machine)
// -----------------------------------------------------------------------------------
void AChevauxChef::MettreApparence()
{
	UWorld* W = GetWorld();
	const float T = W->GetTimeSeconds();
	for (const FChevalEtat& E : Chevaux)
	{
		APawn* P = E.Cheval;
		if (!IsValid(P))
		{
			continue;
		}
		const TWeakObjectPtr<APawn> Cle(P);
		const FString Sig = Signature(E.Robe);
		const FString* Deja = RobesAppliquees.Find(Cle);
		if (!Deja || *Deja != Sig)
		{
			AppliquerRobe(P, E.Robe);
			RobesAppliquees.Add(Cle, Sig);
		}
		MontrerCavalier(P, E.bMonte);

		// Animation de montee du pack (si elle existe)
		bool& Vu = MonteVu.FindOrAdd(Cle);
		if (E.bMonte && !Vu)
		{
			TArray<USkeletalMeshComponent*> Corps;
			P->GetComponents(Corps);
			for (USkeletalMeshComponent* C : Corps)
			{
				MettreBoolAnim(C, TEXT("PlayMountLeft"), true);
			}
			FinMontee.Add(Cle, T + 2.5f);
		}
		Vu = E.bMonte;
		if (float* Fin = FinMontee.Find(Cle))
		{
			if (T >= *Fin)
			{
				TArray<USkeletalMeshComponent*> Corps;
				P->GetComponents(Corps);
				for (USkeletalMeshComponent* C : Corps)
				{
					MettreBoolAnim(C, TEXT("PlayMountLeft"), false);
				}
				FinMontee.Remove(Cle);
			}
		}
	}

	// Sur les clients, le personnage cache du cavalier ne doit pas cogner le cheval
	if (GetNetMode() == NM_Client)
	{
		TSet<TWeakObjectPtr<AActor>> Maintenant;
		for (const FChevalEtat& E : Chevaux)
		{
			if (!IsValid(E.Cheval) || !E.bMonte)
			{
				continue;
			}
			TArray<AActor*> Attaches;
			E.Cheval->GetAttachedActors(Attaches);
			for (AActor* A : Attaches)
			{
				if (Cast<APawn>(A))
				{
					const TWeakObjectPtr<AActor> CleA(A);
					Maintenant.Add(CleA);
					if (!CollisionCoupee.Contains(CleA))
					{
						A->SetActorEnableCollision(false);
					}
				}
			}
		}
		for (const TWeakObjectPtr<AActor>& A : CollisionCoupee)
		{
			if (A.IsValid() && !Maintenant.Contains(A))
			{
				A->SetActorEnableCollision(true);
			}
		}
		CollisionCoupee = Maintenant;
	}
}

void AChevauxChef::AppliquerRobe(APawn* Cheval, const FRobeCheval& Robe)
{
	if (!bMateriauCherche)
	{
		bMateriauCherche = true;
		FString Chemin = Reglages.Materiau;
		if (Chemin.IsEmpty())
		{
			Chemin = FReglagesChevaux().Materiau;
		}
		MateriauRobe = LoadObject<UMaterialInterface>(nullptr, *Chemin);
		if (!MateriauRobe)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Materiau %s introuvable : lancez INSTALLER_CHEVAUX.bat. En attendant : couleurs du pack."), *Chemin);
		}
	}
	UTexture* Texture = LoadObject<UTexture>(nullptr, *Robe.Texture);
	UMaterialInterface* Criniere = Robe.Criniere.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *Robe.Criniere);

	// Sans le materiau : on prend le materiau du pack le plus proche
	UMaterialInterface* Secours = nullptr;
	if (!MateriauRobe)
	{
		const TCHAR* Nom = Robe.Texture.Contains(TEXT("WhiteSpot")) ? TEXT("Horse_Body_WhiteSpot")
			: Robe.Texture.Contains(TEXT("Dark")) ? TEXT("Horse_Body_Dark_Brown") : TEXT("Horse_Body_Light_Brown_MAT");
		Secours = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/HorseStarterKit/Materials/%s.%s"), Nom, Nom));
	}

	bool bCorpsTrouve = false;
	TArray<USkeletalMeshComponent*> Comps;
	Cheval->GetComponents(Comps);
	for (USkeletalMeshComponent* C : Comps)
	{
		if (!C || !C->SkeletalMesh || C->GetFName() == NomCavalier || NomMinuscule(C).Contains(TEXT("rider")))
		{
			continue;
		}
		const TArray<FSkeletalMaterial>& Mats = C->SkeletalMesh->GetMaterials();
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			FString Nom = NomMinuscule(C->GetMaterial(i));
			if (Mats.IsValidIndex(i))
			{
				Nom += TEXT(" ") + NomMinuscule(Mats[i].MaterialInterface) + TEXT(" ") + Mats[i].MaterialSlotName.ToString().ToLower();
			}
			if (Nom.Contains(TEXT("body")))
			{
				bCorpsTrouve = true;
				if (MateriauRobe)
				{
					UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(MateriauRobe, C);
					if (Texture)
					{
						MID->SetTextureParameterValue(TEXT("Robe"), Texture);
					}
					MID->SetScalarParameterValue(TEXT("Desaturer"), Robe.Desaturer);
					MID->SetScalarParameterValue(TEXT("Contraste"), Robe.Contraste);
					MID->SetVectorParameterValue(TEXT("Teinte"), Robe.Teinte);
					MID->SetScalarParameterValue(TEXT("Luminosite"), Robe.Luminosite);
					MID->SetScalarParameterValue(TEXT("Taches"), Robe.Taches);
					MID->SetVectorParameterValue(TEXT("CouleurTaches"), Robe.CouleurTaches);
					MID->SetScalarParameterValue(TEXT("TachesEchelle"), Robe.TachesEchelle);
					MID->SetScalarParameterValue(TEXT("TachesSeuil"), Robe.TachesSeuil);
					C->SetMaterial(i, MID);
				}
				else if (Secours)
				{
					C->SetMaterial(i, Secours);
				}
			}
			else if (Criniere && Nom.Contains(TEXT("mane")))
			{
				C->SetMaterial(i, Criniere);
			}
		}
	}
	if (!bCorpsTrouve && !bAvisSlots)
	{
		bAvisSlots = true;
		for (USkeletalMeshComponent* C : Comps)
		{
			for (int32 i = 0; C && i < C->GetNumMaterials(); ++i)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Chevaux] Pas de materiau \"Body\" trouve. %s emplacement %d = %s"), *C->GetName(), i, *GetNameSafe(C->GetMaterial(i)));
			}
		}
	}

	// Vitesse x2 aussi sur cette machine (sinon le client et le serveur ne sont pas d'accord)
	if (ACharacter* Ch = Cast<ACharacter>(Cheval))
	{
		const ACharacter* Defaut = Cast<ACharacter>(Ch->GetClass()->GetDefaultObject());
		UCharacterMovementComponent* M = Ch->GetCharacterMovement();
		if (M && Defaut && Defaut->GetCharacterMovement())
		{
			M->MaxAcceleration = Defaut->GetCharacterMovement()->MaxAcceleration * Robe.Vitesse;
		}
	}
}

void AChevauxChef::MontrerCavalier(APawn* Cheval, bool bMonte)
{
	TArray<UPrimitiveComponent*> Comps;
	Cheval->GetComponents(Comps);
	for (UPrimitiveComponent* C : Comps)
	{
		if (!C)
		{
			continue;
		}
		if (C->GetFName() == NomCavalier || NomMinuscule(C).Contains(TEXT("rider")))
		{
			if (C->IsVisible() != bMonte)
			{
				C->SetVisibility(bMonte, true);
			}
		}
		else if (bSelleSeulementMonte && EstSelle(C))
		{
			if (C->IsVisible() != bMonte)
			{
				C->SetVisibility(bMonte, false);
			}
		}
	}
}

// -----------------------------------------------------------------------------------
//  Console
// -----------------------------------------------------------------------------------
void AChevauxChef::Info() const
{
	UE_LOG(LogTemp, Log, TEXT("[Chevaux] ===== %d cheval(aux), %d zone(s) verte(s) ====="), Chevaux.Num(), Zones.Num());
	for (int32 i = 0; i < Chevaux.Num(); ++i)
	{
		const FChevalEtat& E = Chevaux[i];
		const FVector P = IsValid(E.Cheval) ? E.Cheval->GetActorLocation() : FVector::ZeroVector;
		UE_LOG(LogTemp, Log, TEXT("[Chevaux]   %s : %s, X=%.0f Y=%.0f m, vitesse x%.1f, zone %d"), *E.Robe.Nom,
			!IsValid(E.Cheval) ? TEXT("absent") : E.bMonte ? TEXT("MONTE") : TEXT("en liberte"), P.X / 100.f, P.Y / 100.f, E.Robe.Vitesse,
			Serveur.IsValidIndex(i) ? Serveur[i].Zone + 1 : 0);
	}
}

void AChevauxChef::AmenerPres(APawn* Joueur)
{
	if (!EstServeur() || !Joueur)
	{
		return;
	}
	float Meilleure = MAX_flt;
	FChevalServeur* Mieux = nullptr;
	for (FChevalServeur& S : Serveur)
	{
		APawn* P = S.Cheval.Get();
		if (!P || P->Controller)
		{
			continue;
		}
		const float D = FVector::Dist(P->GetActorLocation(), Joueur->GetActorLocation());
		if (D < Meilleure)
		{
			Meilleure = D;
			Mieux = &S;
		}
	}
	if (Mieux)
	{
		APawn* P = Mieux->Cheval.Get();
		const FVector Lieu = Joueur->GetActorLocation() + Joueur->GetActorForwardVector() * 400.f + FVector(0.f, 0.f, 80.f);
		P->TeleportTo(Lieu, FRotator(0.f, Joueur->GetActorRotation().Yaw + 90.f, 0.f));
		Mieux->Chemin.Reset();
		Mieux->Pause = 30.f; // il attend 30 s qu'on monte
		UE_LOG(LogTemp, Log, TEXT("[Chevaux] Cheval %s amene devant vous (test). Appuyez sur E pour monter."), *Chevaux[IndexDe(P)].Robe.Nom);
	}
}
