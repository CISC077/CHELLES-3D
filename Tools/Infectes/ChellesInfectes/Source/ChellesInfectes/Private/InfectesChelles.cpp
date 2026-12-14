// CHELLES 3D - Les SCIENTIFIQUES INFECTES (demande de Rachid, 13/12/2026)
//
// Regles :
//   - deux sortes : combinaison JAUNE et combinaison NOIRE (meme corps, couleurs differentes) ;
//   - ils rodent devant les entrees d'immeubles et dans les forets, pres des joueurs ;
//   - des qu'ils voient un joueur, ils hurlent et courent vers lui ;
//   - ils ont le casque en feu et lancent des boules de feu : 3 boules = mort (34 % chacune) ;
//   - ils meurent comme les zombies : une balle dans la tete, ou 3 balles dans le corps.
//
// Rien n'est ecrit dans les assets du projet : le corps et les animations sont ceux importes par
// Tools\Infectes\INSTALLER_SCIENTIFIQUES_INFECTES.bat dans /Game/Personnages/Infectes/Joueur.
#include "InfectesChelles.h"

#include <initializer_list>

#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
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
#include "GameFramework/Volume.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#define DOSSIER_INFECTE TEXT("/Game/Personnages/Infectes/Joueur")
#define CHEMIN_ENNEMI_MODELE TEXT("/Game/FPS_Game/Blueprints/Bonus/AI/AI_Soldier.AI_Soldier_C")
#define CHEMIN_SANG TEXT("/Game/FPS_Game/Particles/P_body_bullet_NoStop.P_body_bullet_NoStop")

static const FName MarqueInfecte(TEXT("ChellesInfecte"));
static const FName MarqueJoueurHorsJeu(TEXT("ChellesHorsJeu"));

// ===================================================================================
//  Petits outils
// ===================================================================================
namespace
{
	FString CheminReglages()
	{
		return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesInfectes"), TEXT("Infectes.txt"));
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

	template <typename T>
	T* ChargerPremier(std::initializer_list<const TCHAR*> Chemins)
	{
		for (const TCHAR* C : Chemins)
		{
			if (T* O = LoadObject<T>(nullptr, C, nullptr, LOAD_NoWarn))
			{
				O->AddToRoot(); // garde en memoire pour toute la partie
				return O;
			}
		}
		return nullptr;
	}

	UParticleSystem* ParticuleFeu()
	{
		static UParticleSystem* Feu = nullptr;
		static bool bCherche = false;
		if (!bCherche)
		{
			bCherche = true;
			Feu = ChargerPremier<UParticleSystem>({ TEXT("/Game/StarterContent/Particles/P_Fire.P_Fire"), TEXT("/Game/FPS_Game/Particles/P_Fire.P_Fire") });
			if (!Feu)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Infectes] Particule P_Fire introuvable : casques et boules sans flammes."));
			}
		}
		return Feu;
	}

	UParticleSystem* ParticuleExplosion()
	{
		static UParticleSystem* P = nullptr;
		static bool bCherche = false;
		if (!bCherche)
		{
			bCherche = true;
			P = ChargerPremier<UParticleSystem>({ TEXT("/Game/StarterContent/Particles/P_Explosion.P_Explosion"), TEXT("/Game/FPS_Game/Particles/P_Explosion.P_Explosion") });
		}
		return P;
	}

	UParticleSystem* ParticuleFumee()
	{
		static UParticleSystem* P = nullptr;
		static bool bCherche = false;
		if (!bCherche)
		{
			bCherche = true;
			P = ChargerPremier<UParticleSystem>({ TEXT("/Game/StarterContent/Particles/P_Smoke.P_Smoke"), TEXT("/Game/FPS_Game/Particles/P_Smoke.P_Smoke") });
		}
		return P;
	}

	USoundBase* SonBoule()
	{
		static USoundBase* S = nullptr;
		static bool bCherche = false;
		if (!bCherche)
		{
			bCherche = true;
			S = ChargerPremier<USoundBase>({ TEXT("/Game/StarterContent/Audio/Explosion02.Explosion02"), TEXT("/Game/StarterContent/Audio/Explosion01.Explosion01") });
		}
		return S;
	}

	USoundBase* SonFeu()
	{
		static USoundBase* S = nullptr;
		static bool bCherche = false;
		if (!bCherche)
		{
			bCherche = true;
			S = ChargerPremier<USoundBase>({ TEXT("/Game/StarterContent/Audio/Fire01_Cue.Fire01_Cue"), TEXT("/Game/StarterContent/Audio/Fire01.Fire01") });
		}
		return S;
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
			return;
		}
	}

	/** Grand message en haut de l'ecran (Slate : marche aussi dans le jeu exporte). */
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
			.Padding(FMargin(0.f, 190.f, 0.f, 0.f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(Texte))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 26))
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

	const FLinearColor OrangeFeu(1.f, 0.42f, 0.05f, 1.f);
	const FLinearColor RougeAlerte(0.95f, 0.12f, 0.05f, 1.f);
	const FLinearColor Or(1.f, 0.78f, 0.15f, 1.f);

	enum EActionInfecte : uint8
	{
		ActionAucune = 0,
		ActionCri,
		ActionLancer,
		ActionTouche
	};

	/** Le joueur le plus proche (pour la disparition de loin). */
	float DistanceJoueurLePlusProche(UWorld* W, const FVector& Ou)
	{
		float Plus = TNumericLimits<float>::Max();
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		{
			if (APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr)
			{
				Plus = FMath::Min(Plus, FVector::Dist(P->GetActorLocation(), Ou));
			}
		}
		return Plus;
	}
}

// ===================================================================================
//  Reglages
// ===================================================================================
static void LireFichierReglages(FReglagesInfectes& R)
{
	R = FReglagesInfectes();
	R.MotsEntree = Liste(TEXT("door,porte,entree,entrance,doorway,portail,lobby,hall_,digicode,interphone"));
	R.MotsImmeuble = Liste(TEXT("building,batiment,immeuble,residence,tower,tour_,hlm,apartment,appart,house,maison,facade,flat_"));
	R.MotsForet = Liste(TEXT("tree,arbre,pine,sapin,oak,chene,birch,bouleau,forest,foret,spruce,maple,beech,conifer,trunk,tronc"));

	TArray<FString> Lignes;
	const FString Chemin = CheminReglages();
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
	{
		UE_LOG(LogTemp, Log, TEXT("[Infectes] %s absent : reglages par defaut."), *Chemin);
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

		if (Cle == TEXT("Actif")) R.bActif = EstOui(Valeur);
		else if (Cle == TEXT("NombreInfectes")) R.NombreInfectes = FMath::Clamp((int32)N, 0, 20);
		else if (Cle == TEXT("PourcentDevantImmeubles")) R.PartDevantImmeubles = FMath::Clamp(N, 0.f, 100.f);
		else if (Cle == TEXT("DistanceApparitionMinMetres")) R.DistanceApparitionMin = FMath::Clamp(N, 10.f, 1000.f);
		else if (Cle == TEXT("DistanceApparitionMaxMetres")) R.DistanceApparitionMax = FMath::Clamp(N, 20.f, 2000.f);
		else if (Cle == TEXT("DistanceDisparitionMetres")) R.DistanceDisparition = FMath::Clamp(N, 50.f, 5000.f);
		else if (Cle == TEXT("ReapparitionSecondes")) R.ReapparitionSecondes = FMath::Clamp(N, 1.f, 7200.f);
		else if (Cle == TEXT("PourcentNoirs")) R.PartNoirs = FMath::Clamp(N, 0.f, 100.f);
		else if (Cle == TEXT("TailleCm")) R.TailleCm = FMath::Clamp(N, 100.f, 400.f);
		else if (Cle == TEXT("VitesseMarche")) R.VitesseMarche = FMath::Clamp(N, 30.f, 1500.f);
		else if (Cle == TEXT("VitesseCourse")) R.VitesseCourse = FMath::Clamp(N, 100.f, 3000.f);
		else if (Cle == TEXT("DistanceVueMetres")) R.DistanceVue = FMath::Clamp(N, 3.f, 500.f);
		else if (Cle == TEXT("AngleVueDegres")) R.AngleVue = FMath::Clamp(N, 10.f, 360.f);
		else if (Cle == TEXT("DistanceSentirMetres")) R.DistanceSentir = FMath::Clamp(N, 0.f, 100.f);
		else if (Cle == TEXT("DistanceAbandonMetres")) R.DistanceAbandon = FMath::Clamp(N, 10.f, 2000.f);
		else if (Cle == TEXT("PorteeTirMetres")) R.PorteeTir = FMath::Clamp(N, 2.f, 300.f);
		else if (Cle == TEXT("TirToutesLesSecondes")) R.TirToutesLes = FMath::Clamp(N, 0.5f, 30.f);
		else if (Cle == TEXT("VitesseBoule")) R.VitesseBoule = FMath::Clamp(N, 300.f, 10000.f);
		else if (Cle == TEXT("DegatsBoulePourcent")) R.DegatsBoulePourcent = FMath::Clamp(N, 0.f, 100.f);
		else if (Cle == TEXT("PrecisionDegres")) R.PrecisionDegres = FMath::Clamp(N, 0.f, 45.f);
		else if (Cle == TEXT("BruleSecondes")) R.BruleSecondes = FMath::Clamp(N, 0.f, 10.f);
		else if (Cle == TEXT("DegatsCorpsPourcent")) R.DegatsCorpsPourcent = FMath::Clamp(N, 1.f, 100.f);
		else if (Cle == TEXT("TeteTue")) R.bTeteTue = EstOui(Valeur);
		else if (Cle == TEXT("TailleFeuCasque")) R.TailleFeuCasque = FMath::Clamp(N, 0.f, 5.f);
		else if (Cle == TEXT("DistanceEffetsMetres")) R.DistanceEffets = FMath::Clamp(N, 5.f, 1000.f);
		else if (Cle == TEXT("MotsEntree")) R.MotsEntree = Liste(Valeur);
		else if (Cle == TEXT("MotsImmeuble")) R.MotsImmeuble = Liste(Valeur);
		else if (Cle == TEXT("MotsForet")) R.MotsForet = Liste(Valeur);
		else if (Cle == TEXT("ArbresPourForet")) R.ArbresPourForet = FMath::Clamp((int32)N, 1, 100);
		else if (Cle == TEXT("HauteurImmeubleMinMetres")) R.HauteurImmeubleMin = FMath::Clamp(N, 2.f, 100.f) * 100.f;
		else if (Cle == TEXT("XPTue")) R.XPTue = FMath::Clamp((int32)N, 0, 100000);
		else if (Cle == TEXT("XPTete")) R.XPTete = FMath::Clamp((int32)N, 0, 100000);
		else if (Cle == TEXT("Messages")) R.bMessages = EstOui(Valeur);
		else if (Cle == TEXT("AnimationsSurPlace")) R.bBloquerAvance = EstOui(Valeur);
	}
	R.DistanceApparitionMax = FMath::Max(R.DistanceApparitionMax, R.DistanceApparitionMin + 10.f);
	UE_LOG(LogTemp, Log, TEXT("[Infectes] Reglages lus dans %s"), *Chemin);
}

// ===================================================================================
//  ABouleDeFeuInfecte
// ===================================================================================
ABouleDeFeuInfecte::ABouleDeFeuInfecte()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(false); // chaque PC la fait avancer lui-meme (Depart + Vitesse)
	NetUpdateFrequency = 5.f;
	NetCullDistanceSquared = FMath::Square(15000.f);
	SetCanBeDamaged(false);
	Tags.Add(MarqueInfecte);
	Racine = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	RootComponent = Racine;
	InitialLifeSpan = 6.f;
}

void ABouleDeFeuInfecte::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ABouleDeFeuInfecte, Depart, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ABouleDeFeuInfecte, Vitesse, COND_InitialOnly);
}

void ABouleDeFeuInfecte::Lancer(const FVector& InDepart, const FVector& InVitesse, float InDegatsPourcent, float InBrule, AActor* InLanceur)
{
	Depart = InDepart;
	Vitesse = InVitesse;
	DegatsPourcent = InDegatsPourcent;
	Brule = InBrule;
	Lanceur = InLanceur;
	SetActorLocation(Depart);
}

void ABouleDeFeuInfecte::BeginPlay()
{
	Super::BeginPlay();
	if (Depart.IsZero())
	{
		Depart = GetActorLocation();
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (UParticleSystem* Feu = ParticuleFeu())
	{
		Flammes = UGameplayStatics::SpawnEmitterAttached(Feu, Racine, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			FVector(0.45f), EAttachLocation::KeepRelativeOffset, true);
	}
	Lueur = NewObject<UPointLightComponent>(this);
	Lueur->SetupAttachment(Racine);
	Lueur->SetIntensity(3500.f);
	Lueur->SetAttenuationRadius(500.f);
	Lueur->SetLightColor(FLinearColor(1.f, 0.45f, 0.1f));
	Lueur->SetCastShadows(false);
	Lueur->RegisterComponent();
	if (USoundBase* S = SonFeu())
	{
		UGameplayStatics::SpawnSoundAttached(S, Racine, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, 0.6f, 1.4f, 0.f);
	}
}

void ABouleDeFeuInfecte::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bExplosee)
	{
		return;
	}
	const FVector Avant = GetActorLocation();
	Age += DeltaSeconds;
	const FVector Apres = Depart + Vitesse * Age;

	if (!HasAuthority())
	{
		SetActorLocation(Apres);
		return;
	}

	UWorld* W = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BouleInfecte), false);
	Params.AddIgnoredActor(this);
	if (AActor* L = Lanceur.Get())
	{
		Params.AddIgnoredActor(L);
	}
	const FCollisionShape Boule = FCollisionShape::MakeSphere(22.f);

	// 1) un joueur (ou un autre pion) sur le chemin ?
	FHitResult TouchePion;
	bool bPion = false;
	{
		TArray<FHitResult> Coups;
		FCollisionObjectQueryParams Objets;
		Objets.AddObjectTypesToQuery(ECC_Pawn);
		W->SweepMultiByObjectType(Coups, Avant, Apres, FQuat::Identity, Objets, Boule, Params);
		for (const FHitResult& H : Coups)
		{
			AActor* A = H.GetActor();
			if (A && !A->Tags.Contains(MarqueInfecte))
			{
				TouchePion = H;
				bPion = true;
				break;
			}
		}
	}
	// 2) un mur, le sol, une voiture ?
	FHitResult ToucheMur;
	const bool bMur = W->SweepSingleByChannel(ToucheMur, Avant, Apres, FQuat::Identity, ECC_Visibility, Boule, Params)
		&& !(ToucheMur.GetActor() && ToucheMur.GetActor()->Tags.Contains(MarqueInfecte));

	if (bPion && (!bMur || TouchePion.Time <= ToucheMur.Time))
	{
		SetActorLocation(TouchePion.Location);
		Exploser(&TouchePion);
		return;
	}
	if (bMur)
	{
		SetActorLocation(ToucheMur.Location);
		Exploser(&ToucheMur);
		return;
	}
	SetActorLocation(Apres);
	if (Age > 4.f)
	{
		Exploser(nullptr);
	}
}

void ABouleDeFeuInfecte::Exploser(const FHitResult* Touche)
{
	if (bExplosee)
	{
		return;
	}
	bExplosee = true;
	APawn* Victime = nullptr;
	if (Touche)
	{
		AActor* A = Touche->GetActor();
		Victime = Cast<APawn>(A);
		if (!Victime && A)
		{
			Victime = Cast<APawn>(A->GetOwner());
		}
	}
	APawn* Brulee = nullptr;
	int32 Encore = 0;
	if (Victime && Victime->IsPlayerControlled() && EstVivant(Victime))
	{
		const float Max = VieMaxJoueur(Victime);
		const float Degats = Max * DegatsPourcent / 100.f;
		AActor* L = Lanceur.Get();
		AController* Auteur = nullptr;
		if (APawn* PL = Cast<APawn>(L))
		{
			Auteur = PL->GetController();
		}
		UGameplayStatics::ApplyDamage(Victime, Degats, Auteur, L ? L : this, UDamageType::StaticClass());
		Brulee = Victime;

		// Combien de boules il peut encore encaisser (affiche chez lui)
		float Reste = Max;
		LireNombre(Victime, { TEXT("HealthCurrent"), TEXT("Health") }, Reste);
		Encore = (Degats > 0.f && Reste > 0.f) ? FMath::CeilToInt(Reste / Degats) : 0;
		UE_LOG(LogTemp, Log, TEXT("[Infectes] Boule de feu sur %s (-%.0f, reste %.0f)."), *Victime->GetName(), Degats, Reste);
	}
	MulticastExplosion(GetActorLocation(), Brulee, Brulee ? Brule : 0.f, Encore);
	SetActorTickEnabled(false);
	SetLifeSpan(1.f); // laisse le temps au message d'arriver chez tout le monde
}

void ABouleDeFeuInfecte::MulticastExplosion_Implementation(FVector Lieu, APawn* Brulee, float Secondes, int32 Encore)
{
	bExplosee = true;
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (Flammes)
	{
		Flammes->DeactivateSystem();
		Flammes->SetHiddenInGame(true);
	}
	if (Lueur)
	{
		Lueur->SetVisibility(false);
	}
	UWorld* W = GetWorld();
	if (UParticleSystem* Boum = ParticuleExplosion())
	{
		UGameplayStatics::SpawnEmitterAtLocation(W, Boum, Lieu, FRotator::ZeroRotator, FVector(0.35f), true);
	}
	if (USoundBase* S = SonBoule())
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, Lieu, 0.45f, 1.2f);
	}
	if (!IsValid(Brulee))
	{
		return;
	}
	// Le joueur touche brule un instant
	if (Secondes > 0.f)
	{
		if (UParticleSystem* Feu = ParticuleFeu())
		{
			if (UParticleSystemComponent* F = UGameplayStatics::SpawnEmitterAttached(Feu, Brulee->GetRootComponent(), NAME_None,
				FVector(0.f, 0.f, -20.f), FRotator::ZeroRotator, FVector(0.5f), EAttachLocation::KeepRelativeOffset, true))
			{
				TWeakObjectPtr<UParticleSystemComponent> Faible(F);
				FTimerHandle Minuteur;
				W->GetTimerManager().SetTimer(Minuteur, FTimerDelegate::CreateLambda([Faible]()
				{
					if (Faible.IsValid())
					{
						Faible->DeactivateSystem();
					}
				}), Secondes, false);
			}
		}
	}
	// Message seulement chez le joueur touche
	APlayerController* Moi = W->GetFirstPlayerController();
	if (Moi && Moi->GetPawn() == Brulee)
	{
		const FString Texte = Encore >= 1
			? FString::Printf(TEXT("BOULE DE FEU ! Encore %d et tu es mort"), Encore)
			: FString(TEXT("BOULE DE FEU !"));
		MessageEcran(W, Texte, OrangeFeu, 2.5f);
	}
}

// ===================================================================================
//  AScientifiqueInfecte
// ===================================================================================
AScientifiqueInfecte::AScientifiqueInfecte(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	NetUpdateFrequency = 15.f;
	NetCullDistanceSquared = FMath::Square(20000.f);
	Tags.Add(MarqueInfecte);

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->bOrientRotationToMovement = true;
		M->RotationRate = FRotator(0.f, 480.f, 0.f);
		M->MaxWalkSpeed = 120.f;
		M->JumpZVelocity = 480.f;
	}
	GetCapsuleComponent()->InitCapsuleSize(38.f, 90.f);

	if (USkeletalMeshComponent* Corps = GetMesh())
	{
		Corps->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Corps->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		Corps->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		Corps->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Corps->SetGenerateOverlapEvents(false);
	}
}

void AScientifiqueInfecte::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AScientifiqueInfecte, Etat);
	DOREPLIFETIME(AScientifiqueInfecte, bNoir);
	DOREPLIFETIME(AScientifiqueInfecte, TailleCm);
	DOREPLIFETIME(AScientifiqueInfecte, TailleFeu);
}

float AScientifiqueInfecte::Maintenant() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void AScientifiqueInfecte::BeginPlay()
{
	Super::BeginPlay();
	ChargerApparence();
}

void AScientifiqueInfecte::EndPlay(const EEndPlayReason::Type Raison)
{
	EteindreCasque();
	Super::EndPlay(Raison);
}

void AScientifiqueInfecte::Preparer(const FReglagesInfectes& InReglages, bool bInNoir, const FVector& InRepaire, AInfectesChef* InChef)
{
	Reglages = InReglages;
	bNoir = bInNoir;
	TailleCm = Reglages.TailleCm * FMath::FRandRange(0.95f, 1.05f);
	TailleFeu = Reglages.TailleFeuCasque;
	Repaire = InRepaire;
	Chef = InChef;
	Vie = 100.f;
	Etat = EEtatInfecte::Roder;
	PauseJusqua = Maintenant() + FMath::FRandRange(0.5f, 3.f);
	DernierePosition = GetActorLocation();
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->MaxWalkSpeed = Reglages.VitesseMarche;
	}
	bApparenceChargee = false;
	ChargerApparence();
	UE_LOG(LogTemp, Log, TEXT("[Infectes] Un scientifique infecte (%s) rode a %s."), bNoir ? TEXT("noir") : TEXT("jaune"), *GetActorLocation().ToCompactString());
}

void AScientifiqueInfecte::OnRep_Apparence()
{
	bApparenceChargee = false;
	ChargerApparence();
}

UAnimSequence* AScientifiqueInfecte::Anim(const TCHAR* Nom) const
{
	UAnimSequence* const* A = Anims.Find(FName(Nom));
	return A ? *A : nullptr;
}

FName AScientifiqueInfecte::OsTete() const
{
	const USkeletalMeshComponent* Corps = GetMesh();
	const USkeletalMesh* Peau = Corps ? Corps->SkeletalMesh : nullptr;
	if (!Peau)
	{
		return NAME_None;
	}
	const FReferenceSkeleton& Os = Peau->GetRefSkeleton();
	for (int32 i = 0; i < Os.GetNum(); ++i)
	{
		const FString Nom = Os.GetBoneName(i).ToString().ToLower();
		if (Nom.EndsWith(TEXT("head")))
		{
			return Os.GetBoneName(i);
		}
	}
	return NAME_None;
}

void AScientifiqueInfecte::ChargerApparence()
{
	USkeletalMeshComponent* Corps = GetMesh();
	if (!Corps)
	{
		return;
	}
	USkeletalMesh* Peau = LoadObject<USkeletalMesh>(nullptr, DOSSIER_INFECTE TEXT("/SK_Infecte.SK_Infecte"), nullptr, LOAD_NoWarn);
	if (!Peau)
	{
		static bool bDejaDit = false;
		if (!bDejaDit)
		{
			bDejaDit = true;
			UE_LOG(LogTemp, Warning, TEXT("[Infectes] Corps introuvable (%s/SK_Infecte) : lancez Tools\\Infectes\\INSTALLER_SCIENTIFIQUES_INFECTES.bat."), DOSSIER_INFECTE);
		}
		return;
	}
	if (Corps->SkeletalMesh != Peau)
	{
		Corps->SetSkeletalMesh(Peau);
	}

	// Couleurs : combinaison noire = M_InfecteNoir, jaune = celle du corps (M_Infecte)
	if (bNoir)
	{
		if (UMaterialInterface* Noir = LoadObject<UMaterialInterface>(nullptr, DOSSIER_INFECTE TEXT("/M_InfecteNoir.M_InfecteNoir"), nullptr, LOAD_NoWarn))
		{
			for (int32 i = 0; i < Corps->GetNumMaterials(); ++i)
			{
				Corps->SetMaterial(i, Noir);
			}
		}
	}
	else
	{
		Corps->EmptyOverrideMaterials();
	}

	// Taille : le corps importe mesure "Hauteur" ; on veut TailleCm
	const FBoxSphereBounds Boite = Peau->GetImportedBounds();
	const float Hauteur = FMath::Max(10.f, Boite.BoxExtent.Z * 2.f);
	const float Echelle = TailleCm / Hauteur;
	Corps->SetRelativeScale3D(FVector(Echelle));
	const float DemiHauteur = TailleCm * 0.5f;
	GetCapsuleComponent()->SetCapsuleSize(FMath::Max(30.f, TailleCm * 0.21f), DemiHauteur);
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
	if (bModeleTrouve && Etat != EEtatInfecte::Mort)
	{
		for (int32 Canal = 0; Canal < (int32)ECC_MAX; ++Canal)
		{
			const ECollisionChannel C = (ECollisionChannel)Canal;
			Corps->SetCollisionResponseToChannel(C, ReponsesCorps.GetResponse(C));
			GetCapsuleComponent()->SetCollisionResponseToChannel(C, ReponsesCapsule.GetResponse(C));
		}
	}
	if (Etat != EEtatInfecte::Mort)
	{
		Corps->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Corps->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
	Corps->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// Animations (importees par l'installateur). Plusieurs noms possibles : la 1re trouvee est gardee.
	struct FChoix { const TCHAR* Cle; const TCHAR* Noms[3]; bool bSurPlace; };
	const FChoix Choix[] = {
		{ TEXT("Repos"), { TEXT("Repos"), TEXT("Repos2"), nullptr }, true },
		{ TEXT("Marche"), { TEXT("Marche"), TEXT("Marche2"), nullptr }, true },
		{ TEXT("Course"), { TEXT("Course"), TEXT("Course2"), TEXT("Course3") }, true },
		{ TEXT("Lancer"), { TEXT("Lancer"), nullptr, nullptr }, true },
		{ TEXT("Cri"), { TEXT("Cri"), nullptr, nullptr }, true },
		{ TEXT("Touche"), { TEXT("Touche"), nullptr, nullptr }, true },
		{ TEXT("Mort"), { TEXT("Mort"), TEXT("Mort2"), nullptr }, false },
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
				const FString Chemin = FString::Printf(TEXT("%s/Anims/A_Infecte_%s_Anim.A_Infecte_%s_Anim"), DOSSIER_INFECTE, Nom, Nom);
				if (UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *Chemin, nullptr, LOAD_NoWarn))
				{
					Anims.Add(FName(C.Cle), A);
					break;
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[Infectes] %d animations trouvees sur 7."), Anims.Num());
	}
	for (const FChoix& C : Choix)
	{
		if (UAnimSequence* A = Anim(C.Cle))
		{
			if (C.bSurPlace)
			{
				// Animations Mixamo qui avancent toutes seules : gardees sur place
				A->bForceRootLock = Reglages.bBloquerAvance || !HasAuthority();
				A->RootMotionRootLock = ERootMotionRootLock::RefPose;
			}
		}
	}
	AnimEnCours = nullptr;
	bApparenceChargee = true;
	if (Etat != EEtatInfecte::Mort)
	{
		AllumerCasque();
	}
}

void AScientifiqueInfecte::AllumerCasque()
{
	if (GetNetMode() == NM_DedicatedServer || !GetMesh() || !GetMesh()->SkeletalMesh)
	{
		return;
	}
	const FName Tete = OsTete();
	if (!FeuCasque && TailleFeu > 0.f)
	{
		if (UParticleSystem* Feu = ParticuleFeu())
		{
			FeuCasque = NewObject<UParticleSystemComponent>(this);
			FeuCasque->SetTemplate(Feu);
			FeuCasque->bAutoActivate = true;
			FeuCasque->SetupAttachment(GetMesh(), Tete);
			FeuCasque->RegisterComponent();
		}
	}
	if (FeuCasque)
	{
		// Le feu sort du haut du casque, a la taille voulue quelle que soit l'echelle du corps
		FeuCasque->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Tete);
		FeuCasque->SetAbsolute(false, false, true);
		FeuCasque->SetWorldScale3D(FVector(TailleFeu));
		FeuCasque->SetRelativeLocation(FVector::ZeroVector);
	}
	if (!LueurCasque)
	{
		LueurCasque = NewObject<UPointLightComponent>(this);
		LueurCasque->SetupAttachment(GetMesh(), Tete);
		LueurCasque->SetIntensity(2200.f);
		LueurCasque->SetAttenuationRadius(420.f);
		LueurCasque->SetLightColor(FLinearColor(1.f, 0.4f, 0.08f));
		LueurCasque->SetCastShadows(false);
		LueurCasque->RegisterComponent();
	}
}

void AScientifiqueInfecte::EteindreCasque()
{
	if (FeuCasque)
	{
		FeuCasque->DeactivateSystem();
		FeuCasque->DestroyComponent();
		FeuCasque = nullptr;
	}
	if (LueurCasque)
	{
		LueurCasque->DestroyComponent();
		LueurCasque = nullptr;
	}
}

void AScientifiqueInfecte::Jouer(UAnimSequence* A, bool bBoucle, float Vitesse)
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

void AScientifiqueInfecte::Tick(float DeltaSeconds)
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
void AScientifiqueInfecte::TickAffichage(float Dt)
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

	// De loin : animation 15 fois par seconde, flammes du casque coupees (fluidite)
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			const float D2 = FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation());
			const float Voulu = D2 > FMath::Square(4000.f) ? 1.f / 15.f : 0.f;
			if (Corps->PrimaryComponentTick.TickInterval != Voulu)
			{
				Corps->SetComponentTickInterval(Voulu);
			}
			const bool bEffets = D2 < FMath::Square(Reglages.DistanceEffets * 100.f);
			if (FeuCasque && FeuCasque->IsActive() != bEffets)
			{
				if (bEffets) FeuCasque->ActivateSystem(true); else FeuCasque->DeactivateSystem();
			}
			if (LueurCasque)
			{
				LueurCasque->SetVisibility(bEffets);
				if (bEffets)
				{
					// la flamme vacille
					LueurCasque->SetIntensity(1800.f + 700.f * FMath::Abs(FMath::Sin(T * 13.f + GetUniqueID())));
				}
			}
		}
	}

	if (Etat == EEtatInfecte::Mort)
	{
		if (!bMortJouee)
		{
			bMortJouee = true;
			EteindreCasque();
			Jouer(Anim(TEXT("Mort")), false);
		}
		return;
	}
	if (T < ActionJusqua)
	{
		return; // un cri, un lancer... en cours
	}
	const float Vitesse = GetVelocity().Size2D();
	if (Vitesse > 280.f)
	{
		UAnimSequence* Course = Anim(TEXT("Course"));
		Jouer(Course ? Course : Anim(TEXT("Marche")), true, FMath::Clamp(Vitesse / 520.f, 0.8f, 1.5f));
	}
	else if (Vitesse > 20.f)
	{
		Jouer(Anim(TEXT("Marche")), true, FMath::Clamp(Vitesse / 120.f, 0.7f, 1.8f));
	}
	else
	{
		Jouer(Anim(TEXT("Repos")), true);
	}
}

void AScientifiqueInfecte::MulticastAction_Implementation(uint8 Action)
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
	float Max = 1.2f;
	switch (Action)
	{
	case ActionCri: Nom = TEXT("Cri"); Max = 1.3f; break;
	case ActionLancer: Nom = TEXT("Lancer"); Vitesse = 1.3f; Max = 0.9f; break;
	case ActionTouche: Nom = TEXT("Touche"); Vitesse = 1.5f; Max = 0.5f; break;
	default: return;
	}
	if (UAnimSequence* A = Anim(Nom))
	{
		Jouer(A, false, Vitesse);
		ActionJusqua = Maintenant() + FMath::Min(A->GetPlayLength() / Vitesse, Max);
	}
	if (Action == ActionCri)
	{
		if (USoundBase* S = SonFeu())
		{
			UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation(), 0.5f, 0.6f);
		}
	}
}

void AScientifiqueInfecte::MulticastSang_Implementation(FVector Lieu)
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
			Sang->AddToRoot();
		}
	}
	if (Sang)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), Sang, Lieu, FRotator::ZeroRotator, FVector(0.8f), true);
	}
}

void AScientifiqueInfecte::MulticastMort_Implementation(bool bTete)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	bMortJouee = false;
	Etat = EEtatInfecte::Mort;
	const FVector Tete = GetActorLocation() + FVector(0.f, 0.f, TailleCm * 0.42f);
	if (UParticleSystem* Fumee = ParticuleFumee())
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), Fumee, Tete, FRotator::ZeroRotator, FVector(0.6f), true);
	}
	if (bTete)
	{
		MulticastSang_Implementation(Tete);
	}
}

void AScientifiqueInfecte::MulticastMessage_Implementation(APlayerState* Pour, const FString& Texte, FLinearColor Couleur, int32 XP)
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
		DonnerXP(W, XP, TEXT("Scientifique infecte"));
	}
	// Pas plus d'un message toutes les 4 secondes (plusieurs infectes peuvent crier en meme temps)
	static float Dernier = -100.f;
	const float T = W->GetRealTimeSeconds();
	if (XP <= 0 && T - Dernier < 4.f)
	{
		return;
	}
	Dernier = T;
	MessageEcran(W, Texte, Couleur, 3.f);
}

// ----------------------------------------------------------------- serveur
void AScientifiqueInfecte::TickServeur(float Dt)
{
	if (Etat == EEtatInfecte::Mort || bParti)
	{
		return;
	}
	// Le cerveau reflechit 10 fois par seconde (le deplacement, lui, reste fluide)
	Accumule += Dt;
	if (Accumule < 0.1f)
	{
		if (!But.IsZero() && Maintenant() >= ActionJusquaServeur && (Etat == EEtatInfecte::Poursuite || Maintenant() >= PauseJusqua))
		{
			FVector Dir = But - GetActorLocation();
			Dir.Z = 0.f;
			if (Dir.SizeSquared() > 80.f * 80.f)
			{
				if (Maintenant() < ContournerJusqua)
				{
					Dir = Dir.RotateAngleAxis(70.f * CoteContournement, FVector::UpVector);
				}
				AddMovementInput(Dir.GetSafeNormal(), 1.f);
			}
		}
		return;
	}
	const float Pas = Accumule;
	Accumule = 0.f;
	const float T = Maintenant();

	// Boule de feu en cours : elle part au milieu du geste
	if (BoulePrevueA > 0.f && T >= BoulePrevueA)
	{
		BoulePrevueA = -1.f;
		LacherBouleMaintenant();
	}

	// Loin de tous les joueurs depuis 20 s : il s'en va (un autre viendra plus pres)
	if (!bTest && DistanceJoueurLePlusProche(GetWorld(), GetActorLocation()) > Reglages.DistanceDisparition * 100.f)
	{
		LoinDepuis += Pas;
		if (LoinDepuis > 20.f)
		{
			Partir();
			return;
		}
	}
	else if (Etat != EEtatInfecte::Poursuite)
	{
		LoinDepuis = 0.f;
	}

	switch (Etat)
	{
	case EEtatInfecte::Roder:
	case EEtatInfecte::Alerte:  Roder(Pas); break;
	case EEtatInfecte::Poursuite: Poursuivre(Pas); break;
	default: break;
	}
}

void AScientifiqueInfecte::CourirVers(const FVector& LeBut, float Vitesse)
{
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->MaxWalkSpeed = Vitesse;
	}
	But = LeBut; // suivi entre deux reflexions (voir TickServeur)
	const float T = Maintenant();
	if (T < ActionJusquaServeur)
	{
		return;
	}
	FVector Dir = LeBut - GetActorLocation();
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

bool AScientifiqueInfecte::Voit(APawn* Joueur, APlayerController* PC) const
{
	const FVector Oeil = GetActorLocation() + FVector(0.f, 0.f, TailleCm * 0.4f);
	const FVector Vise = Joueur->GetPawnViewLocation();
	const FVector Vers = Vise - Oeil;
	const float Distance = Vers.Size();
	if (Distance > Reglages.DistanceVue * 100.f && Distance > Reglages.DistanceSentir * 100.f)
	{
		return false;
	}
	if (Distance > Reglages.DistanceSentir * 100.f)
	{
		// Devant lui seulement (champ de vision)
		const float Cos = FMath::Cos(FMath::DegreesToRadians(Reglages.AngleVue * 0.5f));
		if (FVector::DotProduct(GetActorForwardVector(), Vers.GetSafeNormal2D()) < Cos)
		{
			return false;
		}
	}
	// Rien entre les deux (mur, voiture...) ?
	FCollisionQueryParams Params(SCENE_QUERY_STAT(InfecteVue), false);
	Params.AddIgnoredActor(Joueur);
	Params.AddIgnoredActor(this);
	FHitResult Obstacle;
	return !GetWorld()->LineTraceSingleByChannel(Obstacle, Oeil, Vise, ECC_Visibility, Params);
}

bool AScientifiqueInfecte::Surveiller()
{
	APawn* LePlusProche = nullptr;
	float Plus = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		APawn* Joueur = PC ? PC->GetPawn() : nullptr;
		if (!EstVivant(Joueur))
		{
			continue;
		}
		const float D = FVector::DistSquared(Joueur->GetActorLocation(), GetActorLocation());
		if (D < Plus && Voit(Joueur, PC))
		{
			Plus = D;
			LePlusProche = Joueur;
		}
	}
	if (LePlusProche)
	{
		CommencerPoursuite(LePlusProche, true);
		return true;
	}
	return false;
}

void AScientifiqueInfecte::Roder(float Dt)
{
	if (Surveiller())
	{
		return;
	}
	const float T = Maintenant();
	if (T < PauseJusqua)
	{
		if (UCharacterMovementComponent* M = GetCharacterMovement())
		{
			M->MaxWalkSpeed = Reglages.VitesseMarche;
		}
		But = FVector::ZeroVector;
		return;
	}
	if (But.IsZero() || FVector::DistSquared2D(But, GetActorLocation()) < FMath::Square(120.f) || Bloque > 4)
	{
		// Arrive : petite pause, puis il fait les cent pas devant son entree / dans sa foret
		Bloque = 0;
		PauseJusqua = T + FMath::FRandRange(2.f, 7.f);
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = FMath::FRandRange(200.f, 1200.f);
		But = Repaire + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		But.Z = GetActorLocation().Z;
		return;
	}
	CourirVers(But, Reglages.VitesseMarche);
}

void AScientifiqueInfecte::CommencerPoursuite(APawn* Joueur, bool bCri)
{
	if (!EstVivant(Joueur) || Etat == EEtatInfecte::Mort)
	{
		return;
	}
	const bool bNouveau = Etat != EEtatInfecte::Poursuite || Cible.Get() != Joueur;
	Etat = EEtatInfecte::Poursuite;
	Cible = Joueur;
	LoinDepuis = 0.f;
	if (!bNouveau)
	{
		return;
	}
	const float T = Maintenant();
	SetActorRotation(FRotator(0.f, (Joueur->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.f));
	if (bCri)
	{
		MulticastAction(ActionCri);
		ActionJusquaServeur = T + 1.1f; // il hurle avant de courir
	}
	ProchainTir = FMath::Max(ProchainTir, T + 1.6f);
	if (Reglages.bMessages)
	{
		MulticastMessage(Joueur->GetPlayerState(), TEXT("UN SCIENTIFIQUE INFECTE T'A REPERE !"), RougeAlerte, 0);
	}
	UE_LOG(LogTemp, Log, TEXT("[Infectes] Poursuite de %s."), *Joueur->GetName());
}

void AScientifiqueInfecte::PoursuivreTest(APawn* Joueur)
{
	CommencerPoursuite(Joueur, true);
}

void AScientifiqueInfecte::Poursuivre(float Dt)
{
	APawn* J = Cible.Get();
	const float T = Maintenant();
	if (!EstVivant(J))
	{
		// Le joueur est tombe : il retourne roder
		Etat = EEtatInfecte::Roder;
		Cible = nullptr;
		PauseJusqua = T + 3.f;
		But = FVector::ZeroVector;
		return;
	}
	const FVector Vers = J->GetActorLocation() - GetActorLocation();
	const float Distance = Vers.Size2D();
	if (Distance > Reglages.DistanceAbandon * 100.f)
	{
		LoinDepuis += Dt;
		if (LoinDepuis > 8.f)
		{
			Etat = EEtatInfecte::Roder;
			Cible = nullptr;
			But = FVector::ZeroVector;
			Repaire = GetActorLocation(); // il rode la ou il a perdu le joueur
			return;
		}
	}
	else
	{
		LoinDepuis = 0.f;
	}

	// Boule de feu des qu'il est a portee et qu'il le voit
	if (Distance < Reglages.PorteeTir * 100.f && T >= ProchainTir && T >= ActionJusquaServeur)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(InfecteTir), false);
		Params.AddIgnoredActor(J);
		Params.AddIgnoredActor(this);
		FHitResult Obstacle;
		const FVector Main = GetActorLocation() + FVector(0.f, 0.f, TailleCm * 0.3f);
		if (!GetWorld()->LineTraceSingleByChannel(Obstacle, Main, J->GetPawnViewLocation() - FVector(0.f, 0.f, 30.f), ECC_Visibility, Params))
		{
			LancerBoule(J);
			return;
		}
	}

	if (Distance < 260.f)
	{
		// Tout pres : il s'arrete face au joueur (et continue de lancer)
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Vers.Rotation().Yaw, 0.f), Dt, 8.f));
		But = FVector::ZeroVector;
		return;
	}
	CourirVers(J->GetActorLocation(), Reglages.VitesseCourse);
}

void AScientifiqueInfecte::LancerBoule(APawn* Victime)
{
	const float T = Maintenant();
	CibleDuTir = Victime;
	SetActorRotation(FRotator(0.f, (Victime->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.f));
	BoulePrevueA = T + 0.4f;
	ActionJusquaServeur = T + 0.8f; // il s'arrete pour lancer
	ProchainTir = T + Reglages.TirToutesLes * FMath::FRandRange(0.85f, 1.2f);
	But = FVector::ZeroVector;
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->StopMovementImmediately();
	}
	MulticastAction(ActionLancer);
}

void AScientifiqueInfecte::LacherBouleMaintenant()
{
	APawn* Victime = CibleDuTir.Get();
	if (!EstVivant(Victime) || Etat == EEtatInfecte::Mort)
	{
		return;
	}
	const FVector Devant = GetActorForwardVector();
	const FVector Droite = GetActorRightVector();
	const FVector Depart = GetActorLocation() + Devant * 55.f + Droite * 22.f + FVector(0.f, 0.f, TailleCm * 0.3f);

	// Vise la poitrine, un peu en avance sur sa course
	FVector Vise = Victime->GetActorLocation() + FVector(0.f, 0.f, 25.f);
	const float Temps = FVector::Dist(Depart, Vise) / FMath::Max(100.f, Reglages.VitesseBoule);
	Vise += Victime->GetVelocity() * Temps * 0.6f;
	FVector Dir = (Vise - Depart).GetSafeNormal();
	if (Reglages.PrecisionDegres > 0.f)
	{
		Dir = FMath::VRandCone(Dir, FMath::DegreesToRadians(Reglages.PrecisionDegres));
	}

	const FTransform Ou(Dir.Rotation(), Depart);
	ABouleDeFeuInfecte* Boule = GetWorld()->SpawnActorDeferred<ABouleDeFeuInfecte>(ABouleDeFeuInfecte::StaticClass(), Ou, this, this,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Boule)
	{
		return;
	}
	Boule->Lancer(Depart, Dir * Reglages.VitesseBoule, Reglages.DegatsBoulePourcent, Reglages.BruleSecondes, this);
	UGameplayStatics::FinishSpawningActor(Boule, Ou);
}

float AScientifiqueInfecte::TakeDamage(float Degats, FDamageEvent const& Evenement, AController* Auteur, AActor* Causeur)
{
	if (!HasAuthority() || Etat == EEtatInfecte::Mort || bParti || Degats <= 0.f)
	{
		return 0.f;
	}
	if (Causeur && Causeur->Tags.Contains(MarqueInfecte))
	{
		return 0.f; // un infecte ne blesse pas un autre infecte
	}
	bool bTete = false;
	FVector Impact = GetActorLocation() + FVector(0.f, 0.f, TailleCm * 0.2f);
	if (Evenement.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(Evenement);
		const FString Os = Point.HitInfo.BoneName.ToString().ToLower();
		bTete = Os.Contains(TEXT("head")) || Os.Contains(TEXT("neck"));
		if (!Point.HitInfo.ImpactPoint.IsZero())
		{
			Impact = Point.HitInfo.ImpactPoint;
			// Pas d'os (tir sur la capsule) : la hauteur de l'impact decide
			if (!bTete && Point.HitInfo.BoneName.IsNone())
			{
				bTete = Impact.Z > GetActorLocation().Z + TailleCm * 0.5f - 32.f;
			}
		}
	}
	if (Auteur == nullptr && Causeur)
	{
		Auteur = Causeur->GetInstigatorController();
	}
	MulticastSang(Impact);

	if (bTete && Reglages.bTeteTue)
	{
		Mourir(Auteur, true);
		return Degats;
	}
	Vie -= Reglages.DegatsCorpsPourcent;
	UE_LOG(LogTemp, Log, TEXT("[Infectes] Touche au corps : vie %.0f %%."), FMath::Max(0.f, Vie));
	if (Vie <= 0.5f)
	{
		Mourir(Auteur, false);
		return Degats;
	}
	MulticastAction(ActionTouche);
	APawn* Tireur = Auteur ? Auteur->GetPawn() : nullptr;
	if (Tireur && Tireur->IsPlayerControlled() && Etat != EEtatInfecte::Poursuite)
	{
		CommencerPoursuite(Tireur, false);
	}
	return Degats;
}

void AScientifiqueInfecte::Mourir(AController* Tueur, bool bTete)
{
	Etat = EEtatInfecte::Mort;
	BoulePrevueA = -1.f;
	But = FVector::ZeroVector;
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->StopMovementImmediately();
		M->DisableMovement();
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (GetMesh())
	{
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	MulticastMort(bTete);
	APlayerState* PS = Tueur ? Tueur->PlayerState : nullptr;
	const int32 XP = bTete ? Reglages.XPTete : Reglages.XPTue;
	if (PS)
	{
		MulticastMessage(PS, bTete
			? FString::Printf(TEXT("INFECTE ELIMINE - TIR A LA TETE ! +%d XP"), XP)
			: FString::Printf(TEXT("INFECTE ELIMINE ! +%d XP"), XP), Or, XP);
	}
	if (AInfectesChef* LeChef = Chef.Get())
	{
		LeChef->SignalerMort();
	}
	SetLifeSpan(8.f);
	UE_LOG(LogTemp, Log, TEXT("[Infectes] Abattu%s par %s."), bTete ? TEXT(" (tete)") : TEXT(""), PS ? *PS->GetPlayerName() : TEXT("?"));
}

void AScientifiqueInfecte::Partir()
{
	if (bParti)
	{
		return;
	}
	bParti = true;
	Destroy();
}

FString AScientifiqueInfecte::Resume() const
{
	static const TCHAR* Noms[] = { TEXT("rode"), TEXT("alerte"), TEXT("poursuit un joueur"), TEXT("mort") };
	return FString::Printf(TEXT("%s (%s), vie %.0f %%, a %s"), Noms[FMath::Clamp((int32)Etat, 0, 3)], bNoir ? TEXT("noir") : TEXT("jaune"),
		Vie, *GetActorLocation().ToCompactString());
}

// ===================================================================================
//  AInfectesChef
// ===================================================================================
AInfectesChef::AInfectesChef()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f;
	bReplicates = false; // le chef ne vit que sur le serveur ; les infectes, eux, sont repliques
	SetCanBeDamaged(false);
}

bool AInfectesChef::EstServeur() const
{
	return GetNetMode() != NM_Client;
}

void AInfectesChef::BeginPlay()
{
	Super::BeginPlay();
	RelireReglages();
	ProchaineApparition = GetWorld()->GetTimeSeconds() + 15.f;
	UE_LOG(LogTemp, Log, TEXT("[Infectes] Pret : %d scientifiques infectes autour des joueurs."), Reglages.NombreInfectes);
}

void AInfectesChef::RelireReglages()
{
	LireFichierReglages(Reglages);
}

void AInfectesChef::JoueursVivants(TArray<APawn*>& Resultat) const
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

void AInfectesChef::SignalerMort()
{
	ProchaineApparition = FMath::Max(ProchaineApparition, GetWorld()->GetTimeSeconds() + Reglages.ReapparitionSecondes);
}

void AInfectesChef::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!EstServeur())
	{
		return;
	}
	UWorld* W = GetWorld();
	const float T = W->GetTimeSeconds();
	Infectes.RemoveAll([](AScientifiqueInfecte* I) { return !IsValid(I) || I->EstParti(); });

	// Le plugin ChellesOptimisation gele les PNJ loin du joueur : les infectes doivent pouvoir
	// finir leur poursuite ou repartir (ils ne coutent presque rien)
	for (AScientifiqueInfecte* I : Infectes)
	{
		if (!I->IsActorTickEnabled())
		{
			I->SetActorTickEnabled(true);
		}
		if (UCharacterMovementComponent* M = I->GetCharacterMovement())
		{
			if (!M->IsComponentTickEnabled())
			{
				M->SetComponentTickEnabled(true);
			}
		}
	}

	if (!Reglages.bActif)
	{
		return;
	}
	TArray<APawn*> Joueurs;
	JoueursVivants(Joueurs);
	if (Joueurs.Num() == 0 || T < ProchaineApparition)
	{
		return;
	}
	if (!bRepairesCherches)
	{
		ChercherRepaires();
	}
	int32 Vivants = 0;
	for (AScientifiqueInfecte* I : Infectes)
	{
		if (IsValid(I) && !I->EstMort())
		{
			++Vivants;
		}
	}
	if (Vivants >= Reglages.NombreInfectes)
	{
		return;
	}

	// Un joueur au hasard ; une entree d'immeuble ou un coin de foret a bonne distance, hors de sa vue si possible
	APawn* Joueur = Joueurs[FMath::RandRange(0, Joueurs.Num() - 1)];
	const FVector Pos = Joueur->GetActorLocation();
	const float Min = Reglages.DistanceApparitionMin * 100.f;
	const float Max = Reglages.DistanceApparitionMax * 100.f;
	FVector Vue = Joueur->GetControlRotation().Vector();
	Vue.Z = 0.f;
	Vue.Normalize();

	const bool bImmeuble = FMath::FRandRange(0.f, 100.f) < Reglages.PartDevantImmeubles;
	auto Candidats = [&](const TArray<FVector>& Endroits, TArray<FVector>& Caches, TArray<FVector>& Visibles)
	{
		for (const FVector& R : Endroits)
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
	};
	TArray<FVector> Caches, Visibles;
	Candidats(bImmeuble ? Entrees : Forets, Caches, Visibles);
	if (Caches.Num() + Visibles.Num() == 0)
	{
		Candidats(bImmeuble ? Forets : Entrees, Caches, Visibles); // l'autre sorte d'endroit
	}
	TArray<FVector>& Choix = Caches.Num() ? Caches : Visibles;
	FVector Sol;
	FVector LeRepaire;
	bool bTrouve = false;
	for (int32 Essai = 0; Essai < 6 && Choix.Num() && !bTrouve; ++Essai)
	{
		LeRepaire = Choix[FMath::RandRange(0, Choix.Num() - 1)];
		bTrouve = TrouverSol(LeRepaire, 0.f, 400.f, Sol, nullptr);
	}
	if (!bTrouve)
	{
		// Ni entree ni foret a cote : un coin au hasard autour du joueur
		bTrouve = TrouverSol(Pos, Min, Max, Sol, Joueur);
		LeRepaire = Sol;
	}
	ProchaineApparition = T + 3.f; // un par un, pas tous d'un coup
	if (bTrouve)
	{
		if (AScientifiqueInfecte* I = FaireApparaitre(Sol, LeRepaire))
		{
			Infectes.Add(I);
		}
	}
}

bool AInfectesChef::TrouverSol(const FVector& Autour, float DistMin, float DistMax, FVector& Resultat, const APawn* Joueur) const
{
	UWorld* W = GetWorld();
	const float DemiHauteur = Reglages.TailleCm * 0.55f;
	const float Rayon = Reglages.TailleCm * 0.21f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(InfecteSol), false);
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
			const float Dos = FMath::Atan2(-Vue.Y, -Vue.X); // de preference dans son dos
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

AScientifiqueInfecte* AInfectesChef::FaireApparaitre(const FVector& Sol, const FVector& LeRepaire)
{
	UWorld* W = GetWorld();
	const float DemiHauteur = Reglages.TailleCm * 0.55f;
	const FTransform Ou(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Sol + FVector(0.f, 0.f, DemiHauteur + 5.f));
	AScientifiqueInfecte* I = W->SpawnActorDeferred<AScientifiqueInfecte>(AScientifiqueInfecte::StaticClass(), Ou, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
	if (!I)
	{
		return nullptr;
	}
	// couleur et taille choisies AVANT l'arrivee chez les joueurs
	const bool bNoir = FMath::FRandRange(0.f, 100.f) < Reglages.PartNoirs;
	I->bNoir = bNoir;
	I->TailleCm = Reglages.TailleCm;
	I->TailleFeu = Reglages.TailleFeuCasque;
	UGameplayStatics::FinishSpawningActor(I, Ou);
	if (!IsValid(I))
	{
		return nullptr;
	}
	if (!I->GetController())
	{
		I->SpawnDefaultController();
	}
	I->Preparer(Reglages, bNoir, LeRepaire, this);
	++Compteur;
	return I;
}

void AInfectesChef::ChercherRepaires()
{
	bRepairesCherches = true;
	Entrees.Reset();
	Forets.Reset();
	const double Debut = FPlatformTime::Seconds();

	const float Case = 1200.f;
	TMap<FIntPoint, TArray<FVector>> Grille;
	int32 NbArbres = 0, NbPortes = 0, NbImmeubles = 0;

	auto AjouterArbre = [&](const FVector& P)
	{
		Grille.FindOrAdd(FIntPoint(FMath::FloorToInt(P.X / Case), FMath::FloorToInt(P.Y / Case))).Add(P);
		++NbArbres;
	};

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (!A || A->IsA<APawn>() || A->IsA<AVolume>() || A->Tags.Contains(MarqueInfecte))
		{
			continue;
		}
		const FString NomActeur = A->GetName();
		const FString ClasseActeur = A->GetClass()->GetName();
		if (ClasseActeur.Contains(TEXT("Landscape")) || ClasseActeur.Contains(TEXT("Sky")) || ClasseActeur.Contains(TEXT("Water")))
		{
			continue;
		}
		const bool bActeurPorte = ContientUnMot(NomActeur, Reglages.MotsEntree);
		const bool bActeurImmeuble = ContientUnMot(NomActeur, Reglages.MotsImmeuble);

		TInlineComponentArray<UPrimitiveComponent*> Composants(A);
		for (UPrimitiveComponent* C : Composants)
		{
			if (!C || !C->IsRegistered() || !C->IsVisible() || C->bHiddenInGame)
			{
				continue;
			}
			UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(C);
			const bool bSprite = C->GetClass()->GetName().Contains(TEXT("Sprite")); // facades photo Paper2D
			if (!SM && !bSprite)
			{
				continue;
			}
			const FString NomMesh = (SM && SM->GetStaticMesh()) ? SM->GetStaticMesh()->GetName() : FString();

			// Arbres -> forets
			if (SM && ContientUnMot(NomMesh, Reglages.MotsForet))
			{
				if (UInstancedStaticMeshComponent* ISM = Cast<UInstancedStaticMeshComponent>(SM))
				{
					const int32 N = ISM->GetInstanceCount();
					const int32 Saut = FMath::Max(1, N / 3000);
					for (int32 i = 0; i < N; i += Saut)
					{
						FTransform Tr;
						if (ISM->GetInstanceTransform(i, Tr, true))
						{
							AjouterArbre(Tr.GetLocation());
						}
					}
				}
				else
				{
					AjouterArbre(C->GetComponentLocation());
				}
				continue;
			}
			if (Cast<UInstancedStaticMeshComponent>(SM))
			{
				continue; // herbe, fleurs, cailloux...
			}

			// Portes / entrees reconnues par leur nom
			const FBoxSphereBounds B = C->Bounds;
			const FVector Ex = B.BoxExtent;
			const float Bas = B.Origin.Z - Ex.Z;
			if (bActeurPorte || ContientUnMot(NomMesh, Reglages.MotsEntree))
			{
				Entrees.Add(FVector(B.Origin.X, B.Origin.Y, Bas));
				++NbPortes;
				continue;
			}

			// Immeubles : par le nom, ou par la forme (haut et large, mais pas une tuile entiere de la ville)
			const float Hauteur = Ex.Z * 2.f;
			const float Large = FMath::Max(Ex.X, Ex.Y);
			const float Etroit = FMath::Min(Ex.X, Ex.Y);
			const bool bForme = Hauteur >= Reglages.HauteurImmeubleMin && Hauteur < 15000.f && Large >= 300.f && Large <= 8000.f;
			if (!bForme && !(bActeurImmeuble || ContientUnMot(NomMesh, Reglages.MotsImmeuble)))
			{
				continue;
			}
			if (Large < 200.f || Large > 8000.f)
			{
				continue;
			}
			// Le pied d'une facade, 2,5 m devant (cote au hasard). Facade fine : devant ou derriere.
			const bool bX = Ex.X >= Ex.Y; // la facade s'etend le long de X
			const float Cote = FMath::RandBool() ? 1.f : -1.f;
			FVector Pied;
			if (Etroit < 120.f)
			{
				Pied = bX ? FVector(B.Origin.X, B.Origin.Y + Cote * (Ex.Y + 250.f), Bas) : FVector(B.Origin.X + Cote * (Ex.X + 250.f), B.Origin.Y, Bas);
			}
			else if (FMath::RandBool())
			{
				Pied = FVector(B.Origin.X, B.Origin.Y + Cote * (Ex.Y + 250.f), Bas);
			}
			else
			{
				Pied = FVector(B.Origin.X + Cote * (Ex.X + 250.f), B.Origin.Y, Bas);
			}
			Entrees.Add(Pied);
			++NbImmeubles;
		}
	}
	int32 NbForets = 0;
	for (const TPair<FIntPoint, TArray<FVector>>& Paire : Grille)
	{
		if (Paire.Value.Num() >= Reglages.ArbresPourForet)
		{
			FVector Somme = FVector::ZeroVector;
			for (const FVector& P : Paire.Value)
			{
				Somme += P;
			}
			Forets.Add(Somme / Paire.Value.Num());
			++NbForets;
		}
	}
	while (Entrees.Num() > 800)
	{
		Entrees.RemoveAtSwap(FMath::RandRange(0, Entrees.Num() - 1));
	}
	while (Forets.Num() > 400)
	{
		Forets.RemoveAtSwap(FMath::RandRange(0, Forets.Num() - 1));
	}
	UE_LOG(LogTemp, Log, TEXT("[Infectes] Repaires : %d entrees (%d portes + %d immeubles), %d coins de foret (%d arbres) en %.0f ms."),
		Entrees.Num(), NbPortes, NbImmeubles, NbForets, NbArbres, (FPlatformTime::Seconds() - Debut) * 1000.0);
}

void AInfectesChef::ForcerApparition(APawn* Pres, bool bPoursuivre)
{
	if (!Pres)
	{
		return;
	}
	FVector Sol;
	if (!TrouverSol(Pres->GetActorLocation(), 1200.f, 2500.f, Sol, Pres))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Infectes] Pas de place libre autour du joueur."));
		return;
	}
	if (AScientifiqueInfecte* I = FaireApparaitre(Sol, Sol))
	{
		I->bTest = true;
		Infectes.Add(I);
		if (bPoursuivre)
		{
			I->PoursuivreTest(Pres);
		}
		UE_LOG(LogTemp, Log, TEXT("[Infectes] Infecte de test a %.0f m."), FVector::Dist(Sol, Pres->GetActorLocation()) / 100.f);
	}
}

void AInfectesChef::Info() const
{
	UE_LOG(LogTemp, Log, TEXT("[Infectes] %s | %d entrees | %d forets | %d en jeu | %d apparus depuis le debut"),
		Reglages.bActif ? TEXT("ACTIF") : TEXT("coupe (Actif=Non)"), Entrees.Num(), Forets.Num(), Infectes.Num(), Compteur);
	for (AScientifiqueInfecte* I : Infectes)
	{
		if (IsValid(I))
		{
			UE_LOG(LogTemp, Log, TEXT("[Infectes]   - %s"), *I->Resume());
		}
	}
}
