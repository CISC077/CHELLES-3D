// CHELLES 3D - Caisses "BONUS SURVIE" (modele SM_box) dispersees sur la carte (30/11/2026) - UE 4.27
#include "CaisseSurvie.h"
#include "ArsenalChelles.h"
#include "CaisseMunitions.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

// ---------------------------------------------------------------------------
//  Reglages (Plugins\ChellesArmes\CaissesSurvie.txt)
// ---------------------------------------------------------------------------
FString FReglagesCaissesSurvie::Chemin()
{
	return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesArmes"), TEXT("CaissesSurvie.txt"));
}

const FReglagesCaissesSurvie& FReglagesCaissesSurvie::Lire(bool bRelire)
{
	static FReglagesCaissesSurvie R;
	static bool bLu = false;
	if (bLu && !bRelire)
	{
		return R;
	}
	bLu = true;
	R = FReglagesCaissesSurvie();
	R.Interdits = { TEXT("road"), TEXT("route"), TEXT("asphalt"), TEXT("chaussee"), TEXT("highway"), TEXT("street_tile"), TEXT("crosswalk"), TEXT("water") };
	FString Contenu;
	if (!FFileHelper::LoadFileToString(Contenu, *Chemin()))
	{
		UE_LOG(LogTemp, Log, TEXT("[CaissesSurvie] %s introuvable : reglages par defaut."), *Chemin());
		return R;
	}
	TArray<FString> Lignes;
	Contenu.ParseIntoArrayLines(Lignes);
	for (FString Ligne : Lignes)
	{
		Ligne.TrimStartAndEndInline();
		FString Cle, Valeur;
		if (Ligne.StartsWith(TEXT("#")) || !Ligne.Split(TEXT("="), &Cle, &Valeur))
		{
			continue;
		}
		Cle.TrimStartAndEndInline();
		Valeur.TrimStartAndEndInline();
		const bool bOui = Valeur.StartsWith(TEXT("O"), ESearchCase::IgnoreCase) || Valeur == TEXT("1");
		auto Est = [&Cle](const TCHAR* Nom) { return Cle.Equals(Nom, ESearchCase::IgnoreCase); };
		if (Est(TEXT("CaissesSurvie")))        { R.bActif = bOui; }
		else if (Est(TEXT("Nombre")))          { R.Nombre = FMath::Clamp(FCString::Atoi(*Valeur), 0, 150); }
		else if (Est(TEXT("Attente")))         { R.Attente = FMath::Max(5.f, FCString::Atof(*Valeur)); }
		else if (Est(TEXT("Bouger")))          { R.bBouger = bOui; }
		else if (Est(TEXT("Rayon")))           { R.Rayon = FMath::Max(0.f, FCString::Atof(*Valeur) * 100.f); }
		else if (Est(TEXT("Ecart")))           { R.Ecart = FMath::Max(0.f, FCString::Atof(*Valeur) * 100.f); }
		else if (Est(TEXT("EcartMunitions")))  { R.EcartMunitions = FMath::Max(0.f, FCString::Atof(*Valeur) * 100.f); }
		else if (Est(TEXT("HauteurMax")))      { R.HauteurMax = FMath::Max(100.f, FCString::Atof(*Valeur) * 100.f); }
		else if (Est(TEXT("PourcentMurs")))    { R.PourcentMurs = FMath::Clamp(FCString::Atoi(*Valeur), 0, 100); }
		else if (Est(TEXT("Modele")))          { R.Modele = Valeur; }
		else if (Est(TEXT("Taille")))          { R.Taille = FMath::Max(0.f, FCString::Atof(*Valeur)); }
		else if (Est(TEXT("Lumiere")))         { R.bLumiere = bOui; }
		else if (Est(TEXT("Vie")))             { R.bVie = bOui; }
		else if (Est(TEXT("Munitions")))       { R.bMunitions = bOui; }
		else if (Est(TEXT("Bouclier")))        { R.Bouclier = FMath::Max(0, FCString::Atoi(*Valeur)); }
		else if (Est(TEXT("KitsSurvie")))      { R.KitsSurvie = FMath::Max(0, FCString::Atoi(*Valeur)); }
		else if (Est(TEXT("XP")))              { R.XP = FMath::Max(0, FCString::Atoi(*Valeur)); }
		else if (Est(TEXT("Flammes")))         { R.Flammes = FMath::Max(0, FCString::Atoi(*Valeur)); }
		else if (Est(TEXT("Mitrailleuse")))    { R.Mitrailleuse = FMath::Max(0, FCString::Atoi(*Valeur)); }
		else if (Est(TEXT("Son")))             { R.Son = Valeur; }
		else if (Est(TEXT("Interdits")))
		{
			R.Interdits.Reset();
			TArray<FString> Mots;
			Valeur.ParseIntoArray(Mots, TEXT(","), true);
			for (FString M : Mots)
			{
				M.TrimStartAndEndInline();
				if (!M.IsEmpty())
				{
					R.Interdits.Add(M.ToLower());
				}
			}
		}
		else if (Est(TEXT("Place")))
		{
			TArray<FString> XYZ;
			Valeur.ParseIntoArray(XYZ, TEXT(","), true);
			if (XYZ.Num() >= 3)
			{
				R.Places.Add(FVector(FCString::Atof(*XYZ[0]), FCString::Atof(*XYZ[1]), FCString::Atof(*XYZ[2])));
			}
		}
	}
	return R;
}

// ---------------------------------------------------------------------------
//  Petits outils par nom (aucun Blueprint modifie)
// ---------------------------------------------------------------------------
namespace
{
	FNumericProperty* SurvieNombre(const UObject* Objet, std::initializer_list<const TCHAR*> Noms)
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

	double SurvieLire(FNumericProperty* P, const UObject* Objet)
	{
		const void* Valeur = P->ContainerPtrToValuePtr<void>(Objet);
		return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(Valeur) : double(P->GetSignedIntPropertyValue(Valeur));
	}

	void SurvieEcrire(FNumericProperty* P, UObject* Objet, double Nouveau)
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

	bool SurvieSoigner(APawn* Pion)
	{
		FNumericProperty* Vie = SurvieNombre(Pion, { TEXT("HealthCurrent"), TEXT("Health"), TEXT("CurrentHealth"), TEXT("Vie"), TEXT("HP") });
		if (!Vie)
		{
			return false;
		}
		FNumericProperty* Max = SurvieNombre(Pion, { TEXT("HealthMax"), TEXT("MaxHealth"), TEXT("Max Health"), TEXT("MaxHP"), TEXT("DefaultHealth"), TEXT("VieMax") });
		const double Actuelle = SurvieLire(Vie, Pion);
		const double Plein = Max ? SurvieLire(Max, Pion) : FMath::Max(100.0, Actuelle);
		if (Actuelle <= 0.0 || Actuelle >= Plein - 0.5)
		{
			return false; // a terre / mort, ou deja plein
		}
		SurvieEcrire(Vie, Pion, Plein);
		return true;
	}

	bool SurvieProteger(APawn* Pion, int32 Quantite)
	{
		if (Quantite <= 0)
		{
			return false;
		}
		FNumericProperty* B = SurvieNombre(Pion, { TEXT("ArmorCurrent"), TEXT("Armor"), TEXT("ShieldCurrent"), TEXT("Shield"), TEXT("CurrentShield"), TEXT("CurrentArmor"), TEXT("Bouclier") });
		if (!B)
		{
			return false; // le personnage n'a pas de bouclier
		}
		FNumericProperty* Max = SurvieNombre(Pion, { TEXT("ArmorMax"), TEXT("MaxArmor"), TEXT("ShieldMax"), TEXT("MaxShield"), TEXT("BouclierMax") });
		const double Avant = SurvieLire(B, Pion);
		double Apres = Avant + Quantite;
		if (Max && SurvieLire(Max, Pion) > 0.0)
		{
			Apres = FMath::Min(Apres, SurvieLire(Max, Pion));
		}
		if (Apres <= Avant)
		{
			return false;
		}
		SurvieEcrire(B, Pion, Apres);
		return true;
	}

	void SurvieAjouterArsenal(APawn* Pion, const TCHAR* Propriete, int32 Quantite)
	{
		APlayerController* PC = Pion ? Cast<APlayerController>(Pion->GetController()) : nullptr;
		UWorld* W = Pion ? Pion->GetWorld() : nullptr;
		if (!PC || !W || Quantite <= 0)
		{
			return;
		}
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (It->GetOwner() == PC && It->GetClass()->GetName() == TEXT("ArsenalRelais"))
			{
				if (FIntProperty* P = FindFProperty<FIntProperty>(It->GetClass(), FName(Propriete)))
				{
					P->SetPropertyValue_InContainer(*It, P->GetPropertyValue_InContainer(*It) + Quantite);
					It->ForceNetUpdate();
				}
				return;
			}
		}
	}

	/** Appelle une fonction d'un autre plugin par son nom (sans dependance). Renvoie true si trouvee. */
	bool SurvieAppelerParNom(UWorld* W, const TCHAR* Classe, const TCHAR* Fonction, TFunctionRef<void(UFunction*, uint8*)> Remplir)
	{
		if (!W)
		{
			return false;
		}
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (It->GetClass()->GetName() != Classe)
			{
				continue;
			}
			UFunction* F = It->FindFunction(Fonction);
			if (!F || F->ParmsSize <= 0)
			{
				return false;
			}
			uint8* Params = (uint8*)FMemory_Alloca(F->ParmsSize);
			FMemory::Memzero(Params, F->ParmsSize);
			for (TFieldIterator<FProperty> P(F); P && P->HasAnyPropertyFlags(CPF_Parm); ++P)
			{
				P->InitializeValue_InContainer(Params);
			}
			Remplir(F, Params);
			It->ProcessEvent(F, Params);
			for (TFieldIterator<FProperty> P(F); P && P->HasAnyPropertyFlags(CPF_Parm); ++P)
			{
				P->DestroyValue_InContainer(Params);
			}
			return true;
		}
		return false;
	}

	bool SurvieEstJoueur(const APawn* Pion)
	{
		return Pion && Pion->GetPlayerState() && !Pion->GetPlayerState()->IsABot();
	}

	UStaticMesh* SurvieModeleCaisse()
	{
		static TWeakObjectPtr<UStaticMesh> Cache;
		static FString CheminCache;
		const FString& Chemin = FReglagesCaissesSurvie::Lire().Modele;
		if (Chemin.IsEmpty())
		{
			return nullptr;
		}
		if (Cache.IsValid() && CheminCache == Chemin)
		{
			return Cache.Get();
		}
		CheminCache = Chemin;
		Cache = LoadObject<UStaticMesh>(nullptr, *Chemin);
		if (!Cache.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("[CaissesSurvie] Modele introuvable : %s (caisse en bois a la place)."), *Chemin);
		}
		return Cache.Get();
	}

	/** Le sol touche est-il une route (ou de l'eau) ? On regarde les noms de l'objet, du modele et de la matiere. */
	bool SurvieSolInterdit(const FHitResult& Sol)
	{
		const TArray<FString>& Mots = FReglagesCaissesSurvie::Lire().Interdits;
		if (Mots.Num() == 0)
		{
			return false;
		}
		TArray<FString> Noms;
		if (AActor* A = Sol.GetActor())
		{
			Noms.Add(A->GetName());
			Noms.Add(A->GetClass()->GetName());
		}
		if (UPrimitiveComponent* C = Sol.GetComponent())
		{
			Noms.Add(C->GetName());
			if (UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(C))
			{
				if (SM->GetStaticMesh())
				{
					Noms.Add(SM->GetStaticMesh()->GetName());
				}
			}
			int32 Section = 0;
			UMaterialInterface* Matiere = Sol.FaceIndex >= 0 ? C->GetMaterialFromCollisionFaceIndex(Sol.FaceIndex, Section) : nullptr;
			if (!Matiere && C->GetNumMaterials() == 1)
			{
				Matiere = C->GetMaterial(0);
			}
			if (Matiere)
			{
				Noms.Add(Matiere->GetName());
			}
		}
		for (const FString& Nom : Noms)
		{
			const FString Bas = Nom.ToLower();
			for (const FString& Mot : Mots)
			{
				if (Bas.Contains(Mot))
				{
					return true;
				}
			}
		}
		return false;
	}
}

// ---------------------------------------------------------------------------
//  Une caisse
// ---------------------------------------------------------------------------
ACaisseSurvie::ACaisseSurvie()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);
	NetCullDistanceSquared = FMath::Square(20000.f); // vue a 200 m

	Zone = CreateDefaultSubobject<USphereComponent>(TEXT("Zone"));
	Zone->InitSphereRadius(110.f);
	Zone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Zone->SetGenerateOverlapEvents(true);
	RootComponent = Zone;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Bois(TEXT("/Game/StarterContent/Materials/M_Wood_Pine.M_Wood_Pine"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Couleur(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Caisse = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Caisse"));
	Caisse->SetupAttachment(Zone);
	Caisse->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Caisse->SetCollisionResponseToAllChannels(ECR_Ignore);
	Caisse->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Caisse->SetGenerateOverlapEvents(false);
	Caisse->SetCastShadow(false);
	Caisse->SetRelativeLocation(FVector(0.f, 0.f, -20.f));
	Caisse->SetRelativeScale3D(FVector(0.8f));
	if (Cube.Succeeded())
	{
		Caisse->SetStaticMesh(Cube.Object);
	}
	if (Bois.Succeeded())
	{
		Caisse->SetMaterial(0, Bois.Object);
	}

	Bande = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bande"));
	Bande->SetupAttachment(Caisse);
	Bande->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bande->SetCastShadow(false);
	Bande->SetRelativeScale3D(FVector(1.02f, 1.02f, 0.25f));
	if (Cube.Succeeded())
	{
		Bande->SetStaticMesh(Cube.Object);
	}
	if (Couleur.Succeeded())
	{
		Bande->SetMaterial(0, Couleur.Object);
	}

	Texte = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Texte"));
	Texte->SetupAttachment(Zone);
	Texte->SetHorizontalAlignment(EHTA_Center);
	Texte->SetVerticalAlignment(EVRTA_TextCenter);
	Texte->SetWorldSize(16.f);
	Texte->SetTextRenderColor(FColor(60, 255, 110));
	Texte->SetText(FText::FromString(TEXT("BONUS SURVIE")));

	Texte2 = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Texte2"));
	Texte2->SetupAttachment(Zone);
	Texte2->SetHorizontalAlignment(EHTA_Center);
	Texte2->SetVerticalAlignment(EVRTA_TextCenter);
	Texte2->SetWorldSize(16.f);
	Texte2->SetTextRenderColor(FColor(60, 255, 110));
	Texte2->SetText(FText::FromString(TEXT("BONUS SURVIE")));

	Lumiere = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lumiere"));
	Lumiere->SetupAttachment(Zone);
	Lumiere->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	Lumiere->SetIntensity(1500.f);
	Lumiere->SetAttenuationRadius(320.f);
	Lumiere->SetLightColor(FLinearColor(0.2f, 1.f, 0.35f));
	Lumiere->SetCastShadows(false);
	Lumiere->MaxDrawDistance = 6000.f;
}

void ACaisseSurvie::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACaisseSurvie, bVide);
}

void ACaisseSurvie::BeginPlay()
{
	Super::BeginPlay();
	Habiller();
	Zone->OnComponentBeginOverlap.AddDynamic(this, &ACaisseSurvie::AuContact);
	MontrerEtat();
}

void ACaisseSurvie::Habiller()
{
	// Le centre de l'acteur est 60 cm au-dessus du sol : on pose le bas de la caisse sur le sol.
	const FReglagesCaissesSurvie& R = FReglagesCaissesSurvie::Lire();
	float Haut = 60.f; // hauteur de la caisse (cm)
	if (UStaticMesh* M = SurvieModeleCaisse())
	{
		const FBox Boite = M->GetBoundingBox();
		const FVector Dim = Boite.GetSize();
		const float Plus = FMath::Max3(Dim.X, Dim.Y, Dim.Z);
		const float Echelle = (R.Taille > 0.f && Plus > 1.f) ? R.Taille / Plus : 1.f;
		Caisse->SetStaticMesh(M);
		Caisse->EmptyOverrideMaterials();
		Caisse->SetRelativeScale3D(FVector(Echelle));
		Caisse->SetRelativeLocation(FVector(0.f, 0.f, -60.f - Boite.Min.Z * Echelle));
		Bande->SetVisibility(false);
		Bande->SetHiddenInGame(true);
		Haut = Dim.Z * Echelle;
	}
	else
	{
		// Pas de SM_box : caisse en bois avec une bande verte
		const float Echelle = FMath::Max(R.Taille, 30.f) / 100.f;
		Caisse->SetRelativeScale3D(FVector(Echelle));
		Caisse->SetRelativeLocation(FVector(0.f, 0.f, -60.f + 50.f * Echelle));
		if (UMaterialInstanceDynamic* Vert = Bande->CreateAndSetMaterialInstanceDynamic(0))
		{
			Vert->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.1f, 0.9f, 0.25f));
		}
		Haut = 100.f * Echelle;
	}
	// Le texte flotte au-dessus de la caisse, lisible des deux cotes
	const float ZTexte = -60.f + Haut + 22.f;
	Texte->SetRelativeLocation(FVector(0.f, 0.f, ZTexte));
	Texte->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
	Texte2->SetRelativeLocation(FVector(0.f, 0.f, ZTexte));
	Texte2->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	Lumiere->SetRelativeLocation(FVector(0.f, 0.f, -60.f + Haut + 40.f));
}

FString ACaisseSurvie::Donner(APawn* Pion, bool bServeur)
{
	const FReglagesCaissesSurvie& R = FReglagesCaissesSurvie::Lire();
	TArray<FString> Gains;
	if (R.bVie && SurvieSoigner(Pion))
	{
		Gains.Add(TEXT("VIE AU MAX"));
	}
	if (SurvieProteger(Pion, R.Bouclier))
	{
		Gains.Add(FString::Printf(TEXT("BOUCLIER +%d"), R.Bouclier));
	}
	if (R.bMunitions)
	{
		const int32 N = ACaisseMunitions::RemplirArmes(Pion);
		if (bServeur)
		{
			SurvieAjouterArsenal(Pion, TEXT("ChargeFlammes"), R.Flammes);
			SurvieAjouterArsenal(Pion, TEXT("ChargeMitrailleuse"), R.Mitrailleuse);
		}
		if (N > 0 || R.Flammes > 0 || R.Mitrailleuse > 0)
		{
			Gains.Add(TEXT("MUNITIONS"));
		}
	}
	// Kit de survie du PvP (plugin ChellesPvP) : decide par le serveur
	if (bServeur && R.KitsSurvie > 0)
	{
		const int32 Kits = R.KitsSurvie;
		const bool bPvP = SurvieAppelerParNom(GetWorld(), TEXT("PvPChelles"), TEXT("AjouterKitsSurvie"), [Pion, Kits](UFunction* F, uint8* Params)
		{
			if (FObjectPropertyBase* PJ = CastField<FObjectPropertyBase>(F->FindPropertyByName(TEXT("Joueur"))))
			{
				PJ->SetObjectPropertyValue_InContainer(Params, Pion);
			}
			if (FIntProperty* PN = CastField<FIntProperty>(F->FindPropertyByName(TEXT("Nombre"))))
			{
				PN->SetPropertyValue_InContainer(Params, Kits);
			}
		});
		if (bPvP)
		{
			Gains.Add(FString::Printf(TEXT("+%d KIT DE SURVIE"), Kits));
		}
	}
	// XP : comptee sur la machine du joueur (plugin ChellesPouvoirs)
	if (R.XP > 0 && Pion->IsLocallyControlled())
	{
		const int32 XP = R.XP;
		if (SurvieAppelerParNom(GetWorld(), TEXT("PouvoirsChelles"), TEXT("GagnerXPBonus"), [XP](UFunction* F, uint8* Params)
		{
			if (FIntProperty* PQ = CastField<FIntProperty>(F->FindPropertyByName(TEXT("Quantite"))))
			{
				PQ->SetPropertyValue_InContainer(Params, XP);
			}
			if (FStrProperty* PR = CastField<FStrProperty>(F->FindPropertyByName(TEXT("Raison"))))
			{
				PR->SetPropertyValue_InContainer(Params, FString(TEXT("caisse bonus survie")));
			}
		}))
		{
			Gains.Add(FString::Printf(TEXT("+%d XP"), XP));
		}
	}
	Pion->ForceNetUpdate();
	return Gains.Num() > 0 ? FString::Join(Gains, TEXT("   ")) : FString(TEXT("DEJA AU MAX"));
}

void ACaisseSurvie::AuContact(UPrimitiveComponent* Composant, AActor* Autre, UPrimitiveComponent* AutreComposant, int32 Index, bool bBalayage, const FHitResult& Impact)
{
	APawn* Pion = Cast<APawn>(Autre);
	if (bVide || !SurvieEstJoueur(Pion))
	{
		return;
	}
	const FReglagesCaissesSurvie& R = FReglagesCaissesSurvie::Lire();
	if (HasAuthority())
	{
		// Serveur / hote / solo : il decide pour tout le monde
		const FString Gains = Donner(Pion, true);
		bVide = true;
		MontrerEtat();
		ForceNetUpdate();
		UE_LOG(LogTemp, Log, TEXT("[CaissesSurvie] %s : %s prend le bonus (%s)."), *GetName(), *Pion->GetName(), *Gains);
		if (Pion->IsLocallyControlled())
		{
			Aviser(FString::Printf(TEXT("BONUS SURVIE !   %s"), *Gains));
		}
		// Cachee pendant l'attente : on la deplace tout de suite (les joueurs ne voient rien bouger)
		if (R.bBouger && !bFixe)
		{
			FVector Nouveau;
			if (ACaissesSurvieGestion::TrouverEndroit(GetWorld(), Nouveau, this))
			{
				SetActorLocation(Nouveau + FVector(0.f, 0.f, 60.f));
				SetActorRotation(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));
			}
		}
		GetWorldTimerManager().SetTimer(Minuteur, this, &ACaisseSurvie::Revenir, R.Attente, false);
	}
	else if (Pion->IsLocallyControlled())
	{
		// Client : copie locale tout de suite (compteurs a jour) + XP sur sa machine
		const FString Gains = Donner(Pion, false);
		Aviser(FString::Printf(TEXT("BONUS SURVIE !   %s"), *Gains));
	}
}

void ACaisseSurvie::Revenir()
{
	bVide = false;
	MontrerEtat();
	ForceNetUpdate();
	TArray<AActor*> Dessus;
	Zone->GetOverlappingActors(Dessus, APawn::StaticClass());
	for (AActor* A : Dessus)
	{
		if (!bVide)
		{
			AuContact(Zone, A, nullptr, 0, false, FHitResult());
		}
	}
}

void ACaisseSurvie::OnRep_Vide()
{
	MontrerEtat();
}

void ACaisseSurvie::MontrerEtat()
{
	const bool bVisible = !bVide;
	const FReglagesCaissesSurvie& R = FReglagesCaissesSurvie::Lire();
	Caisse->SetVisibility(bVisible, false);
	Bande->SetVisibility(bVisible && SurvieModeleCaisse() == nullptr);
	Texte->SetVisibility(bVisible);
	Texte2->SetVisibility(bVisible);
	Lumiere->SetVisibility(bVisible && R.bLumiere);
	if (bVide && !R.Son.IsEmpty() && GetNetMode() != NM_DedicatedServer)
	{
		if (USoundBase* Son = LoadObject<USoundBase>(nullptr, *R.Son))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Son, GetActorLocation());
		}
	}
}

void ACaisseSurvie::Aviser(const FString& Message) const
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	for (TActorIterator<AArsenalChelles> It(W); It; ++It)
	{
		It->AvisLocal(Message);
		return;
	}
}

// ---------------------------------------------------------------------------
//  Recherche d'un bon endroit (serveur)
// ---------------------------------------------------------------------------
namespace
{
	struct FSurvieDeparts
	{
		FVector Centre = FVector::ZeroVector;
		float ZMoyen = 0.f;
		bool bTrouve = false;
	};

	FSurvieDeparts SurvieLireDeparts(UWorld* W)
	{
		FSurvieDeparts D;
		int32 N = 0;
		for (TActorIterator<APlayerStart> It(W); It; ++It)
		{
			D.Centre += It->GetActorLocation();
			++N;
		}
		if (N > 0)
		{
			D.Centre /= N;
			D.bTrouve = true;
		}
		else if (APlayerController* PC = W->GetFirstPlayerController())
		{
			if (PC->GetPawn())
			{
				D.Centre = PC->GetPawn()->GetActorLocation();
				D.bTrouve = true;
			}
		}
		D.ZMoyen = D.Centre.Z;
		return D;
	}

	/** Pose au sol sous un point. Refuse pentes, routes et eau. */
	bool SurvieSolSous(UWorld* W, const FVector& Point, FVector& Sol, const FCollisionQueryParams& Params)
	{
		FHitResult Impact;
		if (!W->LineTraceSingleByChannel(Impact, Point + FVector(0.f, 0.f, 200.f), Point - FVector(0.f, 0.f, 500.f), ECC_Visibility, Params))
		{
			return false;
		}
		if (Impact.ImpactNormal.Z < 0.85f || SurvieSolInterdit(Impact))
		{
			return false;
		}
		Sol = Impact.ImpactPoint;
		return true;
	}

	/** Cherche un mur (objet haut d'au moins 3 m) a moins de 6 m et se colle a 90 cm devant lui. */
	bool SurvieVersUnMur(UWorld* W, FVector& Lieu, const FCollisionQueryParams& Params)
	{
		const FVector Depart = Lieu + FVector(0.f, 0.f, 100.f);
		float Meilleur = TNumericLimits<float>::Max();
		FHitResult Choisi;
		const float Decalage = FMath::FRandRange(0.f, 30.f);
		for (int32 i = 0; i < 12; ++i)
		{
			const FVector Dir = FRotator(0.f, Decalage + i * 30.f, 0.f).Vector();
			FHitResult Impact;
			if (W->LineTraceSingleByChannel(Impact, Depart, Depart + Dir * 600.f, ECC_Visibility, Params)
				&& FMath::Abs(Impact.ImpactNormal.Z) < 0.3f
				&& Impact.GetComponent() && Impact.GetComponent()->Bounds.BoxExtent.Z * 2.f >= 300.f
				&& Impact.Distance < Meilleur)
			{
				Meilleur = Impact.Distance;
				Choisi = Impact;
			}
		}
		if (Meilleur == TNumericLimits<float>::Max())
		{
			return false;
		}
		const FVector Normale = FVector(Choisi.ImpactNormal.X, Choisi.ImpactNormal.Y, 0.f).GetSafeNormal();
		FVector Sol;
		if (!SurvieSolSous(W, Choisi.ImpactPoint + Normale * 90.f - FVector(0.f, 0.f, 100.f), Sol, Params))
		{
			return false;
		}
		Lieu = Sol;
		return true;
	}

	/** Place libre : rien dans la caisse, pas de plafond juste au-dessus, loin des autres caisses. */
	bool SurviePlaceLibre(UWorld* W, const FVector& Sol, float ZMoyen, const AActor* Ignorer, const FCollisionQueryParams& Params)
	{
		const FReglagesCaissesSurvie& R = FReglagesCaissesSurvie::Lire();
		if (Sol.Z > ZMoyen + R.HauteurMax)
		{
			return false; // toit
		}
		FCollisionObjectQueryParams Objets;
		Objets.AddObjectTypesToQuery(ECC_WorldStatic);
		Objets.AddObjectTypesToQuery(ECC_WorldDynamic);
		if (W->OverlapAnyTestByObjectType(Sol + FVector(0.f, 0.f, 62.f), FQuat::Identity, Objets, FCollisionShape::MakeSphere(45.f), Params))
		{
			return false; // dans un mur, un banc, une voiture...
		}
		FHitResult Plafond;
		if (W->LineTraceSingleByChannel(Plafond, Sol + FVector(0.f, 0.f, 120.f), Sol + FVector(0.f, 0.f, 600.f), ECC_Visibility, Params))
		{
			return false; // a l'interieur d'un batiment
		}
		for (TActorIterator<ACaisseSurvie> It(W); It; ++It)
		{
			if (*It != Ignorer && FVector::DistSquared2D(It->GetActorLocation(), Sol) < FMath::Square(R.Ecart))
			{
				return false;
			}
		}
		for (TActorIterator<ACaisseMunitions> It(W); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Sol) < FMath::Square(R.EcartMunitions))
			{
				return false;
			}
		}
		return true;
	}
}

bool ACaissesSurvieGestion::TrouverEndroit(UWorld* W, FVector& Sortie, const AActor* Ignorer)
{
	if (!W)
	{
		return false;
	}
	const FReglagesCaissesSurvie& R = FReglagesCaissesSurvie::Lire();
	const FSurvieDeparts D = SurvieLireDeparts(W);
	if (!D.bTrouve)
	{
		return false;
	}
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CaissesSurvie), true); // trace complexe : matiere du sol
	Params.bReturnFaceIndex = true;
	if (Ignorer)
	{
		Params.AddIgnoredActor(Ignorer);
	}
	const float RayonSansNav = R.Rayon > 0.f ? R.Rayon : 40000.f;
	for (int32 t = 0; t < 60; ++t)
	{
		FVector Lieu;
		bool bOk = false;
		if (Nav)
		{
			FNavLocation Point;
			bOk = R.Rayon > 0.f ? Nav->GetRandomPointInNavigableRadius(D.Centre, R.Rayon, Point) : Nav->GetRandomPoint(Point);
			Lieu = Point.Location;
		}
		if (!bOk)
		{
			// Sans NavMesh : point au hasard puis le sol en dessous
			const FVector2D Hasard = FMath::RandPointInCircle(RayonSansNav);
			const FVector Haut = D.Centre + FVector(Hasard.X, Hasard.Y, 5000.f);
			FHitResult Sol;
			if (!W->LineTraceSingleByChannel(Sol, Haut, Haut - FVector(0.f, 0.f, 12000.f), ECC_Visibility, Params))
			{
				continue;
			}
			Lieu = Sol.ImpactPoint;
		}
		FVector Sol;
		if (!SurvieSolSous(W, Lieu, Sol, Params))
		{
			continue;
		}
		// La plupart des caisses au pied des murs (trottoirs), les autres dans les parcs / places
		const bool bVeutMur = FMath::RandRange(0, 99) < R.PourcentMurs;
		if (bVeutMur && !SurvieVersUnMur(W, Sol, Params) && t < 40)
		{
			continue;
		}
		if (!SurviePlaceLibre(W, Sol, D.ZMoyen, Ignorer, Params))
		{
			continue;
		}
		Sortie = Sol;
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------
//  Pose des caisses (serveur)
// ---------------------------------------------------------------------------
ACaissesSurvieGestion::ACaissesSurvieGestion()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f;
	SetReplicates(false);
}

void ACaissesSurvieGestion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W || bPosees || W->GetTimeSeconds() < ProchainEssai)
	{
		return;
	}
	bPosees = true;
	if (Poser() == 0 && FReglagesCaissesSurvie::Lire().bActif && ++Essais < 12)
	{
		bPosees = false; // NavMesh pas encore pret : nouvel essai
		ProchainEssai = W->GetTimeSeconds() + 5.f;
	}
}

int32 ACaissesSurvieGestion::Poser()
{
	UWorld* W = GetWorld();
	const FReglagesCaissesSurvie& R = FReglagesCaissesSurvie::Lire();
	if (!W || !R.bActif)
	{
		return 0;
	}
	int32 Deja = 0;
	for (TActorIterator<ACaisseSurvie> It(W); It; ++It)
	{
		++Deja;
	}
	if (Deja > 0)
	{
		return Deja;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 1) Places choisies a la main (Place=X,Y,Z)
	int32 Fixes = 0;
	for (const FVector& P : R.Places)
	{
		if (ACaisseSurvie* C = W->SpawnActor<ACaisseSurvie>(ACaisseSurvie::StaticClass(), P + FVector(0.f, 0.f, 60.f), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Spawn))
		{
			C->bFixe = true;
			++Fixes;
		}
	}
	// 2) Le reste au hasard, un peu partout
	int32 Hasard = 0;
	const double Debut = FPlatformTime::Seconds();
	for (int32 i = 0; i < R.Nombre; ++i)
	{
		FVector Sol;
		if (!TrouverEndroit(W, Sol))
		{
			continue;
		}
		if (W->SpawnActor<ACaisseSurvie>(ACaisseSurvie::StaticClass(), Sol + FVector(0.f, 0.f, 60.f), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Spawn))
		{
			++Hasard;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[CaissesSurvie] %d caisse(s) BONUS SURVIE posee(s) : %d au hasard + %d a la main (%.0f ms, modele %s)."),
		Hasard + Fixes, Hasard, Fixes, (FPlatformTime::Seconds() - Debut) * 1000.0, SurvieModeleCaisse() ? *R.Modele : TEXT("caisse en bois"));
	return Hasard + Fixes;
}

void ACaissesSurvieGestion::Commande(const TArray<FString>& Arguments)
{
	const FString Quoi = Arguments.Num() > 0 ? Arguments[0] : TEXT("Nombre");
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	if (Quoi.Equals(TEXT("Relire"), ESearchCase::IgnoreCase) || Quoi.Equals(TEXT("Reposer"), ESearchCase::IgnoreCase))
	{
		FReglagesCaissesSurvie::Lire(true);
		if (Quoi.Equals(TEXT("Reposer"), ESearchCase::IgnoreCase))
		{
			for (TActorIterator<ACaisseSurvie> It(W); It; ++It)
			{
				It->Destroy();
			}
			Poser();
		}
		return;
	}
	if (Quoi.Equals(TEXT("Ici"), ESearchCase::IgnoreCase))
	{
		// Pose une caisse aux pieds du joueur et la garde pour les prochaines parties
		APlayerController* PC = W->GetFirstPlayerController();
		APawn* Pion = PC ? PC->GetPawn() : nullptr;
		if (!Pion)
		{
			return;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CaissesSurvieIci), false, Pion);
		FHitResult Sol;
		FVector Lieu = Pion->GetActorLocation() + Pion->GetActorForwardVector() * 150.f;
		if (W->LineTraceSingleByChannel(Sol, Lieu + FVector(0.f, 0.f, 100.f), Lieu - FVector(0.f, 0.f, 500.f), ECC_Visibility, Params))
		{
			Lieu = Sol.ImpactPoint;
		}
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ACaisseSurvie* C = W->SpawnActor<ACaisseSurvie>(ACaisseSurvie::StaticClass(), Lieu + FVector(0.f, 0.f, 60.f), FRotator(0.f, Pion->GetActorRotation().Yaw, 0.f), Spawn))
		{
			C->bFixe = true;
		}
		const FString Ligne = FString::Printf(TEXT("\r\nPlace=%.0f,%.0f,%.0f"), Lieu.X, Lieu.Y, Lieu.Z);
		if (FPaths::FileExists(FReglagesCaissesSurvie::Chemin())
			&& FFileHelper::SaveStringToFile(Ligne, *FReglagesCaissesSurvie::Chemin(), FFileHelper::EEncodingOptions::ForceAnsi, &IFileManager::Get(), FILEWRITE_Append))
		{
			UE_LOG(LogTemp, Log, TEXT("[CaissesSurvie] Caisse posee ici et gardee dans CaissesSurvie.txt :%s"), *Ligne);
		}
		else
		{
			UE_LOG(LogTemp, Log, TEXT("[CaissesSurvie] Caisse posee ici. A copier dans CaissesSurvie.txt :%s"), *Ligne);
		}
		return;
	}
	int32 N = 0;
	for (TActorIterator<ACaisseSurvie> It(W); It; ++It)
	{
		++N;
		if (Quoi.Equals(TEXT("Liste"), ESearchCase::IgnoreCase))
		{
			const FVector L = It->GetActorLocation();
			UE_LOG(LogTemp, Log, TEXT("[CaissesSurvie]   %s : %.0f, %.0f, %.0f%s"), *It->GetName(), L.X, L.Y, L.Z - 60.f, It->bFixe ? TEXT(" (a la main)") : TEXT(""));
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[CaissesSurvie] %d caisse(s) BONUS SURVIE dans la carte."), N);
}
