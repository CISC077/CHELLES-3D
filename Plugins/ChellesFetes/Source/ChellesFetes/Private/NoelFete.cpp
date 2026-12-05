// CHELLES 3D - Fete de NOEL du calendrier (05/12/2026), tout le mois de decembre.
//  - les sapins de Noel (poses par ChellesMeteo) recoivent des boules lumineuses multicolores qui scintillent + une etoile ;
//    s'il n'y en a aucun, le plugin pose ses propres sapins (SapinsSecours) ;
//  - ambiance un peu plus sombre et orangee (post-process leger, le ciel de ChellesMeteo continue de tourner) ;
//  - un traineau du Pere Noel et ses rennes volent au-dessus du circuit des bus navettes (ChellesBus) et lachent
//    des cadeaux colores : on les ramasse en passant dessus (+XP) ;
//  - musique de Noel tout le mois (morceaux fabriques par Claude, sans droits) : touche N = couper / remettre ;
//  - buches de Noel (au pied des sapins et dans le quartier) : +VIE ;
//  - distributeurs de chocolat chaud aux marshmallows (pres des arrets de bus) : +VIE.
// Tout est leger : boules en instances (1 dessin par couleur), aucune particule, lumieres seulement pres du joueur.
#include "FetesChelles.h"
#include "FetesRelais.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/UnrealType.h"

namespace
{
	void MessageNoel(const FString& Texte, bool bEcran = false, const FColor& Teinte = FColor(255, 80, 70), float Duree = 4.f)
	{
		UE_LOG(LogTemp, Log, TEXT("[Fetes] %s"), *Texte);
		if (bEcran && GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, Duree, Teinte, Texte);
		}
	}

	FString CheminObjet(const FString& Chemin)
	{
		if (Chemin.IsEmpty() || Chemin.Contains(TEXT(".")))
		{
			return Chemin;
		}
		return Chemin + TEXT(".") + FPaths::GetBaseFilename(Chemin);
	}

	template <typename T>
	T* ChargerNoel(const FString& Chemin)
	{
		if (Chemin.IsEmpty())
		{
			return nullptr;
		}
		return LoadObject<T>(nullptr, *CheminObjet(Chemin), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	const FLinearColor Rouge(0.55f, 0.02f, 0.02f);
	const FLinearColor Or(1.f, 0.62f, 0.12f);
	const FLinearColor Blanc(0.9f, 0.9f, 0.92f);
	const FLinearColor Brun(0.22f, 0.11f, 0.04f);
	const FLinearColor Chocolat(0.13f, 0.05f, 0.02f);
	const FLinearColor Sapin(0.02f, 0.16f, 0.04f);
	const FLinearColor Peau(0.85f, 0.55f, 0.42f);

	/** Taille d'un maillage pour qu'il fasse Cm centimetres de haut (ou de large). */
	float EchellePour(UStaticMesh* M, float Cm)
	{
		if (!M)
		{
			return 1.f;
		}
		const FVector E = M->GetBounds().BoxExtent;
		const float Plus = FMath::Max3(E.X, E.Y, E.Z) * 2.f;
		return Plus > 1.f ? Cm / Plus : 1.f;
	}
}

// ---------------------------------------------------------------- Outils

float AFetesChelles::TempsPartage() const
{
	// meme horloge pour tous les joueurs : le traineau est au meme endroit chez tout le monde
	UWorld* Monde = GetWorld();
	if (!Monde)
	{
		return 0.f;
	}
	if (AGameStateBase* GS = Monde->GetGameState())
	{
		return GS->GetServerWorldTimeSeconds();
	}
	return Monde->GetTimeSeconds();
}

FString AFetesChelles::TexteCalendrier() const
{
	static const TCHAR* Noms[13] = { TEXT(""), TEXT("janvier"), TEXT("fevrier"), TEXT("mars"), TEXT("avril"), TEXT("mai"), TEXT("juin"),
		TEXT("juillet"), TEXT("aout"), TEXT("septembre"), TEXT("octobre"), TEXT("novembre"), TEXT("decembre") };
	FString Texte;
	for (int32 m = 1; m <= 12; ++m)
	{
		Texte += FString::Printf(TEXT("%s=%s%s"), Noms[m], *Reglages.FeteDuMois[m], m < 12 ? TEXT(", ") : TEXT(""));
	}
	return Texte;
}

bool AFetesChelles::VieDuJoueur(float& Vie, float& VieMax) const
{
	return AFetesRelais::LireVie(UGameplayStatics::GetPlayerPawn(this, 0), Vie, VieMax);
}

AFetesRelais* AFetesChelles::MonRelais()
{
	if (Relais && !Relais->IsPendingKill())
	{
		return Relais;
	}
	Relais = nullptr;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return nullptr;
	}
	for (TActorIterator<AFetesRelais> It(GetWorld()); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			Relais = *It;
			break;
		}
	}
	return Relais;
}

void AFetesChelles::DonnerXP(int32 Quantite, const FString& Raison)
{
	if (Quantite <= 0)
	{
		return;
	}
	// plugin ChellesPouvoirs : appel par le nom (comme ChellesNoel), pas de dependance entre plugins
	UClass* Classe = FindObject<UClass>(ANY_PACKAGE, TEXT("PouvoirsChelles"));
	if (!Classe)
	{
		return;
	}
	for (TActorIterator<AActor> It(GetWorld(), Classe); It; ++It)
	{
		UFunction* Fonction = It->FindFunction(TEXT("GagnerXPBonus"));
		if (!Fonction)
		{
			return;
		}
		struct FParametres
		{
			int32 Quantite;
			FString Raison;
		};
		FParametres Parametres{ Quantite, Raison };
		if (Fonction->ParmsSize == sizeof(FParametres))
		{
			It->ProcessEvent(Fonction, &Parametres);
		}
		return;
	}
}

// ---------------------------------------------------------------- Lancement

void AFetesChelles::LancerNoel()
{
	// boules lumineuses : 2 groupes (A et B scintillent a tour de role) par couleur, + l'etoile doree
	const TArray<FLinearColor>& Couleurs = Reglages.CouleursBoules;
	for (int32 i = 0; i <= Couleurs.Num() * 2; ++i)
	{
		const bool bEtoile = (i == Couleurs.Num() * 2);
		const FLinearColor Teinte = bEtoile ? FLinearColor(1.f, 0.75f, 0.2f) : Couleurs[i / 2];
		UMaterialInstanceDynamic* Mid = nullptr;
		if (MateriauLumiere)
		{
			Mid = UMaterialInstanceDynamic::Create(MateriauLumiere, this);
			Mid->SetVectorParameterValue(TEXT("Couleur"), Teinte);
			Mid->SetScalarParameterValue(TEXT("Force"), bEtoile ? Reglages.ForceBoules * 1.5f : Reglages.ForceBoules);
		}
		else if (MateriauBase)
		{
			Mid = UMaterialInstanceDynamic::Create(MateriauBase, this);
			Mid->SetVectorParameterValue(TEXT("Color"), Teinte);
		}
		UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(this);
		Ism->SetMobility(EComponentMobility::Movable);
		Ism->SetStaticMesh(Cube);
		Ism->SetMaterial(0, Mid);
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ism->SetGenerateOverlapEvents(false);
		Ism->SetCastShadow(false);
		Ism->SetCullDistances(0, 25000); // plus de 250 m : pas dessine
		Ism->SetupAttachment(RootComponent);
		Ism->RegisterComponent();
		Ism->SetWorldTransform(FTransform::Identity);
		Crees.Add(Ism);
		Boules.Add(Ism);
		MateriauxBoules.Add(Mid);
	}

	// cadeaux du traineau : ceux du Christmas_pack (deja colores)
	MaillagesCadeaux.Reset();
	for (int32 i = 1; i <= 8; ++i)
	{
		if (UStaticMesh* M = ChargerNoel<UStaticMesh>(FString::Printf(TEXT("/Game/Christmas_pack/Mesh/Decoration/SM_decoration_present_%d"), i)))
		{
			MaillagesCadeaux.Add(M);
		}
	}

	if (Reglages.bCielNoel)
	{
		PreparerCielNoel();
	}
	if (Reglages.bTraineau)
	{
		FabriquerTraineau();
		LireCircuitBus();
		ProchainCadeau = 5.f;
	}
	ProchaineDecoration = 2.f;   // les sapins de ChellesMeteo sont poses au debut de la partie
	EssaisDecoration = 0;
	bBonusPoses = false;
	bMusiqueCoupee = false;
	JouerMusiqueNoel();
}

// ---------------------------------------------------------------- Sapins multicolores

void AFetesChelles::DecorerSapins()
{
	UWorld* Monde = GetWorld();
	FRandomStream Hasard(77500 + SapinsDecores.Num() * 31);
	int32 Nouveaux = 0;
	for (TActorIterator<AActor> It(Monde); It; ++It)
	{
		AActor* A = *It;
		if (!A || !A->ActorHasTag(TEXT("ChellesMeteoSapin")) || SapinsDecores.Contains(A))
		{
			continue;
		}
		const FBox Boite = A->GetComponentsBoundingBox(false);
		if (!Boite.IsValid)
		{
			continue;
		}
		SapinsDecores.Add(A);
		DecorerUnSapin(A, Boite, Hasard);
		++Nouveaux;
	}
	if (Nouveaux > 0)
	{
		MessageNoel(FString::Printf(TEXT("Noel : %d sapin(s) decore(s) de boules multicolores."), Nouveaux));
	}
}

void AFetesChelles::DecorerUnSapin(AActor* LeSapin, const FBox& Boite, FRandomStream& Hasard)
{
	const int32 NbCouleurs = Reglages.CouleursBoules.Num();
	if (NbCouleurs == 0 || Boules.Num() < NbCouleurs * 2 + 1)
	{
		return;
	}
	const FVector Centre = Boite.GetCenter();
	const FVector Etendue = Boite.GetExtent();
	const float Bas = Boite.Min.Z;
	const float Hauteur = Boite.Max.Z - Boite.Min.Z;
	const float Rayon = FMath::Min(Etendue.X, Etendue.Y) * 0.82f;
	PiedsDesSapins.Add(FVector(Centre.X, Centre.Y, Bas));

	const float Taille = Reglages.TailleBoule / 100.f;
	const int32 N = Reglages.BoulesParSapin;
	const float Tours = 5.f;
	const float Decalage = Hasard.FRandRange(0.f, 2.f * PI);
	for (int32 i = 0; i < N; ++i)
	{
		const float t = (i + 0.5f) / float(N);
		const float Niveau = 0.12f + 0.8f * t;                 // de bas en haut du feuillage
		const float R = Rayon * (1.f - Niveau) * 1.08f + 6.f;  // le sapin est un cone
		const float Angle = Decalage + t * Tours * 2.f * PI + Hasard.FRandRange(-0.25f, 0.25f);
		const FVector P(Centre.X + FMath::Cos(Angle) * R, Centre.Y + FMath::Sin(Angle) * R, Bas + Hauteur * Niveau);
		const int32 Couleur = i % NbCouleurs;
		const int32 Groupe = (i / NbCouleurs) % 2;
		const FTransform T(FRotator(45.f, Hasard.FRandRange(0.f, 90.f), 45.f), P, FVector(Taille));
		Boules[Couleur * 2 + Groupe]->AddInstance(T);
	}
	if (Reglages.bEtoileSapin)
	{
		const FVector Haut(Centre.X, Centre.Y, Boite.Max.Z + 12.f);
		const float E = FMath::Max(0.22f, Hauteur / 1600.f);
		UInstancedStaticMeshComponent* Etoile = Boules.Last();
		Etoile->AddInstance(FTransform(FRotator(0.f, 0.f, 45.f), Haut, FVector(0.06f, E, E)));
		Etoile->AddInstance(FTransform(FRotator(0.f, 0.f, 0.f), Haut, FVector(0.06f, E * 0.8f, E * 0.8f)));
	}
}

void AFetesChelles::PoserSapinsSecours()
{
	// ChellesMeteo n'a pose aucun sapin : on en fabrique quelques-uns (cones verts) sur l'herbe
	const FVector Centre = Depart();
	FRandomStream Hasard(77500 + 1225);
	const float Rayon = FMath::Min(Reglages.RayonNoel, 250.f) * 100.f;
	UMaterialInterface* Vert = Couleur(Sapin);
	UMaterialInterface* Tronc = Couleur(Brun);
	TArray<FVector> Poses;
	for (int32 Essai = 0; Essai < Reglages.SapinsSecours * 60 && Poses.Num() < Reglages.SapinsSecours; ++Essai)
	{
		const float Angle = Hasard.FRandRange(0.f, 2.f * PI);
		const float Dist = Rayon * FMath::Sqrt(Hasard.FRand());
		FVector Sol;
		if (!TrouverSol(Centre + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f), Sol, true))
		{
			continue;
		}
		bool bTropPres = false;
		for (const FVector& Autre : Poses)
		{
			bTropPres |= FVector::Dist2D(Autre, Sol) < 3000.f;
		}
		if (bTropPres || !PlaceLibre(Sol, 200.f, 450.f))
		{
			continue;
		}
		Poses.Add(Sol);
		USceneComponent* Racine = NouvelleRacine(FTransform(Sol));
		Piece(Racine, Cylindre, Tronc, FVector(0, 0, 40.f), FRotator::ZeroRotator, FVector(0.35f, 0.35f, 0.8f));
		Piece(Racine, Cone, Vert, FVector(0, 0, 160.f), FRotator::ZeroRotator, FVector(2.6f, 2.6f, 2.0f));
		Piece(Racine, Cone, Vert, FVector(0, 0, 270.f), FRotator::ZeroRotator, FVector(2.0f, 2.0f, 1.7f));
		Piece(Racine, Cone, Vert, FVector(0, 0, 360.f), FRotator::ZeroRotator, FVector(1.3f, 1.3f, 1.3f));
		const FBox Boite(Sol + FVector(-130.f, -130.f, 0.f), Sol + FVector(130.f, 130.f, 425.f));
		DecorerUnSapin(nullptr, Boite, Hasard);
	}
	MessageNoel(FString::Printf(TEXT("Noel : aucun sapin de ChellesMeteo, %d sapin(s) de secours pose(s)."), Poses.Num()));
}

// ---------------------------------------------------------------- Ciel de Noel

void AFetesChelles::PreparerCielNoel()
{
	// Un post-process leger, sans limite de zone : teinte orangee + un peu plus sombre.
	// On ne touche ni au soleil ni au ciel de ChellesMeteo (cycle rapide), qui continuent de tourner.
	CielNoel = NewObject<UPostProcessComponent>(this);
	CielNoel->bUnbound = true;
	CielNoel->Priority = 50.f;
	CielNoel->BlendWeight = 1.f;
	CielNoel->Settings.bOverride_SceneColorTint = true;
	CielNoel->Settings.SceneColorTint = Reglages.TeinteCiel;
	CielNoel->SetupAttachment(RootComponent);
	CielNoel->RegisterComponent();
	Crees.Add(CielNoel);
	NuitLisse = 0.f;
}

// ---------------------------------------------------------------- Traineau

void AFetesChelles::FabriquerTraineau()
{
	const float T = Reglages.TailleTraineau;
	Traineau = NouvelleRacine(FTransform(Depart() + FVector(0, 0, Reglages.HauteurTraineau * 100.f)));
	USceneComponent* Corps = NewObject<USceneComponent>(this);
	Corps->SetMobility(EComponentMobility::Movable);
	Corps->SetupAttachment(Traineau);
	Corps->SetRelativeScale3D(FVector(T));
	Corps->RegisterComponent();
	Crees.Add(Corps);

	UMaterialInterface* MRouge = Couleur(Rouge);
	UMaterialInterface* MOr = Couleur(Or, 2.f, true);
	UMaterialInterface* MBlanc = Couleur(Blanc);
	UMaterialInterface* MBrun = Couleur(Brun);
	UMaterialInterface* MPeau = Couleur(Peau);
	UMaterialInterface* MNoir = Couleur(FLinearColor(0.01f, 0.01f, 0.01f));
	UMaterialInterface* MNez = Couleur(FLinearColor(1.f, 0.02f, 0.02f), 25.f, true);

	// --- le traineau (oriente vers +X)
	Piece(Corps, Cube, MRouge, FVector(0, 0, 80.f), FRotator::ZeroRotator, FVector(2.2f, 1.2f, 0.6f));
	Piece(Corps, Cube, MRouge, FVector(-100.f, 0, 125.f), FRotator(-8.f, 0, 0), FVector(0.3f, 1.2f, 1.0f));
	Piece(Corps, Cube, MRouge, FVector(105.f, 0, 100.f), FRotator(-35.f, 0, 0), FVector(0.3f, 1.2f, 0.55f));
	Piece(Corps, Cube, MOr, FVector(0, 0, 112.f), FRotator::ZeroRotator, FVector(2.25f, 1.26f, 0.06f));
	for (int32 Cote = -1; Cote <= 1; Cote += 2)
	{
		Piece(Corps, Cylindre, MOr, FVector(0, Cote * 55.f, 18.f), FRotator(90.f, 0, 0), FVector(0.1f, 0.1f, 2.7f));
		Piece(Corps, Cylindre, MOr, FVector(140.f, Cote * 55.f, 38.f), FRotator(40.f, 0, 0), FVector(0.1f, 0.1f, 0.55f));
		Piece(Corps, Cube, MOr, FVector(-60.f, Cote * 55.f, 40.f), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 0.4f));
		Piece(Corps, Cube, MOr, FVector(60.f, Cote * 55.f, 40.f), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 0.4f));
		// harnais jusqu'aux rennes
		Piece(Corps, Cylindre, MOr, FVector(330.f, Cote * 45.f, 105.f), FRotator(90.f, 0, 0), FVector(0.03f, 0.03f, 4.2f));
	}
	// la hotte pleine de cadeaux
	if (UStaticMesh* Sac = ChargerNoel<UStaticMesh>(TEXT("/Game/Christmas_pack/Mesh/Decoration/SM_decoration_bag_1")))
	{
		Piece(Corps, Sac, nullptr, FVector(-55.f, 0, 115.f), FRotator::ZeroRotator, FVector(EchellePour(Sac, 110.f)));
	}
	else
	{
		Piece(Corps, Sphere, MBrun, FVector(-55.f, 0, 150.f), FRotator::ZeroRotator, FVector(0.9f, 0.9f, 1.0f));
	}
	for (int32 i = 0; i < 3 && i < MaillagesCadeaux.Num(); ++i)
	{
		UStaticMesh* C = MaillagesCadeaux[(i * 3) % MaillagesCadeaux.Num()];
		Piece(Corps, C, nullptr, FVector(-20.f + i * 25.f, -35.f + i * 30.f, 112.f), FRotator(0, i * 25.f, 0), FVector(EchellePour(C, 35.f)));
	}
	// le Pere Noel
	Piece(Corps, Cylindre, MRouge, FVector(25.f, 0, 145.f), FRotator::ZeroRotator, FVector(0.55f, 0.55f, 0.7f));
	Piece(Corps, Cylindre, MBlanc, FVector(25.f, 0, 112.f), FRotator::ZeroRotator, FVector(0.58f, 0.58f, 0.08f));
	Piece(Corps, Sphere, MPeau, FVector(28.f, 0, 200.f), FRotator::ZeroRotator, FVector(0.36f));
	Piece(Corps, Sphere, MBlanc, FVector(40.f, 0, 186.f), FRotator::ZeroRotator, FVector(0.25f, 0.34f, 0.32f));
	Piece(Corps, Cone, MRouge, FVector(24.f, 0, 235.f), FRotator(-15.f, 0, 0), FVector(0.36f, 0.36f, 0.45f));
	Piece(Corps, Cylindre, MBlanc, FVector(27.f, 0, 214.f), FRotator::ZeroRotator, FVector(0.38f, 0.38f, 0.06f));
	Piece(Corps, Sphere, MBlanc, FVector(16.f, 0, 258.f), FRotator::ZeroRotator, FVector(0.1f));
	Piece(Corps, Cylindre, MRouge, FVector(55.f, 22.f, 160.f), FRotator(60.f, 0, 0), FVector(0.13f, 0.13f, 0.5f));
	Piece(Corps, Cylindre, MRouge, FVector(55.f, -22.f, 160.f), FRotator(60.f, 0, 0), FVector(0.13f, 0.13f, 0.5f));

	// --- 4 rennes (2 par 2), le premier a le nez rouge qui brille
	JambesRennes.Reset();
	for (int32 r = 0; r < 4; ++r)
	{
		const float X = 280.f + (r / 2) * 170.f;
		const float Y = (r % 2 == 0) ? 55.f : -55.f;
		USceneComponent* Renne = NewObject<USceneComponent>(this);
		Renne->SetMobility(EComponentMobility::Movable);
		Renne->SetupAttachment(Corps);
		Renne->SetRelativeLocation(FVector(X, Y, 0.f));
		Renne->RegisterComponent();
		Crees.Add(Renne);
		Piece(Renne, Sphere, MBrun, FVector(0, 0, 110.f), FRotator::ZeroRotator, FVector(1.15f, 0.45f, 0.5f));
		Piece(Renne, Sphere, MBlanc, FVector(-50.f, 0, 120.f), FRotator::ZeroRotator, FVector(0.18f));
		Piece(Renne, Cylindre, MBrun, FVector(55.f, 0, 145.f), FRotator(-40.f, 0, 0), FVector(0.16f, 0.16f, 0.55f));
		Piece(Renne, Sphere, MBrun, FVector(78.f, 0, 172.f), FRotator::ZeroRotator, FVector(0.42f, 0.24f, 0.24f));
		Piece(Renne, Sphere, (r == 0) ? MNez : MNoir, FVector(99.f, 0, 170.f), FRotator::ZeroRotator, FVector(0.08f));
		for (int32 Cote = -1; Cote <= 1; Cote += 2)
		{
			Piece(Renne, Cylindre, MOr, FVector(70.f, Cote * 10.f, 200.f), FRotator(-20.f, 0, Cote * 25.f), FVector(0.03f, 0.03f, 0.45f));
			Piece(Renne, Cylindre, MOr, FVector(66.f, Cote * 16.f, 212.f), FRotator(30.f, 0, Cote * 20.f), FVector(0.025f, 0.025f, 0.2f));
		}
		Piece(Renne, Cylindre, MRouge, FVector(35.f, 0, 125.f), FRotator(0, 0, 90.f), FVector(0.42f, 0.42f, 0.05f));
		for (int32 j = 0; j < 4; ++j)
		{
			USceneComponent* Hanche = NewObject<USceneComponent>(this);
			Hanche->SetMobility(EComponentMobility::Movable);
			Hanche->SetupAttachment(Renne);
			Hanche->SetRelativeLocation(FVector((j < 2) ? 35.f : -35.f, (j % 2 == 0) ? 15.f : -15.f, 100.f));
			Hanche->RegisterComponent();
			Crees.Add(Hanche);
			Piece(Hanche, Cylindre, MBrun, FVector(0, 0, -32.f), FRotator::ZeroRotator, FVector(0.07f, 0.07f, 0.62f));
			JambesRennes.Add(Hanche);
		}
	}

	// les grelots du traineau (on les entend quand il passe pres de soi)
	if (USoundBase* Son = ChargerNoel<USoundBase>(Reglages.SonGrelots))
	{
		USoundAttenuation* Portee = NewObject<USoundAttenuation>(this);
		Portee->Attenuation.bAttenuate = true;
		Portee->Attenuation.bSpatialize = true;
		Portee->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		Portee->Attenuation.AttenuationShapeExtents = FVector(1500.f, 0.f, 0.f);
		Portee->Attenuation.FalloffDistance = 9000.f;
		Grelots = NewObject<UAudioComponent>(this);
		Grelots->SetupAttachment(Traineau);
		Grelots->SetSound(Son);
		Grelots->AttenuationSettings = Portee;
		Grelots->SetVolumeMultiplier(Reglages.VolumeGrelots);
		Grelots->bAutoActivate = false;
		Grelots->RegisterComponent();
		Grelots->Play();
		Crees.Add(Grelots);
	}
	else
	{
		MessageNoel(TEXT("Grelots du traineau absents (") + Reglages.SonGrelots + TEXT(") : lancez Tools\\Fetes\\INSTALLER_NOEL_FETES.bat"));
	}
}

void AFetesChelles::LireCircuitBus()
{
	// Le trajet du bus navette (ChellesBus, variable "Trajet" repliquee), lu par son nom : pas de dependance entre plugins.
	TArray<FVector> Points;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Bus = *It;
		if (!Bus || Bus->GetClass()->GetName() != TEXT("BusChelles"))
		{
			continue;
		}
		if (FByteProperty* Sens = FindFProperty<FByteProperty>(Bus->GetClass(), TEXT("Sens")))
		{
			if (Sens->GetPropertyValue_InContainer(Bus) != 0 && Points.Num() > 0)
			{
				continue;
			}
		}
		FArrayProperty* Trajet = FindFProperty<FArrayProperty>(Bus->GetClass(), TEXT("Trajet"));
		if (!Trajet || !Trajet->Inner || Trajet->Inner->ElementSize != sizeof(FVector))
		{
			continue;
		}
		FScriptArrayHelper Tableau(Trajet, Trajet->ContainerPtrToValuePtr<void>(Bus));
		if (Tableau.Num() < 8)
		{
			continue;
		}
		Points.Reset();
		for (int32 i = 0; i < Tableau.Num(); ++i)
		{
			Points.Add(*reinterpret_cast<const FVector*>(Tableau.GetRawPtr(i)));
		}
	}

	TArray<FVector> Nouveau;
	if (Points.Num() >= 8)
	{
		// un point tous les 8 m au moins, puis on adoucit les virages (le traineau vole, il ne prend pas les angles droits)
		for (const FVector& P : Points)
		{
			if (Nouveau.Num() == 0 || FVector::Dist(Nouveau.Last(), P) >= 800.f)
			{
				Nouveau.Add(P);
			}
		}
		for (int32 Passe = 0; Passe < 3 && Nouveau.Num() > 6; ++Passe)
		{
			TArray<FVector> Doux = Nouveau;
			const int32 N = Nouveau.Num();
			for (int32 i = 0; i < N; ++i)
			{
				Doux[i] = (Nouveau[(i + N - 1) % N] + Nouveau[i] * 2.f + Nouveau[(i + 1) % N]) * 0.25f;
			}
			Nouveau = Doux;
		}
	}
	const bool bBus = Nouveau.Num() >= 6;
	if (!bBus)
	{
		if (Circuit.Num() > 0)
		{
			return; // on garde le circuit qu'on a
		}
		// pas de navette : un grand cercle au-dessus du point de depart
		const FVector C = Depart();
		for (int32 i = 0; i < 48; ++i)
		{
			const float A = 2.f * PI * i / 48.f;
			Nouveau.Add(C + FVector(FMath::Cos(A) * 15000.f, FMath::Sin(A) * 15000.f, 0.f));
		}
	}
	Circuit = Nouveau;
	CumulCircuit.Reset();
	LongueurCircuit = 0.f;
	for (int32 i = 0; i < Circuit.Num(); ++i)
	{
		CumulCircuit.Add(LongueurCircuit);
		LongueurCircuit += FVector::Dist(Circuit[i], Circuit[(i + 1) % Circuit.Num()]);
	}
	ProchaineLectureCircuit = Temps + (bBus ? 120.f : 10.f);
	MessageNoel(FString::Printf(TEXT("Noel : circuit du traineau %s, %d points, %.0f m."),
		bBus ? TEXT("= trajet des bus navettes") : TEXT("de secours (pas de navette trouvee)"), Circuit.Num(), LongueurCircuit / 100.f));
}

FVector AFetesChelles::PointCircuit(float S, FVector* Direction) const
{
	const int32 N = Circuit.Num();
	if (N < 2 || LongueurCircuit <= 1.f)
	{
		return Depart();
	}
	S = FMath::Fmod(S, LongueurCircuit);
	if (S < 0.f)
	{
		S += LongueurCircuit;
	}
	// recherche par dichotomie du segment
	int32 Bas = 0, Haut = N - 1;
	while (Bas < Haut)
	{
		const int32 Milieu = (Bas + Haut + 1) / 2;
		if (CumulCircuit[Milieu] <= S) { Bas = Milieu; } else { Haut = Milieu - 1; }
	}
	const FVector& A = Circuit[Bas];
	const FVector& B = Circuit[(Bas + 1) % N];
	const float L = FMath::Max(1.f, FVector::Dist(A, B));
	if (Direction)
	{
		*Direction = (B - A).GetSafeNormal();
	}
	return FMath::Lerp(A, B, FMath::Clamp((S - CumulCircuit[Bas]) / L, 0.f, 1.f));
}

void AFetesChelles::AnimerTraineau(float DeltaSeconds)
{
	if (!Traineau)
	{
		return;
	}
	if (Temps >= ProchaineLectureCircuit)
	{
		LireCircuitBus();
	}
	const float Vitesse = Reglages.VitesseTraineau / 0.036f; // km/h -> cm/s
	const float S = TempsPartage() * Vitesse;
	FVector Dir;
	const FVector Ici = PointCircuit(S, &Dir);
	const FVector Devant = PointCircuit(S + 1500.f);
	const FVector Cible = Ici + FVector(0, 0, Reglages.HauteurTraineau * 100.f + 120.f * FMath::Sin(Temps * 0.7f));
	const FRotator CapVoulu = FRotator(0.f, (Devant - Ici).Rotation().Yaw, 0.f);
	if (!bTraineauPlace || FVector::DistSquared(PositionTraineau, Cible) > FMath::Square(5000.f))
	{
		PositionTraineau = Cible;
		CapTraineau = CapVoulu;
		bTraineauPlace = true;
	}
	else
	{
		PositionTraineau = FMath::VInterpTo(PositionTraineau, Cible, DeltaSeconds, 6.f);
		CapTraineau = FMath::RInterpTo(CapTraineau, CapVoulu, DeltaSeconds, 1.8f);
	}
	// il penche un peu dans les virages
	const float Virage = FRotator::NormalizeAxis(CapVoulu.Yaw - CapTraineau.Yaw);
	Traineau->SetWorldLocationAndRotation(PositionTraineau, FRotator(0.f, CapTraineau.Yaw, FMath::Clamp(Virage * 0.6f, -18.f, 18.f)));

	// les rennes galopent (seulement si on est assez pres pour le voir)
	FVector Camera;
	FRotator Regard;
	const bool bVu = PointDeVue(Camera, Regard) && FVector::DistSquared(Camera, PositionTraineau) < FMath::Square(15000.f);
	if (bVu)
	{
		for (int32 i = 0; i < JambesRennes.Num(); ++i)
		{
			if (JambesRennes[i])
			{
				const float Galop = FMath::Sin(Temps * 9.f + (i % 4) * 1.6f + (i / 4) * 0.7f) * 35.f;
				JambesRennes[i]->SetRelativeRotation(FRotator(Galop, 0.f, 0.f));
			}
		}
	}

	// les cadeaux
	if (Temps >= ProchainCadeau)
	{
		ProchainCadeau = Temps + Reglages.CadeauToutesLes;
		LacherCadeau();
	}
}

void AFetesChelles::LacherCadeau()
{
	if (!Traineau)
	{
		return;
	}
	// trop de cadeaux par terre : le plus vieux disparait
	while (CadeauxTraineau.Num() >= Reglages.CadeauxAuSolMax)
	{
		if (CadeauxTraineau[0].Maillage.IsValid())
		{
			CadeauxTraineau[0].Maillage->DestroyComponent();
		}
		CadeauxTraineau.RemoveAt(0);
	}
	const int32 Numero = NumeroCadeau++;
	FRandomStream Hasard(Numero * 7919 + 77);
	const FRotator Cap(0.f, CapTraineau.Yaw, 0.f);
	FCadeauTraineau C;
	C.Position = PositionTraineau - Cap.Vector() * 80.f * Reglages.TailleTraineau + FVector(0, 0, 100.f);
	C.Vitesse = Cap.Vector() * Hasard.FRandRange(-150.f, 150.f) + FRotator(0.f, Cap.Yaw + 90.f, 0.f).Vector() * Hasard.FRandRange(-250.f, 250.f);
	C.Tourne = FRotator(Hasard.FRandRange(-120.f, 120.f), Hasard.FRandRange(-180.f, 180.f), 0.f);

	// ou va-t-il tomber ? (sol, trottoir ou toit)
	FCollisionQueryParams Requete(TEXT("CadeauTraineau"), false, this);
	FHitResult Impact;
	const FVector Chute = C.Position + C.Vitesse * 3.f;
	if (GetWorld()->LineTraceSingleByChannel(Impact, FVector(Chute.X, Chute.Y, C.Position.Z), FVector(Chute.X, Chute.Y, C.Position.Z - 50000.f), ECC_Visibility, Requete))
	{
		C.SolZ = Impact.ImpactPoint.Z;
	}
	else
	{
		C.SolZ = C.Position.Z - Reglages.HauteurTraineau * 100.f;
	}

	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetMobility(EComponentMobility::Movable);
	if (MaillagesCadeaux.Num() > 0)
	{
		UStaticMesh* Maillage = MaillagesCadeaux[Hasard.RandRange(0, MaillagesCadeaux.Num() - 1)];
		M->SetStaticMesh(Maillage);
		M->SetRelativeScale3D(FVector(EchellePour(Maillage, Reglages.TailleCadeauTraineau)));
	}
	else
	{
		// pas de Christmas_pack : une boite de couleur avec un ruban dore
		M->SetStaticMesh(Cube);
		const FLinearColor& Teinte = Reglages.CouleursBoules[Hasard.RandRange(0, Reglages.CouleursBoules.Num() - 1)];
		M->SetMaterial(0, Couleur(Teinte * 0.6f));
		M->SetRelativeScale3D(FVector(Reglages.TailleCadeauTraineau / 100.f));
	}
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetGenerateOverlapEvents(false);
	M->SetCastShadow(true);
	M->SetupAttachment(RootComponent);
	M->RegisterComponent();
	M->SetWorldLocation(C.Position);
	C.Maillage = M;
	CadeauxTraineau.Add(C);
}

void AFetesChelles::AnimerCadeaux(float DeltaSeconds, const FVector& Joueur, bool bJoueur)
{
	for (int32 i = CadeauxTraineau.Num() - 1; i >= 0; --i)
	{
		FCadeauTraineau& C = CadeauxTraineau[i];
		UStaticMeshComponent* M = C.Maillage.Get();
		C.Age += DeltaSeconds;
		if (!M || C.Age > Reglages.DureeCadeauSol + 30.f)
		{
			if (M)
			{
				M->DestroyComponent();
			}
			CadeauxTraineau.RemoveAt(i);
			continue;
		}
		if (!C.bAuSol)
		{
			// chute avec un peu de freinage dans l'air
			C.Vitesse.Z -= 980.f * DeltaSeconds;
			C.Vitesse.Z = FMath::Max(C.Vitesse.Z, -2500.f);
			C.Vitesse.X *= 1.f - 0.4f * DeltaSeconds;
			C.Vitesse.Y *= 1.f - 0.4f * DeltaSeconds;
			C.Position += C.Vitesse * DeltaSeconds;
			const float Demi = Reglages.TailleCadeauTraineau * 0.5f;
			if (C.Position.Z <= C.SolZ + 2.f)
			{
				C.Position.Z = C.SolZ;
				C.bAuSol = true;
				// pose bien a plat, cale sur le sol
				const FBox B = M->Bounds.GetBox();
				const float SousLeCadeau = B.IsValid ? (M->GetComponentLocation().Z - B.Min.Z) : Demi;
				M->SetWorldLocationAndRotation(C.Position + FVector(0, 0, SousLeCadeau), FRotator(0.f, C.Tourne.Yaw, 0.f));
				C.Position = M->GetComponentLocation();
			}
			else
			{
				M->SetWorldLocationAndRotation(C.Position, M->GetComponentRotation() + C.Tourne * DeltaSeconds);
			}
			continue;
		}
		// au sol : on le ramasse en passant dessus
		if (bJoueur && FVector::DistSquared(Joueur, C.Position) < FMath::Square(180.f))
		{
			M->DestroyComponent();
			CadeauxTraineau.RemoveAt(i);
			DonnerXP(Reglages.XPCadeauTraineau, TEXT("Cadeau du traineau"));
			MessageNoel(FString::Printf(TEXT("CADEAU DU PERE NOEL !  +%d XP"), Reglages.XPCadeauTraineau), true, FColor(255, 215, 0), 3.f);
		}
	}
}

// ---------------------------------------------------------------- Buches et chocolat chaud

USceneComponent* AFetesChelles::FabriquerBuche(const FVector& Sol, float Lacet)
{
	USceneComponent* Racine = NouvelleRacine(FTransform(FRotator(0.f, Lacet, 0.f), Sol + FVector(0, 0, 55.f)));
	UMaterialInterface* MChoco = Couleur(Chocolat);
	UMaterialInterface* MBout = Couleur(FLinearColor(0.42f, 0.22f, 0.1f));
	UMaterialInterface* MSucre = Couleur(Blanc);
	UMaterialInterface* MHoux = Couleur(FLinearColor(0.02f, 0.3f, 0.05f));
	UMaterialInterface* MBaie = Couleur(FLinearColor(0.8f, 0.02f, 0.02f));
	UMaterialInterface* MHalo = Couleur(FLinearColor(1.f, 0.6f, 0.2f), 3.f, true);
	// la buche (couchee) et ses deux bouts plus clairs (les cernes du bois)
	Piece(Racine, Cylindre, MChoco, FVector::ZeroVector, FRotator(90.f, 0, 0), FVector(0.32f, 0.32f, 0.78f));
	Piece(Racine, Cylindre, MBout, FVector(39.5f, 0, 0), FRotator(90.f, 0, 0), FVector(0.29f, 0.29f, 0.02f));
	Piece(Racine, Cylindre, MBout, FVector(-39.5f, 0, 0), FRotator(90.f, 0, 0), FVector(0.29f, 0.29f, 0.02f));
	Piece(Racine, Cylindre, MChoco, FVector(14.f, 0, 17.f), FRotator::ZeroRotator, FVector(0.13f, 0.13f, 0.16f));
	// sucre glace + houx
	Piece(Racine, Sphere, MSucre, FVector(-8.f, 0, 13.f), FRotator::ZeroRotator, FVector(0.6f, 0.26f, 0.08f));
	Piece(Racine, Sphere, MHoux, FVector(-14.f, 5.f, 18.f), FRotator(0, 30.f, 0), FVector(0.1f, 0.05f, 0.025f));
	Piece(Racine, Sphere, MHoux, FVector(-14.f, -5.f, 18.f), FRotator(0, -30.f, 0), FVector(0.1f, 0.05f, 0.025f));
	Piece(Racine, Sphere, MBaie, FVector(-11.f, 0, 20.f), FRotator::ZeroRotator, FVector(0.04f));
	Piece(Racine, Sphere, MBaie, FVector(-15.f, 2.f, 21.f), FRotator::ZeroRotator, FVector(0.04f));
	// halo dore au sol : on voit de loin que c'est un bonus
	Piece(Racine, Cylindre, MHalo, FVector(0, 0, -53.f), FRotator::ZeroRotator, FVector(0.8f, 0.8f, 0.01f));
	return Racine;
}

USceneComponent* AFetesChelles::FabriquerDistributeur(const FVector& Sol, float Lacet)
{
	USceneComponent* Racine = NouvelleRacine(FTransform(FRotator(0.f, Lacet, 0.f), Sol));
	UMaterialInterface* MRouge = Couleur(Rouge);
	UMaterialInterface* MBlanc = Couleur(Blanc);
	UMaterialInterface* MNoir = Couleur(FLinearColor(0.02f, 0.02f, 0.02f));
	UMaterialInterface* MEcran = Couleur(FLinearColor(1.f, 0.42f, 0.1f), 4.f, true);
	UMaterialInterface* MChoco = Couleur(Chocolat);
	// la machine (face avant = +X)
	Piece(Racine, Cube, MRouge, FVector(0, 0, 95.f), FRotator::ZeroRotator, FVector(0.8f, 0.75f, 1.9f));
	Piece(Racine, Cube, MBlanc, FVector(0, 0, 193.f), FRotator::ZeroRotator, FVector(0.86f, 0.8f, 0.08f));
	Piece(Racine, Cube, MBlanc, FVector(0, 0, 3.f), FRotator::ZeroRotator, FVector(0.84f, 0.79f, 0.06f));
	Piece(Racine, Cube, MEcran, FVector(40.5f, 0, 128.f), FRotator::ZeroRotator, FVector(0.02f, 0.58f, 0.55f));
	Piece(Racine, Cube, MNoir, FVector(40.5f, 0, 68.f), FRotator::ZeroRotator, FVector(0.03f, 0.32f, 0.3f));
	Piece(Racine, Cube, MBlanc, FVector(44.f, 0, 54.f), FRotator::ZeroRotator, FVector(0.1f, 0.3f, 0.02f));
	// le gobelet de chocolat chaud et ses marshmallows
	const FVector Tasse(44.f, 0, 56.f);
	if (UStaticMesh* Gobelet = ChargerNoel<UStaticMesh>(TEXT("/Game/ChristmasHoliday/Meshes/SM_Cup01a")))
	{
		const float E = EchellePour(Gobelet, 14.f);
		const FBoxSphereBounds B = Gobelet->GetBounds();
		Piece(Racine, Gobelet, nullptr, Tasse + FVector(0, 0, (B.BoxExtent.Z - B.Origin.Z) * E), FRotator::ZeroRotator, FVector(E));
	}
	else
	{
		Piece(Racine, Cylindre, MBlanc, Tasse + FVector(0, 0, 6.f), FRotator::ZeroRotator, FVector(0.09f, 0.09f, 0.12f));
	}
	Piece(Racine, Cylindre, MChoco, Tasse + FVector(0, 0, 12.5f), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 0.01f));
	Piece(Racine, Cube, MBlanc, Tasse + FVector(1.f, 2.f, 14.f), FRotator(0, 20.f, 10.f), FVector(0.03f));
	Piece(Racine, Cube, MBlanc, Tasse + FVector(-2.f, -2.f, 14.f), FRotator(10.f, 50.f, 0), FVector(0.03f));
	Piece(Racine, Cube, MBlanc, Tasse + FVector(2.f, -3.f, 14.5f), FRotator(0, 5.f, 20.f), FVector(0.028f));
	// sucre d'orge sur le cote
	if (UStaticMesh* Sucre = ChargerNoel<UStaticMesh>(TEXT("/Game/ChristmasHoliday/Meshes/SM_CandyCane01")))
	{
		Piece(Racine, Sucre, nullptr, FVector(0, 41.f, 150.f), FRotator(0, 90.f, 0), FVector(EchellePour(Sucre, 60.f)));
	}
	// l'enseigne
	const TCHAR* Lignes[2] = { TEXT("CHOCOLAT CHAUD"), TEXT("+ MARSHMALLOWS") };
	for (int32 i = 0; i < 2; ++i)
	{
		UTextRenderComponent* Texte = NewObject<UTextRenderComponent>(this);
		Texte->SetupAttachment(Racine);
		Texte->SetRelativeLocation(FVector(41.5f, 0, i == 0 ? 172.f : 156.f));
		Texte->SetText(FText::FromString(Lignes[i]));
		Texte->SetHorizontalAlignment(EHTA_Center);
		Texte->SetVerticalAlignment(EVRTA_TextCenter);
		Texte->SetWorldSize(i == 0 ? 10.5f : 8.f);
		Texte->SetTextRenderColor(i == 0 ? FColor::White : FColor(255, 220, 150));
		Texte->SetCastShadow(false);
		Texte->RegisterComponent();
		Crees.Add(Texte);
	}
	return Racine;
}

void AFetesChelles::PoserBuchesEtDistributeurs()
{
	bBonusPoses = true;
	const FDateTime Aujourdhui = FDateTime::Now();
	FRandomStream Hasard(77500 + Aujourdhui.GetDayOfYear() * 13); // nouvelles places chaque jour, les memes pour tous
	const FVector Centre = Depart();
	const float Rayon = Reglages.RayonNoel * 100.f;
	TArray<FVector> Prises;
	auto Libre = [&Prises](const FVector& P, float Ecart)
	{
		for (const FVector& Q : Prises)
		{
			if (FVector::Dist2D(P, Q) < Ecart)
			{
				return false;
			}
		}
		return true;
	};

	// --- buches : d'abord au pied des sapins, puis dans le quartier
	int32 NbBuches = 0;
	TArray<FVector> Pieds = PiedsDesSapins;
	for (int32 i = 0; i < Pieds.Num() && NbBuches < Reglages.Buches; ++i)
	{
		for (int32 Essai = 0; Essai < 8; ++Essai)
		{
			const float A = Hasard.FRandRange(0.f, 2.f * PI);
			const FVector XY = Pieds[i] + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Hasard.FRandRange(220.f, 320.f);
			FVector Sol;
			if (TrouverSol(XY + FVector(0, 0, 200.f), Sol, false) && Libre(Sol, 500.f) && PlaceLibre(Sol, 50.f, 80.f))
			{
				FBonusNoel B;
				B.Racine = FabriquerBuche(Sol, Hasard.FRandRange(0.f, 360.f));
				B.Position = Sol;
				B.BaseZ = Sol.Z + 55.f;
				B.Lacet = Hasard.FRandRange(0.f, 360.f);
				B.Phase = Hasard.FRandRange(0.f, 6.f);
				BonusNoel.Add(B);
				Prises.Add(Sol);
				++NbBuches;
				break;
			}
		}
	}
	for (int32 Essai = 0; Essai < Reglages.Buches * 60 && NbBuches < Reglages.Buches; ++Essai)
	{
		const float A = Hasard.FRandRange(0.f, 2.f * PI);
		const float D = Rayon * FMath::Sqrt(Hasard.FRand());
		FVector Sol;
		if (!TrouverSol(Centre + FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f), Sol, false) || !Libre(Sol, 2500.f) || !PlaceLibre(Sol, 60.f, 80.f))
		{
			continue;
		}
		FBonusNoel B;
		B.Racine = FabriquerBuche(Sol, Hasard.FRandRange(0.f, 360.f));
		B.Position = Sol;
		B.BaseZ = Sol.Z + 55.f;
		B.Lacet = Hasard.FRandRange(0.f, 360.f);
		B.Phase = Hasard.FRandRange(0.f, 6.f);
		BonusNoel.Add(B);
		Prises.Add(Sol);
		++NbBuches;
	}

	// --- distributeurs de chocolat chaud : a cote des arrets de bus (navettes), sinon dans le quartier
	TArray<AActor*> Arrets;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->GetClass()->GetName().Contains(TEXT("Arret_Bus")) && !It->ActorHasTag(TEXT("NavetteDesactive")))
		{
			Arrets.Add(*It);
		}
	}
	// les plus proches du depart d'abord (la ou sont les joueurs)
	Arrets.Sort([&Centre](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Centre) < FVector::DistSquared(B.GetActorLocation(), Centre);
	});
	int32 NbDistributeurs = 0;
	auto Poser = [&](const FVector& Sol, float Lacet)
	{
		FBonusNoel B;
		B.Racine = FabriquerDistributeur(Sol, Lacet);
		B.Position = Sol + FRotator(0.f, Lacet, 0.f).Vector() * 60.f; // on se sert devant la machine
		B.BaseZ = Sol.Z;
		B.Lacet = Lacet;
		B.bDistributeur = true;
		if (USceneComponent* R = B.Racine.Get())
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetMobility(EComponentMobility::Movable);
			L->SetupAttachment(R);
			L->SetRelativeLocation(FVector(90.f, 0, 150.f));
			L->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
			L->SetIntensity(1500.f);
			L->SetAttenuationRadius(450.f);
			L->SetCastShadows(false);
			L->SetVisibility(false);
			L->RegisterComponent();
			Crees.Add(L);
			B.Lumiere = L;
		}
		BonusNoel.Add(B);
		Prises.Add(Sol);
		++NbDistributeurs;
	};
	for (AActor* Arret : Arrets)
	{
		if (NbDistributeurs >= Reglages.Distributeurs)
		{
			break;
		}
		const FVector Lieu = Arret->GetActorLocation();
		if (!Libre(Lieu, 4000.f))
		{
			continue;
		}
		for (int32 Essai = 0; Essai < 8; ++Essai)
		{
			const float A = Essai * 45.f + Arret->GetActorRotation().Yaw;
			const FVector XY = Lieu + FRotator(0.f, A, 0.f).Vector() * 320.f;
			FVector Sol;
			if (TrouverSol(XY + FVector(0, 0, 300.f), Sol, false) && FMath::Abs(Sol.Z - Lieu.Z) < 150.f && PlaceLibre(Sol, 60.f, 200.f))
			{
				// face a l'arret, la ou les gens attendent
				Poser(Sol, (Lieu - Sol).Rotation().Yaw);
				break;
			}
		}
	}
	for (int32 Essai = 0; Essai < Reglages.Distributeurs * 80 && NbDistributeurs < Reglages.Distributeurs; ++Essai)
	{
		const float A = Hasard.FRandRange(0.f, 2.f * PI);
		const float D = Rayon * FMath::Sqrt(Hasard.FRand());
		FVector Sol;
		if (!TrouverSol(Centre + FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f), Sol, false) || !Libre(Sol, 4000.f) || !PlaceLibre(Sol, 70.f, 200.f))
		{
			continue;
		}
		Poser(Sol, (Centre - Sol).Rotation().Yaw);
	}
	MessageNoel(FString::Printf(TEXT("Noel : %d buche(s) de Noel et %d distributeur(s) de chocolat chaud poses (%d arret(s) de bus trouves)."),
		NbBuches, NbDistributeurs, Arrets.Num()));
}

void AFetesChelles::AnimerBonus(float DeltaSeconds, const FVector& Joueur, bool bJoueur)
{
	const float Maintenant = Temps;
	const bool bNuit = NuitLisse > 0.5f;
	for (FBonusNoel& B : BonusNoel)
	{
		USceneComponent* R = B.Racine.Get();
		if (!R)
		{
			continue;
		}
		const float Dist2 = FVector::DistSquared2D(Joueur, B.Position);
		const bool bProche = Dist2 < FMath::Square(6000.f);
		if (B.bDistributeur)
		{
			if (UPointLightComponent* L = B.Lumiere.Get())
			{
				const bool bAllume = bNuit && bProche;
				if (L->IsVisible() != bAllume)
				{
					L->SetVisibility(bAllume);
				}
			}
			if (bJoueur && Dist2 < FMath::Square(170.f) && FMath::Abs(Joueur.Z - B.BaseZ) < 250.f && Maintenant >= B.ProchainUsage)
			{
				float Vie = 0.f, VieMax = 100.f;
				if (VieDuJoueur(Vie, VieMax) && Vie >= VieMax)
				{
					if (Maintenant >= ProchainMessageViePleine)
					{
						ProchainMessageViePleine = Maintenant + 6.f;
						MessageNoel(TEXT("Chocolat chaud : votre vie est deja pleine, revenez quand vous serez blesse !"), true, FColor(255, 200, 140), 3.f);
					}
					continue;
				}
				B.ProchainUsage = Maintenant + Reglages.AttenteChocolat;
				if (AFetesRelais* MonR = MonRelais())
				{
					MonR->DerniereVieRendue = -1.f;
					MonR->ServeurBonus(EBonusFete::Chocolat);
				}
				else if (GetNetMode() != NM_Client)
				{
					const float Rendu = AFetesRelais::Soigner(UGameplayStatics::GetPlayerPawn(this, 0), Reglages.VieChocolat);
					MessageNoel(FString::Printf(TEXT("CHOCOLAT CHAUD AUX MARSHMALLOWS !  +%.0f VIE"), Rendu), true, FColor(255, 170, 90), 3.f);
				}
			}
			continue;
		}

		// buche : cachee le temps de repousser
		const bool bDisponible = Maintenant >= B.ProchainUsage;
		if (R->IsVisible() != bDisponible)
		{
			R->SetVisibility(bDisponible, true);
		}
		if (!bDisponible)
		{
			continue;
		}
		if (bProche)
		{
			// elle tourne doucement et flotte (seulement si on est assez pres pour la voir)
			const float Z = B.BaseZ + 8.f * FMath::Sin(Temps * 2.f + B.Phase);
			R->SetWorldLocationAndRotation(FVector(B.Position.X, B.Position.Y, Z), FRotator(0.f, B.Lacet + Temps * 40.f, 0.f));
		}
		if (bJoueur && Dist2 < FMath::Square(160.f) && FMath::Abs(Joueur.Z - B.BaseZ) < 250.f)
		{
			float Vie = 0.f, VieMax = 100.f;
			if (VieDuJoueur(Vie, VieMax) && Vie >= VieMax)
			{
				if (Maintenant >= ProchainMessageViePleine)
				{
					ProchainMessageViePleine = Maintenant + 6.f;
					MessageNoel(TEXT("Buche de Noel : votre vie est deja pleine, gardez-la pour plus tard !"), true, FColor(255, 200, 140), 3.f);
				}
				continue;
			}
			B.ProchainUsage = Maintenant + Reglages.ReapparitionBuche;
			if (AFetesRelais* MonR = MonRelais())
			{
				MonR->DerniereVieRendue = -1.f;
				MonR->ServeurBonus(EBonusFete::Buche);
			}
			else if (GetNetMode() != NM_Client)
			{
				const float Rendu = AFetesRelais::Soigner(UGameplayStatics::GetPlayerPawn(this, 0), Reglages.VieBuche);
				MessageNoel(FString::Printf(TEXT("BUCHE DE NOEL !  +%.0f VIE"), Rendu), true, FColor(255, 140, 60), 3.f);
			}
		}
	}

	// reponse du serveur : combien de vie a ete rendue
	if (Relais && Relais->DerniereVieRendue >= 0.f)
	{
		const float Rendu = Relais->DerniereVieRendue;
		Relais->DerniereVieRendue = -1.f;
		if (Rendu > 0.f)
		{
			MessageNoel(Relais->DernierType == EBonusFete::Buche
				? FString::Printf(TEXT("BUCHE DE NOEL !  +%.0f VIE"), Rendu)
				: FString::Printf(TEXT("CHOCOLAT CHAUD AUX MARSHMALLOWS !  +%.0f VIE"), Rendu),
				true, FColor(255, 150, 70), 3.f);
		}
	}
}

// ---------------------------------------------------------------- Musique

void AFetesChelles::JouerMusiqueNoel()
{
	if (Reglages.MusiquesNoel.Num() == 0)
	{
		return;
	}
	if (!MusiqueNoel)
	{
		MusiqueNoel = NewObject<UAudioComponent>(this);
		MusiqueNoel->SetupAttachment(RootComponent);
		MusiqueNoel->bAllowSpatialization = false;
		MusiqueNoel->bIsUISound = false;
		MusiqueNoel->bAutoActivate = false;
		MusiqueNoel->RegisterComponent();
		MusiqueNoel->OnAudioFinished.AddDynamic(this, &AFetesChelles::MusiqueNoelFinie);
		Crees.Add(MusiqueNoel);
	}
	for (int32 Essai = 0; Essai < Reglages.MusiquesNoel.Num(); ++Essai)
	{
		const int32 i = (MorceauNoel + Essai) % Reglages.MusiquesNoel.Num();
		if (USoundBase* Son = ChargerNoel<USoundBase>(Reglages.MusiquesNoel[i]))
		{
			MorceauNoel = i;
			MusiqueNoel->SetSound(Son);
			MusiqueNoel->SetVolumeMultiplier(Reglages.VolumeMusiqueNoel);
			MusiqueNoel->Play();
			MusiqueNoel->SetPaused(bMusiqueCoupee);
			MessageNoel(TEXT("Musique de Noel : ") + FPaths::GetBaseFilename(Reglages.MusiquesNoel[i]));
			return;
		}
	}
	MessageNoel(TEXT("Aucune musique de Noel trouvee (MusiquesNoel= dans Fetes.txt) : lancez Tools\\Fetes\\INSTALLER_NOEL_FETES.bat"));
}

void AFetesChelles::MusiqueNoelFinie()
{
	if (FeteEnCours != EFeteChelles::Noel)
	{
		return;
	}
	++MorceauNoel;
	JouerMusiqueNoel();
}

void AFetesChelles::BasculerMusique()
{
	bMusiqueCoupee = !bMusiqueCoupee;
	if (MusiqueNoel)
	{
		MusiqueNoel->SetPaused(bMusiqueCoupee);
	}
	MessageNoel(bMusiqueCoupee ? TEXT("Musique de Noel coupee (N pour la remettre)") : TEXT("Musique de Noel remise"), true, FColor(200, 230, 255), 2.f);
}

// ---------------------------------------------------------------- Chaque image

void AFetesChelles::AnimerNoel(float DeltaSeconds)
{
	// sapins : ChellesMeteo les pose au debut de la partie (et la console Chelles.Meteo PoserSapin plus tard)
	if (Temps >= ProchaineDecoration)
	{
		++EssaisDecoration;
		ProchaineDecoration = Temps + (EssaisDecoration < 20 ? 3.f : 30.f);
		DecorerSapins();
		if (EssaisDecoration == 8 && SapinsDecores.Num() == 0 && Reglages.SapinsSecours > 0)
		{
			PoserSapinsSecours();
		}
	}
	if (!bBonusPoses && Temps > 9.f)
	{
		PoserBuchesEtDistributeurs();
	}

	// nuit ? (heure du ciel de ChellesMeteo) : regarde toutes les 2 secondes, change en douceur
	if (FMath::Fmod(Temps, 2.f) < DeltaSeconds)
	{
		NuitVoulue = EstNuit() ? 1.f : 0.f;
	}
	NuitLisse = FMath::FInterpConstantTo(NuitLisse, NuitVoulue, DeltaSeconds, 0.1f);
	if (CielNoel)
	{
		const float Sombre = 1.f - 0.5f * Reglages.AssombrirCiel;
		const FLinearColor T = FMath::Lerp(Reglages.TeinteCiel, Reglages.TeinteCielNuit, NuitLisse) * Sombre;
		CielNoel->Settings.SceneColorTint = FLinearColor(T.R, T.G, T.B, 1.f);
	}

	// les boules scintillent : groupes A et B a tour de role, chaque couleur a son rythme
	const int32 NbCouleurs = Reglages.CouleursBoules.Num();
	if (MateriauLumiere && Reglages.Scintillement > 0.f)
	{
		for (int32 c = 0; c < NbCouleurs; ++c)
		{
			for (int32 g = 0; g < 2; ++g)
			{
				UMaterialInstanceDynamic* Mid = MateriauxBoules.IsValidIndex(c * 2 + g) ? MateriauxBoules[c * 2 + g] : nullptr;
				if (Mid)
				{
					const float Onde = FMath::Sin(2.f * PI * (Temps * 0.8f * Reglages.Scintillement + c / float(NbCouleurs)) + g * PI);
					Mid->SetScalarParameterValue(TEXT("Force"), Reglages.ForceBoules * (0.25f + 0.75f * FMath::Max(0.f, Onde)));
				}
			}
		}
	}

	FVector Joueur = FVector::ZeroVector;
	bool bJoueur = false;
	if (APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Joueur = P->GetActorLocation();
		bJoueur = true;
	}
	AnimerTraineau(DeltaSeconds);
	AnimerCadeaux(DeltaSeconds, Joueur, bJoueur);
	AnimerBonus(DeltaSeconds, Joueur, bJoueur);

	// touche N = couper / remettre la musique (comme la musique du jeu)
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PC->WasInputKeyJustPressed(EKeys::N))
		{
			BasculerMusique();
		}
	}
}
