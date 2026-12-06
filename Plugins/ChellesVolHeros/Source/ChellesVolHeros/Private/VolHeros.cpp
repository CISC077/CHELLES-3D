// CHELLES 3D - Vol des heros : le pack SuperheroFlight complet pour tous les personnages qui volent.
// Voir VolHeros.h pour le principe. Reglages : Plugins\ChellesVolHeros\VolHeros.txt
#include "VolHeros.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "UObject/UnrealType.h"

// Assets du pack SuperheroFlight (Content\SuperheroFlight)
#define CHEMIN_COMPOSANT_VOL TEXT("/Game/SuperheroFlight/Blueprints/Components/BP_SuperheroFlightComponent.BP_SuperheroFlightComponent_C")
#define CHEMIN_ANIM_PACK TEXT("/Game/SuperheroFlight/Characters/Mannequin/Animations/ABP_Player.ABP_Player_C")
#define CHEMIN_MANNEQUIN_PACK TEXT("/Game/SuperheroFlight/Characters/Mannequin/Character/Mesh/SK_Mannequin.SK_Mannequin")
#define CHEMIN_JOUEUR_PACK TEXT("/Game/SuperheroFlight/Blueprints/Characters/BP_Player.BP_Player_C")
#define CHEMIN_ANIMS_VOL TEXT("/Game/SuperheroFlight/Characters/Mannequin/Animations/Flight")

static const FName TagVolHeros(TEXT("ChellesVolHeros"));
/** Nom du composant de vol d'origine dans BP_Player / BP_SpiderMan_Vol : ces personnages volent deja tout seuls */
static const FName NomComposantOrigine(TEXT("SuperheroFlightComponent"));

// ---------------------------------------------------------------------------
// Outils (reflexion : aucune dependance vers le pack ni vers les autres plugins)
// ---------------------------------------------------------------------------
namespace VolHerosOutils
{
	/** Appelle une fonction / un evenement Blueprint ; les parametres booleens recoivent bValeur, les nombres Entier. */
	static bool Appeler(UObject* Objet, const TCHAR* Nom, bool bValeur = false, int32 Entier = 0)
	{
		if (!IsValid(Objet))
		{
			return false;
		}
		UFunction* Fonction = Objet->FindFunction(FName(Nom));
		if (!Fonction)
		{
			return false;
		}
		const int32 Taille = FMath::Max<int32>(Fonction->ParmsSize, 1);
		uint8* Parametres = (uint8*)FMemory_Alloca(Taille);
		FMemory::Memzero(Parametres, Taille);
		for (TFieldIterator<FProperty> It(Fonction); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			FProperty* P = *It;
			P->InitializeValue_InContainer(Parametres);
			if (P->HasAnyPropertyFlags(CPF_ReturnParm))
			{
				continue;
			}
			if (FBoolProperty* B = CastField<FBoolProperty>(P))
			{
				B->SetPropertyValue_InContainer(Parametres, bValeur);
			}
			else if (FByteProperty* Octet = CastField<FByteProperty>(P))
			{
				Octet->SetPropertyValue_InContainer(Parametres, (uint8)FMath::Clamp(Entier, 0, 255));
			}
			else if (FEnumProperty* E = CastField<FEnumProperty>(P))
			{
				E->GetUnderlyingProperty()->SetIntPropertyValue(E->ContainerPtrToValuePtr<void>(Parametres), (int64)Entier);
			}
			else if (FIntProperty* I = CastField<FIntProperty>(P))
			{
				I->SetPropertyValue_InContainer(Parametres, Entier);
			}
		}
		Objet->ProcessEvent(Fonction, Parametres);
		for (TFieldIterator<FProperty> It(Fonction); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			It->DestroyValue_InContainer(Parametres);
		}
		return true;
	}

	static bool LireBool(UObject* Objet, const TCHAR* Nom)
	{
		if (!IsValid(Objet))
		{
			return false;
		}
		if (FBoolProperty* P = FindFProperty<FBoolProperty>(Objet->GetClass(), FName(Nom)))
		{
			return P->GetPropertyValue_InContainer(Objet);
		}
		return false;
	}

	static UObject* LireObjet(UObject* Objet, const TCHAR* Nom)
	{
		if (!IsValid(Objet))
		{
			return nullptr;
		}
		if (FObjectPropertyBase* P = FindFProperty<FObjectPropertyBase>(Objet->GetClass(), FName(Nom)))
		{
			return P->GetObjectPropertyValue_InContainer(Objet);
		}
		return nullptr;
	}

	static bool Oui(const FString& V)
	{
		return V.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || V.Equals(TEXT("1")) || V.Equals(TEXT("True"), ESearchCase::IgnoreCase) || V.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
	}

	/** Nom d'os simplifie : "mixamorig:LeftArm" -> "leftarm", "upperarm_l" -> "upperarml", "Bip01 L Thigh" -> "lthigh" */
	static FString Normaliser(const FString& Nom)
	{
		FString N = Nom.ToLower();
		int32 Pos = INDEX_NONE;
		if (N.FindLastChar(TEXT(':'), Pos))
		{
			N = N.Mid(Pos + 1);
		}
		N.ReplaceInline(TEXT("mixamorig"), TEXT(""));
		N.ReplaceInline(TEXT("bip001"), TEXT(""));
		N.ReplaceInline(TEXT("bip01"), TEXT(""));
		FString Propre;
		Propre.Reserve(N.Len());
		for (TCHAR C : N)
		{
			if (FChar::IsAlnum(C))
			{
				Propre.AppendChar(C);
			}
		}
		// "mixamorig1:" laisse parfois un chiffre devant
		while (Propre.Len() > 1 && FChar::IsDigit(Propre[0]))
		{
			Propre.RemoveAt(0);
		}
		return Propre;
	}

	/** Os du mannequin du pack et leurs noms possibles sur les autres squelettes (Mixamo, Biped, UE4...) */
	struct FOsCanonique
	{
		FString Nom;            // nom exact dans le mannequin du pack
		TArray<FString> Alias;  // noms simplifies acceptes sur le corps du personnage
		FString Enfant;         // os suivant de la chaine (pour orienter le membre)
	};

	static const TArray<FOsCanonique>& Canoniques()
	{
		static TArray<FOsCanonique> Liste;
		if (Liste.Num() > 0)
		{
			return Liste;
		}
		auto Ajouter = [](const FString& Nom, std::initializer_list<FString> Alias, const FString& Enfant)
		{
			FOsCanonique O;
			O.Nom = Nom;
			O.Alias = TArray<FString>(Alias);
			O.Enfant = Enfant;
			Liste.Add(O);
		};
		Ajouter(TEXT("pelvis"), { TEXT("pelvis"), TEXT("hips"), TEXT("hip") }, TEXT("spine_01"));
		Ajouter(TEXT("spine_01"), { TEXT("spine01"), TEXT("spine") }, TEXT("spine_02"));
		Ajouter(TEXT("spine_02"), { TEXT("spine02"), TEXT("spine1") }, TEXT("spine_03"));
		Ajouter(TEXT("spine_03"), { TEXT("spine03"), TEXT("spine2") }, TEXT("neck_01"));
		Ajouter(TEXT("neck_01"), { TEXT("neck01"), TEXT("neck") }, TEXT("head"));
		Ajouter(TEXT("head"), { TEXT("head") }, TEXT(""));

		const TCHAR* Cotes[2][3] = { { TEXT("l"), TEXT("left"), TEXT("l") }, { TEXT("r"), TEXT("right"), TEXT("r") } };
		for (int32 c = 0; c < 2; ++c)
		{
			const FString S = Cotes[c][0];  // suffixe : upperarm_l
			const FString W = Cotes[c][1];  // Mixamo : LeftArm
			const FString P = Cotes[c][2];  // Biped : L UpperArm
			const FString _S = TEXT("_") + S;
			Ajouter(TEXT("clavicle") + _S, { TEXT("clavicle") + S, W + TEXT("shoulder"), P + TEXT("clavicle") }, TEXT("upperarm") + _S);
			Ajouter(TEXT("upperarm") + _S, { TEXT("upperarm") + S, W + TEXT("arm"), P + TEXT("upperarm") }, TEXT("lowerarm") + _S);
			Ajouter(TEXT("lowerarm") + _S, { TEXT("lowerarm") + S, W + TEXT("forearm"), P + TEXT("forearm") }, TEXT("hand") + _S);
			Ajouter(TEXT("hand") + _S, { TEXT("hand") + S, W + TEXT("hand"), P + TEXT("hand") }, TEXT("middle_01") + _S);
			Ajouter(TEXT("thigh") + _S, { TEXT("thigh") + S, W + TEXT("upleg"), P + TEXT("thigh") }, TEXT("calf") + _S);
			Ajouter(TEXT("calf") + _S, { TEXT("calf") + S, W + TEXT("leg"), P + TEXT("calf") }, TEXT("foot") + _S);
			Ajouter(TEXT("foot") + _S, { TEXT("foot") + S, W + TEXT("foot"), P + TEXT("foot") }, TEXT("ball") + _S);
			Ajouter(TEXT("ball") + _S, { TEXT("ball") + S, W + TEXT("toebase"), P + TEXT("toe0"), P + TEXT("toe") }, TEXT(""));

			const TCHAR* Doigts[5][2] = { { TEXT("thumb"), TEXT("0") }, { TEXT("index"), TEXT("1") }, { TEXT("middle"), TEXT("2") }, { TEXT("ring"), TEXT("3") }, { TEXT("pinky"), TEXT("4") } };
			for (int32 d = 0; d < 5; ++d)
			{
				const FString Doigt = Doigts[d][0];
				const FString NumBiped = Doigts[d][1];
				for (int32 n = 1; n <= 3; ++n)
				{
					const FString Nom = FString::Printf(TEXT("%s_0%d"), *Doigt, n) + _S;
					const FString Enfant = n < 3 ? FString::Printf(TEXT("%s_0%d"), *Doigt, n + 1) + _S : FString();
					const FString Biped = P + TEXT("finger") + NumBiped + (n == 1 ? FString() : FString::FromInt(n - 1));
					Ajouter(Nom, { FString::Printf(TEXT("%s0%d"), *Doigt, n) + S, W + TEXT("hand") + Doigt + FString::FromInt(n), Biped }, Enfant);
				}
			}
		}
		return Liste;
	}

	static void RefEnEspaceComposant(const FReferenceSkeleton& Ref, TArray<FTransform>& Sortie)
	{
		const TArray<FTransform>& Pose = Ref.GetRefBonePose();
		const int32 N = Ref.GetNum();
		Sortie.SetNum(N);
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Parent = Ref.GetParentIndex(i);
			Sortie[i] = Parent >= 0 ? Pose[i] * Sortie[Parent] : Pose[i];
		}
	}
}
using namespace VolHerosOutils;

// ---------------------------------------------------------------------------
// Relais reseau
// ---------------------------------------------------------------------------

AVolHerosRelais::AVolHerosRelais()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	NetUpdateFrequency = 1.f;
	SetHidden(true);
}

void AVolHerosRelais::ServeurEsquive_Implementation(uint8 Direction)
{
	if (AVolHeros* Gestion = AVolHeros::Trouver(GetWorld()))
	{
		Gestion->EsquiveDemandee(this, Direction);
	}
}

void AVolHerosRelais::MultiMontage_Implementation(ACharacter* Perso, uint8 Quoi, uint8 Direction, uint8 Style)
{
	if (AVolHeros* Gestion = AVolHeros::Trouver(GetWorld()))
	{
		Gestion->JouerMontage(Perso, Quoi, Direction, Style);
	}
}

// ---------------------------------------------------------------------------
// Gestionnaire
// ---------------------------------------------------------------------------

AVolHeros::AVolHeros()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // apres l'animation du mannequin : on recopie sa pose du moment
	bReplicates = false;
	SetHidden(true);
}

AVolHeros* AVolHeros::Trouver(UWorld* Monde)
{
	if (!Monde)
	{
		return nullptr;
	}
	for (TActorIterator<AVolHeros> It(Monde); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AVolHeros::BeginPlay()
{
	Super::BeginPlay();
	LireReglages();
	StyleChoisi = StyleDepart;
	int32 Sauve = -1;
	if (GConfig && GConfig->GetInt(TEXT("ChellesVolHeros"), TEXT("Style"), Sauve, GGameUserSettingsIni) && Sauve >= 0)
	{
		StyleChoisi = Sauve % 5;
	}
}

void AVolHeros::EndPlay(const EEndPlayReason::Type Raison)
{
	for (FVolantHeros& E : Volants)
	{
		Retirer(E, false);
	}
	Volants.Reset();
	Garde.Reset();
	Super::EndPlay(Raison);
}

void AVolHeros::LireReglages()
{
	bActif = true;
	bCopierAnimations = true;
	bPourLesBots = false;
	ToucheRapide = EKeys::LeftShift;
	ToucheEsquive = EKeys::LeftAlt;
	ToucheViser = EKeys::RightMouseButton;
	ToucheStyleSuivant = EKeys::PageUp;
	ToucheStylePrecedent = EKeys::PageDown;
	StyleDepart = 0;
	DelaiEsquive = 0.6f;
	Exclus.Reset();
	Sons.Reset();
	Sons.Add(TEXT("Son.Esquive"), TEXT("/Game/Audio/Camera/Cam_Whoosh_Short_Cue | 0.9 | 1.0"));
	Sons.Add(TEXT("Son.VolRapide"), TEXT("/Game/SuperPowers/Powers/Speedster/SFX/Cue/WindGust_Cue | 0.8 | 1.1"));
	Sons.Add(TEXT("Son.Style"), TEXT("/Game/Audio/SoundFX/Whoosh3_Cue | 0.6 | 1.2"));
	Sons.Add(TEXT("Son.AtterrissageHeros"), TEXT("/Game/SuperPowers/Powers/Super/SFX/Cue/ShockWave_Cue | 0.9 | 0.9"));

	const FString Chemin = FPaths::ProjectPluginsDir() / TEXT("ChellesVolHeros/VolHeros.txt");
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
	{
		UE_LOG(LogTemp, Log, TEXT("[VolHeros] %s absent : reglages par defaut."), *Chemin);
		return;
	}
	auto Touche = [](const FString& V, const FKey& Defaut)
	{
		const FKey K(*V);
		return K.IsValid() ? K : Defaut;
	};
	for (FString Ligne : Lignes)
	{
		Ligne.TrimStartAndEndInline();
		if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT("#")))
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
		if (Cle.Equals(TEXT("Actif"), ESearchCase::IgnoreCase)) bActif = Oui(Valeur);
		else if (Cle.Equals(TEXT("CopierAnimations"), ESearchCase::IgnoreCase)) bCopierAnimations = Oui(Valeur);
		else if (Cle.Equals(TEXT("PourLesBots"), ESearchCase::IgnoreCase)) bPourLesBots = Oui(Valeur);
		else if (Cle.Equals(TEXT("ToucheVolRapide"), ESearchCase::IgnoreCase)) ToucheRapide = Touche(Valeur, EKeys::LeftShift);
		else if (Cle.Equals(TEXT("ToucheEsquive"), ESearchCase::IgnoreCase)) ToucheEsquive = Touche(Valeur, EKeys::LeftAlt);
		else if (Cle.Equals(TEXT("ToucheViser"), ESearchCase::IgnoreCase)) ToucheViser = Touche(Valeur, EKeys::RightMouseButton);
		else if (Cle.Equals(TEXT("ToucheStyleSuivant"), ESearchCase::IgnoreCase)) ToucheStyleSuivant = Touche(Valeur, EKeys::PageUp);
		else if (Cle.Equals(TEXT("ToucheStylePrecedent"), ESearchCase::IgnoreCase)) ToucheStylePrecedent = Touche(Valeur, EKeys::PageDown);
		else if (Cle.Equals(TEXT("Style"), ESearchCase::IgnoreCase))
		{
			const TCHAR Lettre = Valeur.IsEmpty() ? TEXT('A') : FChar::ToUpper(Valeur[0]);
			StyleDepart = (Lettre >= TEXT('A') && Lettre <= TEXT('E')) ? int32(Lettre - TEXT('A')) : FMath::Clamp(FCString::Atoi(*Valeur) - 1, 0, 4);
		}
		else if (Cle.Equals(TEXT("DelaiEsquive"), ESearchCase::IgnoreCase)) DelaiEsquive = FMath::Max(0.1f, FCString::Atof(*Valeur));
		else if (Cle.Equals(TEXT("Exclus"), ESearchCase::IgnoreCase))
		{
			Valeur.ParseIntoArray(Exclus, TEXT(";"), true);
			for (FString& X : Exclus)
			{
				X.TrimStartAndEndInline();
			}
			Exclus.RemoveAll([](const FString& X) { return X.IsEmpty() || X.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase); });
		}
		else if (Cle.StartsWith(TEXT("Son."), ESearchCase::IgnoreCase))
		{
			Sons.Add(Cle, Valeur);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[VolHeros] Reglages : Actif=%d CopierAnimations=%d Rapide=%s Esquive=%s Viser=%s Styles=%s/%s"),
		bActif, bCopierAnimations, *ToucheRapide.ToString(), *ToucheEsquive.ToString(), *ToucheViser.ToString(),
		*ToucheStyleSuivant.ToString(), *ToucheStylePrecedent.ToString());
}

void AVolHeros::Charger()
{
	if (bChargementFait)
	{
		return;
	}
	bChargementFait = true;
	ClasseComposant = LoadClass<UActorComponent>(nullptr, CHEMIN_COMPOSANT_VOL);
	ClasseAnim = LoadClass<UAnimInstance>(nullptr, CHEMIN_ANIM_PACK);
	ClasseJoueurPack = LoadClass<AActor>(nullptr, CHEMIN_JOUEUR_PACK);
	Mannequin = LoadObject<USkeletalMesh>(nullptr, CHEMIN_MANNEQUIN_PACK);
	if (Mannequin)
	{
		RefEnEspaceComposant(Mannequin->RefSkeleton, RefPackCS);
	}
	bPackManquant = !ClasseComposant;
	if (bPackManquant)
	{
		UE_LOG(LogTemp, Warning, TEXT("[VolHeros] Composant du pack introuvable (%s) : le vol reste celui d'avant."), CHEMIN_COMPOSANT_VOL);
	}
	if (!ClasseAnim || !Mannequin)
	{
		UE_LOG(LogTemp, Warning, TEXT("[VolHeros] Animations du pack introuvables (ABP_Player / SK_Mannequin) : vol sans les gestes du pack."));
	}
	UE_LOG(LogTemp, Log, TEXT("[VolHeros] Pack SuperheroFlight : composant=%s anim=%s mannequin=%s"),
		*GetNameSafe(ClasseComposant), *GetNameSafe(ClasseAnim), *GetNameSafe(Mannequin));
}

bool AVolHeros::EstServeur() const
{
	return GetNetMode() != NM_Client;
}

APlayerController* AVolHeros::PCLocal() const
{
	UWorld* W = GetWorld();
	return W ? W->GetFirstPlayerController() : nullptr;
}

AVolHerosRelais* AVolHeros::MonRelais() const
{
	APlayerController* PC = PCLocal();
	if (!PC)
	{
		return nullptr;
	}
	for (TActorIterator<AVolHerosRelais> It(GetWorld()); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

void AVolHeros::GererRelais()
{
	UWorld* W = GetWorld();
	if (!W || !EstServeur())
	{
		return;
	}
	TArray<AVolHerosRelais*> Relais;
	for (TActorIterator<AVolHerosRelais> It(W); It; ++It)
	{
		Relais.Add(*It);
	}
	TSet<APlayerController*> Servis;
	for (AVolHerosRelais* R : Relais)
	{
		APlayerController* PC = Cast<APlayerController>(R->GetOwner());
		if (!PC)
		{
			R->Destroy();
			continue;
		}
		Servis.Add(PC);
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && !Servis.Contains(PC))
		{
			FActorSpawnParameters Params;
			Params.Owner = PC;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			W->SpawnActor<AVolHerosRelais>(AVolHerosRelais::StaticClass(), FTransform::Identity, Params);
		}
	}
}

// ---------------------------------------------------------------------------
// Qui recoit le pack
// ---------------------------------------------------------------------------

UActorComponent* AVolHeros::ComposantAjoute(ACharacter* Perso)
{
	if (!IsValid(Perso))
	{
		return nullptr;
	}
	for (UActorComponent* C : Perso->GetComponents())
	{
		if (IsValid(C) && C->GetFName() != NomComposantOrigine && C->GetClass()->GetName().Contains(TEXT("SuperheroFlightComponent")))
		{
			return C;
		}
	}
	return nullptr;
}

bool AVolHeros::EnVolPack(UActorComponent* Composant)
{
	return LireBool(Composant, TEXT("IsFlying"));
}

bool AVolHeros::EnVolRapide(UActorComponent* Composant)
{
	return LireBool(Composant, TEXT("IsSprint"));
}

uint8 AVolHeros::StyleDe(UActorComponent* Composant)
{
	if (!IsValid(Composant))
	{
		return 0;
	}
	FProperty* P = Composant->GetClass()->FindPropertyByName(TEXT("FlightType"));
	int64 Valeur = 0;
	if (FByteProperty* Octet = CastField<FByteProperty>(P))
	{
		Valeur = Octet->GetPropertyValue_InContainer(Composant);
	}
	else if (FEnumProperty* E = CastField<FEnumProperty>(P))
	{
		Valeur = E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(Composant));
	}
	return (uint8)FMath::Clamp<int64>(Valeur, 0, 4);
}

bool AVolHeros::PorteUnJetPack(ACharacter* Perso) const
{
	UClass* Classe = FindObject<UClass>(nullptr, TEXT("/Script/ChellesJetPack.JetPackChelles"));
	FObjectProperty* Porteur = Classe ? FindFProperty<FObjectProperty>(Classe, TEXT("Porteur")) : nullptr;
	if (!Porteur)
	{
		return false;
	}
	for (TActorIterator<AActor> It(GetWorld(), Classe); It; ++It)
	{
		if (Porteur->GetObjectPropertyValue_InContainer(*It) == Perso)
		{
			return true;
		}
	}
	return false;
}

bool AVolHeros::PeutRecevoirLePack(ACharacter* Perso) const
{
	if (!bActif || bPackManquant || !IsValid(Perso) || !Perso->GetCharacterMovement() || !Perso->GetCapsuleComponent())
	{
		return false;
	}
	if (!Perso->IsPlayerControlled() && !bPourLesBots)
	{
		return false; // passants, zombies, bots : pas de pack
	}
	// Soldat habille en Spider-Male / Spider-Femelle / PANTERA par la roue : il a deja son volant du pack
	if (Perso->Tags.Contains(FName(TEXT("ChellesSansHabillage"))))
	{
		return false;
	}
	if (ClasseJoueurPack && Perso->IsA(ClasseJoueurPack))
	{
		return false; // BP_Player / BP_SpiderMan_Vol : le pack d'origine
	}
	for (UActorComponent* C : Perso->GetComponents())
	{
		if (C && C->GetFName() == NomComposantOrigine && C->GetClass()->GetName().Contains(TEXT("SuperheroFlight")))
		{
			return false;
		}
	}
	if (Exclus.Num() > 0)
	{
		const FString Classe = Perso->GetClass()->GetName();
		const FString Corps = Perso->GetMesh() ? GetNameSafe(Perso->GetMesh()->SkeletalMesh) : FString();
		for (const FString& X : Exclus)
		{
			if (Classe.Contains(X) || Corps.Contains(X))
			{
				return false;
			}
		}
	}
	return !PorteUnJetPack(Perso); // le JetPack a son propre vol
}

FVolantHeros& AVolHeros::EtatDe(ACharacter* Perso)
{
	for (FVolantHeros& E : Volants)
	{
		if (E.Perso.Get() == Perso)
		{
			return E;
		}
	}
	FVolantHeros& Nouveau = Volants.AddDefaulted_GetRef();
	Nouveau.Perso = Perso;
	return Nouveau;
}

// ---------------------------------------------------------------------------
// Creation / retrait
// ---------------------------------------------------------------------------

USkeletalMeshComponent* AVolHeros::CreerMarionnette(ACharacter* Perso)
{
	if (!Perso || !Mannequin || !ClasseAnim || !Perso->GetCapsuleComponent())
	{
		return nullptr;
	}
	// Mannequin invisible du pack : il joue ABP_Player (les vraies animations du pack, pilotees par le composant
	// de vol de ce personnage) ; sa pose est recopiee chaque image sur le corps visible.
	USkeletalMeshComponent* M = NewObject<USkeletalMeshComponent>(Perso, MakeUniqueObjectName(Perso, USkeletalMeshComponent::StaticClass(), TEXT("ChellesVolHerosMarionnette")));
	M->ComponentTags.Add(TagVolHeros);
	M->SetupAttachment(Perso->GetCapsuleComponent());
	const float DemiHauteur = Perso->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	M->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -DemiHauteur), FRotator(0.f, -90.f, 0.f));
	M->SetSkeletalMesh(Mannequin);
	M->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	M->SetAnimInstanceClass(ClasseAnim);
	M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	M->bEnableUpdateRateOptimizations = false;
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetGenerateOverlapEvents(false);
	M->CastShadow = false;
	M->bCastHiddenShadow = false;
	M->bReceivesDecals = false;
	M->bHiddenInGame = true; // invisible, mais il s'anime quand meme (AlwaysTickPoseAndRefreshBones)
	M->RegisterComponent();
	Garde.Add(M);
	return M;
}

UActorComponent* AVolHeros::CreerComposant(ACharacter* Perso)
{
	if (!Perso || !ClasseComposant)
	{
		return nullptr;
	}
	UActorComponent* V = NewObject<UActorComponent>(Perso, ClasseComposant, MakeUniqueObjectName(Perso, ClasseComposant, TEXT("ChellesVolHerosComposant")));
	V->ComponentTags.Add(TagVolHeros);
	V->RegisterComponent();
	V->SetIsReplicated(true); // les autres joueurs le recoivent (vol, effets, styles vus par tous)
	Garde.Add(V);
	UE_LOG(LogTemp, Log, TEXT("[VolHeros] %s recoit le pack SuperheroFlight."), *Perso->GetName());
	return V;
}

void AVolHeros::Retirer(FVolantHeros& E, bool bDetruireComposant)
{
	RetirerJumeaux(E);
	if (USkeletalMeshComponent* M = E.Marionnette.Get())
	{
		Garde.Remove(M);
		M->DestroyComponent();
	}
	E.Marionnette.Reset();
	if (bDetruireComposant)
	{
		if (UActorComponent* V = E.Composant.Get())
		{
			Garde.Remove(V);
			V->DestroyComponent();
		}
		E.Composant.Reset();
	}
	E.EffetsDeplaces.Reset();
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void AVolHeros::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Horloge += DeltaSeconds;
	if (!bActif)
	{
		return;
	}
	Charger();
	if (bPackManquant)
	{
		return;
	}
	UWorld* W = GetWorld();
	const bool bServeur = EstServeur();

	if (Horloge >= ProchaineRecherche)
	{
		ProchaineRecherche = Horloge + 0.2f;
		if (bServeur)
		{
			GererRelais();
		}
		for (TActorIterator<ACharacter> It(W); It; ++It)
		{
			ACharacter* C = *It;
			if (UActorComponent* V = ComposantAjoute(C))
			{
				EtatDe(C).Composant = V;
				continue;
			}
			if (bServeur && C->GetCharacterMovement() && C->GetCharacterMovement()->MovementMode == MOVE_Flying && PeutRecevoirLePack(C))
			{
				FVolantHeros& E = EtatDe(C);
				if (!E.Marionnette.IsValid())
				{
					E.Marionnette = CreerMarionnette(C); // avant le composant : il trouve tout de suite le mannequin
				}
				E.Composant = CreerComposant(C);
			}
		}
	}

	for (int32 i = Volants.Num() - 1; i >= 0; --i)
	{
		FVolantHeros& E = Volants[i];
		ACharacter* C = E.Perso.Get();
		if (!C || C->IsPendingKill())
		{
			Volants.RemoveAt(i);
			continue;
		}
		if (!E.Composant.IsValid())
		{
			// Composant retire (fin du vol, ou retire par le serveur) : on rend le corps normal
			Retirer(E, false);
			Volants.RemoveAt(i);
			continue;
		}
		if (bServeur)
		{
			SuivreServeur(E, DeltaSeconds);
			if (!E.Composant.IsValid())
			{
				Volants.RemoveAt(i);
				continue;
			}
		}
		if (C->IsLocallyControlled() && C->GetController() == PCLocal())
		{
			SuivreJoueurLocal(E, DeltaSeconds);
		}
		if (GetNetMode() != NM_DedicatedServer)
		{
			SuivreApparence(E, DeltaSeconds);
		}
		else if (!E.Marionnette.IsValid())
		{
			E.Marionnette = CreerMarionnette(C); // le serveur anime aussi le mannequin (esquives du pack)
		}
	}
	Garde.RemoveAll([](UObject* O) { return !IsValid(O); });
}

void AVolHeros::SuivreServeur(FVolantHeros& E, float DeltaSeconds)
{
	ACharacter* C = E.Perso.Get();
	UActorComponent* V = E.Composant.Get();
	UCharacterMovementComponent* Mvt = C ? C->GetCharacterMovement() : nullptr;
	if (!C || !V || !Mvt)
	{
		return;
	}
	const bool bEnVol = EnVolPack(V);
	const float Vitesse = C->GetVelocity().Size();

	// Atterrissage de super-heros : on finit un vol rapide (ou tres vite) pres du sol
	if (E.bEtaitEnVolServeur && !bEnVol && (E.bRapideServeur || E.VitessePrecedente > 1500.f))
	{
		FHitResult Sol;
		const FVector Pieds = C->GetActorLocation();
		FCollisionQueryParams Requete(SCENE_QUERY_STAT(VolHerosSol), false, C);
		if (GetWorld()->LineTraceSingleByChannel(Sol, Pieds, Pieds - FVector(0.f, 0.f, 400.f), ECC_Visibility, Requete))
		{
			const uint8 Style = StyleDe(V);
			AVolHerosRelais* Relais = nullptr;
			for (TActorIterator<AVolHerosRelais> It(GetWorld()); It; ++It)
			{
				Relais = *It;
				break;
			}
			if (Relais)
			{
				Relais->MultiMontage(C, 1, 0, Style);
			}
			else
			{
				JouerMontage(C, 1, 0, Style);
			}
		}
	}
	if (bEnVol)
	{
		E.bRapideServeur = EnVolRapide(V);
		E.VitessePrecedente = Vitesse;
	}
	E.bEtaitEnVolServeur = bEnVol;

	// Plus en vol depuis 4 s (et plus d'animation du pack) : on retire le composant
	USkeletalMeshComponent* M = E.Marionnette.Get();
	const bool bMontage = M && M->GetAnimInstance() && M->GetAnimInstance()->GetCurrentActiveMontage();
	if (!bEnVol && Mvt->MovementMode != MOVE_Flying && !bMontage)
	{
		E.TempsSansVolServeur += DeltaSeconds;
		if (E.TempsSansVolServeur > 4.f)
		{
			UE_LOG(LogTemp, Log, TEXT("[VolHeros] %s s'est pose : pack retire."), *C->GetName());
			Retirer(E, true);
		}
	}
	else
	{
		E.TempsSansVolServeur = 0.f;
	}
}

void AVolHeros::SuivreJoueurLocal(FVolantHeros& E, float DeltaSeconds)
{
	ACharacter* C = E.Perso.Get();
	UActorComponent* V = E.Composant.Get();
	APlayerController* PC = PCLocal();
	UCharacterMovementComponent* Mvt = C ? C->GetCharacterMovement() : nullptr;
	if (!C || !V || !PC || !Mvt)
	{
		return;
	}

	// Style de vol choisi (A a E) : on le redonne a chaque nouveau composant
	if (!E.bStyleApplique)
	{
		E.bStyleApplique = true;
		const int32 Actuel = StyleDe(V);
		const int32 Pas = (StyleChoisi - Actuel + 5) % 5;
		for (int32 i = 0; i < Pas; ++i)
		{
			Appeler(V, TEXT("ChangeFlightType"), true);
		}
	}

	// Decollage : ChellesPouvoirs (ESPACE en l'air, ou P) vient de passer le personnage en vol -> vol du pack
	if (Mvt->MovementMode == MOVE_Flying && !EnVolPack(V) && !E.bDemarreCeVol)
	{
		E.bDemarreCeVol = true;
		E.TempsDepuisDemarrage = 0.f;
		Mvt->SetMovementMode(MOVE_Falling); // le pack decolle depuis un saut, comme avec ESPACE dans le pack
		Appeler(V, TEXT("StartFlight"));
		if (!EnVolPack(V))
		{
			Appeler(V, TEXT("SetIsFlyingFunc"), true);
			Appeler(V, TEXT("SetFlightMovementParamFunc"), true);
		}
		if (Mvt->MovementMode != MOVE_Flying)
		{
			Mvt->SetMovementMode(MOVE_Flying);
		}
	}
	E.TempsDepuisDemarrage += DeltaSeconds;

	const bool bEnVolPack = EnVolPack(V);
	if (bEnVolPack && Mvt->MovementMode != MOVE_Flying && E.TempsDepuisDemarrage > 0.5f)
	{
		Appeler(V, TEXT("StopFlight")); // atterrissage demande par ChellesPouvoirs (CTRL au sol, P, duree de vol)
	}
	else if (E.bEtaitEnVolPack && !bEnVolPack && Mvt->MovementMode == MOVE_Flying)
	{
		FinirEnvolPouvoirs(PC); // le pack s'est pose tout seul (atterrissage de super-heros) : fin de l'ENVOL
		Mvt->SetMovementMode(MOVE_Falling);
	}
	if (Mvt->MovementMode != MOVE_Flying && !EnVolPack(V))
	{
		E.bDemarreCeVol = false;
	}
	E.bEtaitEnVolPack = EnVolPack(V);

	const FVector Lieu = C->GetActorLocation();
	const bool bVole = E.bEtaitEnVolPack;

	// Vol rapide (supersonique) : maintenir MAJ GAUCHE
	const bool bRapide = bVole && PC->IsInputKeyDown(ToucheRapide);
	if (bRapide != E.bSprintEnvoye)
	{
		E.bSprintEnvoye = bRapide;
		Appeler(V, TEXT("SetSprintEvent"), bRapide);
		if (bRapide)
		{
			JouerSon(TEXT("Son.VolRapide"), Lieu);
		}
	}
	// Viser en vol : maintenir CLIC DROIT
	const bool bVise = bVole && PC->IsInputKeyDown(ToucheViser);
	if (bVise != E.bViseEnvoye)
	{
		E.bViseEnvoye = bVise;
		Appeler(V, TEXT("SetAimingEvent"), bVise);
	}
	if (!bVole)
	{
		DebutAppuiEsquive = -1.f;
		return;
	}

	// 5 styles de vol : PAGE HAUT / PAGE BAS
	const bool bSuivant = PC->WasInputKeyJustPressed(ToucheStyleSuivant);
	const bool bPrecedent = PC->WasInputKeyJustPressed(ToucheStylePrecedent);
	if (bSuivant || bPrecedent)
	{
		Appeler(V, TEXT("ChangeFlightType"), bSuivant);
		StyleChoisi = (StyleChoisi + (bSuivant ? 1 : 4)) % 5;
		if (GConfig)
		{
			GConfig->SetInt(TEXT("ChellesVolHeros"), TEXT("Style"), StyleChoisi, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
		JouerSon(TEXT("Son.Style"), Lieu);
		Afficher(FString::Printf(TEXT("Style de vol %c (%d/5)"), TCHAR('A' + StyleChoisi), StyleChoisi + 1), 2.f);
	}

	// Esquive : ALT GAUCHE seul (Alt+K, Alt+C... ne declenchent pas d'esquive)
	if (PC->WasInputKeyJustPressed(ToucheEsquive))
	{
		DebutAppuiEsquive = Horloge;
		bAutreToucheAvecEsquive = false;
	}
	if (DebutAppuiEsquive >= 0.f && PC->IsInputKeyDown(ToucheEsquive))
	{
		static const FKey Autres[] = {
			EKeys::K, EKeys::C, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J, EKeys::L, EKeys::M,
			EKeys::N, EKeys::O, EKeys::P, EKeys::R, EKeys::T, EKeys::U, EKeys::V, EKeys::X, EKeys::Y, EKeys::B,
			EKeys::Tab, EKeys::F4, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Enter };
		for (const FKey& K : Autres)
		{
			if (PC->WasInputKeyJustPressed(K))
			{
				bAutreToucheAvecEsquive = true;
				break;
			}
		}
	}
	if (DebutAppuiEsquive >= 0.f && PC->WasInputKeyJustReleased(ToucheEsquive))
	{
		const bool bValide = !bAutreToucheAvecEsquive && (Horloge - DebutAppuiEsquive) < 0.45f;
		DebutAppuiEsquive = -1.f;
		if (bValide && Horloge - E.DerniereEsquive >= DelaiEsquive)
		{
			E.DerniereEsquive = Horloge;
			const FRotator Lacet(0.f, PC->GetControlRotation().Yaw, 0.f);
			const FVector Entree = C->GetLastMovementInputVector();
			const float Droite = FVector::DotProduct(Entree, FRotationMatrix(Lacet).GetUnitAxis(EAxis::Y));
			const float Avant = FVector::DotProduct(Entree, FRotationMatrix(Lacet).GetUnitAxis(EAxis::X));
			const bool bBas = PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::C);
			uint8 Direction = 0; // haut
			if (FMath::Abs(Droite) > 0.3f && FMath::Abs(Droite) >= FMath::Abs(Avant))
			{
				Direction = Droite > 0.f ? 3 : 2;
			}
			else if (bBas || Avant < -0.3f)
			{
				Direction = 1;
			}
			if (AVolHerosRelais* R = MonRelais())
			{
				R->ServeurEsquive(Direction);
			}
			else if (EstServeur())
			{
				JouerMontage(C, 0, Direction, StyleDe(V));
			}
		}
	}
}

void AVolHeros::EsquiveDemandee(AVolHerosRelais* Relais, uint8 Direction)
{
	APlayerController* PC = Relais ? Cast<APlayerController>(Relais->GetOwner()) : nullptr;
	ACharacter* C = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UActorComponent* V = ComposantAjoute(C);
	if (!C || !V)
	{
		return;
	}
	const bool bVole = EnVolPack(V) || (C->GetCharacterMovement() && C->GetCharacterMovement()->MovementMode == MOVE_Flying);
	FVolantHeros& E = EtatDe(C);
	if (!bVole || Horloge - E.DerniereEsquive < DelaiEsquive * 0.8f)
	{
		return;
	}
	E.DerniereEsquive = Horloge;
	Relais->MultiMontage(C, 0, Direction & 3, StyleDe(V));
}

UAnimMontage* AVolHeros::MontagePack(uint8 Quoi, uint8 Direction, uint8 Style) const
{
	const TCHAR Lettre = TCHAR('A' + FMath::Min<int32>(Style, 4));
	FString Chemin;
	if (Quoi == 0)
	{
		static const TCHAR* Sens[4] = { TEXT("U"), TEXT("D"), TEXT("L"), TEXT("R") };
		const FString Nom = FString::Printf(TEXT("AM_Flight_Dodge_%c_%s"), Lettre, Sens[Direction & 3]);
		Chemin = FString::Printf(TEXT("%s/Dodge/%c/%s.%s"), CHEMIN_ANIMS_VOL, Lettre, *Nom, *Nom);
	}
	else
	{
		const FString Nom = FString::Printf(TEXT("AM_SuperheroLanding_%c"), Lettre);
		Chemin = FString::Printf(TEXT("%s/Land/%s.%s"), CHEMIN_ANIMS_VOL, *Nom, *Nom);
	}
	return LoadObject<UAnimMontage>(nullptr, *Chemin);
}

void AVolHeros::JouerMontage(ACharacter* Perso, uint8 Quoi, uint8 Direction, uint8 Style)
{
	if (!IsValid(Perso))
	{
		return;
	}
	Charger();
	FVolantHeros& E = EtatDe(Perso);
	if (!E.Composant.IsValid())
	{
		E.Composant = ComposantAjoute(Perso);
	}
	if (!E.Marionnette.IsValid())
	{
		E.Marionnette = CreerMarionnette(Perso);
	}
	USkeletalMeshComponent* M = E.Marionnette.Get();
	UAnimInstance* Anim = M ? M->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = MontagePack(Quoi, Direction, Style);
	if (Anim && Montage && !Anim->Montage_IsPlaying(Montage))
	{
		// Les "notifies" du montage appellent le composant de vol du personnage (mouvement de l'esquive,
		// effets Niagara de l'atterrissage, secousse de camera) : exactement comme dans le pack.
		Anim->Montage_Play(Montage, 1.f);
	}
	E.TempsInactif = 0.f;
	JouerSon(Quoi == 0 ? TEXT("Son.Esquive") : TEXT("Son.AtterrissageHeros"), Perso->GetActorLocation());
}

void AVolHeros::FinirEnvolPouvoirs(APlayerController* PC)
{
	UClass* Classe = FindObject<UClass>(nullptr, TEXT("/Script/ChellesPouvoirs.PouvoirsRelais"));
	if (!PC || !Classe)
	{
		return;
	}
	for (TActorIterator<AActor> It(GetWorld(), Classe); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			Appeler(*It, TEXT("ServeurFinEnvol"));
			return;
		}
	}
}

// ---------------------------------------------------------------------------
// Apparence : corps recopie sur le mannequin du pack
// ---------------------------------------------------------------------------

void AVolHeros::SuivreApparence(FVolantHeros& E, float DeltaSeconds)
{
	ACharacter* C = E.Perso.Get();
	UActorComponent* V = E.Composant.Get();
	if (!C || !V)
	{
		return;
	}
	if (!E.Marionnette.IsValid())
	{
		E.Marionnette = CreerMarionnette(C); // chez les autres joueurs : des que le composant arrive
	}
	USkeletalMeshComponent* M = E.Marionnette.Get();
	const UCharacterMovementComponent* Mvt = C->GetCharacterMovement();
	const bool bMontage = M && M->GetAnimInstance() && M->GetAnimInstance()->GetCurrentActiveMontage();
	const bool bVisuelActif = EnVolPack(V) || (Mvt && Mvt->MovementMode == MOVE_Flying) || bMontage;

	if (bVisuelActif)
	{
		E.TempsInactif = 0.f;
		if (bCopierAnimations && M && M->SkeletalMesh)
		{
			PreparerJumeaux(E);
			for (FJumeauVolHeros& J : E.Jumeaux)
			{
				Recopier(J, M, C);
			}
		}
		DeplacerEffets(E);
	}
	else
	{
		E.TempsInactif += DeltaSeconds;
		if (E.TempsInactif > 0.2f && E.Jumeaux.Num() > 0)
		{
			RetirerJumeaux(E);
		}
	}
}

void AVolHeros::DeplacerEffets(FVolantHeros& E)
{
	// Trainees / ondes du pack accrochees a un os qui n'existe pas sur ce corps : on les accroche au mannequin du pack
	USkeletalMeshComponent* M = E.Marionnette.Get();
	UActorComponent* V = E.Composant.Get();
	if (!M || !V)
	{
		return;
	}
	static const TCHAR* Noms[] = { TEXT("FlightTrailRef"), TEXT("FlightWaveRef"), TEXT("UnderDustRef"), TEXT("SonicBoomRef") };
	for (const TCHAR* Nom : Noms)
	{
		USceneComponent* Effet = Cast<USceneComponent>(LireObjet(V, Nom));
		if (!Effet)
		{
			continue;
		}
		USkinnedMeshComponent* Parent = Cast<USkinnedMeshComponent>(Effet->GetAttachParent());
		const FName Os = Effet->GetAttachSocketName();
		if (Parent && Parent != M && !Os.IsNone() && !Parent->DoesSocketExist(Os) && M->DoesSocketExist(Os))
		{
			Effet->AttachToComponent(M, FAttachmentTransformRules::KeepRelativeTransform, Os);
		}
	}
}

void AVolHeros::PreparerJumeaux(FVolantHeros& E)
{
	ACharacter* C = E.Perso.Get();
	USkeletalMeshComponent* M = E.Marionnette.Get();
	if (!C || !M)
	{
		return;
	}
	// Corps change en plein vol (Wraith, habillage...) : on refait les copies
	bool bAJour = E.Jumeaux.Num() > 0;
	for (const FJumeauVolHeros& J : E.Jumeaux)
	{
		if (J.OsPack.Num() == 0 && !J.Source.IsValid() && !J.Copie.IsValid())
		{
			continue; // rien a recopier sur ce personnage (deja verifie)
		}
		USkeletalMeshComponent* S = J.Source.Get();
		UPoseableMeshComponent* P = J.Copie.Get();
		if (!S || !P || S->SkeletalMesh != P->SkeletalMesh || S->MasterPoseComponent.IsValid())
		{
			bAJour = false;
			break;
		}
	}
	if (bAJour)
	{
		return;
	}
	if (E.Jumeaux.Num() > 0)
	{
		RetirerJumeaux(E);
	}

	TArray<USkeletalMeshComponent*> Corps;
	C->GetComponents<USkeletalMeshComponent>(Corps);
	TArray<USkinnedMeshComponent*> Peaux;
	C->GetComponents<USkinnedMeshComponent>(Peaux);
	for (USkeletalMeshComponent* S : Corps)
	{
		if (!S || S == M || S->ComponentHasTag(TagVolHeros) || !S->IsRegistered() || !S->SkeletalMesh
			|| S->MasterPoseComponent.IsValid() || S->bOnlyOwnerSee || !S->GetVisibleFlag())
		{
			continue;
		}
		bool bVisible = S->bRenderInMainPass;
		if (!bVisible)
		{
			// Corps qui ne s'affiche pas lui-meme mais que des morceaux visibles suivent (looks, Wraith)
			for (USkinnedMeshComponent* K : Peaux)
			{
				if (K && K != S && K->MasterPoseComponent.Get() == S && K->GetVisibleFlag())
				{
					bVisible = true;
					break;
				}
			}
		}
		if (!bVisible)
		{
			continue;
		}
		FJumeauVolHeros J;
		if (PreparerJumeau(J, S, M))
		{
			E.Jumeaux.Add(MoveTemp(J));
		}
	}
	if (E.Jumeaux.Num() == 0)
	{
		// Rien a recopier : on ne recommence pas a chaque image
		E.Jumeaux.AddDefaulted();
	}
}

bool AVolHeros::PreparerJumeau(FJumeauVolHeros& J, USkeletalMeshComponent* Source, USkeletalMeshComponent* Marionnette)
{
	ACharacter* C = Cast<ACharacter>(Source->GetOwner());
	if (!C || !Mannequin || RefPackCS.Num() == 0)
	{
		return false;
	}
	const FReferenceSkeleton& Ref = Source->SkeletalMesh->RefSkeleton;
	const FReferenceSkeleton& RefPack = Mannequin->RefSkeleton;
	const int32 N = Ref.GetNum();

	TMap<FString, int32> Noms;
	for (int32 i = 0; i < N; ++i)
	{
		const FString Simple = Normaliser(Ref.GetBoneName(i).ToString());
		if (!Noms.Contains(Simple))
		{
			Noms.Add(Simple, i);
		}
	}
	J.OsPack.Init(INDEX_NONE, N);
	J.EnfantCorps.Init(INDEX_NONE, N);
	J.EnfantPack.Init(INDEX_NONE, N);
	TMap<FString, int32> Trouves;
	for (const FOsCanonique& O : Canoniques())
	{
		const int32 IndexPack = RefPack.FindBoneIndex(FName(*O.Nom));
		if (IndexPack == INDEX_NONE)
		{
			continue;
		}
		for (const FString& Alias : O.Alias)
		{
			if (const int32* Index = Noms.Find(Alias))
			{
				if (J.OsPack[*Index] == INDEX_NONE)
				{
					J.OsPack[*Index] = IndexPack;
					Trouves.Add(O.Nom, *Index);
				}
				break;
			}
		}
	}
	if (!Trouves.Contains(TEXT("pelvis")) || !Trouves.Contains(TEXT("head")) || Trouves.Num() < 10)
	{
		return false; // pas un corps humain (arme, accessoire...)
	}
	for (const FOsCanonique& O : Canoniques())
	{
		const int32* Os = Trouves.Find(O.Nom);
		const int32* Enfant = O.Enfant.IsEmpty() ? nullptr : Trouves.Find(O.Enfant);
		if (Os && Enfant)
		{
			J.EnfantCorps[*Os] = *Enfant;
			J.EnfantPack[*Os] = RefPack.FindBoneIndex(FName(*O.Enfant));
		}
	}
	J.Bassin = Trouves[TEXT("pelvis")];
	J.BassinPack = RefPack.FindBoneIndex(TEXT("pelvis"));
	RefEnEspaceComposant(Ref, J.RefCorpsCS);

	// Copie du corps (meme modele, memes materiaux) dont on pose les os nous-memes
	UPoseableMeshComponent* P = NewObject<UPoseableMeshComponent>(C, MakeUniqueObjectName(C, UPoseableMeshComponent::StaticClass(), TEXT("ChellesVolHerosCorps")));
	P->ComponentTags.Add(TagVolHeros);
	P->SetSkeletalMesh(Source->SkeletalMesh);
	if (USceneComponent* Parent = Source->GetAttachParent())
	{
		P->SetupAttachment(Parent, Source->GetAttachSocketName());
	}
	P->SetRelativeTransform(Source->GetRelativeTransform());
	P->bOwnerNoSee = Source->bOwnerNoSee;
	P->bOnlyOwnerSee = Source->bOnlyOwnerSee;
	P->CastShadow = Source->CastShadow;
	P->bCastHiddenShadow = Source->bCastHiddenShadow;
	P->bRenderInMainPass = Source->bRenderInMainPass;
	P->bRenderInDepthPass = Source->bRenderInDepthPass;
	P->bReceivesDecals = false;
	P->bHiddenInGame = Source->bHiddenInGame;
	P->BoundsScale = FMath::Max(Source->BoundsScale, 2.f); // poses allongees du vol rapide : pas de disparition a l'ecran
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetGenerateOverlapEvents(false);
	P->RegisterComponent();
	for (int32 i = 0; i < Source->GetNumMaterials(); ++i)
	{
		P->SetMaterial(i, Source->GetMaterial(i));
	}
	Garde.Add(P);
	J.Source = Source;
	J.Copie = P;

	// Objets accroches a un os (arme en main, cape, lasso...) : sur le meme os de la copie
	const ENetMode Mode = GetNetMode();
	TArray<USceneComponent*> Enfants = Source->GetAttachChildren();
	for (USceneComponent* Ch : Enfants)
	{
		if (!Ch || Ch == P || Ch->GetAttachSocketName().IsNone())
		{
			continue;
		}
		USkinnedMeshComponent* Peau = Cast<USkinnedMeshComponent>(Ch);
		if (Peau && Peau->MasterPoseComponent.Get() == Source)
		{
			continue;
		}
		AActor* Proprio = Ch->GetOwner();
		const bool bPermis = Mode == NM_Standalone || Mode == NM_Client || !Proprio || Proprio == C || !Proprio->GetIsReplicated();
		if (!bPermis)
		{
			continue;
		}
		const FName Os = Ch->GetAttachSocketName();
		Ch->AttachToComponent(P, FAttachmentTransformRules::KeepRelativeTransform, Os);
		J.Accroches.Add(TPair<TWeakObjectPtr<USceneComponent>, FName>(Ch, Os));
	}

	// La source disparait pendant le vol (elle continue de s'animer en dessous, sans rien casser)
	if (Source->GetVisibleFlag())
	{
		Source->SetVisibility(false, false);
		J.bSourceCacheeParMoi = true;
	}
	UE_LOG(LogTemp, Log, TEXT("[VolHeros] %s : corps %s anime par le pack (%d os relies)."), *C->GetName(), *GetNameSafe(Source->SkeletalMesh), Trouves.Num());
	return true;
}

void AVolHeros::RetirerJumeaux(FVolantHeros& E)
{
	for (FJumeauVolHeros& J : E.Jumeaux)
	{
		RetirerJumeau(J);
	}
	E.Jumeaux.Reset();
}

void AVolHeros::RetirerJumeau(FJumeauVolHeros& J)
{
	USkeletalMeshComponent* S = J.Source.Get();
	UPoseableMeshComponent* P = J.Copie.Get();
	if (S && P)
	{
		for (const TWeakObjectPtr<USkinnedMeshComponent>& K : J.Esclaves)
		{
			if (K.IsValid() && K->MasterPoseComponent.Get() == P)
			{
				K->SetMasterPoseComponent(S);
			}
		}
		for (const TPair<TWeakObjectPtr<USceneComponent>, FName>& A : J.Accroches)
		{
			if (A.Key.IsValid() && A.Key->GetAttachParent() == P)
			{
				A.Key->AttachToComponent(S, FAttachmentTransformRules::KeepRelativeTransform, A.Value);
			}
		}
	}
	if (S && J.bSourceCacheeParMoi)
	{
		S->SetVisibility(true, false);
	}
	if (P)
	{
		Garde.Remove(P);
		P->DestroyComponent();
	}
	J.Copie.Reset();
	J.Esclaves.Reset();
	J.Accroches.Reset();
	J.bSourceCacheeParMoi = false;
}

void AVolHeros::Recopier(FJumeauVolHeros& J, USkeletalMeshComponent* Marionnette, ACharacter* Perso)
{
	USkeletalMeshComponent* S = J.Source.Get();
	UPoseableMeshComponent* P = J.Copie.Get();
	if (!S || !P || !P->SkeletalMesh || !Marionnette || !Perso)
	{
		return;
	}

	// La copie suit l'etat de la source (effet verre, cameleon, habillage, couleurs)
	if (S->GetVisibleFlag())
	{
		S->SetVisibility(false, false);
		J.bSourceCacheeParMoi = true;
	}
	if (P->bHiddenInGame != S->bHiddenInGame)
	{
		P->SetHiddenInGame(S->bHiddenInGame);
	}
	if (P->bRenderInMainPass != S->bRenderInMainPass)
	{
		P->SetRenderInMainPass(S->bRenderInMainPass);
	}
	if (!P->GetRelativeTransform().Equals(S->GetRelativeTransform(), 0.01f))
	{
		P->SetRelativeTransform(S->GetRelativeTransform());
	}
	for (int32 i = 0; i < S->GetNumMaterials() && i < P->GetNumMaterials(); ++i)
	{
		UMaterialInterface* Mat = S->GetMaterial(i);
		if (P->GetMaterial(i) != Mat)
		{
			P->SetMaterial(i, Mat);
		}
	}
	// Morceaux (habits, looks) qui suivaient la source : ils suivent la copie
	TArray<USkinnedMeshComponent*> Peaux;
	Perso->GetComponents<USkinnedMeshComponent>(Peaux);
	for (USkinnedMeshComponent* K : Peaux)
	{
		if (K && K != P && K->MasterPoseComponent.Get() == S)
		{
			K->SetMasterPoseComponent(P);
			J.Esclaves.AddUnique(K);
		}
	}

	// --- Recopie de la pose du mannequin du pack, os par os ---
	const TArray<FTransform>& PoseActuelle = Marionnette->GetComponentSpaceTransforms();
	if (PoseActuelle.Num() < RefPackCS.Num())
	{
		return; // mannequin pas encore anime
	}
	const FReferenceSkeleton& Ref = P->SkeletalMesh->RefSkeleton;
	const TArray<FTransform>& Pose = Ref.GetRefBonePose();
	const int32 N = Ref.GetNum();
	if (P->BoneSpaceTransforms.Num() != N || J.OsPack.Num() != N || J.RefCorpsCS.Num() != N)
	{
		return;
	}

	const FTransform Acteur = Perso->GetActorTransform();
	const FTransform PackVersActeur = Marionnette->GetComponentTransform().GetRelativeTransform(Acteur);
	const FTransform CorpsVersActeur = P->GetComponentTransform().GetRelativeTransform(Acteur);
	const FQuat QPack = PackVersActeur.GetRotation();
	const FQuat QCorps = CorpsVersActeur.GetRotation();
	const FQuat QCorpsInv = QCorps.Inverse();

	// Alignement des membres : la T-pose (Mixamo) et la A-pose (mannequin du pack) n'ont pas les bras au meme endroit
	J.Alignement.SetNum(N);
	for (int32 i = 0; i < N; ++i)
	{
		J.Alignement[i] = FQuat::Identity;
		const int32 s = J.OsPack[i];
		if (s == INDEX_NONE)
		{
			continue;
		}
		const int32 ec = J.EnfantCorps[i];
		const int32 ep = J.EnfantPack[i];
		if (ec != INDEX_NONE && ep != INDEX_NONE && RefPackCS.IsValidIndex(ep))
		{
			FVector DirCorps = QCorps.RotateVector(J.RefCorpsCS[ec].GetLocation() - J.RefCorpsCS[i].GetLocation());
			FVector DirPack = QPack.RotateVector(RefPackCS[ep].GetLocation() - RefPackCS[s].GetLocation());
			if (DirCorps.Normalize() && DirPack.Normalize())
			{
				J.Alignement[i] = FQuat::FindBetweenNormals(DirCorps, DirPack);
			}
		}
		else
		{
			int32 Parent = Ref.GetParentIndex(i);
			while (Parent != INDEX_NONE && J.OsPack[Parent] == INDEX_NONE)
			{
				Parent = Ref.GetParentIndex(Parent);
			}
			if (Parent != INDEX_NONE)
			{
				J.Alignement[i] = J.Alignement[Parent];
			}
		}
	}

	// Hauteur du bassin : le corps peut etre plus petit / plus grand que le mannequin
	float Rapport = 1.f;
	if (J.Bassin != INDEX_NONE && J.BassinPack != INDEX_NONE)
	{
		const float HauteurCorps = CorpsVersActeur.TransformVector(J.RefCorpsCS[J.Bassin].GetLocation()).Z;
		const float HauteurPack = PackVersActeur.TransformVector(RefPackCS[J.BassinPack].GetLocation()).Z;
		if (HauteurPack > 1.f && HauteurCorps > 1.f)
		{
			Rapport = FMath::Clamp(HauteurCorps / HauteurPack, 0.2f, 5.f);
		}
	}

	J.CalculCS.SetNum(N);
	for (int32 i = 0; i < N; ++i)
	{
		const int32 Parent = Ref.GetParentIndex(i);
		const FTransform ParentCS = Parent >= 0 ? J.CalculCS[Parent] : FTransform::Identity;
		const int32 s = J.OsPack[i];
		if (s != INDEX_NONE && PoseActuelle.IsValidIndex(s) && RefPackCS.IsValidIndex(s))
		{
			const FQuat PackActuelA = QPack * PoseActuelle[s].GetRotation();
			const FQuat PackRefA = QPack * RefPackCS[s].GetRotation();
			const FQuat CorpsRefA = QCorps * J.RefCorpsCS[i].GetRotation();
			FQuat RotationCS = QCorpsInv * (PackActuelA * PackRefA.Inverse() * J.Alignement[i] * CorpsRefA);
			RotationCS.Normalize();
			FVector PositionCS;
			if (i == J.Bassin)
			{
				const FVector Decalage = PackVersActeur.TransformVector(PoseActuelle[s].GetLocation() - RefPackCS[s].GetLocation());
				const FVector PositionA = CorpsVersActeur.TransformPosition(J.RefCorpsCS[i].GetLocation()) + Decalage * Rapport;
				PositionCS = CorpsVersActeur.InverseTransformPosition(PositionA);
			}
			else
			{
				PositionCS = ParentCS.TransformPosition(Pose[i].GetLocation());
			}
			J.CalculCS[i] = FTransform(RotationCS, PositionCS, FVector::OneVector);
			FTransform Locale = J.CalculCS[i].GetRelativeTransform(ParentCS);
			Locale.SetScale3D(Pose[i].GetScale3D());
			P->BoneSpaceTransforms[i] = Locale;
		}
		else
		{
			J.CalculCS[i] = Pose[i] * ParentCS;
			P->BoneSpaceTransforms[i] = Pose[i];
		}
	}
	P->RefreshBoneTransforms();
}

// ---------------------------------------------------------------------------
// Sons, messages, console
// ---------------------------------------------------------------------------

void AVolHeros::JouerSon(const FString& Cle, const FVector& Lieu)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FString* Ligne = Sons.Find(Cle);
	if (!Ligne || Ligne->IsEmpty() || Ligne->StartsWith(TEXT("Aucun"), ESearchCase::IgnoreCase))
	{
		return;
	}
	TArray<FString> Morceaux;
	Ligne->ParseIntoArray(Morceaux, TEXT("|"), true);
	if (Morceaux.Num() == 0)
	{
		return;
	}
	for (FString& M : Morceaux)
	{
		M.TrimStartAndEndInline();
	}
	USoundBase* Son = LoadObject<USoundBase>(nullptr, *Morceaux[0]);
	if (!Son)
	{
		return;
	}
	float Volume = Morceaux.Num() > 1 ? FCString::Atof(*Morceaux[1]) : 1.f;
	const float Hauteur = Morceaux.Num() > 2 ? FCString::Atof(*Morceaux[2]) : 1.f;
	float Effets = 1.f;
	if (GConfig)
	{
		GConfig->GetFloat(TEXT("ChellesMenu"), TEXT("VolumeEffets"), Effets, GGameUserSettingsIni);
	}
	Volume *= FMath::Clamp(Effets, 0.f, 2.f);
	if (Volume > 0.01f)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Son, Lieu, Volume, Hauteur > 0.f ? Hauteur : 1.f);
	}
}

void AVolHeros::Afficher(const FString& Texte, float Duree) const
{
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(42990, Duree, FColor::Cyan, Texte);
	}
}

void AVolHeros::Commande(const TArray<FString>& Arguments)
{
	const FString Quoi = Arguments.Num() > 0 ? Arguments[0] : TEXT("Info");
	if (Quoi == TEXT("0"))
	{
		bActif = false;
		for (FVolantHeros& E : Volants)
		{
			Retirer(E, EstServeur());
		}
		Volants.Reset();
		Afficher(TEXT("Vol des heros : COUPE (vol d'avant)."));
		return;
	}
	if (Quoi == TEXT("1"))
	{
		bActif = true;
		Afficher(TEXT("Vol des heros : ACTIF (pack SuperheroFlight pour tous)."));
		return;
	}
	if (Quoi.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		LireReglages();
		Afficher(TEXT("VolHeros.txt relu."));
		return;
	}
	Charger();
	if (Quoi.Equals(TEXT("Fonctions"), ESearchCase::IgnoreCase) && ClasseComposant)
	{
		for (TFieldIterator<UFunction> It(ClasseComposant, EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			FString Params;
			for (TFieldIterator<FProperty> P(*It); P && P->HasAnyPropertyFlags(CPF_Parm); ++P)
			{
				Params += FString::Printf(TEXT("%s %s, "), *P->GetCPPType(), *P->GetName());
			}
			UE_LOG(LogTemp, Log, TEXT("[VolHeros] Fonction du pack : %s(%s)"), *It->GetName(), *Params);
		}
		Afficher(TEXT("Liste des fonctions du pack ecrite dans le journal (Saved\\Logs)."));
		return;
	}
	APlayerController* PC = PCLocal();
	ACharacter* C = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UActorComponent* V = ComposantAjoute(C);
	const FVolantHeros* E = nullptr;
	for (const FVolantHeros& X : Volants)
	{
		if (X.Perso.Get() == C)
		{
			E = &X;
		}
	}
	Afficher(FString::Printf(TEXT("Vol des heros : %s | pack %s | perso %s | composant %s | en vol %s | rapide %s | style %c | corps recopies %d"),
		bActif ? TEXT("actif") : TEXT("coupe"), bPackManquant ? TEXT("MANQUANT") : TEXT("ok"), *GetNameSafe(C),
		V ? TEXT("oui") : TEXT("non"), EnVolPack(V) ? TEXT("oui") : TEXT("non"), EnVolRapide(V) ? TEXT("oui") : TEXT("non"),
		TCHAR('A' + StyleChoisi), E ? E->Jumeaux.Num() : 0), 8.f);
}
