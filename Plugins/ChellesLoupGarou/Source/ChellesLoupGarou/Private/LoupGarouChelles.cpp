// CHELLES 3D - Le LOUP-GAROU (demande de Rachid, 29/11/2026)
//
// Regles :
//   - il rode la nuit, a partir de 22 h (heure du jeu : plugin ChellesMeteo, sinon heure de Paris),
//     dans les forets (arbres serres) et les abris sombres, pres des joueurs ;
//   - les soirs de pleine lune (vraie lune du calendrier) il est plus grand, plus rapide, plus mechant ;
//   - il devore les passants / citoyens qu'il croise ;
//   - si un joueur le regarde plus de 3 secondes, il le poursuit et l'attaque ;
//   - il tue en 3 coups de griffes, ou en 1 croc ;
//   - s'il perd 50 % de sa vie, il s'enfuit tres vite pour ne pas mourir.
//
// Rien n'est ecrit dans les assets du projet : le corps et les animations sont ceux importes par
// Tools\LoupGarou\INSTALLER_LOUP_GAROU.bat dans /Game/Personnages/LoupGarou/Joueur.
// Serveur VPS : au plus 1 a 2 loups en meme temps, cerveau 10 fois par seconde, aucune animation calculee.
#include "LoupGarouChelles.h"

#include <initializer_list>

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundAttenuation.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "HurlementLoup.h"

#define DOSSIER_LOUP TEXT("/Game/Personnages/LoupGarou/Joueur")
#define CHEMIN_ENNEMI_MODELE TEXT("/Game/FPS_Game/Blueprints/Bonus/AI/AI_Soldier.AI_Soldier_C")
#define CHEMIN_SANG TEXT("/Game/FPS_Game/Particles/P_body_bullet_NoStop.P_body_bullet_NoStop")

static const FName MarqueLoup(TEXT("ChellesLoupGarou"));
static const FName MarqueVictime(TEXT("ChellesVictimeLoup"));
static const FName MarqueJoueurHorsJeu(TEXT("ChellesHorsJeu"));

// ===================================================================================
//  Petits outils
// ===================================================================================
namespace
{
	FString CheminReglages()
	{
		return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesLoupGarou"), TEXT("LoupGarou.txt"));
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
		TArray<FString> R;
		for (FString M : Morceaux)
		{
			M.TrimStartAndEndInline();
			if (!M.IsEmpty())
			{
				R.Add(M.ToLower());
			}
		}
		return R;
	}

	bool ContientUnMot(const FString& Nom, const TArray<FString>& Mots)
	{
		const FString Bas = Nom.ToLower();
		for (const FString& M : Mots)
		{
			if (Bas.Contains(M))
			{
				return true;
			}
		}
		return false;
	}

	bool LireNombre(UObject* Objet, std::initializer_list<const TCHAR*> Noms, float& Valeur)
	{
		if (!Objet)
		{
			return false;
		}
		for (const TCHAR* Nom : Noms)
		{
			FProperty* P = Objet->GetClass()->FindPropertyByName(FName(Nom));
			if (FFloatProperty* F = CastField<FFloatProperty>(P)) { Valeur = F->GetPropertyValue_InContainer(Objet); return true; }
			if (FDoubleProperty* D = CastField<FDoubleProperty>(P)) { Valeur = (float)D->GetPropertyValue_InContainer(Objet); return true; }
			if (FIntProperty* I = CastField<FIntProperty>(P)) { Valeur = (float)I->GetPropertyValue_InContainer(Objet); return true; }
		}
		return false;
	}

	bool LireBooleen(UObject* Objet, std::initializer_list<const TCHAR*> Noms, bool& Valeur)
	{
		if (!Objet)
		{
			return false;
		}
		for (const TCHAR* Nom : Noms)
		{
			if (FBoolProperty* B = CastField<FBoolProperty>(Objet->GetClass()->FindPropertyByName(FName(Nom))))
			{
				Valeur = B->GetPropertyValue_InContainer(Objet);
				return true;
			}
		}
		return false;
	}

	bool EstVivant(APawn* Joueur)
	{
		if (!IsValid(Joueur) || Joueur->Tags.Contains(MarqueJoueurHorsJeu))
		{
			return false;
		}
		bool bMort = false;
		if (LireBooleen(Joueur, { TEXT("IsDead"), TEXT("isDead"), TEXT("bIsDead"), TEXT("Dead") }, bMort) && bMort)
		{
			return false;
		}
		float Vie = 1.f;
		if (LireNombre(Joueur, { TEXT("HealthCurrent"), TEXT("Health") }, Vie) && Vie <= 0.f)
		{
			return false;
		}
		return true;
	}

	float VieMaxJoueur(APawn* Joueur)
	{
		float Max = 100.f;
		if (LireNombre(Joueur, { TEXT("HealthMax"), TEXT("MaxHealth") }, Max) && Max > 0.f)
		{
			return Max;
		}
		return 100.f;
	}

	/** Heure de Paris (heure d'ete automatique) quand le plugin meteo n'est pas la (ex. serveur VPS en UTC). */
	float HeureDeParis()
	{
		const FDateTime Utc = FDateTime::UtcNow();
		auto DernierDimanche = [](int32 Annee, int32 Mois)
		{
			int32 Jour = FDateTime::DaysInMonth(Annee, Mois);
			while (FDateTime(Annee, Mois, Jour).GetDayOfWeek() != EDayOfWeek::Sunday)
			{
				--Jour;
			}
			return FDateTime(Annee, Mois, Jour, 1);
		};
		const int32 A = Utc.GetYear();
		const bool bEte = Utc >= DernierDimanche(A, 3) && Utc < DernierDimanche(A, 10);
		const FDateTime Paris = Utc + FTimespan::FromHours(bEte ? 2.0 : 1.0);
		return Paris.GetHour() + Paris.GetMinute() / 60.f + Paris.GetSecond() / 3600.f;
	}

	/** Age de la lune en jours (0 = nouvelle lune, ~14,8 = pleine lune). */
	float AgeDeLaLune()
	{
		const double Jour = FDateTime::UtcNow().GetJulianDay();
		const double Synodique = 29.530588853;
		double Age = FMath::Fmod(Jour - 2451550.1, Synodique);
		if (Age < 0.0)
		{
			Age += Synodique;
		}
		return (float)Age;
	}

	/** Donne de l'XP au joueur de CE PC (plugin ChellesPouvoirs, appele par son nom). */
	void DonnerXP(UWorld* W, int32 Quantite, const FString& Raison)
	{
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
				PR->SetPropertyValue_InContainer(Params, Raison);
			}
			It->ProcessEvent(F, Params);
			for (TFieldIterator<FProperty> P(F); P && P->HasAnyPropertyFlags(CPF_Parm); ++P)
			{
				P->DestroyValue_InContainer(Params);
			}
			UE_LOG(LogTemp, Log, TEXT("[LoupGarou] +%d XP (%s)."), Quantite, *Raison);
			return;
		}
	}

	/** Grand message au milieu de l'ecran (Slate : marche aussi dans le jeu exporte). */
	void MessageEcran(UWorld* W, const FString& Texte, const FLinearColor& Couleur, float Duree)
	{
		if (!W || !GEngine || !GEngine->GameViewport || W->GetNetMode() == NM_DedicatedServer || !FSlateApplication::IsInitialized())
		{
			return;
		}
		UGameViewportClient* Vue = GEngine->GameViewport;
		TSharedRef<SWidget> Widget =
			SNew(SBox)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Top)
			.Padding(FMargin(0.f, 140.f, 0.f, 0.f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(Texte))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 30))
				.ColorAndOpacity(FSlateColor(Couleur))
				.ShadowOffset(FVector2D(2.f, 2.f))
				.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f))
				.Justification(ETextJustify::Center)
			];
		Vue->AddViewportWidgetContent(Widget, 60);
		TWeakObjectPtr<UGameViewportClient> VueFaible(Vue);
		TWeakPtr<SWidget> WidgetFaible = Widget;
		FTimerHandle Minuteur;
		W->GetTimerManager().SetTimer(Minuteur, FTimerDelegate::CreateLambda([VueFaible, WidgetFaible]()
		{
			TSharedPtr<SWidget> A = WidgetFaible.Pin();
			if (VueFaible.IsValid() && A.IsValid())
			{
				VueFaible->RemoveViewportWidgetContent(A.ToSharedRef());
			}
		}), FMath::Max(1.f, Duree), false);
	}

	const FLinearColor RougeSang(0.85f, 0.05f, 0.03f, 1.f);
	const FLinearColor Or(1.f, 0.78f, 0.15f, 1.f);
	const FLinearColor Lune(0.78f, 0.85f, 1.f, 1.f);

	enum EActionLoup : uint8
	{
		ActionAucune = 0,
		ActionGriffe,
		ActionCroc,
		ActionCri,
		ActionTouche,
		ActionManger,
		ActionVictoire,
		ActionHurlement,
		ActionGrogner
	};
}

// ===================================================================================
//  Reglages
// ===================================================================================
static void LireFichierReglages(FReglagesLoupGarou& R)
{
	R = FReglagesLoupGarou();
	R.MotsVictimes = Liste(TEXT("Passant,Citoyen,Pieton,PNJ,Civil"));
	R.MotsForet = Liste(TEXT("tree,arbre,pine,sapin,oak,chene,birch,bouleau,forest,foret,spruce,maple,beech,conifer,trunk,tronc,bush_big"));
	R.MotsAbri = Liste(TEXT("abri,shelter,shed,cabane,tunnel,garage,hangar,bus_stop,busstop,abribus,ruin,barn,grange,grotte,cave_,underpass"));

	TArray<FString> Lignes;
	const FString Chemin = CheminReglages();
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
	{
		UE_LOG(LogTemp, Log, TEXT("[LoupGarou] %s absent : reglages par defaut."), *Chemin);
		return;
	}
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
		const float N = FCString::Atof(*Valeur.Replace(TEXT(","), TEXT(".")));
		const bool bListe = Cle.StartsWith(TEXT("Mots"));
		if (!bListe && Valeur.Contains(TEXT(":")) && Cle.StartsWith(TEXT("Heure")))
		{
			// 22:30 -> 22.5
			FString H, M;
			Valeur.Split(TEXT(":"), &H, &M);
			const float NH = FCString::Atof(*H) + FCString::Atof(*M) / 60.f;
			if (Cle == TEXT("HeureDebut")) R.HeureDebut = FMath::Fmod(NH, 24.f);
			else if (Cle == TEXT("HeureFin")) R.HeureFin = FMath::Fmod(NH, 24.f);
			continue;
		}

		if (Cle == TEXT("Actif")) R.bActif = EstOui(Valeur);
		else if (Cle == TEXT("HeureDebut")) R.HeureDebut = FMath::Fmod(FMath::Max(0.f, N), 24.f);
		else if (Cle == TEXT("HeureFin")) R.HeureFin = FMath::Fmod(FMath::Max(0.f, N), 24.f);
		else if (Cle == TEXT("PleineLune")) R.PleineLune = Valeur;
		else if (Cle == TEXT("JoursAutourPleineLune")) R.JoursAutourPleineLune = FMath::Clamp(N, 0.f, 7.f);
		else if (Cle == TEXT("NombreLoups")) R.NombreLoups = FMath::Clamp((int32)N, 0, 6);
		else if (Cle == TEXT("NombreLoupsPleineLune")) R.NombreLoupsPleineLune = FMath::Clamp((int32)N, 0, 6);
		else if (Cle == TEXT("DistanceApparitionMinMetres")) R.DistanceApparitionMin = FMath::Clamp(N, 15.f, 1000.f);
		else if (Cle == TEXT("DistanceApparitionMaxMetres")) R.DistanceApparitionMax = FMath::Clamp(N, 20.f, 2000.f);
		else if (Cle == TEXT("DistanceDisparitionMetres")) R.DistanceDisparition = FMath::Clamp(N, 50.f, 5000.f);
		else if (Cle == TEXT("ReapparitionSecondes")) R.ReapparitionSecondes = FMath::Clamp(N, 5.f, 7200.f);
		else if (Cle == TEXT("TailleCm")) R.TailleCm = FMath::Clamp(N, 100.f, 600.f);
		else if (Cle == TEXT("TaillePleineLune")) R.TaillePleineLune = FMath::Clamp(N, 0.5f, 3.f);
		else if (Cle == TEXT("VitesseMarche")) R.VitesseMarche = FMath::Clamp(N, 50.f, 1500.f);
		else if (Cle == TEXT("VitesseCourse")) R.VitesseCourse = FMath::Clamp(N, 100.f, 3000.f);
		else if (Cle == TEXT("VitesseCoursePleineLune")) R.VitesseCoursePleineLune = FMath::Clamp(N, 100.f, 3000.f);
		else if (Cle == TEXT("VitesseFuite")) R.VitesseFuite = FMath::Clamp(N, 100.f, 3000.f);
		else if (Cle == TEXT("SecondesRegard")) R.SecondesRegard = FMath::Clamp(N, 0.2f, 60.f);
		else if (Cle == TEXT("SecondesRegardPleineLune")) R.SecondesRegardPleineLune = FMath::Clamp(N, 0.2f, 60.f);
		else if (Cle == TEXT("DistanceVueMetres")) R.DistanceVue = FMath::Clamp(N, 5.f, 500.f);
		else if (Cle == TEXT("DistanceSentirMetres")) R.DistanceSentir = FMath::Clamp(N, 0.f, 100.f);
		else if (Cle == TEXT("DistanceAbandonMetres")) R.DistanceAbandon = FMath::Clamp(N, 20.f, 2000.f);
		else if (Cle == TEXT("DegatsGriffePourcent")) R.DegatsGriffePourcent = FMath::Clamp(N, 0.f, 100.f);
		else if (Cle == TEXT("DegatsGriffePleineLunePourcent")) R.DegatsGriffePleineLune = FMath::Clamp(N, 0.f, 100.f);
		else if (Cle == TEXT("ChanceCrocPourcent")) R.ChanceCroc = FMath::Clamp(N, 0.f, 100.f);
		else if (Cle == TEXT("ChanceCrocPleineLunePourcent")) R.ChanceCrocPleineLune = FMath::Clamp(N, 0.f, 100.f);
		else if (Cle == TEXT("AttaqueToutesLesSecondes")) R.AttaqueToutesLes = FMath::Clamp(N, 0.3f, 10.f);
		else if (Cle == TEXT("AttaqueToutesLesSecondesPleineLune")) R.AttaqueToutesLesPleineLune = FMath::Clamp(N, 0.3f, 10.f);
		else if (Cle == TEXT("VieBalles")) R.VieBalles = FMath::Clamp((int32)N, 1, 10000);
		else if (Cle == TEXT("VieBallesPleineLune")) R.VieBallesPleineLune = FMath::Clamp((int32)N, 1, 10000);
		else if (Cle == TEXT("TeteVaut")) R.TeteVaut = FMath::Clamp((int32)N, 1, 1000);
		else if (Cle == TEXT("SeuilFuitePourcent")) R.SeuilFuitePourcent = FMath::Clamp(N, 0.f, 99.f);
		else if (Cle == TEXT("AttaquePassants")) R.bAttaquePassants = EstOui(Valeur);
		else if (Cle == TEXT("DistanceProieMetres")) R.DistanceProie = FMath::Clamp(N, 2.f, 300.f);
		else if (Cle == TEXT("VictimesMaxParNuit")) R.VictimesMaxParNuit = FMath::Clamp((int32)N, 0, 1000);
		else if (Cle == TEXT("MotsVictimes")) R.MotsVictimes = Liste(Valeur);
		else if (Cle == TEXT("MotsForet")) R.MotsForet = Liste(Valeur);
		else if (Cle == TEXT("MotsAbri")) R.MotsAbri = Liste(Valeur);
		else if (Cle == TEXT("ArbresPourForet")) R.ArbresPourForet = FMath::Clamp((int32)N, 1, 100);
		else if (Cle == TEXT("XPTue")) R.XPTue = FMath::Clamp((int32)N, 0, 100000);
		else if (Cle == TEXT("XPFuite")) R.XPFuite = FMath::Clamp((int32)N, 0, 100000);
		else if (Cle == TEXT("VolumeHurlement")) R.VolumeHurlement = FMath::Clamp(N, 0.f, 4.f);
		else if (Cle == TEXT("Messages")) R.bMessages = EstOui(Valeur);
		else if (Cle == TEXT("AnimationsSurPlace")) R.bBloquerAvance = EstOui(Valeur);
	}
	R.DistanceApparitionMax = FMath::Max(R.DistanceApparitionMax, R.DistanceApparitionMin + 10.f);
	UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Reglages lus dans %s"), *Chemin);
}

// ===================================================================================
//  ALoupGarou
// ===================================================================================
ALoupGarou::ALoupGarou(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	NetUpdateFrequency = 20.f;
	NetCullDistanceSquared = FMath::Square(25000.f);
	Tags.Add(MarqueLoup);

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->bOrientRotationToMovement = true;
		M->RotationRate = FRotator(0.f, 540.f, 0.f);
		M->MaxWalkSpeed = 170.f;
		M->JumpZVelocity = 520.f;
	}
	GetCapsuleComponent()->InitCapsuleSize(45.f, 107.f);

	if (USkeletalMeshComponent* Corps = GetMesh())
	{
		Corps->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Corps->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		Corps->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		Corps->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Corps->SetGenerateOverlapEvents(false);
	}
}

void ALoupGarou::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALoupGarou, Etat);
	DOREPLIFETIME(ALoupGarou, bPleineLune);
	DOREPLIFETIME(ALoupGarou, TailleCm);
	DOREPLIFETIME(ALoupGarou, bAvanceBloquee);
}

float ALoupGarou::Maintenant() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void ALoupGarou::BeginPlay()
{
	Super::BeginPlay();
	ChargerApparence();
}

void ALoupGarou::Preparer(const FReglagesLoupGarou& InReglages, bool bInPleineLune, const FVector& InRepaire, ALoupGarouChef* InChef)
{
	Reglages = InReglages;
	bPleineLune = bInPleineLune;
	TailleCm = Reglages.TailleCm * (bPleineLune ? Reglages.TaillePleineLune : 1.f);
	bAvanceBloquee = Reglages.bBloquerAvance;
	Repaire = InRepaire;
	Chef = InChef;
	VieMax = bPleineLune ? Reglages.VieBallesPleineLune : Reglages.VieBalles;
	Vie = VieMax;
	Etat = EEtatLoup::Roder;
	PauseJusqua = Maintenant() + 1.f;
	DernierePosition = GetActorLocation();
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->MaxWalkSpeed = Reglages.VitesseMarche;
	}
	bApparenceChargee = false;
	ChargerApparence();
	UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Un loup-garou sort %s(%d balles de vie) a %s."),
		bPleineLune ? TEXT("PLEINE LUNE ") : TEXT(""), VieMax, *GetActorLocation().ToCompactString());
}

void ALoupGarou::OnRep_Apparence()
{
	bApparenceChargee = false;
	ChargerApparence();
}

UAnimSequence* ALoupGarou::Anim(const TCHAR* Nom) const
{
	UAnimSequence* const* A = Anims.Find(FName(Nom));
	return A ? *A : nullptr;
}

void ALoupGarou::ChargerApparence()
{
	USkeletalMeshComponent* Corps = GetMesh();
	if (!Corps)
	{
		return;
	}
	USkeletalMesh* Peau = LoadObject<USkeletalMesh>(nullptr, DOSSIER_LOUP TEXT("/SK_LoupGarou.SK_LoupGarou"), nullptr, LOAD_NoWarn);
	if (!Peau)
	{
		static bool bDejaDit = false;
		if (!bDejaDit)
		{
			bDejaDit = true;
			UE_LOG(LogTemp, Warning, TEXT("[LoupGarou] Corps introuvable (%s/SK_LoupGarou) : lancez Tools\\LoupGarou\\INSTALLER_LOUP_GAROU.bat."), DOSSIER_LOUP);
		}
		return;
	}
	if (Corps->SkeletalMesh != Peau)
	{
		Corps->SetSkeletalMesh(Peau);
	}

	// Taille : le corps importe mesure "Hauteur" ; on veut TailleCm
	const float Hauteur = FMath::Max(10.f, Peau->GetImportedBounds().BoxExtent.Z * 2.f);
	const float Echelle = TailleCm / Hauteur;
	Corps->SetRelativeScale3D(FVector(Echelle));
	const float DemiHauteur = TailleCm * 0.5f;
	GetCapsuleComponent()->SetCapsuleSize(FMath::Max(30.f, TailleCm * 0.21f), DemiHauteur);
	// Les pieds du modele (bas de sa boite) poses en bas de la capsule
	const FBoxSphereBounds Boite = Peau->GetImportedBounds();
	const float Pieds = (Boite.Origin.Z - Boite.BoxExtent.Z) * Echelle;
	Corps->SetRelativeLocation(FVector(0.f, 0.f, -DemiHauteur - Pieds));

	// Memes collisions que les soldats ennemis de FPS_Game : les armes du jeu le touchent
	static bool bModeleLu = false;
	static FCollisionResponseContainer ReponsesCorps(ECR_Block);
	static FCollisionResponseContainer ReponsesCapsule(ECR_Block);
	static bool bModeleTrouve = false;
	if (!bModeleLu)
	{
		bModeleLu = true;
		if (UClass* Modele = LoadClass<ACharacter>(nullptr, CHEMIN_ENNEMI_MODELE, nullptr, LOAD_NoWarn))
		{
			if (const ACharacter* CDO = Cast<ACharacter>(Modele->GetDefaultObject()))
			{
				if (CDO->GetMesh())
				{
					ReponsesCorps = CDO->GetMesh()->GetCollisionResponseToChannels();
				}
				if (CDO->GetCapsuleComponent())
				{
					ReponsesCapsule = CDO->GetCapsuleComponent()->GetCollisionResponseToChannels();
				}
				bModeleTrouve = true;
			}
		}
	}
	if (bModeleTrouve)
	{
		for (int32 Canal = 0; Canal < (int32)ECC_MAX; ++Canal)
		{
			const ECollisionChannel C = (ECollisionChannel)Canal;
			Corps->SetCollisionResponseToChannel(C, ReponsesCorps.GetResponse(C));
			GetCapsuleComponent()->SetCollisionResponseToChannel(C, ReponsesCapsule.GetResponse(C));
		}
	}
	Corps->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Corps->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Corps->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// Animations (importees par l'installateur). Plusieurs noms possibles : la 1re trouvee est gardee.
	struct FChoix { const TCHAR* Cle; const TCHAR* Noms[3]; bool bSurPlace; };
	const FChoix Choix[] = {
		{ TEXT("Repos"), { TEXT("Repos"), TEXT("Repos2"), nullptr }, true },
		{ TEXT("Marche"), { TEXT("Marche"), TEXT("Marche2"), nullptr }, true },
		{ TEXT("Course"), { TEXT("Course"), TEXT("Course2"), TEXT("Course3") }, true },
		{ TEXT("Griffe"), { TEXT("Griffe"), TEXT("Coup"), TEXT("Attaque2") }, true },
		{ TEXT("Croc"), { TEXT("Croc"), TEXT("Griffe"), TEXT("Attaque2") }, false },
		{ TEXT("Cri"), { TEXT("Cri"), TEXT("Muscles"), nullptr }, true },
		{ TEXT("Touche"), { TEXT("Touche"), nullptr, nullptr }, false },
		{ TEXT("Mort"), { TEXT("Mort"), TEXT("Mort2"), nullptr }, false },
		{ TEXT("Manger"), { TEXT("Manger"), TEXT("Croc"), nullptr }, false },
		{ TEXT("Victoire"), { TEXT("Muscles"), TEXT("Cri"), nullptr }, true },
	};
	if (Anims.Num() == 0)
	{
		for (const FChoix& C : Choix)
		{
			for (const TCHAR* Nom : C.Noms)
			{
				if (!Nom)
				{
					break;
				}
				const FString Chemin = FString::Printf(TEXT("%s/Anims/A_LoupGarou_%s_Anim.A_LoupGarou_%s_Anim"), DOSSIER_LOUP, Nom, Nom);
				if (UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *Chemin, nullptr, LOAD_NoWarn))
				{
					Anims.Add(FName(C.Cle), A);
					break;
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[LoupGarou] %d animations trouvees sur 10."), Anims.Num());
	}
	// Animations Mixamo qui avancent toutes seules : on les garde sur place
	// (sinon le loup glisse puis revient en arriere a chaque boucle). AnimationsSurPlace=Non pour couper.
	for (const FChoix& C : Choix)
	{
		if (UAnimSequence* A = Anim(C.Cle))
		{
			if (C.bSurPlace)
			{
				A->bForceRootLock = bAvanceBloquee;
				A->RootMotionRootLock = ERootMotionRootLock::RefPose;
			}
		}
	}
	AnimEnCours = nullptr;
	bApparenceChargee = true;
}

void ALoupGarou::Jouer(UAnimSequence* A, bool bBoucle, float Vitesse)
{
	USkeletalMeshComponent* Corps = GetMesh();
	if (!A || !Corps || !Corps->SkeletalMesh)
	{
		return;
	}
	if (A == AnimEnCours && bBoucle)
	{
		Corps->SetPlayRate(Vitesse);
		return;
	}
	AnimEnCours = A;
	Corps->PlayAnimation(A, bBoucle);
	Corps->SetPlayRate(Vitesse);
}

void ALoupGarou::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		TickServeur(DeltaSeconds);
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		TickAffichage(DeltaSeconds);
	}
}

// ----------------------------------------------------------------- affichage
void ALoupGarou::TickAffichage(float Dt)
{
	if (!bApparenceChargee)
	{
		ChargerApparence();
		if (!bApparenceChargee)
		{
			return;
		}
	}
	USkeletalMeshComponent* Corps = GetMesh();
	if (!Corps)
	{
		return;
	}
	const float T = Maintenant();

	// De loin (plus de 40 m de la camera), animation 15 fois par seconde seulement
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			const bool bLoin = FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) > FMath::Square(4000.f);
			const float Voulu = bLoin ? 1.f / 15.f : 0.f;
			if (Corps->PrimaryComponentTick.TickInterval != Voulu)
			{
				Corps->SetComponentTickInterval(Voulu);
			}
		}
	}

	if (Etat == EEtatLoup::Mort)
	{
		if (!bMortJouee)
		{
			bMortJouee = true;
			Jouer(Anim(TEXT("Mort")), false);
		}
		return;
	}
	if (T < ActionJusqua)
	{
		return; // un coup, un croc, un cri... en cours
	}
	const float Vitesse = GetVelocity().Size2D();
	if (Vitesse > 330.f)
	{
		UAnimSequence* Course = Anim(TEXT("Course"));
		Jouer(Course ? Course : Anim(TEXT("Marche")), true, FMath::Clamp(Vitesse / 600.f, 0.8f, 1.5f));
	}
	else if (Vitesse > 25.f)
	{
		Jouer(Anim(TEXT("Marche")), true, FMath::Clamp(Vitesse / 170.f, 0.7f, 1.6f));
	}
	else
	{
		Jouer(Anim(TEXT("Repos")), true);
	}
}

void ALoupGarou::MulticastAction_Implementation(uint8 Action)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!bApparenceChargee)
	{
		ChargerApparence();
	}
	const TCHAR* Nom = nullptr;
	float Vitesse = 1.f;
	switch (Action)
	{
	case ActionGriffe: Nom = TEXT("Griffe"); Vitesse = bPleineLune ? 1.3f : 1.1f; break;
	case ActionCroc: Nom = TEXT("Croc"); Vitesse = 1.2f; break;
	case ActionCri: Nom = TEXT("Cri"); Hurler(1.f); break;
	case ActionTouche: Nom = TEXT("Touche"); Vitesse = 1.4f; break;
	case ActionManger: Nom = TEXT("Manger"); break;
	case ActionVictoire: Nom = TEXT("Victoire"); Hurler(0.9f); break;
	case ActionHurlement: Hurler(1.f); return;
	case ActionGrogner: Hurler(0.5f); return;
	default: return;
	}
	if (UAnimSequence* A = Anim(Nom))
	{
		Jouer(A, false, Vitesse);
		// Les longues animations Mixamo sont coupees : le loup reprend vite la course
		const float Max = (Action == ActionManger) ? 4.f : (Action == ActionCri || Action == ActionVictoire) ? 2.5f : 1.3f;
		ActionJusqua = Maintenant() + FMath::Min(A->GetPlayLength() / Vitesse, Max);
	}
}

void ALoupGarou::Hurler(float Hauteur)
{
	UWorld* W = GetWorld();
	if (!W || (HasAuthority() && Reglages.VolumeHurlement <= 0.f))
	{
		return;
	}
	UHurlementLoup* Son = NewObject<UHurlementLoup>(this);
	Son->Hauteur = Hauteur * (bPleineLune ? 0.92f : 1.f);
	Son->Longueur = Hauteur < 0.75f ? 1.3f : 3.2f;
	static USoundAttenuation* Portee = nullptr;
	if (!Portee)
	{
		Portee = NewObject<USoundAttenuation>(GetTransientPackage(), TEXT("PorteeHurlementLoup"));
		Portee->AddToRoot();
		Portee->Attenuation.bAttenuate = true;
		Portee->Attenuation.bSpatialize = true;
		Portee->Attenuation.AttenuationShapeExtents = FVector(800.f, 0.f, 0.f);
		Portee->Attenuation.FalloffDistance = 9000.f;
	}
	const float Volume = HasAuthority() ? Reglages.VolumeHurlement : 1.f;
	if (UAudioComponent* Lecteur = UGameplayStatics::SpawnSoundAtLocation(this, Son, GetActorLocation() + FVector(0.f, 0.f, TailleCm * 0.4f),
		FRotator::ZeroRotator, Volume, 1.f, 0.f, Portee))
	{
		TWeakObjectPtr<UAudioComponent> Faible(Lecteur);
		FTimerHandle Minuteur;
		W->GetTimerManager().SetTimer(Minuteur, FTimerDelegate::CreateLambda([Faible]()
		{
			if (Faible.IsValid())
			{
				Faible->Stop();
			}
		}), Son->Longueur + 0.3f, false);
	}
}

void ALoupGarou::MulticastSang_Implementation(FVector Lieu)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	static UParticleSystem* Sang = nullptr;
	static bool bSangCherche = false;
	if (!bSangCherche)
	{
		bSangCherche = true;
		Sang = LoadObject<UParticleSystem>(nullptr, CHEMIN_SANG, nullptr, LOAD_NoWarn);
		if (Sang)
		{
			Sang->AddToRoot(); // garde en memoire pour toute la partie
		}
	}
	if (Sang)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), Sang, Lieu, FRotator::ZeroRotator, FVector(0.8f), true);
	}
}

void ALoupGarou::MulticastDevorer_Implementation(FVector Lieu)
{
	// Les passants sont propres a chaque PC : chacun couche le sien le plus proche
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	ACharacter* Victime = nullptr;
	float Meilleure = FMath::Square(350.f);
	for (TActorIterator<ACharacter> It(W); It; ++It)
	{
		ACharacter* C = *It;
		if (!IsValid(C) || C == this || C->IsPlayerControlled() || C->Tags.Contains(MarqueVictime) || C->Tags.Contains(MarqueLoup))
		{
			continue;
		}
		if (!ContientUnMot(C->GetClass()->GetName(), Reglages.MotsVictimes.Num() ? Reglages.MotsVictimes : Liste(TEXT("Passant,Citoyen,Pieton,PNJ,Civil"))))
		{
			continue;
		}
		const float D = FVector::DistSquared(C->GetActorLocation(), Lieu);
		if (D < Meilleure)
		{
			Meilleure = D;
			Victime = C;
		}
	}
	if (!Victime)
	{
		return;
	}
	Victime->Tags.AddUnique(MarqueVictime);
	if (AController* IA = Victime->GetController())
	{
		if (!IA->IsA<APlayerController>())
		{
			IA->UnPossess();
			IA->Destroy();
		}
	}
	if (UCharacterMovementComponent* M = Victime->GetCharacterMovement())
	{
		M->StopMovementImmediately();
		M->DisableMovement();
	}
	Victime->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (USkeletalMeshComponent* Corps = Victime->GetMesh())
	{
		if (Corps->GetPhysicsAsset())
		{
			Corps->SetCollisionProfileName(TEXT("Ragdoll"));
			Corps->SetAllBodiesSimulatePhysics(true);
			Corps->SetSimulatePhysics(true);
			Corps->WakeAllRigidBodies();
		}
		else
		{
			// Pas de squelette physique : on le couche simplement au sol
			Corps->bPauseAnims = true;
			Corps->SetWorldRotation(FRotator(0.f, Victime->GetActorRotation().Yaw, 90.f));
		}
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		MulticastSang_Implementation(Victime->GetActorLocation());
	}
	Victime->SetLifeSpan(20.f);
}

void ALoupGarou::MulticastMort_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	bMortJouee = false;
	Etat = EEtatLoup::Mort;
	Hurler(0.7f);
}

void ALoupGarou::MulticastMessage_Implementation(APlayerState* Pour, const FString& Texte, FLinearColor Couleur, int32 XP)
{
	UWorld* W = GetWorld();
	if (!W || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	APlayerController* Moi = W->GetFirstPlayerController();
	if (Pour && (!Moi || Moi->PlayerState != Pour))
	{
		return; // ce message est pour un autre joueur
	}
	if (XP > 0)
	{
		DonnerXP(W, XP, TEXT("Loup-garou"));
	}
	AfficherMessage(Texte, Couleur, 3.5f);
}

void ALoupGarou::AfficherMessage(const FString& Texte, FLinearColor Couleur, float Duree)
{
	MessageEcran(GetWorld(), Texte, Couleur, Duree);
}

// ----------------------------------------------------------------- serveur
void ALoupGarou::TickServeur(float Dt)
{
	if (Etat == EEtatLoup::Mort || bParti)
	{
		return;
	}
	// Le cerveau reflechit 10 fois par seconde (le deplacement, lui, reste fluide)
	Accumule += Dt;
	if (Accumule < 0.1f)
	{
		// la course continue entre deux reflexions
		if (Etat == EEtatLoup::Poursuite || Etat == EEtatLoup::Chasse || Etat == EEtatLoup::Fuite || (Etat == EEtatLoup::Roder && Maintenant() >= PauseJusqua))
		{
			if (Maintenant() >= ActionJusquaServeur && !ButRoder.IsZero())
			{
				FVector Dir = ButRoder - GetActorLocation();
				Dir.Z = 0.f;
				if (Dir.SizeSquared() > 100.f * 100.f || Etat != EEtatLoup::Roder)
				{
					if (Maintenant() < ContournerJusqua)
					{
						Dir = Dir.RotateAngleAxis(70.f * CoteContournement, FVector::UpVector);
					}
					AddMovementInput(Dir.GetSafeNormal(), 1.f);
				}
			}
		}
		return;
	}
	const float Pas = Accumule;
	Accumule = 0.f;
	const float T = Maintenant();

	// Coup en cours : les degats tombent au milieu de l'animation
	if (CoupPrevuA > 0.f && T >= CoupPrevuA)
	{
		CoupPrevuA = -1.f;
		FrapperMaintenant();
		if (Etat == EEtatLoup::Mort || bParti || !IsValid(this))
		{
			return;
		}
	}

	// Loin de tous les joueurs depuis 20 s : il retourne dans l'ombre (un autre viendra plus pres)
	{
		float Plus = TNumericLimits<float>::Max();
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr)
			{
				Plus = FMath::Min(Plus, FVector::DistSquared(P->GetActorLocation(), GetActorLocation()));
			}
		}
		if (Plus > FMath::Square(Reglages.DistanceDisparition * 100.f))
		{
			CibleLoinDepuis += Pas;
			if (CibleLoinDepuis > 20.f && Etat != EEtatLoup::Poursuite)
			{
				Partir();
				return;
			}
		}
		else if (Etat != EEtatLoup::Poursuite)
		{
			CibleLoinDepuis = 0.f;
		}
	}

	switch (Etat)
	{
	case EEtatLoup::Roder:     Roder(Pas); break;
	case EEtatLoup::Guetter:   Guetter(Pas); break;
	case EEtatLoup::Chasse:    Chasser(Pas); break;
	case EEtatLoup::Poursuite: Poursuivre(Pas); break;
	case EEtatLoup::Fuite:     Fuir(Pas); break;
	default: break;
	}
}

void ALoupGarou::CourirVers(const FVector& But, float Vitesse, float Dt)
{
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->MaxWalkSpeed = Vitesse;
	}
	ButRoder = But; // suivi entre deux reflexions (voir TickServeur)
	const float T = Maintenant();
	if (T < ActionJusquaServeur)
	{
		return;
	}
	FVector Dir = But - GetActorLocation();
	Dir.Z = 0.f;
	if (T < ContournerJusqua)
	{
		Dir = Dir.RotateAngleAxis(70.f * CoteContournement, FVector::UpVector);
	}
	AddMovementInput(Dir.GetSafeNormal(), 1.f);

	// Coince contre un mur ou une voiture : il saute et contourne
	if (T >= ProchainControle)
	{
		ProchainControle = T + 1.f;
		const float Parcouru = FVector::Dist2D(GetActorLocation(), DernierePosition);
		DernierePosition = GetActorLocation();
		if (Parcouru < Vitesse * 0.15f)
		{
			++Bloque;
			Jump();
			ContournerJusqua = T + 1.5f;
			if (Bloque % 3 == 0)
			{
				CoteContournement = -CoteContournement;
			}
		}
		else
		{
			Bloque = 0;
		}
	}
}

void ALoupGarou::Roder(float Dt)
{
	const float T = Maintenant();
	SurveillerRegards(Dt);
	if (Etat != EEtatLoup::Roder)
	{
		return;
	}

	// Un passant pas loin ?
	if (Reglages.bAttaquePassants && T >= ProchaineProie)
	{
		ProchaineProie = T + 1.5f;
		ALoupGarouChef* LeChef = Chef.Get();
		if (!LeChef || LeChef->PeutEncoreDevorer())
		{
			if (ACharacter* P = ChercherProie())
			{
				Proie = P;
				Etat = EEtatLoup::Chasse;
				MulticastAction(ActionGrogner);
				return;
			}
		}
	}

	// Un hurlement de temps en temps (on l'entend de loin)
	if (FMath::FRand() < Dt / 60.f)
	{
		MulticastAction(ActionHurlement);
	}

	if (T < PauseJusqua)
	{
		if (UCharacterMovementComponent* M = GetCharacterMovement())
		{
			M->MaxWalkSpeed = Reglages.VitesseMarche;
		}
		ButRoder = FVector::ZeroVector;
		return;
	}
	if (ButRoder.IsZero() || FVector::DistSquared2D(ButRoder, GetActorLocation()) < FMath::Square(150.f) || Bloque > 4)
	{
		// Arrive : petite pause, puis un autre coin autour du repaire
		Bloque = 0;
		PauseJusqua = T + FMath::FRandRange(2.f, 6.f);
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = FMath::FRandRange(300.f, 2000.f);
		ButRoder = Repaire + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		ButRoder.Z = GetActorLocation().Z;
		return;
	}
	CourirVers(ButRoder, Reglages.VitesseMarche, Dt);
}

void ALoupGarou::SurveillerRegards(float Dt)
{
	UWorld* W = GetWorld();
	const float Seuil = bPleineLune ? Reglages.SecondesRegardPleineLune : Reglages.SecondesRegard;
	const FVector Poitrine = GetActorLocation() + FVector(0.f, 0.f, TailleCm * 0.25f);
	APawn* LePlusFixant = nullptr;
	float LePlusLong = 0.f;

	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		APawn* Joueur = PC ? PC->GetPawn() : nullptr;
		if (!EstVivant(Joueur))
		{
			continue;
		}
		const FVector Oeil = Joueur->GetPawnViewLocation();
		const FVector Vers = Poitrine - Oeil;
		const float Distance = Vers.Size();

		// Trop pres : il le sent, regarde ou pas
		const float Sentir = Reglages.DistanceSentir * 100.f * (bPleineLune ? 2.f : 1.f);
		if (Distance < Sentir)
		{
			CommencerPoursuite(Joueur, true);
			return;
		}
		bool bRegarde = false;
		if (Distance < Reglages.DistanceVue * 100.f * (bPleineLune ? 1.5f : 1.f))
		{
			const FVector Vue = PC->GetControlRotation().Vector();
			const float Devant = FVector::DotProduct(Vue, Vers);
			if (Devant > 0.f)
			{
				const float Ecart = FVector::CrossProduct(Vue, Vers).Size(); // distance au centre de l'ecran
				if (Ecart < 140.f + Devant * 0.06f)
				{
					// Rien entre les deux (mur, voiture...) ?
					FCollisionQueryParams Params(SCENE_QUERY_STAT(LoupGarouRegard), false);
					Params.AddIgnoredActor(Joueur);
					Params.AddIgnoredActor(this);
					FHitResult Obstacle;
					bRegarde = !W->LineTraceSingleByChannel(Obstacle, Oeil, Poitrine, ECC_Visibility, Params);
				}
			}
		}
		float& Temps = Regards.FindOrAdd(Joueur);
		Temps = bRegarde ? Temps + Dt : 0.f;
		if (Temps > LePlusLong)
		{
			LePlusLong = Temps;
			LePlusFixant = Joueur;
		}
	}

	if (LePlusFixant && LePlusLong >= Seuil)
	{
		CommencerPoursuite(LePlusFixant, true);
		return;
	}
	if (LePlusFixant && LePlusLong >= FMath::Min(1.f, Seuil * 0.4f) && Etat != EEtatLoup::Guetter && Etat != EEtatLoup::Poursuite)
	{
		// Il sent qu'on le regarde : il s'arrete, se tourne et grogne
		Etat = EEtatLoup::Guetter;
		Cible = LePlusFixant;
		PauseJusqua = Maintenant() + 3.f;
		MulticastAction(ActionGrogner);
	}
}

void ALoupGarou::Guetter(float Dt)
{
	APawn* J = Cible.Get();
	if (J)
	{
		const FVector Vers = J->GetActorLocation() - GetActorLocation();
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Vers.Rotation().Yaw, 0.f), Dt, 5.f));
	}
	ButRoder = FVector::ZeroVector;
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->StopMovementImmediately();
	}
	SurveillerRegards(Dt);
	if (Etat == EEtatLoup::Guetter && Maintenant() >= PauseJusqua)
	{
		// On a detourne les yeux a temps : il reprend sa ronde
		Etat = EEtatLoup::Roder;
		PauseJusqua = Maintenant() + 1.f;
	}
}

ACharacter* ALoupGarou::ChercherProie() const
{
	ACharacter* Meilleure = nullptr;
	float Dist = FMath::Square(Reglages.DistanceProie * 100.f);
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* C = *It;
		if (!IsValid(C) || C == this || C->IsPlayerControlled() || C->Tags.Contains(MarqueVictime) || C->Tags.Contains(MarqueLoup)
			|| C->CustomTimeDilation <= 0.f)
		{
			continue;
		}
		if (!ContientUnMot(C->GetClass()->GetName(), Reglages.MotsVictimes))
		{
			continue;
		}
		const float D = FVector::DistSquared(C->GetActorLocation(), GetActorLocation());
		if (D < Dist && FMath::Abs(C->GetActorLocation().Z - GetActorLocation().Z) < 400.f)
		{
			Dist = D;
			Meilleure = C;
		}
	}
	return Meilleure;
}

void ALoupGarou::Chasser(float Dt)
{
	SurveillerRegards(Dt);
	if (Etat != EEtatLoup::Chasse)
	{
		return;
	}
	ACharacter* P = Proie.Get();
	if (!IsValid(P) || P->Tags.Contains(MarqueVictime))
	{
		Etat = EEtatLoup::Roder;
		return;
	}
	const float Vitesse = bPleineLune ? Reglages.VitesseCoursePleineLune : Reglages.VitesseCourse;
	const FVector Vers = P->GetActorLocation() - GetActorLocation();
	if (Vers.Size2D() < 170.f + TailleCm * 0.15f)
	{
		SetActorRotation(FRotator(0.f, Vers.Rotation().Yaw, 0.f));
		ButRoder = FVector::ZeroVector;
		GetCharacterMovement()->StopMovementImmediately();
		MulticastAction(ActionManger);
		MulticastDevorer(P->GetActorLocation());
		if (ALoupGarouChef* LeChef = Chef.Get())
		{
			LeChef->CompterVictime();
		}
		ActionJusquaServeur = Maintenant() + 4.f;
		PauseJusqua = Maintenant() + 5.f;
		Proie = nullptr;
		Etat = EEtatLoup::Roder;
		return;
	}
	if (Vers.Size() > Reglages.DistanceProie * 200.f)
	{
		Etat = EEtatLoup::Roder; // trop loin, il abandonne
		return;
	}
	CourirVers(P->GetActorLocation(), Vitesse, Dt);
}

void ALoupGarou::CommencerPoursuite(APawn* Joueur, bool bCri)
{
	if (!EstVivant(Joueur) || Etat == EEtatLoup::Fuite || Etat == EEtatLoup::Mort)
	{
		return;
	}
	const bool bNouveau = Etat != EEtatLoup::Poursuite || Cible.Get() != Joueur;
	Etat = EEtatLoup::Poursuite;
	Cible = Joueur;
	Proie = nullptr;
	CibleLoinDepuis = 0.f;
	Regards.Reset();
	if (bNouveau)
	{
		if (bCri)
		{
			MulticastAction(ActionCri);
			ActionJusquaServeur = Maintenant() + 1.2f; // il hurle avant de bondir
		}
		if (Reglages.bMessages)
		{
			MulticastMessage(Joueur->GetPlayerState(), bPleineLune
				? TEXT("PLEINE LUNE : LE LOUP-GAROU ENRAGE TE POURSUIT !")
				: TEXT("LE LOUP-GAROU TE POURSUIT ! Bats-toi ou fuis !"), RougeSang, 0);
		}
		UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Poursuite de %s."), *Joueur->GetName());
	}
}

void ALoupGarou::PoursuivreTest(APawn* Joueur)
{
	CommencerPoursuite(Joueur, true);
}

void ALoupGarou::Poursuivre(float Dt)
{
	APawn* J = Cible.Get();
	if (!EstVivant(J))
	{
		// Le joueur est tombe : cri de victoire, puis il retourne roder
		Etat = EEtatLoup::Roder;
		Cible = nullptr;
		MulticastAction(ActionVictoire);
		ActionJusquaServeur = Maintenant() + 2.5f;
		PauseJusqua = Maintenant() + 4.f;
		return;
	}
	const FVector Vers = J->GetActorLocation() - GetActorLocation();
	const float Distance = Vers.Size2D();
	if (Distance > Reglages.DistanceAbandon * 100.f)
	{
		CibleLoinDepuis += Dt;
		if (CibleLoinDepuis > 8.f)
		{
			Etat = EEtatLoup::Roder;
			Cible = nullptr;
			MulticastAction(ActionHurlement);
			return;
		}
	}
	else
	{
		CibleLoinDepuis = 0.f;
	}

	const float Portee = 150.f + TailleCm * 0.2f;
	if (Distance < Portee && FMath::Abs(Vers.Z) < TailleCm)
	{
		SetActorRotation(FRotator(0.f, Vers.Rotation().Yaw, 0.f));
		ButRoder = FVector::ZeroVector;
		if (Maintenant() >= ProchaineAttaque && Maintenant() >= ActionJusquaServeur)
		{
			Attaquer(J);
		}
		return;
	}
	CourirVers(J->GetActorLocation(), bPleineLune ? Reglages.VitesseCoursePleineLune : Reglages.VitesseCourse, Dt);
}

void ALoupGarou::Attaquer(APawn* Victime)
{
	const float T = Maintenant();
	const float Chance = bPleineLune ? Reglages.ChanceCrocPleineLune : Reglages.ChanceCroc;
	bCoupEstCroc = FMath::FRandRange(0.f, 100.f) < Chance;
	CibleDuCoup = Victime;
	CoupPrevuA = T + (bCoupEstCroc ? 0.7f : 0.45f);
	ActionJusquaServeur = T + (bCoupEstCroc ? 1.3f : 0.8f);
	ProchaineAttaque = T + (bPleineLune ? Reglages.AttaqueToutesLesPleineLune : Reglages.AttaqueToutesLes) + (bCoupEstCroc ? 0.6f : 0.f);
	MulticastAction(bCoupEstCroc ? ActionCroc : ActionGriffe);
}

void ALoupGarou::FrapperMaintenant()
{
	APawn* Victime = CibleDuCoup.Get();
	if (!EstVivant(Victime) || Etat == EEtatLoup::Fuite)
	{
		return;
	}
	const FVector Ecart = Victime->GetActorLocation() - GetActorLocation();
	if (Ecart.Size2D() > 230.f + TailleCm * 0.25f || FMath::Abs(Ecart.Z) > TailleCm)
	{
		return; // il a esquive
	}
	const float Max = VieMaxJoueur(Victime);
	float Degats;
	if (bCoupEstCroc)
	{
		Degats = Max * 1.5f + 1.f; // 1 croc = mort
		if (Reglages.bMessages)
		{
			MulticastMessage(Victime->GetPlayerState(), TEXT("CROC ! Le loup-garou t'a devore..."), RougeSang, 0);
		}
	}
	else
	{
		Degats = Max * (bPleineLune ? Reglages.DegatsGriffePleineLune : Reglages.DegatsGriffePourcent) / 100.f;
	}
	MulticastSang(Victime->GetActorLocation() + FVector(0.f, 0.f, 40.f));
	UGameplayStatics::ApplyDamage(Victime, Degats, GetController(), this, UDamageType::StaticClass());
}

float ALoupGarou::TakeDamage(float Degats, FDamageEvent const& Evenement, AController* Auteur, AActor* Causeur)
{
	if (!HasAuthority() || Etat == EEtatLoup::Mort || bParti || Degats <= 0.f)
	{
		return 0.f;
	}
	if (Causeur && Causeur->Tags.Contains(MarqueLoup))
	{
		return 0.f;
	}
	int32 Balles = 1;
	FVector Impact = GetActorLocation() + FVector(0.f, 0.f, TailleCm * 0.2f);
	if (Evenement.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(Evenement);
		const FString Os = Point.HitInfo.BoneName.ToString().ToLower();
		if (Os.Contains(TEXT("head")) || Os.Contains(TEXT("neck")))
		{
			Balles = Reglages.TeteVaut;
		}
		if (!Point.HitInfo.ImpactPoint.IsZero())
		{
			Impact = Point.HitInfo.ImpactPoint;
		}
	}
	else if (Evenement.IsOfType(FRadialDamageEvent::ClassID))
	{
		Balles = FMath::Clamp(FMath::RoundToInt(Degats / 30.f), 1, 8); // explosion
	}
	Vie -= Balles;
	MulticastSang(Impact);
	if (Auteur)
	{
		DernierTireur = Auteur;
	}
	UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Touche (-%d) : %d/%d."), Balles, FMath::Max(0, Vie), VieMax);

	if (Vie <= 0)
	{
		Mourir(Auteur);
		return Degats;
	}
	if (!bDejaFui && Vie <= FMath::CeilToInt(VieMax * (1.f - Reglages.SeuilFuitePourcent / 100.f)))
	{
		CommencerFuite(Auteur);
		return Degats;
	}
	APawn* Tireur = Auteur ? Auteur->GetPawn() : nullptr;
	if (Tireur && Tireur->IsPlayerControlled() && Etat != EEtatLoup::Fuite && Etat != EEtatLoup::Poursuite)
	{
		CommencerPoursuite(Tireur, true);
	}
	return Degats;
}

void ALoupGarou::CommencerFuite(AController* Auteur)
{
	bDejaFui = true;
	Etat = EEtatLoup::Fuite;
	Cible = nullptr;
	FuiteDepuis = 0.f;
	CoupPrevuA = -1.f;
	ActionJusquaServeur = 0.f;
	MulticastAction(ActionHurlement);
	if (Reglages.bMessages)
	{
		APlayerState* PS = Auteur ? Auteur->PlayerState : nullptr;
		MulticastMessage(PS, FString::Printf(TEXT("Le loup-garou est blesse : il s'enfuit ! +%d XP"), Reglages.XPFuite), Or, PS ? Reglages.XPFuite : 0);
	}
	UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Blesse a 50 %% : il s'enfuit."));
}

void ALoupGarou::Fuir(float Dt)
{
	FuiteDepuis += Dt;
	// S'eloigne du joueur le plus proche
	APawn* Proche = nullptr;
	float Dist = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (P)
		{
			const float D = FVector::DistSquared(P->GetActorLocation(), GetActorLocation());
			if (D < Dist)
			{
				Dist = D;
				Proche = P;
			}
		}
	}
	if (!Proche || Dist > FMath::Square(7000.f) || FuiteDepuis > 25.f)
	{
		Partir(); // il a disparu dans la nuit
		return;
	}
	FVector Loin = GetActorLocation() - Proche->GetActorLocation();
	Loin.Z = 0.f;
	if (ButFuite.IsZero() || FVector::DistSquared2D(ButFuite, GetActorLocation()) < FMath::Square(400.f))
	{
		ButFuite = GetActorLocation() + Loin.GetSafeNormal().RotateAngleAxis(FMath::FRandRange(-35.f, 35.f), FVector::UpVector) * 3000.f;
	}
	CourirVers(ButFuite, Reglages.VitesseFuite, Dt);
}

void ALoupGarou::Mourir(AController* Tueur)
{
	Etat = EEtatLoup::Mort;
	CoupPrevuA = -1.f;
	ButRoder = FVector::ZeroVector;
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->StopMovementImmediately();
		M->DisableMovement();
	}
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	MulticastMort();
	APlayerState* PS = Tueur ? Tueur->PlayerState : nullptr;
	if (Reglages.bMessages || PS)
	{
		MulticastMessage(PS, FString::Printf(TEXT("LOUP-GAROU ABATTU ! +%d XP"), Reglages.XPTue), Or, PS ? Reglages.XPTue : 0);
	}
	if (ALoupGarouChef* LeChef = Chef.Get())
	{
		LeChef->SignalerDepart();
	}
	SetLifeSpan(10.f);
	UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Abattu par %s."), PS ? *PS->GetPlayerName() : TEXT("?"));
}

void ALoupGarou::Partir()
{
	if (bParti)
	{
		return;
	}
	bParti = true;
	if (ALoupGarouChef* LeChef = Chef.Get())
	{
		if (bDejaFui)
		{
			LeChef->SignalerDepart();
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Il disparait dans la nuit."));
	Destroy();
}

FString ALoupGarou::Resume() const
{
	static const TCHAR* Noms[] = { TEXT("rode"), TEXT("chasse un passant"), TEXT("poursuit un joueur"), TEXT("s'enfuit"), TEXT("mort"), TEXT("guette") };
	return FString::Printf(TEXT("%s, vie %d/%d%s, a %s"), Noms[FMath::Clamp((int32)Etat, 0, 5)], Vie, VieMax,
		bPleineLune ? TEXT(", PLEINE LUNE") : TEXT(""), *GetActorLocation().ToCompactString());
}

// ===================================================================================
//  ALoupGarouChef
// ===================================================================================
ALoupGarouChef::ALoupGarouChef()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f;
	bReplicates = true;
	bAlwaysRelevant = true;
	NetUpdateFrequency = 1.f;
	SetCanBeDamaged(false);
}

void ALoupGarouChef::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALoupGarouChef, bNuit);
	DOREPLIFETIME(ALoupGarouChef, bPleineLuneCeSoir);
}

bool ALoupGarouChef::EstServeur() const
{
	return GetNetMode() != NM_Client;
}

void ALoupGarouChef::BeginPlay()
{
	Super::BeginPlay();
	RelireReglages();
	ProchaineApparition = GetWorld()->GetTimeSeconds() + 20.f;
	UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Pret. Heure du jeu %.2f, nuit de %.1f h a %.1f h, lune %.1f jours%s."),
		Heure(), Reglages.HeureDebut, Reglages.HeureFin, AgeDeLaLune(), CalculerPleineLune() ? TEXT(" (PLEINE LUNE)") : TEXT(""));
}

void ALoupGarouChef::RelireReglages()
{
	LireFichierReglages(Reglages);
}

float ALoupGarouChef::Heure() const
{
	// 1) l'heure du ciel (plugin ChellesMeteo : mode Reel, Accelere ou Fixe)
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->GetClass()->GetName() == TEXT("MeteoChelles"))
		{
			float H = -1.f;
			if (LireNombre(*It, { TEXT("HeureActuelle") }, H) && H >= 0.f)
			{
				return FMath::Fmod(H, 24.f);
			}
			break;
		}
	}
	// 2) sinon l'heure de Paris
	return HeureDeParis();
}

bool ALoupGarouChef::EstLaNuit() const
{
	const float H = Heure();
	if (Reglages.HeureDebut > Reglages.HeureFin)
	{
		return H >= Reglages.HeureDebut || H < Reglages.HeureFin; // 22 h -> 6 h
	}
	return H >= Reglages.HeureDebut && H < Reglages.HeureFin;
}

bool ALoupGarouChef::CalculerPleineLune() const
{
	if (PleineLuneForcee >= 0)
	{
		return PleineLuneForcee == 1;
	}
	if (Reglages.PleineLune.Equals(TEXT("Oui"), ESearchCase::IgnoreCase))
	{
		return true;
	}
	if (Reglages.PleineLune.Equals(TEXT("Non"), ESearchCase::IgnoreCase))
	{
		return false;
	}
	return FMath::Abs(AgeDeLaLune() - 14.765f) <= Reglages.JoursAutourPleineLune + 0.5f;
}

void ALoupGarouChef::OnRep_PleineLune()
{
	if (bPleineLuneCeSoir)
	{
		MessageEcran(GetWorld(), TEXT("PLEINE LUNE CE SOIR... les loups-garous sont enrages."), Lune, 5.f);
	}
}

void ALoupGarouChef::JoueursVivants(TArray<APawn*>& Resultat) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (EstVivant(P))
		{
			Resultat.Add(P);
		}
	}
}

void ALoupGarouChef::SignalerDepart()
{
	ProchaineApparition = FMath::Max(ProchaineApparition, GetWorld()->GetTimeSeconds() + Reglages.ReapparitionSecondes);
}

void ALoupGarouChef::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!EstServeur())
	{
		return;
	}
	UWorld* W = GetWorld();
	const float T = W->GetTimeSeconds();
	Loups.RemoveAll([](ALoupGarou* L) { return !IsValid(L) || L->EstParti(); });

	// Le plugin ChellesOptimisation gele les PNJ a plus de 100 m du joueur : le loup-garou, lui,
	// doit pouvoir continuer sa poursuite, sa fuite ou repartir (il ne coute presque rien).
	for (ALoupGarou* L : Loups)
	{
		if (!L->IsActorTickEnabled())
		{
			L->SetActorTickEnabled(true);
		}
		if (UCharacterMovementComponent* M = L->GetCharacterMovement())
		{
			if (!M->IsComponentTickEnabled())
			{
				M->SetComponentTickEnabled(true);
			}
		}
	}

	const bool bNuitMaintenant = Reglages.bActif && EstLaNuit();
	const bool bPL = bNuitMaintenant && CalculerPleineLune();
	if (bNuitMaintenant != bNuit)
	{
		bNuit = bNuitMaintenant;
		if (!bNuit)
		{
			VictimesCetteNuit = 0;
		}
		UE_LOG(LogTemp, Log, TEXT("[LoupGarou] %s (heure du jeu %.2f)."), bNuit ? TEXT("La nuit tombe : les loups-garous sortent") : TEXT("Le jour se leve : les loups-garous rentrent"), Heure());
	}
	if (bPL != bPleineLuneCeSoir)
	{
		bPleineLuneCeSoir = bPL;
		if (GetNetMode() != NM_DedicatedServer && Reglages.bMessages)
		{
			OnRep_PleineLune();
		}
	}

	if (!bNuit)
	{
		// Le jour : ceux qui ne poursuivent personne disparaissent
		for (ALoupGarou* L : Loups)
		{
			if (IsValid(L) && !L->EstMort() && !L->bTest && L->Etat != EEtatLoup::Poursuite)
			{
				L->Partir();
			}
		}
		return;
	}

	TArray<APawn*> Joueurs;
	JoueursVivants(Joueurs);
	if (Joueurs.Num() == 0)
	{
		return;
	}
	if (!bRepairesCherches)
	{
		ChercherRepaires();
	}

	int32 Vivants = 0;
	for (ALoupGarou* L : Loups)
	{
		if (IsValid(L) && !L->EstMort())
		{
			++Vivants;
		}
	}
	const int32 Voulu = bPleineLuneCeSoir ? Reglages.NombreLoupsPleineLune : Reglages.NombreLoups;
	if (Vivants >= Voulu || T < ProchaineApparition)
	{
		return;
	}

	// Un joueur au hasard ; un repaire (foret / abri) a bonne distance, hors de sa vue si possible
	APawn* Joueur = Joueurs[FMath::RandRange(0, Joueurs.Num() - 1)];
	const FVector Pos = Joueur->GetActorLocation();
	const float Min = Reglages.DistanceApparitionMin * 100.f;
	const float Max = Reglages.DistanceApparitionMax * 100.f;
	FVector Vue = Joueur->GetControlRotation().Vector();
	Vue.Z = 0.f;
	Vue.Normalize();

	TArray<FVector> Caches, Visibles;
	for (const FVector& R : Repaires)
	{
		const float D = FVector::Dist2D(R, Pos);
		if (D < Min || D > Max || FMath::Abs(R.Z - Pos.Z) > 1500.f)
		{
			continue;
		}
		FVector Vers = R - Pos;
		Vers.Z = 0.f;
		(FVector::DotProduct(Vers.GetSafeNormal(), Vue) < 0.4f ? Caches : Visibles).Add(R);
	}
	TArray<FVector>& Choix = Caches.Num() ? Caches : Visibles;
	FVector Sol;
	FVector LeRepaire;
	bool bTrouve = false;
	for (int32 Essai = 0; Essai < 6 && Choix.Num() && !bTrouve; ++Essai)
	{
		LeRepaire = Choix[FMath::RandRange(0, Choix.Num() - 1)];
		bTrouve = TrouverSol(LeRepaire, 0.f, 600.f, Sol, nullptr);
	}
	if (!bTrouve)
	{
		// Pas de foret ni d'abri a cote : un coin sombre au hasard autour du joueur
		bTrouve = TrouverSol(Pos, Min, Max, Sol, Joueur);
		LeRepaire = Sol;
	}
	ProchaineApparition = T + 15.f;
	if (bTrouve)
	{
		if (ALoupGarou* L = FaireApparaitre(Sol, LeRepaire))
		{
			Loups.Add(L);
		}
	}
}

bool ALoupGarouChef::TrouverSol(const FVector& Autour, float DistMin, float DistMax, FVector& Resultat, const APawn* Joueur) const
{
	UWorld* W = GetWorld();
	const float DemiHauteur = Reglages.TailleCm * Reglages.TaillePleineLune * 0.5f;
	const float Rayon = Reglages.TailleCm * 0.21f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LoupGarouSol), false);
	for (TActorIterator<APawn> It(W); It; ++It)
	{
		Params.AddIgnoredActor(*It);
	}
	FVector Vue = Joueur ? Joueur->GetControlRotation().Vector() : FVector::ZeroVector;
	Vue.Z = 0.f;
	Vue.Normalize();

	for (int32 Essai = 0; Essai < 20; ++Essai)
	{
		float Angle = FMath::FRandRange(0.f, 2.f * PI);
		if (Joueur && Essai < 12)
		{
			// de preference dans son dos
			const float Dos = FMath::Atan2(-Vue.Y, -Vue.X);
			Angle = Dos + FMath::FRandRange(-1.2f, 1.2f);
		}
		const float Dist = FMath::FRandRange(DistMin, DistMax);
		const FVector XY = Autour + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		FHitResult Sol;
		if (!W->LineTraceSingleByChannel(Sol, FVector(XY.X, XY.Y, Autour.Z + 2500.f), FVector(XY.X, XY.Y, Autour.Z - 2500.f), ECC_Visibility, Params))
		{
			continue;
		}
		if (FMath::Abs(Sol.ImpactPoint.Z - Autour.Z) > 600.f || Sol.ImpactNormal.Z < 0.7f)
		{
			continue;
		}
		const FVector Centre = Sol.ImpactPoint + FVector(0.f, 0.f, DemiHauteur + 5.f);
		if (W->OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Rayon, DemiHauteur), Params))
		{
			continue;
		}
		Resultat = Sol.ImpactPoint;
		return true;
	}
	return false;
}

ALoupGarou* ALoupGarouChef::FaireApparaitre(const FVector& Sol, const FVector& LeRepaire)
{
	UWorld* W = GetWorld();
	const bool bPL = bNuit ? bPleineLuneCeSoir : CalculerPleineLune();
	const float DemiHauteur = Reglages.TailleCm * (bPL ? Reglages.TaillePleineLune : 1.f) * 0.5f;
	const FTransform Ou(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Sol + FVector(0.f, 0.f, DemiHauteur + 5.f));
	ALoupGarou* L = W->SpawnActorDeferred<ALoupGarou>(ALoupGarou::StaticClass(), Ou, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
	if (!L)
	{
		return nullptr;
	}
	UGameplayStatics::FinishSpawningActor(L, Ou);
	if (!IsValid(L))
	{
		return nullptr;
	}
	if (!L->GetController())
	{
		L->SpawnDefaultController();
	}
	L->Preparer(Reglages, bPL, LeRepaire, this);
	return L;
}

void ALoupGarouChef::ChercherRepaires()
{
	bRepairesCherches = true;
	Repaires.Reset();
	const double Debut = FPlatformTime::Seconds();

	// 1) Arbres : on les range dans des cases de 12 m pour trouver les endroits ou ils sont serres
	const float Case = 1200.f;
	TMap<FIntPoint, TArray<FVector>> Grille;
	int32 NbArbres = 0;
	TArray<FVector> Abris;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (!A || A->IsA<APawn>())
		{
			continue;
		}
		if (ContientUnMot(A->GetName(), Reglages.MotsAbri))
		{
			Abris.Add(A->GetActorLocation());
		}
		TInlineComponentArray<UStaticMeshComponent*> Composants(A);
		for (UStaticMeshComponent* C : Composants)
		{
			UStaticMesh* M = C ? C->GetStaticMesh() : nullptr;
			if (!M)
			{
				continue;
			}
			const FString Nom = M->GetName();
			if (ContientUnMot(Nom, Reglages.MotsAbri))
			{
				Abris.Add(C->GetComponentLocation());
			}
			if (!ContientUnMot(Nom, Reglages.MotsForet))
			{
				continue;
			}
			if (UInstancedStaticMeshComponent* ISM = Cast<UInstancedStaticMeshComponent>(C))
			{
				const int32 N = ISM->GetInstanceCount();
				const int32 Saut = FMath::Max(1, N / 3000);
				for (int32 i = 0; i < N; i += Saut)
				{
					FTransform Tr;
					if (ISM->GetInstanceTransform(i, Tr, true))
					{
						const FVector P = Tr.GetLocation();
						Grille.FindOrAdd(FIntPoint(FMath::FloorToInt(P.X / Case), FMath::FloorToInt(P.Y / Case))).Add(P);
						++NbArbres;
					}
				}
			}
			else
			{
				const FVector P = C->GetComponentLocation();
				Grille.FindOrAdd(FIntPoint(FMath::FloorToInt(P.X / Case), FMath::FloorToInt(P.Y / Case))).Add(P);
				++NbArbres;
			}
		}
	}
	int32 NbForets = 0;
	for (const TPair<FIntPoint, TArray<FVector>>& Paire : Grille)
	{
		if (Paire.Value.Num() >= Reglages.ArbresPourForet)
		{
			// le centre de la case : au milieu des arbres
			FVector Somme = FVector::ZeroVector;
			for (const FVector& P : Paire.Value)
			{
				Somme += P;
			}
			Repaires.Add(Somme / Paire.Value.Num());
			++NbForets;
		}
	}
	for (const FVector& A : Abris)
	{
		Repaires.Add(A);
	}
	// Pas plus de 400 repaires (au hasard)
	while (Repaires.Num() > 400)
	{
		Repaires.RemoveAtSwap(FMath::RandRange(0, Repaires.Num() - 1));
	}
	UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Repaires : %d coins de foret (%d arbres vus) + %d abris = %d (%.0f ms)."),
		NbForets, NbArbres, Abris.Num(), Repaires.Num(), (FPlatformTime::Seconds() - Debut) * 1000.0);
}

void ALoupGarouChef::ForcerApparition(APawn* Pres, bool bPoursuivre)
{
	if (!Pres)
	{
		return;
	}
	FVector Sol;
	if (!TrouverSol(Pres->GetActorLocation(), 1200.f, 2500.f, Sol, Pres))
	{
		UE_LOG(LogTemp, Warning, TEXT("[LoupGarou] Pas de place libre autour du joueur."));
		return;
	}
	if (ALoupGarou* L = FaireApparaitre(Sol, Sol))
	{
		L->bTest = true;
		Loups.Add(L);
		if (bPoursuivre)
		{
			L->PoursuivreTest(Pres);
		}
		UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Loup-garou de test a %.0f m."), FVector::Dist(Sol, Pres->GetActorLocation()) / 100.f);
	}
}

void ALoupGarouChef::Info() const
{
	UE_LOG(LogTemp, Log, TEXT("[LoupGarou] Heure %.2f | nuit %s | lune %.1f jours | pleine lune %s | %d repaires | %d victimes cette nuit"),
		Heure(), bNuit ? TEXT("OUI") : TEXT("non"), AgeDeLaLune(), CalculerPleineLune() ? TEXT("OUI") : TEXT("non"), Repaires.Num(), VictimesCetteNuit);
	for (ALoupGarou* L : Loups)
	{
		if (IsValid(L))
		{
			UE_LOG(LogTemp, Log, TEXT("[LoupGarou]   - %s"), *L->Resume());
		}
	}
}
