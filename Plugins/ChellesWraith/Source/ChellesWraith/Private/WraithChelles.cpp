// CHELLES 3D - Wraith a la place du SOLDAT (voir WraithChelles.h).
//
// Comment ca marche, sans toucher a FPS_Game :
//  - le corps du soldat (SK_Mannequin) n'est plus dessine (RenderInMainPass = faux) mais il est
//    toujours la : collisions, tirs, degats, armes, touches... tout marche comme avant.
//  - un composant "ChellesWraithCorps" (le modele du pack Paragon: Wraith) est accroche au corps
//    du soldat et joue l'Animation Blueprint de Wraith (marche, course, saut, visee).
//  - l'arme 3e personne du soldat est cachee : Wraith tient son propre fusil.
//  - en 1re personne, le fusil de Wraith (seulement la partie "Gun" du modele) est pose sur
//    l'arme du soldat, qui est cachee.
//  - Touche K : skin suivant (lignes Skin= de Wraith.txt). Choix garde dans GameUserSettings.ini.

#include "WraithChelles.h"
#include "WraithRelais.h"

#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/Skeleton.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FName TagWraith(TEXT("ChellesWraith"));
	const FName TagSansHabillage(TEXT("ChellesSansHabillage")); // pose par la roue TAB (Spider-Male, PANTERA...)
	const TCHAR* const Section = TEXT("ChellesWraith");

	FString CheminReglages()
	{
		return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesWraith"), TEXT("Wraith.txt"));
	}

	bool EstOui(const FString& Texte)
	{
		const FString T = Texte.TrimStartAndEnd();
		return T.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || T.Equals(TEXT("1")) || T.Equals(TEXT("True"), ESearchCase::IgnoreCase) || T.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
	}

	/** "0.1, 0.2, 0.3" -> 3 nombres */
	bool LireTrois(const FString& Texte, float& A, float& B, float& C)
	{
		TArray<FString> Morceaux;
		Texte.ParseIntoArray(Morceaux, TEXT(","), true);
		if (Morceaux.Num() < 3)
		{
			return false;
		}
		A = FCString::Atof(*Morceaux[0].TrimStartAndEnd());
		B = FCString::Atof(*Morceaux[1].TrimStartAndEnd());
		C = FCString::Atof(*Morceaux[2].TrimStartAndEnd());
		return true;
	}

	// ------------------------------------------------------------------
	// Lecture des variables des Blueprints FPS_Game par leur nom (aucun lien de compilation)
	// ------------------------------------------------------------------
	UObject* LireObjet(UObject* Objet, FName Nom)
	{
		if (!Objet)
		{
			return nullptr;
		}
		FObjectPropertyBase* P = FindFProperty<FObjectPropertyBase>(Objet->GetClass(), Nom);
		return P ? P->GetObjectPropertyValue_InContainer(Objet) : nullptr;
	}

	bool LireNombre(UObject* Objet, FName Nom, double& Valeur)
	{
		if (!Objet)
		{
			return false;
		}
		FNumericProperty* P = FindFProperty<FNumericProperty>(Objet->GetClass(), Nom);
		if (!P)
		{
			return false;
		}
		const void* Adresse = P->ContainerPtrToValuePtr<void>(Objet);
		Valeur = P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(Adresse) : double(P->GetSignedIntPropertyValue(Adresse));
		return true;
	}

	bool LireBool(UObject* Objet, FName Nom, bool& Valeur)
	{
		if (!Objet)
		{
			return false;
		}
		FBoolProperty* P = FindFProperty<FBoolProperty>(Objet->GetClass(), Nom);
		if (!P)
		{
			return false;
		}
		Valeur = P->GetPropertyValue_InContainer(Objet);
		return true;
	}

	/** Sante du soldat : variable du personnage, ou d'un de ses composants. */
	bool LireSante(ACharacter* C, float& Sante, float& Max)
	{
		double V = 0.0;
		double M = 100.0;
		UObject* Porteur = nullptr;
		if (LireNombre(C, TEXT("HealthCurrent"), V))
		{
			Porteur = C;
		}
		else
		{
			for (UActorComponent* Comp : C->GetComponents())
			{
				if (Comp && LireNombre(Comp, TEXT("HealthCurrent"), V))
				{
					Porteur = Comp;
					break;
				}
			}
		}
		if (!Porteur)
		{
			return false;
		}
		LireNombre(Porteur, TEXT("HealthMax"), M);
		Sante = float(V);
		Max = FMath::Max(1.f, float(M));
		return true;
	}

	UActorComponent* TrouverComposant(AActor* Acteur, const TCHAR* Nom)
	{
		if (!Acteur)
		{
			return nullptr;
		}
		for (UActorComponent* C : Acteur->GetComponents())
		{
			if (C && C->GetName().Equals(Nom))
			{
				return C;
			}
		}
		return nullptr;
	}

	/** Couteau, epee, grenade : on garde l'arme du soldat. */
	bool EstCorpsACorps(const AActor* Arme)
	{
		const FString N = Arme ? Arme->GetClass()->GetName() : FString();
		return N.Contains(TEXT("Sword")) || N.Contains(TEXT("Knife")) || N.Contains(TEXT("Melee")) || N.Contains(TEXT("Grenade")) || N.Contains(TEXT("Couteau"));
	}

	/** Position d'un os du modele en pose de reference, dans l'espace du composant. */
	bool OsReference(const USkeletalMesh* Corps, FName Os, FTransform& Sortie)
	{
		if (!Corps)
		{
			return false;
		}
		const FReferenceSkeleton& Ref = Corps->GetRefSkeleton();
		int32 Index = Ref.FindBoneIndex(Os);
		if (Index == INDEX_NONE)
		{
			return false;
		}
		const TArray<FTransform>& Pose = Ref.GetRefBonePose();
		FTransform T = FTransform::Identity;
		while (Index != INDEX_NONE)
		{
			T = T * Pose[Index];
			Index = Ref.GetParentIndex(Index);
		}
		Sortie = T;
		return true;
	}

	/** 27/11 : os Mixamo par son nom court ("head" trouve "mixamorig:Head", "mixamorig_Head", "Head"). INDEX_NONE si absent. */
	int32 OsCourt(const FReferenceSkeleton& Ref, const TCHAR* Nom)
	{
		for (int32 i = 0; i < Ref.GetNum(); ++i)
		{
			FString N = Ref.GetBoneName(i).ToString();
			int32 P = INDEX_NONE;
			if (N.FindLastChar(TEXT(':'), P))
			{
				N = N.Mid(P + 1);
			}
			else if (N.StartsWith(TEXT("mixamorig"), ESearchCase::IgnoreCase))
			{
				N = N.Mid(9);
				while (N.Len() > 0 && (FChar::IsDigit(N[0]) || N[0] == TEXT('_')))
				{
					N = N.Mid(1);
				}
			}
			if (N.Equals(Nom, ESearchCase::IgnoreCase))
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	FTransform OsRepos(const FReferenceSkeleton& Ref, int32 Index)
	{
		const TArray<FTransform>& Pose = Ref.GetRefBonePose();
		FTransform T = FTransform::Identity;
		for (; Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
		{
			T = T * Pose[Index];
		}
		return T;
	}

	// ------------------------------------------------------------------
	// 01/12/2026 : looks du pack Action_Male_and_Female (NOAH, L'INCONNU)
	// ------------------------------------------------------------------
	bool MotSansInteret(const FString& M)
	{
		static const TCHAR* Liste[] = { TEXT("mi"), TEXT("sk"), TEXT("unisex"), TEXT("clothes"), TEXT("clothing"), TEXT("male"), TEXT("female"),
			TEXT("regular"), TEXT("buff"), TEXT("tall"), TEXT("and"), TEXT("with"), TEXT("without"), TEXT("default"), TEXT("master"), TEXT("inst"),
			TEXT("amf"), TEXT("material"), TEXT("mat") };
		if (M.Len() < 3)
		{
			return true;
		}
		for (const TCHAR* L : Liste)
		{
			if (M == L)
			{
				return true;
			}
		}
		return false;
	}

	TArray<FString> MotsDe(const FString& Texte)
	{
		TArray<FString> Sortie;
		FString Courant;
		for (const TCHAR C : Texte.ToLower() + TEXT(" "))
		{
			if (FChar::IsAlpha(C))
			{
				Courant += C;
				continue;
			}
			if (!MotSansInteret(Courant))
			{
				Sortie.AddUnique(Courant);
			}
			Courant.Reset();
		}
		return Sortie;
	}

	/** Emplacement de materiau du morceau qui ressemble le plus au materiau donne (ex. MI_Male_Body_Blue -> emplacement "Body"). */
	int32 EmplacementPourMateriau(const USkeletalMesh* Mesh, const UMaterialInterface* Mat, const TArray<int32>& DejaPris)
	{
		const TArray<FSkeletalMaterial>& Liste = Mesh->GetMaterials();
		if (Liste.Num() <= 1)
		{
			return DejaPris.Contains(0) ? INDEX_NONE : 0;
		}
		const TArray<FString> Cherches = MotsDe(Mat->GetName());
		int32 Meilleur = INDEX_NONE;
		int32 MeilleurScore = 0;
		for (int32 i = 0; i < Liste.Num(); ++i)
		{
			if (DejaPris.Contains(i))
			{
				continue;
			}
			TArray<FString> Ici = MotsDe(Liste[i].MaterialSlotName.ToString());
			if (Liste[i].MaterialInterface)
			{
				Ici.Append(MotsDe(Liste[i].MaterialInterface->GetName()));
			}
			int32 Score = 0;
			for (const FString& A : Cherches)
			{
				for (const FString& B : Ici)
				{
					if (A == B || (A.Len() >= 4 && B.Contains(A)) || (B.Len() >= 4 && A.Contains(B)))
					{
						++Score;
					}
				}
			}
			if (Score > MeilleurScore)
			{
				MeilleurScore = Score;
				Meilleur = i;
			}
		}
		if (Meilleur == INDEX_NONE && DejaPris.Num() == 0)
		{
			Meilleur = 0; // 1er materiau sans ressemblance : 1er emplacement ; les suivants sans ressemblance sont ignores
		}
		return Meilleur;
	}

	/** Le look de ce skin (numero borne). */
	int32 BornerLook(int32 Look, int32 Nombre)
	{
		return Nombre > 0 ? ((Look % Nombre) + Nombre) % Nombre : 0;
	}

	/** Le soldat n'est plus dessine, mais garde ses reglages (remis a la fin). */
	void Sync(USkeletalMeshComponent* Copie, const UPrimitiveComponent* Modele)
	{
		if (Copie->bOwnerNoSee != Modele->bOwnerNoSee)
		{
			Copie->SetOwnerNoSee(Modele->bOwnerNoSee);
		}
		if (Copie->bOnlyOwnerSee != Modele->bOnlyOwnerSee)
		{
			Copie->SetOnlyOwnerSee(Modele->bOnlyOwnerSee);
		}
		if (Copie->GetVisibleFlag() != Modele->GetVisibleFlag())
		{
			Copie->SetVisibility(Modele->GetVisibleFlag());
		}
		if (Copie->bHiddenInGame != Modele->bHiddenInGame)
		{
			Copie->SetHiddenInGame(Modele->bHiddenInGame);
		}
	}

	/** 27/11 : meme visibilite pour un morceau des lunettes que pour le corps du heros. */
	void SyncMorceau(UPrimitiveComponent* Copie, const UPrimitiveComponent* Modele)
	{
		if (Copie->bOwnerNoSee != Modele->bOwnerNoSee)
		{
			Copie->SetOwnerNoSee(Modele->bOwnerNoSee);
		}
		if (Copie->bOnlyOwnerSee != Modele->bOnlyOwnerSee)
		{
			Copie->SetOnlyOwnerSee(Modele->bOnlyOwnerSee);
		}
		if (Copie->GetVisibleFlag() != Modele->GetVisibleFlag())
		{
			Copie->SetVisibility(Modele->GetVisibleFlag());
		}
		if (Copie->bHiddenInGame != Modele->bHiddenInGame)
		{
			Copie->SetHiddenInGame(Modele->bHiddenInGame);
		}
	}
}

// ======================================================================
//  Demarrage
// ======================================================================

AWraithChelles::AWraithChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetActorHiddenInGame(true);
	Touche = EKeys::K;
	ToucheDanse = EKeys::J; // J depuis le 25/11 (P = pouvoir, D = aller a droite, Y = changer de pouvoir)
	bDanseAlt = false;
}

void AWraithChelles::BeginPlay()
{
	Super::BeginPlay();
	LireReglages();

	int32 Garde = 0;
	if (GConfig && GConfig->GetInt(Section, TEXT("Skin"), Garde, GGameUserSettingsIni))
	{
		SkinLocal = Skins.Num() > 0 ? FMath::Clamp(Garde, 0, Skins.Num() - 1) : 0;
	}
	else
	{
		// Rien de choisi : on garde le soldat d'origine (K ou le menu HABILLAGE pour changer)
		for (int32 i = 0; i < Skins.Num(); ++i)
		{
			if (Skins[i].bSoldat)
			{
				SkinLocal = i;
				break;
			}
		}
	}
	if (GConfig)
	{
		for (const FTenueHeros& T : Tenues)
		{
			int32 Choix = -1;
			if (!TenueLocale.Contains(T.Mot) && GConfig->GetInt(Section, *(TEXT("Tenue_") + T.Mot), Choix, GGameUserSettingsIni))
			{
				TenueLocale.Add(T.Mot, Tenues.IsValidIndex(Choix) && Tenues[Choix].Mot == T.Mot ? Choix : -1);
			}
		}
	}
	// Le skin choisi et le suivant (touche K) se chargent en arriere-plan pendant que la partie demarre
	Precharger(SkinLocal);
	Precharger(SkinSuivant(SkinLocal));
	UE_LOG(LogTemp, Log, TEXT("[Wraith] %d tenues pour les heros de la roue."), Tenues.Num());
	UE_LOG(LogTemp, Log, TEXT("[Wraith] %s, %d skins, skin choisi : %s, touche %s"),
		bActif ? TEXT("actif") : TEXT("coupe"), Skins.Num(), Skins.IsValidIndex(SkinLocal) ? *Skins[SkinLocal].Nom : TEXT("?"), *Touche.ToString());
}

void AWraithChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	for (FSoldatWraith& S : Soldats)
	{
		Retirer(S);
	}
	Soldats.Reset();
	RetirerTenues();
	RetirerAnnonce();
	for (TPair<int32, TSharedPtr<FStreamableHandle>>& P : ChargementsSkins)
	{
		if (P.Value.IsValid())
		{
			P.Value->CancelHandle();
		}
	}
	ChargementsSkins.Reset();
	Super::EndPlay(Raison);
}

namespace
{
	/** Nom de VIP compare sans espaces, points ni accents (MR.SHEMS = Mr Shems, LENA = Lena). */
	FString NomVIPWraith(const FString& Entree)
	{
		// 27/11 : "RACHID|8466" (nom | code personnel) -> RACHID
		FString Brut = Entree, CodePerso;
		Entree.Split(TEXT("|"), &Brut, &CodePerso);
		FString R;
		for (TCHAR C : Brut.ToUpper())
		{
			if (C == 0x00C9 || C == 0x00C8 || C == 0x00CA || C == 0x00E9 || C == 0x00E8 || C == 0x00EA)
			{
				C = TEXT('E');
			}
			if (FChar::IsAlnum(C))
			{
				R.AppendChar(C);
			}
		}
		return R;
	}
}

void AWraithChelles::LireReglages()
{
	// Heros et skins par defaut (si Wraith.txt est absent ou n'a pas de ligne Heros= / Skin=)
	const FString W = TEXT("/Game/ParagonWraith/Characters/Heroes/Wraith");
	const FString D = TEXT("/Game/ParagonDekker/Characters/Heroes/Dekker");
	TArray<FString> HerosDefaut;
	HerosDefaut.Add(TEXT("Heros=Wraith|") + W + TEXT("/Wraith_AnimBlueprint.Wraith_AnimBlueprint_C|") + W + TEXT("/Animations/Fire_A_Slow_Montage.Fire_A_Slow_Montage|")
		+ W + TEXT("/Animations/Death_Backward.Death_Backward|/Game/ParagonWraith/Audio/Cues/|Wraith|Gun|weapon_r;gun_stock_bott;gun_barrel;gun_scope|")
		+ TEXT("/Game/ParagonWraith/FX/Particles/Abilities/ScopedShot/FX/P_Wraith_Sniper_MuzzleFlash.P_Wraith_Sniper_MuzzleFlash"));
	HerosDefaut.Add(TEXT("Heros=Dekker|") + D + TEXT("/Dekker_AnimBlueprint.Dekker_AnimBlueprint_C|") + D + TEXT("/Animations/Fire_Med_V2_Montage.Fire_Med_V2_Montage|")
		+ D + TEXT("/Animations/Death_Bwd.Death_Bwd|") + D + TEXT("/Sounds/SoundCues/|Dekker|Weapon;Wapen|weapon;staff_bottom;staff_top;|")
		+ TEXT("/Game/ParagonDekker/FX/Particles/Abilities/Primary/FX/P_Dekker_PrimaryFire.P_Dekker_PrimaryFire"));
	TArray<FString> SkinsDefaut;
	SkinsDefaut.Add(TEXT("Skin=WRAITH VERT MILITAIRE|") + W + TEXT("/Skins/ODGreen/Meshes/Wraith_ODGreen.Wraith_ODGreen||1|0.10,0.13,0.07|Wraith"));
	SkinsDefaut.Add(TEXT("Skin=WRAITH ROUGE ET NOIR|") + W + TEXT("/Skins/LunarOps/Meshes/Wraith_LunarOps.Wraith_LunarOps|0.85,0.03,0.02|0.12|0.30,0.02,0.02|Wraith"));
	SkinsDefaut.Add(TEXT("Skin=WRAITH BLANC ET CYAN|") + W + TEXT("/Skins/LunarOps/Meshes/Wraith_LunarOps.Wraith_LunarOps||1|0.75,0.78,0.80|Wraith"));
	SkinsDefaut.Add(TEXT("Skin=WRAITH CLASSIQUE|") + W + TEXT("/Meshes/Wraith.Wraith||1|0.45,0.45,0.45|Wraith"));
	SkinsDefaut.Add(TEXT("Skin=DEKKER|") + D + TEXT("/Meshes/Dekker.Dekker||1|0.55,0.50,0.45|Dekker"));
	SkinsDefaut.Add(TEXT("Skin=DEKKER ENERGIE|") + D + TEXT("/Skins/Tier_1/Dekker_Energized/Meshes/DekkerEnergized.DekkerEnergized||1|0.12,0.05,0.18|Dekker"));
	SkinsDefaut.Add(TEXT("Skin=DEKKER GLACE|") + D + TEXT("/Skins/Tier_1/Dekker_Frost/Meshes/DekkerArctic.DekkerArctic||1|0.70,0.80,0.90|Dekker"));
	SkinsDefaut.Add(TEXT("Skin=DEKKER MAGMA|") + D + TEXT("/Skins/Tier_1/Dekker_Magma/Meshes/DekkerMagma.DekkerMagma||1|0.15,0.05,0.03|Dekker"));
	SkinsDefaut.Add(TEXT("Skin=DEKKER SAINT-VALENTIN|") + D + TEXT("/Skins/Tier_1/Dekker_Valentine/Meshes/DekkerValentine.DekkerValentine||1|0.60,0.20,0.30|Dekker"));
	const FString SF = TEXT("/Game/SciFiSoldier");
	HerosDefaut.Add(TEXT("Heros=SciFi|Soldat|||||||"));
	SkinsDefaut.Add(TEXT("Skin=SCI-FI NOIR|") + SF + TEXT("/Meshes/SK_SciFiSoldier.SK_SciFiSoldier||1|0.08,0.08,0.08|SciFi|") + SF + TEXT("/Materials/MI_SciFiSoldier.MI_SciFiSoldier"));
	SkinsDefaut.Add(TEXT("Skin=SCI-FI ROUGE|") + SF + TEXT("/Meshes/SK_SciFiSoldier.SK_SciFiSoldier||1|0.33,0.01,0.00|SciFi|") + SF + TEXT("/Materials/MI_SciFiSoldier_2.MI_SciFiSoldier_2"));
	SkinsDefaut.Add(TEXT("Skin=SCI-FI DORE|") + SF + TEXT("/Meshes/SK_SciFiSoldier.SK_SciFiSoldier||1|0.33,0.14,0.00|SciFi|") + SF + TEXT("/Materials/MI_SciFiSoldier_3.MI_SciFiSoldier_3"));
	SkinsDefaut.Add(TEXT("Skin=SCI-FI BLEU|") + SF + TEXT("/Meshes/SK_SciFiSoldier.SK_SciFiSoldier||1|0.00,0.09,0.40|SciFi|") + SF + TEXT("/Materials/MI_SciFiSoldier_4.MI_SciFiSoldier_4"));
	SkinsDefaut.Add(TEXT("Skin=SCI-FI VERT|") + SF + TEXT("/Meshes/SK_SciFiSoldier.SK_SciFiSoldier||1|0.07,0.08,0.04|SciFi|") + SF + TEXT("/Materials/MI_SciFiSoldier_5.MI_SciFiSoldier_5"));
	SkinsDefaut.Add(TEXT("Skin=SOLDAT D'ORIGINE|Soldat||1||"));

	// Tenues des heros de la roue : Tenue=mot du corps|NOM|teinte|couleur unie|melange|materiaux
	TArray<FString> TenuesDefaut;
	TenuesDefaut.Add(TEXT("Tenue=SK_SpiderMan|SPIDER-MALE|0||0|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_SpiderMan|SPIDER-MALE VERT|0.33||0|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_SpiderMan|SPIDER-MALE BLEU ET VERT|0.66||0|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_SpiderMan|SPIDER-MALE DORE|0.10||0|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_SpiderMan|SPIDER-MALE NOIR|0|0.03,0.03,0.035|0.85|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_SpiderFemelle|SPIDER-FEMELLE|0||0|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_SpiderFemelle|SPIDER-FEMELLE VIOLETTE|0.85||0|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_SpiderFemelle|SPIDER-FEMELLE VERTE|0.40||0|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_SpiderFemelle|SPIDER-FEMELLE ORANGE|0.10||0|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_Pantera|PANTERA|0||0|"));
	TenuesDefaut.Add(TEXT("Tenue=SK_Pantera|PANTERA ROUGE|0|0.55,0.02,0.02|1|Costume"));
	TenuesDefaut.Add(TEXT("Tenue=SK_Pantera|PANTERA BLEUE|0|0.02,0.08,0.60|1|Costume"));
	TenuesDefaut.Add(TEXT("Tenue=SK_Pantera|PANTERA DOREE|0|0.80,0.45,0.06|1|Costume;Accent"));
	TenuesDefaut.Add(TEXT("Tenue=SK_Pantera|PANTERA BLANCHE|0|0.85,0.85,0.90|1|Costume"));

	bActif = true;
	Touche = EKeys::K;
	Tenues.Reset();
	Skins.Reset();
	Heros.Reset();
	Gardes.Reset();
	DansesLues.Reset();
	LunettesLues.Reset();
	SkinsVIP.Reset();
	ToucheLook = EKeys::K;
	bLookAlt = true;
	bLookCtrl = bLookShift = false;
	DossierLooks = TEXT("/Game/Action_Male_and_Female");
	TArray<FString> LooksBruts; // lignes Look= (reliees aux skins a la fin)
	for (TPair<int32, TSharedPtr<FStreamableHandle>>& P : ChargementsSkins)
	{
		if (P.Value.IsValid())
		{
			P.Value->ReleaseHandle(); // les numeros de skins peuvent changer apres Relire
		}
	}
	ChargementsSkins.Reset();
	AvisDonnes.Reset();
	ToucheDanse = EKeys::J;
	bDanseAlt = false;
	bDanseCtrl = bDanseShift = false;
	bDanseArretSeulement = false;

	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *CheminReglages()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Wraith] %s introuvable : reglages par defaut."), *CheminReglages());
	}
	const bool bHerosFichier = Lignes.ContainsByPredicate([](const FString& L) { return L.TrimStart().StartsWith(TEXT("Heros="), ESearchCase::IgnoreCase); });
	const bool bSkinsFichier = Lignes.ContainsByPredicate([](const FString& L) { return L.TrimStart().StartsWith(TEXT("Skin="), ESearchCase::IgnoreCase); });
	if (!bHerosFichier)
	{
		Lignes.Append(HerosDefaut);
	}
	if (!bSkinsFichier)
	{
		Lignes.Append(SkinsDefaut);
	}
	if (!Lignes.ContainsByPredicate([](const FString& L) { return L.TrimStart().StartsWith(TEXT("Tenue="), ESearchCase::IgnoreCase); }))
	{
		Lignes.Append(TenuesDefaut);
	}

	// 25/11 : liste des VIP commune au lobby : Plugins\ChellesMenu\VIP.txt (VIP=NOM), sinon la liste du 25/11
	{
		TArray<FString> LignesVIP;
		if (!FFileHelper::LoadFileToStringArray(LignesVIP, *FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesMenu"), TEXT("VIP.txt"))))
		{
			LignesVIP = { TEXT("VIP=MR.SHEMS"), TEXT("VIP=LENA"), TEXT("VIP=SOFIA"), TEXT("VIP=LINDA"), TEXT("VIP=BRENDA"), TEXT("VIP=REBECCA"), TEXT("VIP=RACHID|8466") };
		}
		for (const FString& L : LignesVIP)
		{
			FString Cle, Valeur;
			if (L.TrimStart().Split(TEXT("="), &Cle, &Valeur) && Cle.TrimStartAndEnd().Equals(TEXT("VIP"), ESearchCase::IgnoreCase))
			{
				SkinsVIP.Add(NomVIPWraith(Valeur));
			}
		}
	}
	for (FString Ligne : Lignes)
	{
		Ligne = Ligne.TrimStartAndEnd();
		if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT(";")) || Ligne.StartsWith(TEXT("#")))
		{
			continue;
		}
		FString Cle, Valeur;
		if (!Ligne.Split(TEXT("="), &Cle, &Valeur))
		{
			continue;
		}
		Cle = Cle.TrimStartAndEnd();
		Valeur = Valeur.TrimStartAndEnd();
		float A = 0.f, B = 0.f, C = 0.f;

		if (Cle.Equals(TEXT("Actif"), ESearchCase::IgnoreCase))
		{
			bActif = EstOui(Valeur);
		}
		else if (Cle.Equals(TEXT("Touche"), ESearchCase::IgnoreCase))
		{
			const FKey K(*Valeur);
			Touche = K.IsValid() ? K : EKeys::K;
		}
		else if (Cle.Equals(TEXT("ToucheDanse"), ESearchCase::IgnoreCase))
		{
			// Alt+D, T, Ctrl+D, Shift+D...
			TArray<FString> Morceaux;
			Valeur.ParseIntoArray(Morceaux, TEXT("+"), true);
			bDanseAlt = bDanseCtrl = bDanseShift = false;
			for (int32 i = 0; i + 1 < Morceaux.Num(); ++i)
			{
				const FString M = Morceaux[i].TrimStartAndEnd();
				bDanseAlt |= M.Equals(TEXT("Alt"), ESearchCase::IgnoreCase);
				bDanseCtrl |= M.Equals(TEXT("Ctrl"), ESearchCase::IgnoreCase);
				bDanseShift |= M.Equals(TEXT("Shift"), ESearchCase::IgnoreCase) || M.Equals(TEXT("Maj"), ESearchCase::IgnoreCase);
			}
			const FKey K(Morceaux.Num() > 0 ? *Morceaux.Last().TrimStartAndEnd() : TEXT("D"));
			ToucheDanse = K.IsValid() ? K : EKeys::J;
		}
		else if (Cle.Equals(TEXT("DanseArretSeulement"), ESearchCase::IgnoreCase))
		{
			bDanseArretSeulement = EstOui(Valeur); // la touche ne lance la danse que si on est immobile au sol
		}
		else if (Cle.Equals(TEXT("VIP"), ESearchCase::IgnoreCase))
		{
			// VIP=MR.SHEMS : personnage reserve, debloque par son code dans le lobby
			SkinsVIP.Add(NomVIPWraith(Valeur));
		}
		else if (Cle.Equals(TEXT("ToucheLook"), ESearchCase::IgnoreCase))
		{
			// 01/12/2026 : Alt+K (par defaut), Ctrl+K, Shift+L...
			TArray<FString> Morceaux;
			Valeur.ParseIntoArray(Morceaux, TEXT("+"), true);
			bLookAlt = bLookCtrl = bLookShift = false;
			for (int32 i = 0; i + 1 < Morceaux.Num(); ++i)
			{
				const FString M = Morceaux[i].TrimStartAndEnd();
				bLookAlt |= M.Equals(TEXT("Alt"), ESearchCase::IgnoreCase);
				bLookCtrl |= M.Equals(TEXT("Ctrl"), ESearchCase::IgnoreCase);
				bLookShift |= M.Equals(TEXT("Shift"), ESearchCase::IgnoreCase) || M.Equals(TEXT("Maj"), ESearchCase::IgnoreCase);
			}
			const FKey K(Morceaux.Num() > 0 ? *Morceaux.Last().TrimStartAndEnd() : TEXT("K"));
			ToucheLook = K.IsValid() ? K : EKeys::K;
		}
		else if (Cle.Equals(TEXT("DossierLooks"), ESearchCase::IgnoreCase))
		{
			DossierLooks = Valeur;
			while (DossierLooks.EndsWith(TEXT("/")))
			{
				DossierLooks.LeftChopInline(1);
			}
		}
		else if (Cle.Equals(TEXT("Look"), ESearchCase::IgnoreCase))
		{
			LooksBruts.Add(Valeur); // Look=NOM DU SKIN|NOM DU LOOK|morceau@materiau,materiau;morceau;...
		}
		else if (Cle.Equals(TEXT("Lunettes"), ESearchCase::IgnoreCase))
		{
			// 27/11/2026 : Lunettes=PREVOR|couleur R,G,B|avant,cote,haut (cm)|taille
			TArray<FString> M;
			Valeur.ParseIntoArray(M, TEXT("|"), false);
			if (M.Num() >= 1 && !M[0].TrimStartAndEnd().IsEmpty())
			{
				FLunettesWraith L;
				TArray<FString> V;
				if (M.IsValidIndex(1) && M[1].ParseIntoArray(V, TEXT(","), true) >= 3)
				{
					L.Couleur = FLinearColor(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2]));
				}
				if (M.IsValidIndex(2) && M[2].ParseIntoArray(V, TEXT(","), true) >= 3)
				{
					L.Decalage = FVector(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2]));
				}
				if (M.IsValidIndex(3) && !M[3].TrimStartAndEnd().IsEmpty())
				{
					L.Taille = FMath::Clamp(FCString::Atof(*M[3]), 0.2f, 5.f);
				}
				LunettesLues.Add(M[0].TrimStartAndEnd().ToUpper(), L);
			}
		}
		else if (Cle.Equals(TEXT("Danses"), ESearchCase::IgnoreCase))
		{
			// Danses=Nom du heros|anim;anim;anim
			FString Nom, Liste;
			if (Valeur.Split(TEXT("|"), &Nom, &Liste))
			{
				TArray<FString> Chemins;
				Liste.ParseIntoArray(Chemins, TEXT(";"), true);
				DansesLues.FindOrAdd(Nom.TrimStartAndEnd()).Append(Chemins);
			}
		}
		else if (Cle.Equals(TEXT("Heros"), ESearchCase::IgnoreCase))
		{
			// Nom|AnimBP|MontageTir|AnimMort|DossierVoix|Prefixe|MotsArme|Os poignee;arriere;avant;haut|EffetBouche
			TArray<FString> M;
			Valeur.ParseIntoArray(M, TEXT("|"), false);
			if (M.Num() < 2)
			{
				continue;
			}
			while (M.Num() < 11)
			{
				M.Add(FString());
			}
			for (FString& Morceau : M)
			{
				Morceau = Morceau.TrimStartAndEnd();
			}
			FHerosWraith H;
			H.Nom = M[0];
			H.bPoseSoldat = M[1].Equals(TEXT("Soldat"), ESearchCase::IgnoreCase);
			H.bAnimsSimples = M[1].StartsWith(TEXT("Anims:"), ESearchCase::IgnoreCase);
			// Animation Blueprint : charge plus tard, en arriere-plan, seulement si un skin de ce heros est choisi
			// (avant le 25/11 : les 4 Animation Blueprint Paragon et toutes leurs animations etaient charges au demarrage)
			H.ClasseAnim = nullptr;
			H.CheminAnim = (H.bPoseSoldat || H.bAnimsSimples) ? FString() : M[1];
			if (H.bAnimsSimples)
			{
				// Anims:repos;marche;course;vol;accroupi;chute   (chemin@0 = image figee au temps 0)
				TArray<FString> Liste;
				M[1].Mid(6).ParseIntoArray(Liste, TEXT(";"), false);
				int32 Trouvees = 0;
				for (int32 i = 0; i < (int32)EEtatAnimWraith::Nombre && i < Liste.Num(); ++i)
				{
					const FString Texte = Liste[i].TrimStartAndEnd();
					FString Chemin = Texte;
					FString Avant, Temps;
					if (Texte.Split(TEXT("@"), &Avant, &Temps, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
					{
						Chemin = Avant.TrimStartAndEnd();
						H.Anims[i].Fige = FMath::Max(0.f, FCString::Atof(*Temps));
					}
					if (!Chemin.IsEmpty())
					{
						H.Anims[i].Anim = LoadObject<UAnimSequenceBase>(nullptr, *Chemin);
						if (H.Anims[i].Anim)
						{
							Gardes.Add(H.Anims[i].Anim);
							++Trouvees;
						}
						else
						{
							UE_LOG(LogTemp, Warning, TEXT("[Wraith] %s : animation introuvable (%s). Lancez Tools\\Personnages\\creer_personnages.py dans Unreal."), *H.Nom, *Chemin);
						}
					}
				}
				UE_LOG(LogTemp, Log, TEXT("[Wraith] %s : %d animations simples."), *H.Nom, Trouvees);
			}
			if (!M[9].IsEmpty())
			{
				H.Taille = FMath::Clamp(FCString::Atof(*M[9]), 0.1f, 10.f);
			}
			if (!M[10].IsEmpty())
			{
				H.Lacet = FCString::Atof(*M[10]);
			}
			// Tir et mort : charges avec le skin (25/11 : 15 heros Paragon, plus rien de lourd au demarrage)
			H.CheminMontage = M[2];
			H.CheminMort = M[3];
			H.MontageTir = nullptr;
			H.AnimMort = nullptr;
			H.DossierVoix = M[4];
			if (!H.DossierVoix.IsEmpty() && !H.DossierVoix.EndsWith(TEXT("/")))
			{
				H.DossierVoix += TEXT("/");
			}
			H.Prefixe = M[5].IsEmpty() ? H.Nom : M[5];
			M[6].ParseIntoArray(H.MotsArme, TEXT(";"), true);
			TArray<FString> Os;
			M[7].ParseIntoArray(Os, TEXT(";"), false);
			if (Os.IsValidIndex(0) && !Os[0].IsEmpty()) H.OsPoignee = FName(*Os[0].TrimStartAndEnd());
			if (Os.IsValidIndex(1) && !Os[1].IsEmpty()) H.OsArriere = FName(*Os[1].TrimStartAndEnd());
			if (Os.IsValidIndex(2) && !Os[2].IsEmpty()) H.OsAvant = FName(*Os[2].TrimStartAndEnd());
			if (Os.IsValidIndex(3) && !Os[3].IsEmpty()) H.OsHaut = FName(*Os[3].TrimStartAndEnd());
			H.EffetBouche = M[8].IsEmpty() ? nullptr : LoadObject<UParticleSystem>(nullptr, *M[8]);
			UObject* AGarder[] = { H.EffetBouche };
			for (UObject* O : AGarder)
			{
				if (O)
				{
					Gardes.Add(O);
				}
			}
			if (H.CheminAnim.IsEmpty() && !H.bPoseSoldat && !H.bAnimsSimples)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Wraith] %s : pas d'Animation Blueprint dans la ligne Heros="), *H.Nom);
			}
			Heros.Add(H);
		}
		else if (Cle.Equals(TEXT("Skin"), ESearchCase::IgnoreCase))
		{
			TArray<FString> M;
			Valeur.ParseIntoArray(M, TEXT("|"), false);
			if (M.Num() < 2)
			{
				continue;
			}
			FSkinWraith Skin;
			Skin.Nom = M[0].TrimStartAndEnd();
			Skin.Corps = M[1].TrimStartAndEnd();
			Skin.bSoldat = Skin.Corps.Equals(TEXT("Soldat"), ESearchCase::IgnoreCase) || Skin.Corps.IsEmpty();
			if (M.IsValidIndex(2) && LireTrois(M[2], A, B, C))
			{
				Skin.bRecolorer = true;
				Skin.Teinte = FLinearColor(A, B, C);
			}
			if (M.IsValidIndex(3) && !M[3].TrimStartAndEnd().IsEmpty())
			{
				Skin.Assombrir = FMath::Clamp(FCString::Atof(*M[3].TrimStartAndEnd()), 0.f, 4.f);
			}
			if (M.IsValidIndex(4) && LireTrois(M[4], A, B, C))
			{
				Skin.bBras = true;
				Skin.Bras = FLinearColor(A, B, C);
			}
			Skin.NomHeros = M.IsValidIndex(5) ? M[5].TrimStartAndEnd() : FString();
			if (M.IsValidIndex(6) && !M[6].TrimStartAndEnd().IsEmpty())
			{
				Skin.Materiau = LoadObject<UMaterialInterface>(nullptr, *M[6].TrimStartAndEnd());
				if (Skin.Materiau)
				{
					Gardes.Add(Skin.Materiau);
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("[Wraith] %s : materiau introuvable (%s)"), *Skin.Nom, *M[6]);
				}
			}
			Skins.Add(Skin);
		}
		else if (Cle.Equals(TEXT("Tenue"), ESearchCase::IgnoreCase))
		{
			TArray<FString> M;
			Valeur.ParseIntoArray(M, TEXT("|"), false);
			if (M.Num() < 2 || M[0].TrimStartAndEnd().IsEmpty())
			{
				continue;
			}
			while (M.Num() < 6)
			{
				M.Add(FString());
			}
			FTenueHeros T;
			T.Mot = M[0].TrimStartAndEnd();
			T.Nom = M[1].TrimStartAndEnd();
			T.Teinte = FCString::Atof(*M[2].TrimStartAndEnd());
			if (LireTrois(M[3], A, B, C))
			{
				T.Unie = FLinearColor(A, B, C);
			}
			T.Melange = FMath::Clamp(FCString::Atof(*M[4].TrimStartAndEnd()), 0.f, 1.f);
			M[5].ParseIntoArray(T.Materiaux, TEXT(";"), true);
			for (FString& Mat : T.Materiaux)
			{
				Mat = Mat.TrimStartAndEnd();
			}
			Tenues.Add(T);
		}
		else if (Cle.Equals(TEXT("Echelle"), ESearchCase::IgnoreCase))
		{
			Echelle = FMath::Clamp(FCString::Atof(*Valeur), 0.2f, 5.f);
		}
		else if (Cle.Equals(TEXT("ArmeWraith"), ESearchCase::IgnoreCase) || Cle.Equals(TEXT("ArmeHeros"), ESearchCase::IgnoreCase))
		{
			bArmeWraith = EstOui(Valeur);
		}
		else if (Cle.Equals(TEXT("ArmeFPP.Decalage"), ESearchCase::IgnoreCase) && LireTrois(Valeur, A, B, C))
		{
			ArmeDecalage = FVector(A, B, C);
		}
		else if (Cle.Equals(TEXT("ArmeFPP.Rotation"), ESearchCase::IgnoreCase) && LireTrois(Valeur, A, B, C))
		{
			ArmeRotation = FRotator(A, B, C);
		}
		else if (Cle.Equals(TEXT("ArmeFPP.Echelle"), ESearchCase::IgnoreCase))
		{
			ArmeEchelle = FMath::Clamp(FCString::Atof(*Valeur), 0.05f, 5.f);
		}
		else if (Cle.Equals(TEXT("EffetsTir"), ESearchCase::IgnoreCase))
		{
			bEffetsTir = EstOui(Valeur);
		}
		else if (Cle.Equals(TEXT("BrasCouleur"), ESearchCase::IgnoreCase))
		{
			bBrasCouleur = EstOui(Valeur);
		}
		else if (Cle.Equals(TEXT("Voix"), ESearchCase::IgnoreCase))
		{
			Voix = FMath::Clamp(FCString::Atof(*Valeur), 0.f, 2.f);
		}
	}

	// Danses de chaque heros (LENA, SOFIA, LUCIA...)
	for (FHerosWraith& H : Heros)
	{
		H.Danses.Reset();
		H.CheminsDanses.Reset();
		H.bExtrasPrets = false;
		if (const TArray<FString>* Liste = DansesLues.Find(H.Nom))
		{
			// Chargees avec le skin du heros (Precharger), pas au demarrage
			for (const FString& Chemin : *Liste)
			{
				if (!Chemin.TrimStartAndEnd().IsEmpty())
				{
					H.CheminsDanses.Add(Chemin.TrimStartAndEnd());
				}
			}
			UE_LOG(LogTemp, Log, TEXT("[Wraith] %s : %d danses (touche %s)."), *H.Nom, H.CheminsDanses.Num(), *NomToucheDanse());
		}
	}

	// Chaque skin retrouve son heros (Wraith par defaut)
	for (FSkinWraith& Skin : Skins)
	{
		Skin.Heros = 0;
		for (int32 i = 0; i < Heros.Num(); ++i)
		{
			if (Heros[i].Nom.Equals(Skin.NomHeros, ESearchCase::IgnoreCase))
			{
				Skin.Heros = i;
				break;
			}
		}
		if (!Skin.bSoldat && !Heros.IsValidIndex(Skin.Heros))
		{
			Skin.bSoldat = true; // aucun heros declare
		}
	}
	// 01/12/2026 : looks (Alt+K) de chaque skin
	for (const FString& Brut : LooksBruts)
	{
		TArray<FString> M;
		Brut.ParseIntoArray(M, TEXT("|"), false);
		if (M.Num() < 3)
		{
			continue;
		}
		const int32 Index = SkinParNom(M[0]);
		if (Index == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Wraith] Look= : skin \"%s\" absent de Wraith.txt."), *M[0].TrimStartAndEnd());
			continue;
		}
		FLookWraith L;
		L.Nom = M[1].TrimStartAndEnd();
		TArray<FString> Morceaux;
		M[2].ParseIntoArray(Morceaux, TEXT(";"), true);
		for (const FString& Morceau : Morceaux)
		{
			FString Mesh = Morceau.TrimStartAndEnd(), Mats;
			Morceau.TrimStartAndEnd().Split(TEXT("@"), &Mesh, &Mats);
			FPieceLookWraith P;
			P.Chemin = CheminLook(Mesh);
			if (P.Chemin.IsEmpty())
			{
				continue;
			}
			TArray<FString> ListeMats;
			Mats.ParseIntoArray(ListeMats, TEXT(","), true);
			for (const FString& Mat : ListeMats)
			{
				const FString C = CheminLook(Mat);
				if (!C.IsEmpty())
				{
					P.Materiaux.Add(C);
				}
			}
			L.Pieces.Add(P);
		}
		if (L.Pieces.Num() > 0)
		{
			Skins[Index].Looks.Add(L);
		}
	}
	for (const FSkinWraith& Skin : Skins)
	{
		if (Skin.Looks.Num() > 0)
		{
			UE_LOG(LogTemp, Log, TEXT("[Wraith] %s : %d looks (touche %s)."), *Skin.Nom, Skin.Looks.Num(), *NomToucheLook());
		}
	}
	if (SkinLocal >= Skins.Num())
	{
		SkinLocal = 0;
	}
}

FString AWraithChelles::CheminLook(const FString& Brut) const
{
	// "Meshes/UE4_Male/SK_Regular_Male_Clothing_Tshirt" -> "/Game/Action_Male_and_Female/Meshes/UE4_Male/SK_Regular_Male_Clothing_Tshirt.SK_Regular_Male_Clothing_Tshirt"
	FString C = Brut.TrimStartAndEnd();
	if (C.IsEmpty())
	{
		return C;
	}
	if (!C.StartsWith(TEXT("/")))
	{
		C = DossierLooks + TEXT("/") + C;
	}
	FString Dossier, Nom;
	if (!C.Split(TEXT("/"), &Dossier, &Nom, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
	{
		return FString();
	}
	if (!Nom.Contains(TEXT(".")))
	{
		C += TEXT(".") + Nom;
	}
	return C;
}

const FHerosWraith* AWraithChelles::HerosDe(const FSoldatWraith& S) const
{
	return Heros.IsValidIndex(S.Heros) ? &Heros[S.Heros] : nullptr;
}

int32 AWraithChelles::SkinSuivant(int32 Index) const
{
	const int32 N = Skins.Num();
	int32 i = N > 0 ? (((Index + 1) % N) + N) % N : 0;
	for (int32 n = 0; n < N && SkinBloque(i); ++n)
	{
		i = (i + 1) % N;
	}
	return i;
}

bool AWraithChelles::SkinBloque(int32 Index) const
{
	if (!Skins.IsValidIndex(Index) || SkinsVIP.Num() == 0 || !SkinsVIP.Contains(NomVIPWraith(Skins[Index].Nom)))
	{
		return false;
	}
	// Un seul code pour tous les VIP, tape dans le lobby, valable jusqu'a la fermeture du jeu (Chelles.VIPDebloque, ChellesMenu)
	const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("Chelles.VIPDebloque"));
	if (V && V->GetInt() != 0)
	{
		return false;
	}
	// 27/11 : ou debloque seul avec son code personnel (VIP=RACHID|8466 -> Chelles.VIPPersos = ";RACHID;")
	const IConsoleVariable* P = IConsoleManager::Get().FindConsoleVariable(TEXT("Chelles.VIPPersos"));
	return !(P && P->GetString().Contains(TEXT(";") + NomVIPWraith(Skins[Index].Nom) + TEXT(";")));
}

void AWraithChelles::AvisUneFois(const FString& Cle, const FString& Texte, bool bEcran)
{
	if (AvisDonnes.Contains(Cle))
	{
		return;
	}
	AvisDonnes.Add(Cle);
	UE_LOG(LogTemp, Warning, TEXT("[Wraith] %s"), *Texte);
	if (bEcran)
	{
		Annonce(Texte);
	}
}

void AWraithChelles::Precharger(int32 Index)
{
	if (!Skins.IsValidIndex(Index) || Skins[Index].bSoldat || Skins[Index].bIntrouvable || ChargementsSkins.Contains(Index))
	{
		return;
	}
	const FSkinWraith& Skin = Skins[Index];
	TArray<FSoftObjectPath> Chemins;
	const FSoftObjectPath CheminCorps(Skin.Corps);
	if (CheminCorps.IsValid())
	{
		Chemins.Add(CheminCorps);
	}
	// 01/12/2026 : morceaux et materiaux de tous les looks (petits fichiers : Alt+K change de look sans attendre)
	for (const FLookWraith& L : Skin.Looks)
	{
		for (const FPieceLookWraith& P : L.Pieces)
		{
			TArray<FString> Tous = P.Materiaux;
			Tous.Add(P.Chemin);
			for (const FString& E : Tous)
			{
				const FSoftObjectPath Ch(E);
				if (Ch.IsValid())
				{
					Chemins.AddUnique(Ch);
				}
			}
		}
	}
	if (Heros.IsValidIndex(Skin.Heros))
	{
		const FHerosWraith& H = Heros[Skin.Heros];
		if (!H.ClasseAnim && !H.bAnimIntrouvable && !H.CheminAnim.IsEmpty())
		{
			const FSoftObjectPath CheminAnim(H.CheminAnim);
			if (CheminAnim.IsValid())
			{
				Chemins.Add(CheminAnim);
			}
		}
		if (!H.bExtrasPrets)
		{
			TArray<FString> Extras = H.CheminsDanses;
			Extras.Add(H.CheminMontage);
			Extras.Add(H.CheminMort);
			for (const FString& E : Extras)
			{
				const FSoftObjectPath P(E);
				if (!E.IsEmpty() && P.IsValid())
				{
					Chemins.Add(P);
				}
			}
		}
	}
	if (Chemins.Num() == 0)
	{
		Skins[Index].bIntrouvable = true;
		AvisUneFois(TEXT("Chemin ") + Skin.Nom, FString::Printf(TEXT("%s : chemin du corps invalide dans Wraith.txt (%s)."), *Skin.Nom, *Skin.Corps), false);
		return;
	}
	// Ne bloque pas le jeu : Unreal charge pendant qu'on joue, SkinPret() dit quand c'est fini
	TSharedPtr<FStreamableHandle> Poignee = Chargeur.RequestAsyncLoad(Chemins, FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority, false);
	ChargementsSkins.Add(Index, Poignee);
}

bool AWraithChelles::SkinPret(int32 Index)
{
	if (!Skins.IsValidIndex(Index) || Skins[Index].bSoldat)
	{
		return false;
	}
	FSkinWraith& Skin = Skins[Index];
	if (Skin.bIntrouvable || !Heros.IsValidIndex(Skin.Heros))
	{
		return false;
	}
	FHerosWraith& H = Heros[Skin.Heros];
	USkeletalMesh* Corps = Cast<USkeletalMesh>(FSoftObjectPath(Skin.Corps).ResolveObject());
	if (!H.ClasseAnim && !H.bAnimIntrouvable && !H.CheminAnim.IsEmpty())
	{
		if (UClass* Classe = Cast<UClass>(FSoftObjectPath(H.CheminAnim).ResolveObject()))
		{
			H.ClasseAnim = Classe;
			Gardes.Add(Classe); // garde en memoire (H.ClasseAnim n'est pas vu par le ramasse-miettes)
		}
	}
	const bool bAnimOk = H.ClasseAnim || H.bAnimIntrouvable || H.CheminAnim.IsEmpty();
	// 01/12/2026 : looks (NOAH, L'INCONNU) : on attend aussi leurs morceaux, tant que le chargement n'est pas fini
	if (Corps && bAnimOk && !PiecesPretes(Skin))
	{
		TSharedPtr<FStreamableHandle>* EnCours = ChargementsSkins.Find(Index);
		if (!EnCours)
		{
			Precharger(Index);
			return false;
		}
		if (EnCours->IsValid() && (*EnCours)->IsLoadingInProgress())
		{
			return false;
		}
		AvisUneFois(TEXT("Morceaux ") + Skin.Nom, FString::Printf(TEXT("%s : des morceaux de look sont introuvables (lignes Look= de Wraith.txt) ; les autres sont poses."), *Skin.Nom), false);
	}
	if (Corps && bAnimOk)
	{
		FinirHeros(H);
		return true;
	}
	TSharedPtr<FStreamableHandle>* Poignee = ChargementsSkins.Find(Index);
	if (!Poignee)
	{
		Precharger(Index);
		return false; // le chargement commence : on garde l'apparence d'avant en attendant
	}
	if (Poignee->IsValid() && (*Poignee)->IsLoadingInProgress())
	{
		return false;
	}
	// Chargement fini mais il manque quelque chose
	if (!Corps)
	{
		Skin.bIntrouvable = true;
		AvisUneFois(TEXT("Corps ") + Skin.Nom, FString::Printf(TEXT("%s introuvable (%s) : soldat d'origine a la place. Verifiez que le pack est dans Content."), *Skin.Nom, *Skin.Corps), true);
		return false;
	}
	if (!H.ClasseAnim && !H.CheminAnim.IsEmpty())
	{
		H.bAnimIntrouvable = true;
		AvisUneFois(TEXT("Anim ") + H.Nom, FString::Printf(TEXT("%s : Animation Blueprint introuvable (%s)."), *H.Nom, *H.CheminAnim), false);
	}
	FinirHeros(H);
	return true;
}

void AWraithChelles::FinirHeros(FHerosWraith& H)
{
	if (H.bExtrasPrets)
	{
		return;
	}
	H.bExtrasPrets = true;
	// Deja charges en arriere-plan par Precharger : ResolveObject suffit presque toujours
	auto Prendre = [](const FString& Chemin) -> UObject*
	{
		if (Chemin.IsEmpty())
		{
			return nullptr;
		}
		const FSoftObjectPath P(Chemin);
		UObject* O = P.ResolveObject();
		return O ? O : P.TryLoad();
	};
	H.MontageTir = Cast<UAnimMontage>(Prendre(H.CheminMontage));
	H.AnimMort = Cast<UAnimSequenceBase>(Prendre(H.CheminMort));
	if (H.MontageTir) Gardes.Add(H.MontageTir);
	if (H.AnimMort) Gardes.Add(H.AnimMort);
	H.Danses.Reset();
	for (const FString& Chemin : H.CheminsDanses)
	{
		if (UAnimSequenceBase* A = Cast<UAnimSequenceBase>(Prendre(Chemin)))
		{
			H.Danses.Add(A);
			Gardes.Add(A);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Wraith] %s : danse introuvable (%s)."), *H.Nom, *Chemin);
		}
	}
}

void AWraithChelles::NettoyerChargements()
{
	TSet<int32> AGarder;
	AGarder.Add(SkinLocal);
	AGarder.Add(SkinSuivant(SkinLocal));
	for (const FSoldatWraith& S : Soldats)
	{
		AGarder.Add(S.Skin);
		AGarder.Add(SkinDe(S.Soldat.Get()));
	}
	for (auto It = ChargementsSkins.CreateIterator(); It; ++It)
	{
		if (!AGarder.Contains(It.Key()))
		{
			if (It.Value().IsValid())
			{
				It.Value()->ReleaseHandle(); // Unreal pourra liberer la memoire de ce skin
			}
			It.RemoveCurrent();
		}
	}
}

APlayerController* AWraithChelles::GetPC() const
{
	UWorld* W = GetWorld();
	return W ? W->GetFirstPlayerController() : nullptr;
}

// ======================================================================
//  Chaque image
// ======================================================================

void AWraithChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float Maintenant = W->GetRealTimeSeconds();

	if (EcranAnnonce.IsValid() && Maintenant > FinAnnonce)
	{
		RetirerAnnonce();
	}

	// Serveur multijoueur : un relais par joueur
	if (W->GetNetMode() == NM_ListenServer || W->GetNetMode() == NM_DedicatedServer)
	{
		if (Maintenant > ProchainRelais)
		{
			ProchainRelais = Maintenant + 1.f;
			GererRelais();
		}
	}

	// Choix fait dans le menu HABILLAGE (LENA...)
	if (Maintenant > ProchaineDemande)
	{
		ProchaineDemande = Maintenant + 0.5f;
		LireDemandeMenu();
	}

	// Touche K : skin suivant (seulement quand on joue le soldat, hors menus)
	APlayerController* PC = GetPC();

	// Touche des danses (J) : LENA, SOFIA, LUCIA... dansent ; chaque nouvel appui = danse suivante ; bouger = arreter
	if (bActif && PC && !PC->bShowMouseCursor && !W->IsPaused() && ToucheDanseAppuyee(PC))
	{
		ACharacter* Moi = Cast<ACharacter>(PC->GetPawn());
		const FSkinWraith* SkinMoi = Skins.IsValidIndex(SkinLocal) ? &Skins[SkinLocal] : nullptr;
		const FHerosWraith* HerosMoi = (SkinMoi && !SkinMoi->bSoldat && Heros.IsValidIndex(SkinMoi->Heros)) ? &Heros[SkinMoi->Heros] : nullptr;
		const bool bImmobile = Moi && Moi->GetVelocity().Size2D() < 15.f && Moi->GetCharacterMovement() && Moi->GetCharacterMovement()->IsMovingOnGround();
		if (EstSoldat(Moi) && HerosMoi && !HerosMoi->bPoseSoldat && (!bDanseArretSeulement || bImmobile || bDanseLocale))
		{
			if (HerosMoi->Danses.Num() > 0)
			{
				const int32 Nb = HerosMoi->Danses.Num();
				if (bDanseLocale)
				{
					// Deja en train de danser : danse suivante (apres la derniere, on recommence a la premiere)
					DanseVoulueLocale = (DanseVoulueLocale + 1) % Nb;
					if (AWraithRelais* R = MonRelais())
					{
						R->ServeurNumeroDanse(DanseVoulueLocale);
					}
					Annonce(FString::Printf(TEXT("DANSE %d / %d   (%s = suivante, bouger = arreter)"), DanseVoulueLocale + 1, Nb, *NomToucheDanse()));
				}
				else
				{
					DanseVoulueLocale = 0;
					if (AWraithRelais* R = MonRelais())
					{
						R->ServeurNumeroDanse(0);
					}
					Danser(true, true);
				}
			}
			else
			{
				Annonce(FString::Printf(TEXT("%s n'a pas encore de danse (ligne Danses= de Wraith.txt)."), *SkinMoi->Nom));
			}
		}
	}
	// 01/12/2026 : Alt+K = look suivant (NOAH, L'INCONNU : tenues du pack Action_Male_and_Female). Pas de K en meme temps.
	const bool bToucheLook = bActif && PC && !PC->bShowMouseCursor && !W->IsPaused() && ToucheLookAppuyee(PC);
	if (bToucheLook)
	{
		ACharacter* Moi = Cast<ACharacter>(PC->GetPawn());
		const FSkinWraith* SkinMoi = Skins.IsValidIndex(SkinLocal) ? &Skins[SkinLocal] : nullptr;
		if (EstSoldat(Moi) && SkinMoi && SkinMoi->Looks.Num() > 0)
		{
			ChangerLook(LookLocal(SkinLocal) + 1, true);
		}
		else
		{
			FString Qui;
			for (const FSkinWraith& Sk : Skins)
			{
				if (Sk.Looks.Num() > 0)
				{
					Qui += (Qui.IsEmpty() ? TEXT("") : TEXT(", ")) + Sk.Nom;
				}
			}
			Annonce(FString::Printf(TEXT("%s : changer de look (%s)"), *NomToucheLook(), Qui.IsEmpty() ? TEXT("aucun perso a looks") : *Qui));
		}
	}
	if (!bToucheLook && bActif && PC && !PC->bShowMouseCursor && !W->IsPaused() && PC->WasInputKeyJustPressed(Touche))
	{
		ACharacter* Moi = Cast<ACharacter>(PC->GetPawn());
		// Soldat au corps Spider-Male (SK_SpiderMan_UE4) en tenue d'origine : K garde son ancien role (couleurs de la tenue).
		// Deja habille (LENA choisie dans HABILLAGE...) : K passe a l'apparence suivante.
		const bool bCorpsMannequin = EstSoldat(Moi) && Moi->GetMesh()->SkeletalMesh->GetName().Contains(TEXT("Mannequin"));
		const bool bDejaHabille = Skins.IsValidIndex(SkinLocal) && !Skins[SkinLocal].bSoldat;
		if (EstSoldat(Moi) && !Moi->Tags.Contains(TagSansHabillage) && (bCorpsMannequin || bDejaHabille))
		{
			// On saute les apparences dont le pack manque
			int32 Prochain = SkinLocal + 1;
			for (int32 n = 0; n < Skins.Num() && (Skins[Prochain % Skins.Num()].bIntrouvable || SkinBloque(Prochain % Skins.Num())); ++n)
			{
				++Prochain;
			}
			ChangerSkin(Prochain, true);
		}
		else if (Moi)
		{
			TenueSuivante(Moi); // Spider-Male, Spider-Femelle, PANTERA...
		}
	}

	// Multijoueur : on donne notre skin au serveur (les autres le voient)
	if (W->GetNetMode() != NM_Standalone && Maintenant > ProchainEnvoi)
	{
		if (AWraithRelais* R = MonRelais())
		{
			if (R->Skin != SkinLocal)
			{
				ProchainEnvoi = Maintenant + 1.f;
				R->ServeurSkin(SkinLocal);
			}
			if (R->Look != LookLocal(SkinLocal))
			{
				ProchainEnvoi = Maintenant + 1.f;
				R->ServeurLook(LookLocal(SkinLocal));
			}
			// Tenue du heros joue en ce moment
			int32 MaTenue = -1;
			if (ACharacter* Moi = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr)
			{
				TArray<USkeletalMeshComponent*> Corps;
				Moi->GetComponents<USkeletalMeshComponent>(Corps);
				for (USkeletalMeshComponent* K : Corps)
				{
					const FString Mot = MotTenue(K);
					if (!Mot.IsEmpty())
					{
						MaTenue = TenueDe(Moi, Mot);
						break;
					}
				}
			}
			if (R->Tenue != MaTenue)
			{
				ProchainEnvoi = Maintenant + 1.f;
				R->ServeurTenue(MaTenue);
			}
		}
	}

	if (bActif && Tenues.Num() > 0 && Maintenant > ProchainesTenues)
	{
		ProchainesTenues = Maintenant + 0.25f;
		SuivreTenues();
	}
	else if (!bActif && Colores.Num() > 0)
	{
		RetirerTenues();
	}

	if (Maintenant > ProchaineRecherche)
	{
		ProchaineRecherche = Maintenant + 0.5f;
		Chercher();
	}

	for (int32 i = Soldats.Num() - 1; i >= 0; --i)
	{
		if (!Soldats[i].Soldat.IsValid())
		{
			Retirer(Soldats[i]);
			Soldats.RemoveAt(i);
			continue;
		}
		Suivre(Soldats[i], DeltaSeconds);
	}
}

bool AWraithChelles::EstSoldat(ACharacter* C) const
{
	if (!IsValid(C) || !C->GetMesh() || !C->GetMesh()->SkeletalMesh || !C->GetPlayerState())
	{
		return false;
	}
	bool bSoldat = false;
	for (UClass* K = C->GetClass(); K; K = K->GetSuperClass())
	{
		if (K->GetName().StartsWith(TEXT("BP_CharacterBase")))
		{
			bSoldat = true;
			break;
		}
	}
	// Le corps du soldat d'origine (pas Spider-Man / PANTERA de la roue TAB)
	return bSoldat && EstCorpsDeSoldat(C->GetMesh()->SkeletalMesh);
}

void AWraithChelles::Chercher()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	for (TActorIterator<ACharacter> It(W); It; ++It)
	{
		ACharacter* C = *It;
		if (!EstSoldat(C))
		{
			continue;
		}
		const bool bDeja = Soldats.ContainsByPredicate([C](const FSoldatWraith& S) { return S.Soldat.Get() == C; });
		if (!bDeja)
		{
			FSoldatWraith S;
			S.Soldat = C;
			Soldats.Add(S);
		}
	}
}

int32 AWraithChelles::SkinDe(ACharacter* Soldat) const
{
	if (!Soldat)
	{
		return SkinLocal;
	}
	UWorld* W = GetWorld();
	if (Soldat->IsLocallyControlled() || !W || W->GetNetMode() == NM_Standalone)
	{
		return SkinLocal;
	}
	APlayerState* PS = Soldat->GetPlayerState();
	for (TActorIterator<AWraithRelais> It(W); It; ++It)
	{
		if (PS && It->Joueur == PS && It->Skin >= 0)
		{
			return It->Skin;
		}
	}
	return 0;
}

void AWraithChelles::Suivre(FSoldatWraith& S, float Dt)
{
	ACharacter* C = S.Soldat.Get();
	const int32 Index = SkinDe(C);
	const bool bVeut = bActif && C && Skins.IsValidIndex(Index) && !Skins[Index].bSoldat && !Skins[Index].bIntrouvable
		&& !C->Tags.Contains(TagSansHabillage)
		&& C->GetMesh() && EstCorpsDeSoldat(C->GetMesh()->SkeletalMesh);
	if (!bVeut)
	{
		if (S.Corps.IsValid() || S.CachesCorps.Num() > 0 || S.Teintes.Num() > 0)
		{
			Retirer(S);
		}
		return;
	}

	Appliquer(S, Skins[Index], Index);
	if (!S.Corps.IsValid())
	{
		return;
	}
	SuivreVoix(S, Dt);
	AnimerSimple(S);
	AnimerDanseHeros(S);
	if (S.bPoseAFaire)
	{
		// Corps tout neuf : sa pose est calculee tout de suite (sinon il apparait une image en T-pose)
		S.bPoseAFaire = false;
		const FHerosWraith* H = HerosDe(S);
		USkeletalMeshComponent* W = S.Corps.Get();
		if (W && !(H && H->bPoseSoldat))
		{
			// 1/60 s et pas 0 : les Animation Blueprint Paragon divisent par le temps ("Divide by zero", test du 25/11)
			W->TickAnimation(FMath::Max(Dt, 1.f / 60.f), false);
			W->RefreshBoneTransforms();
		}
	}
	if (C->IsLocallyControlled())
	{
		SuivreTirs(S);
		if (!S.bIntroJouee)
		{
			S.bIntroJouee = true;
			Dire(S, TEXT("Intro_Statement,Catchphrase"), 1.f, true);
		}
	}
}

// ======================================================================
//  Habiller / deshabiller
// ======================================================================

void AWraithChelles::Appliquer(FSoldatWraith& S, const FSkinWraith& Skin, int32 Index)
{
	ACharacter* C = S.Soldat.Get();
	USkeletalMeshComponent* Mesh = C->GetMesh();
	// 25/11 : le skin se charge en arriere-plan. Tant qu'il n'est pas pret, on garde l'apparence d'avant (pas d'a-coup).
	if (!SkinPret(Index))
	{
		if (Skins.IsValidIndex(Index) && Skins[Index].bIntrouvable && (S.Corps.IsValid() || S.CachesCorps.Num() > 0))
		{
			Retirer(S); // corps introuvable : soldat d'origine
		}
		return;
	}
	USkeletalMesh* Corps = Cast<USkeletalMesh>(FSoftObjectPath(Skin.Corps).ResolveObject());
	if (!Corps)
	{
		return;
	}
	const FHerosWraith& H = Heros[Skin.Heros];

	// Changement de heros (Wraith <-> Dekker) : autres animations, on repart de zero
	if (S.Heros != Skin.Heros && S.Corps.IsValid())
	{
		RetirerLunettes(S);
		RetirerLook(S);
		S.Corps->DestroyComponent();
		S.Corps.Reset();
		RetirerArme(S);
		S.bIntroJouee = false;
	}
	S.Heros = Skin.Heros;

	USkeletalMeshComponent* W = S.Corps.Get();
	if (!W)
	{
		W = NewObject<USkeletalMeshComponent>(C, MakeUniqueObjectName(C, USkeletalMeshComponent::StaticClass(), TEXT("ChellesWraithCorps")));
		W->ComponentTags.Add(TagWraith);
		W->SetupAttachment(Mesh);
		W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		W->SetGenerateOverlapEvents(false);
		W->bReceivesDecals = false;
		W->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; // ombre juste en 1re personne
		W->SetCastShadow(Mesh->CastShadow);
		W->bCastHiddenShadow = Mesh->bCastHiddenShadow;
		W->SetRelativeTransform(PlacementCorps(H));
		W->SetSkeletalMesh(Corps);
		W->RegisterComponent();
		if (H.bPoseSoldat)
		{
			W->SetMasterPoseComponent(Mesh); // memes os que le soldat : il fait exactement ses gestes
		}
		else if (H.bAnimsSimples)
		{
			W->SetAnimationMode(EAnimationMode::AnimationSingleNode); // marche, course, vol... (AnimerSimple)
			S.AnimJouee.Reset();
			S.EtatAnim = -1;
		}
		else if (H.ClasseAnim)
		{
			// Squelette du corps different de celui de l'Animation Blueprint = T-pose : on le dit (une fois)
			const UAnimBlueprintGeneratedClass* Genere = Cast<UAnimBlueprintGeneratedClass>(H.ClasseAnim);
			if (Genere && Genere->TargetSkeleton && Corps->Skeleton && Genere->TargetSkeleton != Corps->Skeleton)
			{
				AvisUneFois(TEXT("Squelette ") + Skin.Nom, FString::Printf(TEXT("%s : le squelette du corps (%s) n'est pas celui de l'animation (%s) -> T-pose possible. Lancez Tools\\Skins\\REPARER_SKINS.bat."),
					*Skin.Nom, *GetNameSafe(Corps->Skeleton), *GetNameSafe(Genere->TargetSkeleton)), false);
			}
			W->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			W->SetAnimInstanceClass(H.ClasseAnim);
		}
		S.Corps = W;
		S.Skin = -1;
		S.bPoseAFaire = true;
		UE_LOG(LogTemp, Log, TEXT("[Wraith] %s habille en %s."), *C->GetName(), *H.Nom);
	}

	if (S.Skin != Index)
	{
		RetirerLook(S); // 01/12 : autre perso (NOAH <-> L'INCONNU) : ses propres morceaux
		if (W->SkeletalMesh != Corps)
		{
			W->SetSkeletalMesh(Corps, false);
			S.bPoseAFaire = true;
		}
		W->EmptyOverrideMaterials();
		if (Skin.Materiau)
		{
			for (int32 i = 0; i < W->GetNumMaterials(); ++i)
			{
				W->SetMaterial(i, Skin.Materiau);
			}
		}
		if (Skin.bRecolorer || Skin.Assombrir < 0.999f)
		{
			Recolorer(W, Skin, false);
		}
		S.Skin = Index;
		PoserLunettes(S, Skin); // 27/11 : lunettes noires de PREVOR (ligne Lunettes= de Wraith.txt)
		if (USkeletalMeshComponent* G = S.ArmeFPP.Get())
		{
			G->DestroyComponent(); // recree avec le nouveau skin
			S.ArmeFPP.Reset();
		}
	}

	// 01/12/2026 : looks (NOAH, L'INCONNU) : le corps du skin ne sert que de squelette, les morceaux du look sont poses dessus
	if (Skin.Looks.Num() > 0)
	{
		const int32 LookVoulu = LookDe(C, Index);
		if (S.Look != LookVoulu || S.PiecesLook.Num() == 0)
		{
			PoserLook(S, Skin, LookVoulu);
		}
		if (W->bRenderInMainPass || W->CastShadow)
		{
			W->bRenderInDepthPass = false;
			W->SetRenderInMainPass(false);
			W->SetCastShadow(false);
		}
	}
	else if (S.PiecesLook.Num() > 0 || !W->bRenderInMainPass)
	{
		RetirerLook(S);
		W->bRenderInDepthPass = true;
		W->SetRenderInMainPass(true);
		W->SetCastShadow(Mesh->CastShadow);
	}

	// Meme visibilite que le corps du soldat (1re / 3e personne, vu par les autres)
	Sync(W, Mesh);
	for (const TWeakObjectPtr<USkeletalMeshComponent>& Morceau : S.PiecesLook)
	{
		if (USkeletalMeshComponent* P = Morceau.Get())
		{
			SyncMorceau(P, W);
			if (P->bCastHiddenShadow != Mesh->bCastHiddenShadow)
			{
				P->bCastHiddenShadow = Mesh->bCastHiddenShadow; // ombre en 1re personne, comme le soldat
				P->MarkRenderStateDirty();
			}
		}
	}
	for (const TWeakObjectPtr<UPrimitiveComponent>& Morceau : S.Lunettes)
	{
		if (UPrimitiveComponent* P = Morceau.Get())
		{
			SyncMorceau(P, W);
		}
	}
	if (W->bCastHiddenShadow != Mesh->bCastHiddenShadow)
	{
		W->bCastHiddenShadow = Mesh->bCastHiddenShadow;
		W->MarkRenderStateDirty();
	}

	CacherCorpsSoldat(S);

	if (C->IsLocallyControlled())
	{
		if (bArmeWraith && H.MotsArme.Num() > 0)
		{
			SuivreArme(S, Corps);
		}
		else if (S.ArmeFPP.IsValid() || S.CachesArme.Num() > 0)
		{
			RetirerArme(S); // heros sans arme a lui : il garde celles du soldat
		}
		if (bBrasCouleur && Skin.bBras && S.SkinBras != Index)
		{
			RemettreBras(S);
			TeindreBras(S, Skin, Index);
		}
		else if ((!bBrasCouleur || !Skin.bBras) && S.Teintes.Num() > 0)
		{
			RemettreBras(S);
		}
	}
}

void AWraithChelles::Cacher(TArray<FCacheWraith>& Liste, UPrimitiveComponent* C)
{
	if (!C || C->ComponentHasTag(TagWraith))
	{
		return;
	}
	FCacheWraith* Info = Liste.FindByPredicate([C](const FCacheWraith& I) { return I.Composant.Get() == C; });
	if (!Info)
	{
		FCacheWraith Nouveau;
		Nouveau.Composant = C;
		Nouveau.bRenduPrincipal = C->bRenderInMainPass;
		Nouveau.bOmbre = C->CastShadow;
		Liste.Add(Nouveau);
	}
	if (C->bRenderInMainPass)
	{
		C->SetRenderInMainPass(false);
	}
	if (C->CastShadow)
	{
		C->SetCastShadow(false);
	}
}

void AWraithChelles::Remettre(TArray<FCacheWraith>& Liste)
{
	for (const FCacheWraith& I : Liste)
	{
		if (UPrimitiveComponent* C = I.Composant.Get())
		{
			C->SetRenderInMainPass(I.bRenduPrincipal);
			C->SetCastShadow(I.bOmbre);
		}
	}
	Liste.Reset();
}

void AWraithChelles::CacherCorpsSoldat(FSoldatWraith& S)
{
	ACharacter* C = S.Soldat.Get();
	USkeletalMeshComponent* Mesh = C->GetMesh();
	Cacher(S.CachesCorps, Mesh);

	// Morceaux du menu HABILLAGE (ils suivent le corps du soldat)
	TArray<USceneComponent*> Enfants;
	Mesh->GetChildrenComponents(true, Enfants);
	for (USceneComponent* E : Enfants)
	{
		USkinnedMeshComponent* Morceau = Cast<USkinnedMeshComponent>(E);
		if (Morceau && Morceau->MasterPoseComponent.Get() == Mesh)
		{
			Cacher(S.CachesCorps, Morceau);
		}
	}

	// Arme 3e personne du soldat : Wraith tient son propre fusil
	const FHerosWraith* H = HerosDe(S);
	// Heros a animations simples (LENA) : ses mains ne visent pas, l'arme 3e personne du soldat flotterait a cote d'elle.
	// On la cache (vue par les autres / en 3e personne). En 1re personne, les armes du soldat restent a l'ecran.
	const bool bCacherArmeSoldat = H && H->bAnimsSimples;
	if (!H || (!bCacherArmeSoldat && (!bArmeWraith || H->MotsArme.Num() == 0)))
	{
		return;
	}
	AActor* Arme = Cast<AActor>(LireObjet(C, TEXT("EquippedWeapon")));
	if (!Arme || EstCorpsACorps(Arme))
	{
		return;
	}
	if (UPrimitiveComponent* TPP = Cast<UPrimitiveComponent>(TrouverComposant(Arme, TEXT("Weapon_Mesh_TPP"))))
	{
		Cacher(S.CachesCorps, TPP);
		TArray<USceneComponent*> Morceaux;
		TPP->GetChildrenComponents(true, Morceaux);
		for (USceneComponent* M : Morceaux)
		{
			if (UMeshComponent* Maillage = Cast<UMeshComponent>(M))
			{
				Cacher(S.CachesCorps, Maillage);
			}
		}
	}
}

void AWraithChelles::MontrerFusilSeul(USkeletalMeshComponent* G, const TArray<FString>& MotsArme)
{
	USkeletalMesh* M = G ? G->SkeletalMesh : nullptr;
	FSkeletalMeshRenderData* Rendu = M ? M->GetResourceForRendering() : nullptr;
	if (!Rendu)
	{
		return;
	}
	const TArray<FSkeletalMaterial>& Materiaux = M->GetMaterials();
	for (int32 L = 0; L < Rendu->LODRenderData.Num(); ++L)
	{
		const FSkeletalMeshLODInfo* Info = M->GetLODInfo(L);
		const TArray<FSkelMeshRenderSection>& Sections = Rendu->LODRenderData[L].RenderSections;
		for (int32 Sct = 0; Sct < Sections.Num(); ++Sct)
		{
			int32 Mat = Sections[Sct].MaterialIndex;
			if (Info && Info->LODMaterialMap.IsValidIndex(Sct) && Info->LODMaterialMap[Sct] != INDEX_NONE)
			{
				Mat = Info->LODMaterialMap[Sct];
			}
			bool bFusil = false;
			if (Materiaux.IsValidIndex(Mat))
			{
				const FString Nom = Materiaux[Mat].MaterialSlotName.ToString() + TEXT(" ") + GetNameSafe(Materiaux[Mat].MaterialInterface);
				for (const FString& Mot : MotsArme)
				{
					bFusil = bFusil || Nom.Contains(Mot);
				}
			}
			G->ShowMaterialSection(Mat, Sct, bFusil, L);
		}
	}
}

FTransform AWraithChelles::PlacementArme(const FHerosWraith& H, USkeletalMesh* Corps, UMeshComponent* MaillageFPP, AActor* Arme) const
{
	// Repere du fusil de Wraith (pose de reference) : poignee = os weapon_r, avant = crosse -> canon
	FTransform Poignee, Canon, Crosse, Lunette;
	if (!OsReference(Corps, H.OsPoignee, Poignee))
	{
		return FTransform::Identity;
	}
	FVector Avant = Poignee.GetUnitAxis(EAxis::X);
	const bool bCrosse = !H.OsArriere.IsNone() && OsReference(Corps, H.OsArriere, Crosse);
	if (bCrosse && !H.OsAvant.IsNone() && OsReference(Corps, H.OsAvant, Canon))
	{
		const FVector D = Canon.GetLocation() - Crosse.GetLocation();
		if (D.Size() > 1.f)
		{
			Avant = D.GetSafeNormal();
		}
	}
	FVector Haut = FVector::UpVector;
	if (bCrosse && !H.OsHaut.IsNone() && OsReference(Corps, H.OsHaut, Lunette))
	{
		const FVector V = Lunette.GetLocation() - Crosse.GetLocation();
		const FVector H = V - Avant * FVector::DotProduct(V, Avant);
		if (H.Size() > 0.5f)
		{
			Haut = H.GetSafeNormal();
		}
	}
	if (FMath::Abs(FVector::DotProduct(Haut, Avant)) > 0.95f)
	{
		Haut = FMath::Abs(Avant.Z) < 0.9f ? FVector::UpVector : FVector::RightVector;
	}
	const FTransform Fusil(FRotationMatrix::MakeFromXZ(Avant, Haut).ToQuat(), Poignee.GetLocation());

	// Repere de l'arme du soldat : avant = vers la bouche du canon (composant ProjectileSpawnFromMuzzleFPP)
	FVector AvantCible = FVector::ForwardVector;
	if (USceneComponent* Bouche = Cast<USceneComponent>(TrouverComposant(Arme, TEXT("ProjectileSpawnFromMuzzleFPP"))))
	{
		const FVector L = MaillageFPP->GetComponentTransform().InverseTransformPosition(Bouche->GetComponentLocation());
		if (L.Size() > 5.f)
		{
			AvantCible = L.GetSafeNormal();
		}
	}
	FVector HautCible = FVector::UpVector;
	if (FMath::Abs(FVector::DotProduct(HautCible, AvantCible)) > 0.95f)
	{
		HautCible = FVector::RightVector;
	}
	const FTransform Cible(FRotationMatrix::MakeFromXZ(AvantCible, HautCible).ToQuat());

	const float EchelleParent = FMath::Max(KINDA_SMALL_NUMBER, MaillageFPP->GetComponentScale().X);
	const FTransform Reglage(ArmeRotation.Quaternion(), ArmeDecalage, FVector(ArmeEchelle / EchelleParent));
	return Fusil.Inverse() * Reglage * Cible;
}

void AWraithChelles::SuivreArme(FSoldatWraith& S, USkeletalMesh* Corps)
{
	ACharacter* C = S.Soldat.Get();
	AActor* Arme = Cast<AActor>(LireObjet(C, TEXT("EquippedWeapon")));
	UMeshComponent* FPP = Arme ? Cast<UMeshComponent>(TrouverComposant(Arme, TEXT("Weapon_Mesh_FPP"))) : nullptr;
	if (!Arme || !FPP || EstCorpsACorps(Arme))
	{
		RetirerArme(S);
		return;
	}
	if (Arme != S.ArmeSuivie.Get() || FPP != S.MaillageFPPSuivi.Get())
	{
		RetirerArme(S);
		S.ArmeSuivie = Arme;
		S.MaillageFPPSuivi = FPP;
		S.MunitionsVues = -1;
	}

	USkeletalMeshComponent* G = S.ArmeFPP.Get();
	if (!G)
	{
		G = NewObject<USkeletalMeshComponent>(C, MakeUniqueObjectName(C, USkeletalMeshComponent::StaticClass(), TEXT("ChellesWraithFusil")));
		G->ComponentTags.Add(TagWraith);
		G->SetupAttachment(FPP);
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetGenerateOverlapEvents(false);
		G->SetCastShadow(false);
		G->bReceivesDecals = false;
		G->SetSkeletalMesh(Corps);
		G->RegisterComponent();
		MontrerFusilSeul(G, Heros[S.Heros].MotsArme);
		if (USkeletalMeshComponent* W = S.Corps.Get())
		{
			for (int32 i = 0; i < W->OverrideMaterials.Num(); ++i)
			{
				if (W->OverrideMaterials[i])
				{
					G->SetMaterial(i, W->OverrideMaterials[i]);
				}
			}
		}
		S.ArmeFPP = G;
	}
	G->SetRelativeTransform(PlacementArme(Heros[S.Heros], Corps, FPP, Arme));
	Sync(G, FPP);

	// L'arme du soldat (et le modele pose par ChellesArmes dessus) n'est plus dessinee
	Cacher(S.CachesArme, FPP);
	TArray<USceneComponent*> Morceaux;
	FPP->GetChildrenComponents(true, Morceaux);
	for (USceneComponent* M : Morceaux)
	{
		UMeshComponent* Maillage = Cast<UMeshComponent>(M);
		if (Maillage && Maillage != G)
		{
			Cacher(S.CachesArme, Maillage);
		}
	}
}

void AWraithChelles::RetirerArme(FSoldatWraith& S)
{
	if (USkeletalMeshComponent* G = S.ArmeFPP.Get())
	{
		G->DestroyComponent();
	}
	S.ArmeFPP.Reset();
	Remettre(S.CachesArme);
	S.ArmeSuivie.Reset();
	S.MaillageFPPSuivi.Reset();
}

void AWraithChelles::TeindreBras(FSoldatWraith& S, const FSkinWraith& Skin, int32 Index)
{
	ACharacter* C = S.Soldat.Get();
	S.SkinBras = Index;
	static const TCHAR* const NomsBras[] = { TEXT("Mesh_FPP"), TEXT("Mesh_FPP_Legs") };
	for (const TCHAR* Nom : NomsBras)
	{
		UMeshComponent* M = Cast<UMeshComponent>(TrouverComposant(C, Nom));
		if (!M)
		{
			continue;
		}
		FMateriauxWraith Avant;
		Avant.Composant = M;
		for (int32 i = 0; i < M->GetNumMaterials(); ++i)
		{
			Avant.Avant.Add(M->OverrideMaterials.IsValidIndex(i) ? M->OverrideMaterials[i] : nullptr);
		}
		bool bChange = false;
		for (int32 i = 0; i < M->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Mat = M->GetMaterial(i);
			FLinearColor Valeur;
			if (!Mat || !Mat->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("BodyColor")), Valeur))
			{
				continue;
			}
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Mat, M);
			D->SetVectorParameterValue(TEXT("BodyColor"), Skin.Bras);
			M->SetMaterial(i, D);
			bChange = true;
		}
		if (bChange)
		{
			S.Teintes.Add(Avant);
		}
	}
}

void AWraithChelles::RemettreBras(FSoldatWraith& S)
{
	for (const FMateriauxWraith& T : S.Teintes)
	{
		UMeshComponent* M = T.Composant.Get();
		if (!M)
		{
			continue;
		}
		for (int32 i = 0; i < T.Avant.Num(); ++i)
		{
			M->SetMaterial(i, T.Avant[i].Get());
		}
	}
	S.Teintes.Reset();
	S.SkinBras = -1;
}

void AWraithChelles::Recolorer(USkeletalMeshComponent* C, const FSkinWraith& Skin, bool bJournal)
{
	const FLinearColor TeinteHSV = Skin.Teinte.LinearRGBToHSV();
	for (int32 i = 0; i < C->GetNumMaterials(); ++i)
	{
		UMaterialInterface* M = C->GetMaterial(i);
		if (!M)
		{
			continue;
		}
		if (UMaterialInstanceDynamic* Deja = Cast<UMaterialInstanceDynamic>(M))
		{
			M = Deja->Parent ? Deja->Parent : M;
		}
		TArray<FMaterialParameterInfo> Infos;
		TArray<FGuid> Ids;
		M->GetAllVectorParameterInfo(Infos, Ids);
		UMaterialInstanceDynamic* D = nullptr;
		for (const FMaterialParameterInfo& Info : Infos)
		{
			FLinearColor Valeur;
			if (!M->GetVectorParameterValue(FHashedMaterialParameterInfo(Info), Valeur))
			{
				continue;
			}
			const FLinearColor HSV = Valeur.LinearRGBToHSV(); // R = teinte, G = saturation, B = luminosite
			const FString N = Info.Name.ToString();
			const bool bCouleur = N.Contains(TEXT("Color")) || N.Contains(TEXT("Colour")) || N.Contains(TEXT("Tint")) || N.Contains(TEXT("Albedo")) || N.Contains(TEXT("Paint"));
			FLinearColor Nouvelle = Valeur;
			bool bChange = false;
			if (Skin.bRecolorer && HSV.G > 0.2f && HSV.B > 0.02f)
			{
				FLinearColor H = HSV;
				H.R = TeinteHSV.R;
				H.G = FMath::Max(HSV.G, TeinteHSV.G);
				Nouvelle = H.HSVToLinearRGB();
				Nouvelle.A = Valeur.A;
				bChange = true;
			}
			else if (Skin.Assombrir < 0.999f && bCouleur && HSV.G <= 0.2f)
			{
				Nouvelle = Valeur * Skin.Assombrir;
				Nouvelle.A = Valeur.A;
				bChange = true;
			}
			if (bJournal)
			{
				UE_LOG(LogTemp, Log, TEXT("[Wraith] %s / %s = (%.2f, %.2f, %.2f)%s"), *M->GetName(), *N, Valeur.R, Valeur.G, Valeur.B, bChange ? TEXT("  -> change") : TEXT(""));
			}
			if (bChange)
			{
				if (!D)
				{
					D = UMaterialInstanceDynamic::Create(M, C);
				}
				D->SetVectorParameterValueByInfo(Info, Nouvelle);
			}
		}
		if (D)
		{
			C->SetMaterial(i, D);
		}
	}
}

void AWraithChelles::RetirerLunettes(FSoldatWraith& S)
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& Morceau : S.Lunettes)
	{
		if (UPrimitiveComponent* P = Morceau.Get())
		{
			P->DestroyComponent();
		}
	}
	S.Lunettes.Reset();
	if (USceneComponent* R = S.LunettesRacine.Get())
	{
		R->DestroyComponent();
	}
	S.LunettesRacine.Reset();
}

void AWraithChelles::PoserLunettes(FSoldatWraith& S, const FSkinWraith& Skin)
{
	// 27/11/2026 (demande Rachid) : une paire de lunettes noires fixee sur la tete de PREVOR.
	// Faite avec les formes de base du moteur (rien a importer). Elle suit l'os de la tete : elle bouge
	// avec les animations et les danses, et les autres joueurs la voient aussi.
	// Placement calcule sur le squelette Mixamo (tete, haut de la tete, pieds) puis reglable dans Wraith.txt.
	RetirerLunettes(S);
	const FLunettesWraith* L = LunettesLues.Find(Skin.Nom.ToUpper());
	USkeletalMeshComponent* W = S.Corps.Get();
	if (!L || !W || !W->SkeletalMesh || !S.Soldat.IsValid())
	{
		return;
	}
	const FReferenceSkeleton& Ref = W->SkeletalMesh->GetRefSkeleton();
	int32 Tete = OsCourt(Ref, TEXT("Head"));
	if (Tete == INDEX_NONE)
	{
		AvisUneFois(TEXT("Lunettes ") + Skin.Nom, FString::Printf(TEXT("%s : pas d'os de tete (Head) pour les lunettes."), *Skin.Nom), false);
		return;
	}
	const FTransform TeteRepos = OsRepos(Ref, Tete);
	const FVector PosTete = TeteRepos.GetLocation();

	// Haut : vers le haut de la tete (sinon depuis le bassin) ; taille de la tete en cm
	FVector Haut = FVector::UpVector;
	float Hauteur = 18.f;
	const int32 Sommet = OsCourt(Ref, TEXT("HeadTop_End"));
	const int32 Bassin = OsCourt(Ref, TEXT("Hips"));
	if (Sommet != INDEX_NONE && (OsRepos(Ref, Sommet).GetLocation() - PosTete).Size() > 1.f)
	{
		Haut = OsRepos(Ref, Sommet).GetLocation() - PosTete;
		Hauteur = Haut.Size();
	}
	else if (Bassin != INDEX_NONE && (PosTete - OsRepos(Ref, Bassin).GetLocation()).Size() > 1.f)
	{
		Haut = PosTete - OsRepos(Ref, Bassin).GetLocation();
		Hauteur = Haut.Size() * 0.3f;
	}
	Haut.Normalize();
	Hauteur = FMath::Clamp(Hauteur, 4.f, 80.f);

	// Avant : la direction des orteils (pied -> bout du pied), a plat
	FVector Avant = FVector::ZeroVector;
	for (const TCHAR* CotePied : { TEXT("Left"), TEXT("Right") })
	{
		const int32 Pied = OsCourt(Ref, *FString::Printf(TEXT("%sFoot"), CotePied));
		const int32 Orteil = OsCourt(Ref, *FString::Printf(TEXT("%sToeBase"), CotePied));
		if (Pied != INDEX_NONE && Orteil != INDEX_NONE)
		{
			Avant += OsRepos(Ref, Orteil).GetLocation() - OsRepos(Ref, Pied).GetLocation();
		}
	}
	Avant -= Haut * FVector::DotProduct(Avant, Haut);
	if (!Avant.Normalize())
	{
		Avant = FVector(0.f, 1.f, 0.f); // Mixamo importe dans Unreal : le personnage regarde vers +Y
		Avant -= Haut * FVector::DotProduct(Avant, Haut);
		Avant.Normalize();
	}
	const FRotator Rot = FRotationMatrix::MakeFromXZ(Avant, Haut).Rotator();
	const FVector Cote = FRotationMatrix(Rot).GetUnitAxis(EAxis::Y);
	// Yeux : ~42 % de la hauteur de la tete au-dessus de l'os, ~50 % devant
	const FVector Yeux = PosTete + Haut * (0.42f * Hauteur + L->Decalage.Z) + Avant * (0.50f * Hauteur + L->Decalage.X) + Cote * L->Decalage.Y;
	const float EchelleLunettes = Hauteur / 18.f * L->Taille; // 27/11 : nom change (masquait le membre Echelle, erreur C4458)
	const FTransform LunettesRepos(Rot, Yeux, FVector(EchelleLunettes));

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylindre = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Matiere = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Cube || !Cylindre)
	{
		return;
	}
	ACharacter* C = S.Soldat.Get();
	USceneComponent* Racine = NewObject<USceneComponent>(C, MakeUniqueObjectName(C, USceneComponent::StaticClass(), TEXT("ChellesLunettes")));
	Racine->ComponentTags.Add(TagWraith);
	Racine->SetupAttachment(W, Ref.GetBoneName(Tete));
	Racine->SetRelativeTransform(LunettesRepos.GetRelativeTransform(TeteRepos));
	Racine->RegisterComponent();
	S.LunettesRacine = Racine;

	UMaterialInstanceDynamic* Monture = nullptr;
	UMaterialInstanceDynamic* Verre = nullptr;
	if (Matiere)
	{
		Monture = UMaterialInstanceDynamic::Create(Matiere, C);
		Monture->SetVectorParameterValue(TEXT("Color"), L->Couleur);
		Verre = UMaterialInstanceDynamic::Create(Matiere, C);
		Verre->SetVectorParameterValue(TEXT("Color"), L->Couleur * 0.5f);
	}
	// Repere des lunettes (cm) : X = devant, Y = cote, Z = haut ; 0 = entre les deux yeux
	auto Morceau = [&](UStaticMesh* Forme, UMaterialInstanceDynamic* Mat, const FVector& Pos, const FRotator& R, const FVector& TailleCm)
	{
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(C, MakeUniqueObjectName(C, UStaticMeshComponent::StaticClass(), TEXT("ChellesLunettesMorceau")));
		M->ComponentTags.Add(TagWraith);
		M->SetStaticMesh(Forme);
		if (Mat)
		{
			M->SetMaterial(0, Mat);
		}
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetGenerateOverlapEvents(false);
		M->SetCastShadow(false);
		M->bReceivesDecals = false;
		M->SetupAttachment(Racine);
		M->SetRelativeTransform(FTransform(R, Pos, TailleCm / 100.f)); // formes de base = 100 cm
		M->RegisterComponent();
		SyncMorceau(M, W);
		S.Lunettes.Add(M);
	};
	for (const float Sens : { -1.f, 1.f })
	{
		Morceau(Cylindre, Verre, FVector(0.f, Sens * 3.3f, -0.3f), FRotator(90.f, 0.f, 0.f), FVector(4.4f, 5.6f, 0.5f));  // verre
		Morceau(Cube, Monture, FVector(-0.1f, Sens * 6.4f, 1.3f), FRotator::ZeroRotator, FVector(0.8f, 0.6f, 1.4f));     // charniere
		Morceau(Cube, Monture, FVector(-5.4f, Sens * 6.6f, 1.4f), FRotator::ZeroRotator, FVector(10.5f, 0.35f, 0.5f));  // branche
	}
	Morceau(Cube, Monture, FVector(0.2f, 0.f, 1.9f), FRotator::ZeroRotator, FVector(0.6f, 13.2f, 0.7f)); // barre du haut
	Morceau(Cube, Monture, FVector(0.2f, 0.f, 0.7f), FRotator::ZeroRotator, FVector(0.5f, 1.6f, 0.4f));  // pont sur le nez
	UE_LOG(LogTemp, Log, TEXT("[Wraith] %s : lunettes posees (os %s, tete %.0f cm)."), *Skin.Nom, *Ref.GetBoneName(Tete).ToString(), Hauteur);
}

void AWraithChelles::Retirer(FSoldatWraith& S)
{
	RetirerLunettes(S);
	RetirerLook(S);
	if (USkeletalMeshComponent* W = S.Corps.Get())
	{
		W->DestroyComponent();
	}
	S.Corps.Reset();
	RetirerArme(S);
	Remettre(S.CachesCorps);
	RemettreBras(S);
	S.Skin = -1;
	S.bMort = false;
	S.SanteVue = -1.f;
	S.AnimJouee.Reset();
	S.EtatAnim = -1;
}

// ======================================================================
//  Touche K et multijoueur
// ======================================================================

void AWraithChelles::ChangerSkin(int32 Nouveau, bool bAnnoncer)
{
	const int32 N = Skins.Num();
	if (N == 0)
	{
		return;
	}
	SkinLocal = ((Nouveau % N) + N) % N;
	Danser(false, false);
	// Le skin choisi et le suivant se chargent en arriere-plan ; les anciens sont liberes
	Precharger(SkinLocal);
	Precharger(SkinSuivant(SkinLocal));
	NettoyerChargements();
	if (GConfig)
	{
		GConfig->SetInt(Section, TEXT("Skin"), SkinLocal, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	if (AWraithRelais* R = MonRelais())
	{
		R->ServeurSkin(SkinLocal);
	}
	if (bAnnoncer)
	{
		const bool bPret = Skins[SkinLocal].bSoldat || SkinPret(SkinLocal);
		Annonce(FString::Printf(TEXT("SOLDAT : %s%s      (%s = skin suivant)"), *Skins[SkinLocal].Nom, bPret ? TEXT("") : TEXT("  (chargement...)"), *Touche.GetDisplayName().ToString()));
		APlayerController* PC = GetPC();
		for (FSoldatWraith& S : Soldats)
		{
			if (PC && S.Soldat.Get() == PC->GetPawn() && !Skins[SkinLocal].bSoldat)
			{
				Suivre(S, 0.f); // habille tout de suite, puis la voix
				Dire(S, TEXT("DraftSelect,Emote_Taunt"), 1.f, true);
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Wraith] Skin : %s"), *Skins[SkinLocal].Nom);
}

AWraithRelais* AWraithChelles::MonRelais() const
{
	APlayerController* PC = GetPC();
	UWorld* W = GetWorld();
	if (!PC || !W)
	{
		return nullptr;
	}
	for (TActorIterator<AWraithRelais> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

void AWraithChelles::GererRelais()
{
	UWorld* W = GetWorld();
	TArray<AWraithRelais*> Relais;
	for (TActorIterator<AWraithRelais> It(W); It; ++It)
	{
		if (!IsValid(It->GetOwner()))
		{
			It->Destroy(); // joueur parti
			continue;
		}
		Relais.Add(*It);
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}
		AWraithRelais* Le = nullptr;
		for (AWraithRelais* R : Relais)
		{
			if (R->GetOwner() == PC)
			{
				Le = R;
				break;
			}
		}
		if (!Le)
		{
			FActorSpawnParameters Params;
			Params.Owner = PC;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Le = W->SpawnActor<AWraithRelais>(AWraithRelais::StaticClass(), FTransform::Identity, Params);
		}
		if (Le && Le->Joueur != PC->PlayerState)
		{
			Le->Joueur = PC->PlayerState;
			Le->ForceNetUpdate();
		}
	}
}

// ======================================================================
//  Voix de Wraith et effets de tir
// ======================================================================

void AWraithChelles::Dire(FSoldatWraith& S, const TCHAR* Repliques, float Chance, bool bForcer)
{
	if (Voix <= 0.f || FMath::FRand() > Chance)
	{
		return;
	}
	USceneComponent* Ou = S.Corps.Get();
	if (!Ou)
	{
		return;
	}
	if (!bForcer && S.VoixEnCours.IsValid() && S.VoixEnCours->IsPlaying())
	{
		return; // il parle deja
	}
	const FHerosWraith* H = HerosDe(S);
	if (!H || H->DossierVoix.IsEmpty())
	{
		return;
	}
	// Repliques = fins de nom ("Effort_Jump") : on cherche <Prefixe>_<fin> dans le dossier des voix du heros
	TArray<FString> Fins;
	FString(Repliques).ParseIntoArray(Fins, TEXT(","), true);
	TArray<USoundBase*> Possibles;
	for (const FString& Fin : Fins)
	{
		const FString Nom = H->Prefixe + TEXT("_") + Fin.TrimStartAndEnd();
		const FString Chemin = FString::Printf(TEXT("%s%s.%s"), *H->DossierVoix, *Nom, *Nom);
		USoundBase* Trouve = nullptr;
		if (USoundBase** Deja = Sons.Find(Chemin))
		{
			Trouve = *Deja;
		}
		else
		{
			Trouve = LoadObject<USoundBase>(nullptr, *Chemin, nullptr, LOAD_Quiet | LOAD_NoWarn);
			Sons.Add(Chemin, Trouve);
		}
		if (Trouve)
		{
			Possibles.Add(Trouve);
		}
	}
	if (Possibles.Num() == 0)
	{
		return;
	}
	USoundBase* Son = Possibles[FMath::RandRange(0, Possibles.Num() - 1)];
	if (S.VoixEnCours.IsValid() && bForcer)
	{
		S.VoixEnCours->Stop();
	}
	S.VoixEnCours = UGameplayStatics::SpawnSoundAttached(Son, Ou, NAME_None, FVector(0.f, 0.f, 150.f), EAttachLocation::KeepRelativeOffset, true, Voix);
}

void AWraithChelles::SuivreVoix(FSoldatWraith& S, float Dt)
{
	ACharacter* C = S.Soldat.Get();
	UWorld* W = GetWorld();
	const float Maintenant = W->GetTimeSeconds();
	UCharacterMovementComponent* Mouvement = C->GetCharacterMovement();
	const bool bAir = Mouvement && Mouvement->IsFalling();
	const FVector V = C->GetVelocity();

	// Saut / atterrissage
	if (bAir && !S.bEnLair)
	{
		S.bEnLair = true;
		S.VitesseZMin = 0.f;
		if (V.Z > 200.f)
		{
			Dire(S, TEXT("Effort_Jump"), 0.6f);
		}
	}
	if (bAir)
	{
		S.VitesseZMin = FMath::Min(S.VitesseZMin, V.Z);
	}
	else if (S.bEnLair)
	{
		S.bEnLair = false;
		if (S.VitesseZMin < -1100.f)
		{
			Dire(S, TEXT("Effort_LandHeavy"), 1.f, true);
		}
		else if (S.VitesseZMin < -600.f)
		{
			Dire(S, TEXT("Effort_Land"), 0.5f);
		}
	}

	// Sante : douleur, sante basse, soin
	float Sante = 0.f, Max = 100.f;
	const bool bSante = LireSante(C, Sante, Max);
	if (bSante)
	{
		if (S.SanteVue >= 0.f)
		{
			const float Perte = S.SanteVue - Sante;
			if (Perte > 0.5f && Sante > 0.f && Maintenant - S.DerniereDouleur > 1.2f)
			{
				S.DerniereDouleur = Maintenant;
				Dire(S, Perte >= Max * 0.25f ? TEXT("Effort_PainHeavy") : TEXT("Effort_Pain"), 1.f, true);
			}
			if (Sante > 0.f && Sante < Max * 0.25f && Maintenant - S.DerniereSanteBasse > 25.f)
			{
				S.DerniereSanteBasse = Maintenant;
				Dire(S, TEXT("Health_Low,Health_Critical"));
			}
			if (-Perte > Max * 0.2f && Maintenant - S.DernierSoin > 10.f)
			{
				S.DernierSoin = Maintenant;
				Dire(S, TEXT("Health_Healed"), 0.7f);
			}
		}
		S.SanteVue = Sante;
	}

	// Mort : Wraith tombe a la place du soldat (le soldat d'origine part en poupee de chiffon, cache)
	bool bMort = false;
	if (!LireBool(C, TEXT("IsDead"), bMort))
	{
		bMort = bSante && Sante <= 0.f;
	}
	USkeletalMeshComponent* Corps = S.Corps.Get();
	if (bMort && !S.bMort)
	{
		S.bMort = true;
		Dire(S, TEXT("Effort_Death,Death"), 1.f, true);
		const FHerosWraith* HM = HerosDe(S);
		if (Corps && !(HM && HM->bPoseSoldat)) // "pose soldat" : il tombe avec le soldat
		{
			Corps->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			const FHerosWraith* H = HM;
			if (H && H->AnimMort)
			{
				Corps->PlayAnimation(H->AnimMort, false);
			}
		}
	}
	else if (!bMort && S.bMort)
	{
		S.bMort = false;
		const FHerosWraith* HV = HerosDe(S);
		if (Corps && C->GetMesh() && !(HV && HV->bPoseSoldat))
		{
			Corps->AttachToComponent(C->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			const FHerosWraith* H = HerosDe(S);
			Corps->SetRelativeTransform(H ? PlacementCorps(*H) : FTransform(FQuat::Identity, FVector::ZeroVector, FVector(Echelle)));
			S.AnimJouee.Reset();
			S.EtatAnim = -1;
			if (H && H->ClasseAnim)
			{
				Corps->SetAnimationMode(EAnimationMode::AnimationBlueprint);
				Corps->SetAnimInstanceClass(H->ClasseAnim);
			}
		}
	}

	// Reste immobile une minute : petite phrase
	if (!bAir && V.Size2D() < 10.f && !S.bMort)
	{
		S.ImmobileDepuis += Dt;
		if (S.ImmobileDepuis > 60.f && !S.bVoixImmobile)
		{
			S.bVoixImmobile = true;
			Dire(S, TEXT("Status_Idle,Status_Idle_010,Status_Idle_020,ProfileIdle_010,ProfileIdle_020"));
		}
	}
	else
	{
		S.ImmobileDepuis = 0.f;
		S.bVoixImmobile = false;
	}
}

void AWraithChelles::SuivreTirs(FSoldatWraith& S)
{
	ACharacter* C = S.Soldat.Get();
	APlayerController* PC = Cast<APlayerController>(C->GetController());
	AActor* Arme = Cast<AActor>(LireObjet(C, TEXT("EquippedWeapon")));
	UWorld* W = GetWorld();
	if (!PC || !Arme || EstCorpsACorps(Arme) || S.bMort || W->IsPaused())
	{
		S.MunitionsVues = -1;
		return;
	}
	const float Maintenant = W->GetTimeSeconds();

	// L'arme a-t-elle tire ? Ses munitions baissent. (Munitions infinies : clic gauche.)
	bool bTir = false;
	bool bInfini = false;
	LireBool(Arme, TEXT("InfiniteAmmo"), bInfini);
	double Munitions = 0.0;
	if (!bInfini && LireNombre(Arme, TEXT("AmmoCurrent"), Munitions))
	{
		const int64 M = int64(Munitions);
		bTir = S.MunitionsVues >= 0 && M < S.MunitionsVues;
		S.MunitionsVues = M;
	}
	else
	{
		bTir = !PC->bShowMouseCursor && PC->IsInputKeyDown(EKeys::LeftMouseButton) && Maintenant - S.DernierTir > 0.25f;
	}
	if (bTir)
	{
		Tir(S);
	}
}

void AWraithChelles::Tir(FSoldatWraith& S)
{
	ACharacter* C = S.Soldat.Get();
	UWorld* W = GetWorld();
	const float Maintenant = W->GetTimeSeconds();
	S.DernierTir = Maintenant;

	USkeletalMeshComponent* Corps = S.Corps.Get();
	USkeletalMeshComponent* FusilFPP = S.ArmeFPP.Get();
	const bool bVue1re = C->GetMesh() && C->GetMesh()->bOwnerNoSee; // en 1re personne le corps est cache au joueur

	const FHerosWraith* H = HerosDe(S);
	UParticleSystem* EffetBouche = H ? H->EffetBouche : nullptr;
	UAnimMontage* MontageTir = H ? H->MontageTir : nullptr;
	if (bEffetsTir && EffetBouche)
	{
		USkeletalMeshComponent* Source = (bVue1re && FusilFPP && FusilFPP->IsVisible()) ? FusilFPP : Corps;
		if (Source && Source->DoesSocketExist(TEXT("Muzzle_01")))
		{
			UParticleSystemComponent* P = UGameplayStatics::SpawnEmitterAttached(EffetBouche, Source, TEXT("Muzzle_01"),
				FVector::ZeroVector, FRotator::ZeroRotator, FVector(Source == FusilFPP ? 0.5f : 1.f), EAttachLocation::SnapToTarget, true);
			if (P && Source == FusilFPP)
			{
				P->SetOnlyOwnerSee(true);
			}
		}
	}
	if (Corps && MontageTir && !S.bDanse)
	{
		if (UAnimInstance* Anim = Corps->GetAnimInstance())
		{
			Anim->Montage_Play(MontageTir, 1.f);
		}
	}
	if (Maintenant - S.DerniereVoixTir > 6.f)
	{
		S.DerniereVoixTir = Maintenant;
		Dire(S, TEXT("Effort_Ability_Primary,Effort_Ability_Primary_Fire,Effort_Attack"), 0.35f);
	}
}

// ======================================================================
//  Message a l'ecran (nom du skin)
// ======================================================================

// ======================================================================
//  Tenues des heros de la roue (Spider-Male, Spider-Femelle, PANTERA)
//  Leurs materiaux recoivent ChellesTeinte / ChellesUnie / ChellesMelange
//  (Tools\TenuesHeros\preparer_tenues_heros.py, une seule fois dans l'editeur).
// ======================================================================

FString AWraithChelles::MotTenue(const USkeletalMeshComponent* C) const
{
	if (!C || !C->SkeletalMesh || C->ComponentHasTag(TagWraith))
	{
		return FString();
	}
	const FString Nom = C->SkeletalMesh->GetName();
	for (const FTenueHeros& T : Tenues)
	{
		if (Nom.Contains(T.Mot))
		{
			return T.Mot;
		}
	}
	return FString();
}

int32 AWraithChelles::TenueDe(ACharacter* C, const FString& Mot) const
{
	int32 Index = -1;
	UWorld* W = GetWorld();
	if (!C || C->IsLocallyControlled() || !W || W->GetNetMode() == NM_Standalone)
	{
		if (const int32* Choix = TenueLocale.Find(Mot))
		{
			Index = *Choix;
		}
	}
	else
	{
		APlayerState* PS = C->GetPlayerState();
		for (TActorIterator<AWraithRelais> It(W); It; ++It)
		{
			if (PS && It->Joueur == PS)
			{
				Index = It->Tenue;
				break;
			}
		}
	}
	return Tenues.IsValidIndex(Index) && Tenues[Index].Mot == Mot ? Index : -1;
}

void AWraithChelles::TenueSuivante(ACharacter* Moi)
{
	TArray<USkeletalMeshComponent*> Corps;
	Moi->GetComponents<USkeletalMeshComponent>(Corps);
	FString Mot;
	for (USkeletalMeshComponent* K : Corps)
	{
		Mot = MotTenue(K);
		if (!Mot.IsEmpty())
		{
			break;
		}
	}
	if (Mot.IsEmpty())
	{
		return; // vehicule, cheval... : pas de tenue
	}
	TArray<int32> Liste;
	for (int32 i = 0; i < Tenues.Num(); ++i)
	{
		if (Tenues[i].Mot == Mot)
		{
			Liste.Add(i);
		}
	}
	if (Liste.Num() == 0)
	{
		return;
	}
	const int32 Actuelle = TenueDe(Moi, Mot);
	const int32 Pos = Liste.Find(Actuelle); // -1 (origine) -> 0 = premiere tenue
	const int32 Nouvelle = Liste[(Pos == INDEX_NONE ? (Liste.Num() > 1 ? 1 : 0) : Pos + 1) % Liste.Num()];
	TenueLocale.Add(Mot, Nouvelle);
	if (GConfig)
	{
		GConfig->SetInt(Section, *(TEXT("Tenue_") + Mot), Nouvelle, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	if (AWraithRelais* R = MonRelais())
	{
		R->ServeurTenue(Nouvelle);
	}
	ProchainesTenues = 0.f; // tout de suite
	SuivreTenues();
	Annonce(FString::Printf(TEXT("%s      (%s = tenue suivante)"), *Tenues[Nouvelle].Nom, *Touche.GetDisplayName().ToString()));
	UE_LOG(LogTemp, Log, TEXT("[Wraith] Tenue : %s"), *Tenues[Nouvelle].Nom);
}

void AWraithChelles::SuivreTenues()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	TSet<USkeletalMeshComponent*> Vus;
	for (TActorIterator<ACharacter> It(W); It; ++It)
	{
		ACharacter* C = *It;
		if (!IsValid(C) || !C->GetPlayerState())
		{
			continue; // seulement les joueurs
		}
		TArray<USkeletalMeshComponent*> Corps;
		C->GetComponents<USkeletalMeshComponent>(Corps);
		for (USkeletalMeshComponent* K : Corps)
		{
			const FString Mot = MotTenue(K);
			if (Mot.IsEmpty())
			{
				continue;
			}
			Vus.Add(K);
			const int32 Index = TenueDe(C, Mot);
			FTenueComposant* T = Colores.FindByPredicate([K](const FTenueComposant& X) { return X.Composant.Get() == K; });
			if (!T)
			{
				FTenueComposant Nouveau;
				Nouveau.Composant = K;
				Nouveau.Maillage = K->SkeletalMesh;
				T = &Colores.Add_GetRef(Nouveau);
			}
			if (T->Maillage.Get() != K->SkeletalMesh)
			{
				RemettreTenue(*T); // autre corps (la roue a change de heros)
				T->Maillage = K->SkeletalMesh;
				T->Tenue = -2;
			}
			bool bAJour = T->Tenue == Index;
			for (int32 i = 0; bAJour && i < T->Poses.Num(); ++i)
			{
				bAJour = !T->Poses[i].IsValid() || K->GetMaterial(i) == T->Poses[i].Get();
			}
			if (!bAJour)
			{
				PoserTenue(*T, Index);
			}
		}
	}
	// Corps disparus ou qui ne sont plus des heros : remis comme avant
	for (int32 i = Colores.Num() - 1; i >= 0; --i)
	{
		USkeletalMeshComponent* K = Colores[i].Composant.Get();
		if (!K || !Vus.Contains(K))
		{
			RemettreTenue(Colores[i]);
			Colores.RemoveAt(i);
		}
	}
}

bool AWraithChelles::PoserTenue(FTenueComposant& T, int32 Index)
{
	RemettreTenue(T);
	T.Tenue = Index;
	USkeletalMeshComponent* K = T.Composant.Get();
	if (!K || !Tenues.IsValidIndex(Index))
	{
		return false;
	}
	const FTenueHeros& Tenue = Tenues[Index];
	if (FMath::IsNearlyZero(FMath::Frac(Tenue.Teinte)) && Tenue.Melange <= 0.f)
	{
		return true; // couleurs d'origine
	}
	static const FName PTeinte(TEXT("ChellesTeinte"));
	static const FName PUnie(TEXT("ChellesUnie"));
	static const FName PMelange(TEXT("ChellesMelange"));
	const int32 N = K->GetNumMaterials();
	T.Avant.SetNum(N);
	T.Poses.SetNum(N);
	bool bUn = false;
	for (int32 i = 0; i < N; ++i)
	{
		UMaterialInterface* M = K->GetMaterial(i);
		if (!M)
		{
			continue;
		}
		float Essai = 0.f;
		if (!M->GetScalarParameterValue(FHashedMaterialParameterInfo(PTeinte), Essai))
		{
			continue; // materiau pas prepare (yeux...)
		}
		UMaterialInterface* Base = M;
		if (UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(M))
		{
			Base = D->Parent ? D->Parent : M;
		}
		bool bUnie = Tenue.Materiaux.Num() == 0;
		for (const FString& Mot : Tenue.Materiaux)
		{
			bUnie = bUnie || Base->GetName().Contains(Mot);
		}
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, K);
		D->SetScalarParameterValue(PTeinte, FMath::Frac(Tenue.Teinte));
		D->SetVectorParameterValue(PUnie, Tenue.Unie);
		D->SetScalarParameterValue(PMelange, bUnie ? Tenue.Melange : 0.f);
		T.Avant[i] = K->OverrideMaterials.IsValidIndex(i) ? K->OverrideMaterials[i] : nullptr;
		K->SetMaterial(i, D);
		T.Poses[i] = D;
		bUn = true;
	}
	if (!bUn && !bAvisTenues)
	{
		bAvisTenues = true;
		const FString Texte = TEXT("Tenues des heros pas preparees : lancez Tools\\TenuesHeros\\preparer_tenues_heros.py dans Unreal.");
		UE_LOG(LogTemp, Warning, TEXT("[Wraith] %s (%s)"), *Texte, *GetNameSafe(K->SkeletalMesh));
		APlayerController* PC = GetPC();
		if (PC && K->GetOwner() == PC->GetPawn())
		{
			Annonce(Texte);
		}
	}
	return bUn;
}

void AWraithChelles::RemettreTenue(FTenueComposant& T)
{
	USkeletalMeshComponent* K = T.Composant.Get();
	for (int32 i = 0; K && i < T.Poses.Num(); ++i)
	{
		// seulement si c'est encore notre materiau (la roue a pu en poser un autre)
		if (T.Poses[i].IsValid() && K->GetMaterial(i) == T.Poses[i].Get())
		{
			K->SetMaterial(i, T.Avant.IsValidIndex(i) ? T.Avant[i].Get() : nullptr);
		}
	}
	T.Poses.Reset();
	T.Avant.Reset();
	T.Tenue = -2;
}

void AWraithChelles::RetirerTenues()
{
	for (FTenueComposant& T : Colores)
	{
		RemettreTenue(T);
	}
	Colores.Reset();
}

void AWraithChelles::Annonce(const FString& Texte)
{
	if (!GEngine || !GEngine->GameViewport || !GetWorld())
	{
		return;
	}
	RetirerAnnonce();
	EcranAnnonce = SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 140.f, 0.f, 0.f))
		[
			SNew(STextBlock)
			.Text(FText::FromString(Texte))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 26))
			.ColorAndOpacity(FLinearColor(1.f, 0.78f, 0.2f))
			.ShadowOffset(FVector2D(2.f, 2.f))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f))
		];
	GEngine->GameViewport->AddViewportWidgetContent(EcranAnnonce.ToSharedRef(), 40);
	FinAnnonce = GetWorld()->GetRealTimeSeconds() + 2.5f;
}

void AWraithChelles::RetirerAnnonce()
{
	if (EcranAnnonce.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(EcranAnnonce.ToSharedRef());
	}
	EcranAnnonce.Reset();
}

// ======================================================================
//  Console : Chelles.Wraith ...
// ======================================================================

// ======================================================================
//  Heros a animations simples (LENA) et choix depuis le menu HABILLAGE
// ======================================================================

bool AWraithChelles::EstCorpsDeSoldat(const USkeletalMesh* Corps)
{
	if (!Corps)
	{
		return false;
	}
	const FString Nom = Corps->GetName();
	return Nom.Contains(TEXT("Mannequin")) || Nom.Equals(TEXT("SK_SpiderMan_UE4"), ESearchCase::IgnoreCase);
}

FTransform AWraithChelles::PlacementCorps(const FHerosWraith& H) const
{
	return FTransform(FRotator(0.f, H.Lacet, 0.f), FVector::ZeroVector, FVector(Echelle * H.Taille));
}

void AWraithChelles::AnimerSimple(FSoldatWraith& S)
{
	const FHerosWraith* H = HerosDe(S);
	USkeletalMeshComponent* Corps = S.Corps.Get();
	ACharacter* C = S.Soldat.Get();
	if (!H || !H->bAnimsSimples || !Corps || !C || S.bMort)
	{
		return;
	}
	const UCharacterMovementComponent* Mouvement = C->GetCharacterMovement();
	const float Vitesse = C->GetVelocity().Size2D();
	const bool bEnLair = Mouvement && (Mouvement->IsFlying() || Mouvement->IsFalling());
	if (AnimerDanse(S, *H, Vitesse, bEnLair))
	{
		return;
	}
	EEtatAnimWraith Etat = EEtatAnimWraith::Repos;
	if (Mouvement && Mouvement->IsFlying())
	{
		Etat = EEtatAnimWraith::Vol;
	}
	else if (Mouvement && Mouvement->IsFalling())
	{
		Etat = EEtatAnimWraith::Chute;
	}
	else if (Mouvement && Mouvement->IsCrouching())
	{
		Etat = EEtatAnimWraith::Accroupi;
	}
	else if (Vitesse > 380.f)
	{
		Etat = EEtatAnimWraith::Course;
	}
	else if (Vitesse > 15.f)
	{
		Etat = EEtatAnimWraith::Marche;
	}

	// Animation manquante : on prend la plus proche
	auto Anim = [H](EEtatAnimWraith E) { return H->Anims[(int32)E].Anim; };
	if (!Anim(Etat))
	{
		switch (Etat)
		{
		case EEtatAnimWraith::Chute:    Etat = Anim(EEtatAnimWraith::Vol) ? EEtatAnimWraith::Vol : EEtatAnimWraith::Repos; break;
		case EEtatAnimWraith::Vol:      Etat = Anim(EEtatAnimWraith::Course) ? EEtatAnimWraith::Course : EEtatAnimWraith::Marche; break;
		case EEtatAnimWraith::Course:   Etat = EEtatAnimWraith::Marche; break;
		case EEtatAnimWraith::Accroupi: Etat = EEtatAnimWraith::Repos; break;
		case EEtatAnimWraith::Repos:    Etat = EEtatAnimWraith::Marche; break;
		default: break;
		}
	}
	const FAnimSimpleWraith& A = H->Anims[(int32)Etat];
	if (!A.Anim)
	{
		return;
	}
	if (Corps->GetAnimationMode() != EAnimationMode::AnimationSingleNode)
	{
		Corps->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		S.AnimJouee.Reset();
	}
	if (S.AnimJouee.Get() != A.Anim || S.EtatAnim != (int32)Etat)
	{
		if (Corps->SkeletalMesh && A.Anim->GetSkeleton() && A.Anim->GetSkeleton() != Corps->SkeletalMesh->Skeleton)
		{
			AvisUneFois(TEXT("SqueletteAnim ") + A.Anim->GetName(), FString::Printf(TEXT("%s : l'animation %s n'a pas le squelette du corps (%s) -> T-pose. Lancez Tools\\Skins\\REPARER_SKINS.bat."),
				*H->Nom, *A.Anim->GetName(), *GetNameSafe(Corps->SkeletalMesh->Skeleton)), false);
		}
		// Accroupi / chute (saut) : joues une fois, on garde la derniere image ; le reste tourne en boucle
		const bool bBoucle = Etat != EEtatAnimWraith::Accroupi && Etat != EEtatAnimWraith::Chute && A.Fige < 0.f;
		Corps->PlayAnimation(A.Anim, bBoucle);
		if (A.Fige >= 0.f)
		{
			Corps->SetPosition(A.Fige, false);
			Corps->Stop();
		}
		S.AnimJouee = A.Anim;
		S.EtatAnim = (int32)Etat;
	}
	// Les pieds suivent la vitesse du soldat
	if (A.Fige < 0.f)
	{
		float Vitesse_ = 1.f;
		if (Etat == EEtatAnimWraith::Marche)
		{
			Vitesse_ = FMath::Clamp(Vitesse / 160.f, 0.6f, 1.6f);
		}
		else if (Etat == EEtatAnimWraith::Course)
		{
			Vitesse_ = FMath::Clamp(Vitesse / 520.f, 0.7f, 1.5f);
		}
		if (!FMath::IsNearlyEqual(Corps->GetPlayRate(), Vitesse_, 0.02f))
		{
			Corps->SetPlayRate(Vitesse_);
		}
	}
}

bool AWraithChelles::ToucheDanseAppuyee(APlayerController* PC) const
{
	if (!PC || !ToucheDanse.IsValid() || !PC->WasInputKeyJustPressed(ToucheDanse))
	{
		return false;
	}
	auto Bas = [PC](const FKey& G, const FKey& D) { return PC->IsInputKeyDown(G) || PC->IsInputKeyDown(D); };
	return (!bDanseAlt || Bas(EKeys::LeftAlt, EKeys::RightAlt))
		&& (!bDanseCtrl || Bas(EKeys::LeftControl, EKeys::RightControl))
		&& (!bDanseShift || Bas(EKeys::LeftShift, EKeys::RightShift));
}

FString AWraithChelles::NomToucheDanse() const
{
	FString Nom;
	if (bDanseCtrl) Nom += TEXT("Ctrl+");
	if (bDanseAlt) Nom += TEXT("Alt+");
	if (bDanseShift) Nom += TEXT("Shift+");
	return Nom + ToucheDanse.GetDisplayName().ToString();
}

bool AWraithChelles::DanseDe(ACharacter* C) const
{
	UWorld* W = GetWorld();
	if (!C || !W)
	{
		return false;
	}
	if (C->IsLocallyControlled() || W->GetNetMode() == NM_Standalone)
	{
		return bDanseLocale;
	}
	APlayerState* PS = C->GetPlayerState();
	for (TActorIterator<AWraithRelais> It(W); It; ++It)
	{
		if (PS && It->Joueur == PS)
		{
			return It->bDanse;
		}
	}
	return false;
}

int32 AWraithChelles::NumeroDanseDe(ACharacter* C) const
{
	UWorld* W = GetWorld();
	if (!C || !W)
	{
		return 0;
	}
	if (C->IsLocallyControlled() || W->GetNetMode() == NM_Standalone)
	{
		return DanseVoulueLocale;
	}
	APlayerState* PS = C->GetPlayerState();
	for (TActorIterator<AWraithRelais> It(W); It; ++It)
	{
		if (PS && It->Joueur == PS)
		{
			return It->NumeroDanse;
		}
	}
	return 0;
}

void AWraithChelles::Danser(bool bDanser, bool bAnnoncer)
{
	if (bDanseLocale == bDanser)
	{
		return;
	}
	bDanseLocale = bDanser;
	if (AWraithRelais* R = MonRelais())
	{
		R->ServeurDanse(bDanser);
	}
	if (bAnnoncer)
	{
		Annonce(bDanser
			? FString::Printf(TEXT("DANSE !   (%s = danse suivante, bouger = arreter, W = camera pour la voir)"), *NomToucheDanse())
			: FString(TEXT("Fin de la danse.")));
	}
	UE_LOG(LogTemp, Log, TEXT("[Wraith] Danse : %s"), bDanser ? TEXT("oui") : TEXT("non"));
}

void AWraithChelles::AnimerDanseHeros(FSoldatWraith& S)
{
	const FHerosWraith* H = HerosDe(S);
	USkeletalMeshComponent* Corps = S.Corps.Get();
	ACharacter* C = S.Soldat.Get();
	if (!H || H->bAnimsSimples || H->bPoseSoldat || !H->ClasseAnim || !Corps || !C || S.bMort)
	{
		return;
	}
	const UCharacterMovementComponent* Mouvement = C->GetCharacterMovement();
	const float Vitesse = C->GetVelocity().Size2D();
	const bool bEnLair = Mouvement && (Mouvement->IsFlying() || Mouvement->IsFalling());
	if (AnimerDanse(S, *H, Vitesse, bEnLair))
	{
		return;
	}
	// Fin de la danse : le heros retrouve son Animation Blueprint (marche, course, tir...)
	if (Corps->GetAnimationMode() != EAnimationMode::AnimationBlueprint)
	{
		Corps->SetPlayRate(1.f);
		Corps->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		Corps->SetAnimInstanceClass(H->ClasseAnim);
		S.bPoseAFaire = true;
	}
}

bool AWraithChelles::AnimerDanse(FSoldatWraith& S, const FHerosWraith& H, float Vitesse, bool bEnLair)
{
	ACharacter* C = S.Soldat.Get();
	USkeletalMeshComponent* Corps = S.Corps.Get();
	UWorld* W = GetWorld();
	const bool bVeut = C && Corps && W && H.Danses.Num() > 0 && DanseDe(C);
	if (!bVeut)
	{
		if (S.bDanse)
		{
			S.bDanse = false;
			S.AnimJouee.Reset();
			S.EtatAnim = -1; // reprend marche / repos
		}
		return false;
	}
	const float Maintenant = W->GetTimeSeconds();
	const int32 Voulue = FMath::Abs(NumeroDanseDe(C)) % H.Danses.Num();
	if (!S.bDanse)
	{
		S.bDanse = true;
		S.DanseIndex = Voulue;
		S.DanseDebut = Maintenant;
		S.DanseFin = 0.f;
	}
	else if (S.DanseIndex != Voulue)
	{
		// J appuyee encore : on passe a la danse suivante tout de suite
		S.DanseIndex = Voulue;
		S.DanseDebut = Maintenant;
		S.DanseFin = 0.f;
	}
	// Le joueur bouge, saute ou s'envole : fin de la danse (0,7 s de marge au debut : l'appui sur D fait faire un petit pas)
	if (C->IsLocallyControlled() && Maintenant - S.DanseDebut > 0.7f && (Vitesse > 40.f || bEnLair))
	{
		Danser(false, false);
		S.bDanse = false;
		S.AnimJouee.Reset();
		S.EtatAnim = -1;
		return false;
	}
	if (Corps->GetAnimationMode() != EAnimationMode::AnimationSingleNode)
	{
		Corps->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		S.DanseFin = 0.f;
	}
	// La danse choisie tourne en boucle jusqu'au prochain appui sur J (25/11/2026)
	if (S.DanseFin <= 0.f || S.AnimJouee.Get() != H.Danses[S.DanseIndex])
	{
		UAnimSequenceBase* A = H.Danses[S.DanseIndex];
		Corps->SetPlayRate(1.f);
		Corps->PlayAnimation(A, true);
		S.AnimJouee = A;
		S.EtatAnim = 100 + S.DanseIndex;
		S.DanseFin = Maintenant + FMath::Max(0.5f, A->GetPlayLength());
	}
	return true;
}

int32 AWraithChelles::SkinParNom(const FString& Nom) const
{
	const FString Cherche = Nom.TrimStartAndEnd();
	for (int32 i = 0; i < Skins.Num(); ++i)
	{
		if (Skins[i].Nom.Equals(Cherche, ESearchCase::IgnoreCase))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void AWraithChelles::LireDemandeMenu()
{
	FString Demande;
	if (!GConfig || !GConfig->GetString(Section, TEXT("Demande"), Demande, GGameUserSettingsIni) || Demande.TrimStartAndEnd().IsEmpty())
	{
		return;
	}
	GConfig->RemoveKey(Section, TEXT("Demande"), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	const int32 Trouve = SkinParNom(Demande);
	if (Trouve == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Wraith] Menu : apparence \"%s\" absente de Wraith.txt."), *Demande);
		return;
	}
	if (!bActif)
	{
		bActif = true;
	}
	UE_LOG(LogTemp, Log, TEXT("[Wraith] Menu HABILLAGE : %s"), *Skins[Trouve].Nom);
	ChangerSkin(Trouve, false);
}

void AWraithChelles::Commande(const TArray<FString>& Arguments)
{
	const FString Quoi = Arguments.Num() > 0 ? Arguments[0] : TEXT("Info");
	auto Nombre = [&Arguments](int32 i, float Defaut) { return Arguments.IsValidIndex(i) ? FCString::Atof(*Arguments[i]) : Defaut; };
	FString Reponse;

	if (Quoi.Equals(TEXT("0")))
	{
		bActif = false;
		Reponse = TEXT("Wraith coupe : soldat d'origine.");
	}
	else if (Quoi.Equals(TEXT("1")))
	{
		bActif = true;
		Reponse = TEXT("Wraith remis.");
	}
	else if (Quoi.Equals(TEXT("Skin"), ESearchCase::IgnoreCase))
	{
		// Chelles.Wraith Skin 3   ou   Chelles.Wraith Skin LENA
		if (Arguments.IsValidIndex(1) && !Arguments[1].IsNumeric())
		{
			TArray<FString> Mots(Arguments);
			Mots.RemoveAt(0);
			const int32 Trouve = SkinParNom(FString::Join(Mots, TEXT(" ")));
			if (Trouve != INDEX_NONE && !SkinBloque(Trouve))
			{
				ChangerSkin(Trouve, true);
				return;
			}
		}
		if (!SkinBloque(int32(Nombre(1, 0.f)) - 1))
		{
			ChangerSkin(int32(Nombre(1, 0.f)) - 1, true);
		}
		return;
	}
	else if (Quoi.Equals(TEXT("Look"), ESearchCase::IgnoreCase))
	{
		// 01/12/2026 : Chelles.Wraith Look 2  (numero du look du perso joue, a partir de 1)
		ChangerLook(int32(Nombre(1, float(LookLocal(SkinLocal) + 2))) - 1, true);
		return;
	}
	else if (Quoi.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		for (FSoldatWraith& S : Soldats)
		{
			Retirer(S);
		}
		RetirerTenues();
		LireReglages();
		Reponse = FString::Printf(TEXT("Wraith.txt relu : %d skins, %d tenues de heros."), Skins.Num(), Tenues.Num());
	}
	else if (Quoi.Equals(TEXT("Arme"), ESearchCase::IgnoreCase))
	{
		ArmeDecalage = FVector(Nombre(1, 0.f), Nombre(2, 0.f), Nombre(3, 0.f));
	}
	else if (Quoi.Equals(TEXT("ArmeRot"), ESearchCase::IgnoreCase))
	{
		ArmeRotation = FRotator(Nombre(1, 0.f), Nombre(2, 0.f), Nombre(3, 0.f));
	}
	else if (Quoi.Equals(TEXT("ArmeEchelle"), ESearchCase::IgnoreCase))
	{
		ArmeEchelle = FMath::Clamp(Nombre(1, 0.8f), 0.05f, 5.f);
	}
	else if (Quoi.Equals(TEXT("Params"), ESearchCase::IgnoreCase))
	{
		for (FSoldatWraith& S : Soldats)
		{
			if (S.Corps.IsValid() && Skins.IsValidIndex(S.Skin))
			{
				Recolorer(S.Corps.Get(), Skins[S.Skin], true);
			}
		}
		Reponse = TEXT("Couleurs des materiaux ecrites dans Saved\\Logs\\FPS_Chelles.log (lignes [Wraith]).");
	}

	if (Quoi.StartsWith(TEXT("Arme"), ESearchCase::IgnoreCase))
	{
		Reponse = FString::Printf(TEXT("A recopier dans Wraith.txt :  ArmeFPP.Decalage=%g,%g,%g   ArmeFPP.Rotation=%g,%g,%g   ArmeFPP.Echelle=%g"),
			ArmeDecalage.X, ArmeDecalage.Y, ArmeDecalage.Z, ArmeRotation.Pitch, ArmeRotation.Yaw, ArmeRotation.Roll, ArmeEchelle);
	}
	if (Reponse.IsEmpty())
	{
		Reponse = FString::Printf(TEXT("Wraith %s - skin %d/%d : %s - %d soldat(s) habille(s) - touche %s. Commandes : 0, 1, Skin N, Relire, Arme X Y Z, ArmeRot P Y R, ArmeEchelle E, Params"),
			bActif ? TEXT("actif") : TEXT("coupe"), SkinLocal + 1, Skins.Num(), Skins.IsValidIndex(SkinLocal) ? *Skins[SkinLocal].Nom : TEXT("?"),
			Soldats.FilterByPredicate([](const FSoldatWraith& S) { return S.Corps.IsValid(); }).Num(), *Touche.ToString());
	}
	UE_LOG(LogTemp, Log, TEXT("[Wraith] %s"), *Reponse);
	Annonce(Reponse);
}

// ======================================================================
//  01/12/2026 : looks (NOAH, L'INCONNU) - pack Action_Male_and_Female, touche Alt+K
// ======================================================================

int32 AWraithChelles::LookLocal(int32 Skin) const
{
	if (!Skins.IsValidIndex(Skin) || Skins[Skin].Looks.Num() == 0)
	{
		return 0;
	}
	int32 Look = 0;
	if (const int32* Garde = LooksLocaux.Find(Skins[Skin].Nom))
	{
		Look = *Garde;
	}
	else if (GConfig)
	{
		GConfig->GetInt(Section, *(TEXT("Look_") + Skins[Skin].Nom.Replace(TEXT(" "), TEXT("_"))), Look, GGameUserSettingsIni);
	}
	return BornerLook(Look, Skins[Skin].Looks.Num());
}

int32 AWraithChelles::LookDe(ACharacter* Soldat, int32 Skin) const
{
	const int32 Nombre = Skins.IsValidIndex(Skin) ? Skins[Skin].Looks.Num() : 0;
	UWorld* W = GetWorld();
	if (!Soldat || Soldat->IsLocallyControlled() || !W || W->GetNetMode() == NM_Standalone)
	{
		return LookLocal(Skin);
	}
	APlayerState* PS = Soldat->GetPlayerState();
	for (TActorIterator<AWraithRelais> It(W); It; ++It)
	{
		if (PS && It->Joueur == PS)
		{
			return BornerLook(It->Look, Nombre);
		}
	}
	return 0;
}

void AWraithChelles::ChangerLook(int32 Nouveau, bool bAnnoncer)
{
	if (!Skins.IsValidIndex(SkinLocal) || Skins[SkinLocal].Looks.Num() == 0)
	{
		return;
	}
	const FSkinWraith& Skin = Skins[SkinLocal];
	const int32 Look = BornerLook(Nouveau, Skin.Looks.Num());
	LooksLocaux.Add(Skin.Nom, Look);
	if (GConfig)
	{
		GConfig->SetInt(Section, *(TEXT("Look_") + Skin.Nom.Replace(TEXT(" "), TEXT("_"))), Look, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	if (AWraithRelais* R = MonRelais())
	{
		R->ServeurLook(Look);
	}
	if (bAnnoncer)
	{
		Annonce(FString::Printf(TEXT("%s : LOOK %d / %d  -  %s      (%s = look suivant)"),
			*Skin.Nom, Look + 1, Skin.Looks.Num(), *Skin.Looks[Look].Nom, *NomToucheLook()));
	}
	APlayerController* PC = GetPC();
	for (FSoldatWraith& S : Soldats)
	{
		if (PC && S.Soldat.Get() == PC->GetPawn())
		{
			Suivre(S, 0.f); // tout de suite
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Wraith] %s : look %d (%s)"), *Skin.Nom, Look + 1, *Skin.Looks[Look].Nom);
}

bool AWraithChelles::ToucheLookAppuyee(APlayerController* PC) const
{
	if (!PC || !ToucheLook.IsValid() || !PC->WasInputKeyJustPressed(ToucheLook))
	{
		return false;
	}
	auto Bas = [PC](const FKey& G, const FKey& D) { return PC->IsInputKeyDown(G) || PC->IsInputKeyDown(D); };
	const bool bAlt = Bas(EKeys::LeftAlt, EKeys::RightAlt);
	const bool bCtrl = Bas(EKeys::LeftControl, EKeys::RightControl);
	const bool bShift = Bas(EKeys::LeftShift, EKeys::RightShift);
	if (!bLookAlt && !bLookCtrl && !bLookShift)
	{
		return true; // touche seule
	}
	return (!bLookAlt || bAlt) && (!bLookCtrl || bCtrl) && (!bLookShift || bShift);
}

FString AWraithChelles::NomToucheLook() const
{
	FString Nom;
	if (bLookCtrl) Nom += TEXT("Ctrl+");
	if (bLookAlt) Nom += TEXT("Alt+");
	if (bLookShift) Nom += TEXT("Shift+");
	return Nom + ToucheLook.GetDisplayName().ToString();
}

bool AWraithChelles::PiecesPretes(const FSkinWraith& Skin) const
{
	for (const FLookWraith& L : Skin.Looks)
	{
		for (const FPieceLookWraith& P : L.Pieces)
		{
			if (!FSoftObjectPath(P.Chemin).ResolveObject())
			{
				return false;
			}
			for (const FString& M : P.Materiaux)
			{
				if (!FSoftObjectPath(M).ResolveObject())
				{
					return false;
				}
			}
		}
	}
	return true;
}

void AWraithChelles::RetirerLook(FSoldatWraith& S)
{
	for (const TWeakObjectPtr<USkeletalMeshComponent>& Morceau : S.PiecesLook)
	{
		if (USkeletalMeshComponent* P = Morceau.Get())
		{
			P->DestroyComponent();
		}
	}
	S.PiecesLook.Reset();
	S.Look = -1;
}

void AWraithChelles::PoserLook(FSoldatWraith& S, const FSkinWraith& Skin, int32 Look)
{
	RetirerLook(S);
	ACharacter* C = S.Soldat.Get();
	USkeletalMeshComponent* Mesh = C ? C->GetMesh() : nullptr;
	if (!Mesh || Skin.Looks.Num() == 0)
	{
		return;
	}
	Look = BornerLook(Look, Skin.Looks.Num());
	S.Look = Look;
	// Le corps entier du pack (ligne Skin=) sert de reference pour placer coiffures, chapeaux et lunettes
	USkeletalMesh* Reference = Cast<USkeletalMesh>(FSoftObjectPath(Skin.Corps).ResolveObject());
	USkeletalMesh* Tete = nullptr;
	for (const FPieceLookWraith& P : Skin.Looks[Look].Pieces)
	{
		USkeletalMesh* M = Cast<USkeletalMesh>(FSoftObjectPath(P.Chemin).ResolveObject());
		if (M && M->FindSocket(FName(TEXT("head_accessories"))))
		{
			Tete = M;
		}
	}
	int32 Poses = 0;
	for (const FPieceLookWraith& P : Skin.Looks[Look].Pieces)
	{
		USkeletalMesh* M = Cast<USkeletalMesh>(FSoftObjectPath(P.Chemin).ResolveObject());
		if (!M)
		{
			M = Cast<USkeletalMesh>(FSoftObjectPath(P.Chemin).TryLoad());
		}
		if (!M)
		{
			AvisUneFois(TEXT("Morceau ") + P.Chemin, FString::Printf(TEXT("%s : morceau introuvable (%s)."), *Skin.Nom, *P.Chemin), false);
			continue;
		}
		USkeletalMeshComponent* K = NewObject<USkeletalMeshComponent>(C, MakeUniqueObjectName(C, USkeletalMeshComponent::StaticClass(), TEXT("ChellesWraithLook")));
		K->ComponentTags.Add(TagWraith); // pas cache par CacherCorpsSoldat (il suit le corps du soldat)
		K->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		K->SetGenerateOverlapEvents(false);
		K->bReceivesDecals = false;
		K->SetCastShadow(Mesh->CastShadow);
		K->bCastHiddenShadow = Mesh->bCastHiddenShadow;
		K->SetSkeletalMesh(M);
		const bool bSuitSquelette = M->GetRefSkeleton().FindBoneIndex(FName(TEXT("pelvis"))) != INDEX_NONE;
		if (bSuitSquelette)
		{
			// Corps, vetements : memes os que le soldat (squelette UE4) -> ils font exactement ses gestes
			K->SetupAttachment(Mesh);
			K->RegisterComponent();
			K->SetMasterPoseComponent(Mesh);
		}
		else
		{
			// Coiffure, chapeau, lunettes, sac : petit squelette a eux -> accroches a l'os de la tete du soldat
			// (meme calcul que le menu HABILLAGE)
			FName Os(TEXT("head"));
			FTransform Relatif = FTransform::Identity;
			if (M->GetImportedBounds().Origin.Z > 80.f)
			{
				FTransform RefTete;
				if (OsReference(Reference ? Reference : Tete, Os, RefTete))
				{
					Relatif = RefTete.Inverse();
				}
			}
			else
			{
				USkeletalMeshSocket* Prise = nullptr;
				for (USkeletalMesh* Avec : { Tete, Reference })
				{
					if (Avec && !Prise)
					{
						Prise = Avec->FindSocket(FName(TEXT("head_accessories")));
					}
				}
				if (Prise)
				{
					Os = Prise->BoneName;
					Relatif = Prise->GetSocketLocalTransform();
				}
			}
			K->SetupAttachment(Mesh, Os);
			K->SetRelativeTransform(Relatif);
			K->RegisterComponent();
		}
		// Couleurs : chaque materiau va sur l'emplacement qui lui ressemble (ex. MI_Unisex_Jeans_Black -> le jean)
		TArray<int32> Pris;
		for (const FString& Chemin : P.Materiaux)
		{
			UMaterialInterface* Mat = Cast<UMaterialInterface>(FSoftObjectPath(Chemin).ResolveObject());
			if (!Mat)
			{
				Mat = Cast<UMaterialInterface>(FSoftObjectPath(Chemin).TryLoad());
			}
			if (!Mat)
			{
				AvisUneFois(TEXT("Materiau ") + Chemin, FString::Printf(TEXT("%s : materiau introuvable (%s)."), *Skin.Nom, *Chemin), false);
				continue;
			}
			const int32 Emplacement = EmplacementPourMateriau(M, Mat, Pris);
			if (Emplacement != INDEX_NONE)
			{
				K->SetMaterial(Emplacement, Mat);
				Pris.Add(Emplacement);
			}
		}
		SyncMorceau(K, Mesh);
		S.PiecesLook.Add(K);
		++Poses;
	}
	UE_LOG(LogTemp, Log, TEXT("[Wraith] %s : look %d \"%s\" pose (%d morceaux)."), *Skin.Nom, Look + 1, *Skin.Looks[Look].Nom, Poses);
}
