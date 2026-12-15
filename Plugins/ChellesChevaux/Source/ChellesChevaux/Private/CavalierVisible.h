// CHELLES 3D - 13/12/2026 : le corps du personnage du joueur prend, os par os, la pose du cavalier du pack (cache).
// Meme methode que le pilote assis des quads / motos (PiloteAssisChelles.h) : une copie invisible (PoseableMesh) du corps
// du personnage recoit les rotations des os du cavalier du pack, le corps visible (et ses vetements) la suivent.
// Marche pour tous les squelettes de personnages (soldat UE4, Wraith/Paragon, Mixamo des persos VIP...).
// Le bassin est pose sur celui du cavalier du pack : le personnage est bien sur la selle, jambes de chaque cote.
// 15/12/2026 : correctif « pas le perso choisi sur le cheval / il disparait apres K » :
//   - le corps du perso choisi (ChellesWraithCorps) suit souvent le corps du soldat (GetMesh, invisible) : on garde alors
//     le soldat comme racine et on fait suivre a la copie TOUS ses suiveurs (corps choisi, looks, vetements) ;
//   - apres K / Alt+K le jeu recree ou change ces morceaux : ils sont repris des l'image suivante, sans attente ;
//   - le corps reste visible meme si la vue 1re personne du soldat le cache (remis comme avant en descendant).
#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"

#ifndef CHELLES_PILOTE_NS
#error "Inclure PiloteAssisChelles.h (avec CHELLES_PILOTE_NS) avant CavalierVisible.h"
#endif

class FCavalierVisible
{
public:
	~FCavalierVisible() { Lacher(); }

	/**
	 * Chaque image : le corps de Perso prend la pose de Patron (cavalier du pack, cache).
	 * bSansTete = vue 1re personne du joueur lui-meme : la tete (et ce qu'elle porte) est rapetissee a rien.
	 */
	bool Suivre(ACharacter* Perso, USkeletalMeshComponent* Patron, bool bSansTete, float Dt)
	{
		if (!IsValid(Perso) || !IsValid(Patron) || !Patron->SkeletalMesh)
		{
			Lacher();
			return false;
		}
		USkeletalMeshComponent* Voulu = TrouverRacine(Perso);
		const bool bChange = Perso != QuiPerso.Get() || Patron != QuiPatron.Get() || Voulu != Racine.Get()
			|| (Voulu && Voulu->SkeletalMesh != MeshRacine.Get()) || Patron->SkeletalMesh != MeshPatron.Get()
			|| (PA.IsValid() && !PA->SkeletalMesh);
		if (bChange && PA.IsValid())
		{
			Lacher(); // autre personnage, autre skin (touche K), autre cheval : on refait la copie tout de suite
			ProchainEssai = 0.f;
		}
		QuiPerso = Perso;
		QuiPatron = Patron;
		if (!PA.IsValid())
		{
			ProchainEssai -= Dt;
			if (ProchainEssai > 0.f)
			{
				return false;
			}
			ProchainEssai = 0.25f; // corps pas encore charge (K charge en arriere-plan) : on reessaie vite
			if (!Preparer(Voulu))
			{
				return false;
			}
		}
		Reprendre();
		Montrer(Perso);
		Poser(bSansTete);
		return true;
	}

	/** Le corps du personnage reprend son animation normale. */
	void Lacher()
	{
		UPoseableMeshComponent* Copie = PA.Get();
		for (FSuiveur& F : Suiveurs)
		{
			USkinnedMeshComponent* M = F.Qui.Get();
			if (M && (!Copie || M->MasterPoseComponent.Get() == Copie))
			{
				USkinnedMeshComponent* Avant = F.Avant.Get();
				M->SetMasterPoseComponent(Avant && Avant != M ? Avant : nullptr, true);
				M->bUseBoundsFromMasterPoseComponent = F.bBornes;
			}
		}
		Suiveurs.Reset();
		if (USkeletalMeshComponent* Mesh = MeshPerso.Get())
		{
			if (bMeshMontre)
			{
				Mesh->SetHiddenInGame(true);
			}
			if (bMeshOwnerSee)
			{
				Mesh->SetOwnerNoSee(true);
			}
		}
		bMeshMontre = false;
		bMeshOwnerSee = false;
		MeshPerso.Reset();
		if (Copie)
		{
			Copie->DestroyComponent();
		}
		PA.Reset();
		Racine.Reset();
		MeshRacine.Reset();
		MeshPatron.Reset();
		OsTete = INDEX_NONE;
	}

	/** Position de la tete du personnage (vue 1re personne). */
	bool Tete(FVector& Lieu) const
	{
		const UPoseableMeshComponent* P = PA.Get();
		if (!P || OsTete == INDEX_NONE || OsTete >= P->GetNumBones())
		{
			return false;
		}
		Lieu = P->GetBoneTransform(OsTete).GetLocation();
		return true;
	}

private:
	struct FSuiveur
	{
		TWeakObjectPtr<USkinnedMeshComponent> Qui;
		TWeakObjectPtr<USkinnedMeshComponent> Avant; // ce qu'il suivait avant (rien = sa propre animation)
		bool bBornes = false;
	};

	TWeakObjectPtr<ACharacter> QuiPerso;
	TWeakObjectPtr<USkeletalMeshComponent> QuiPatron;
	TWeakObjectPtr<USkeletalMeshComponent> Racine;      // le corps dont la copie a le squelette
	TWeakObjectPtr<USkeletalMeshComponent> MeshPerso;   // GetMesh() du personnage
	TWeakObjectPtr<USkeletalMesh> MeshRacine;
	TWeakObjectPtr<USkeletalMesh> MeshPatron;
	TWeakObjectPtr<UPoseableMeshComponent> PA;
	TArray<FSuiveur> Suiveurs;
	TArray<int32> OsSource;
	TArray<FQuat> OsEcart;
	TArray<FTransform> RefCible;
	TArray<FTransform> RefSource;
	int32 OsBassin = INDEX_NONE;
	int32 OsTete = INDEX_NONE;
	bool bMeshMontre = false;
	bool bMeshOwnerSee = false;
	float ProchainEssai = 0.f;

	static bool EstCorpsChoisi(const USceneComponent* K)
	{
		return K && K->GetName().StartsWith(TEXT("ChellesWraithCorps"));
	}

	/**
	 * Le corps qui porte l'animation :
	 * - perso choisi qui suit le soldat (ChellesWraithCorps esclave de GetMesh) ou soldat seul : GetMesh ;
	 * - perso choisi avec sa propre animation : ChellesWraithCorps.
	 */
	USkeletalMeshComponent* TrouverRacine(ACharacter* C) const
	{
		USkeletalMeshComponent* Mesh = C ? C->GetMesh() : nullptr;
		if (!C)
		{
			return nullptr;
		}
		TInlineComponentArray<USkeletalMeshComponent*> Liste;
		C->GetComponents(Liste);
		for (USkeletalMeshComponent* K : Liste)
		{
			if (!K || K == Mesh || !K->SkeletalMesh || K->IsPendingKill() || !EstCorpsChoisi(K))
			{
				continue;
			}
			const USkinnedMeshComponent* Maitre = K->MasterPoseComponent.Get();
			if (Maitre && (Maitre == PA.Get() || Maitre->IsA<UPoseableMeshComponent>()))
			{
				Maitre = AvantDe(K); // deja sur la copie : on regarde ce qu'il suivait avant
			}
			if (!Maitre)
			{
				return K; // sa propre animation
			}
			if (Maitre == Mesh)
			{
				break; // il suit le soldat : la racine est le soldat
			}
		}
		return (Mesh && Mesh->SkeletalMesh) ? Mesh : nullptr;
	}

	USkinnedMeshComponent* AvantDe(const USkinnedMeshComponent* K) const
	{
		for (const FSuiveur& F : Suiveurs)
		{
			if (F.Qui.Get() == K)
			{
				return F.Avant.Get();
			}
		}
		return nullptr;
	}

	void Ajouter(USkinnedMeshComponent* M, USkinnedMeshComponent* Avant)
	{
		UPoseableMeshComponent* Copie = PA.Get();
		if (!M || !Copie || M == Copie || M->IsPendingKill() || !M->SkeletalMesh)
		{
			return;
		}
		for (const FSuiveur& F : Suiveurs)
		{
			if (F.Qui.Get() == M)
			{
				return;
			}
		}
		FSuiveur F;
		F.Qui = M;
		F.Avant = Avant;
		F.bBornes = M->bUseBoundsFromMasterPoseComponent;
		Suiveurs.Add(F);
		M->bUseBoundsFromMasterPoseComponent = true;
		M->SetMasterPoseComponent(Copie, true);
	}

	/** Chaque image : la racine et tout ce qui la suit (corps choisi, looks, vetements, nouveaux morceaux apres K) suivent la copie. */
	void Reprendre()
	{
		USkeletalMeshComponent* R = Racine.Get();
		UPoseableMeshComponent* Copie = PA.Get();
		if (!R || !Copie)
		{
			return;
		}
		Suiveurs.RemoveAll([](const FSuiveur& F) { return !F.Qui.IsValid() || F.Qui->IsPendingKill(); });
		const TArray<TWeakObjectPtr<USkinnedMeshComponent>> Esclaves = R->GetSlavePoseComponents();
		for (const TWeakObjectPtr<USkinnedMeshComponent>& E : Esclaves)
		{
			Ajouter(E.Get(), R);
		}
		// la racine elle-meme, sauf le soldat invisible derriere un perso choisi (il garde son animation, personne ne le voit)
		if (R != MeshPerso.Get() || !AUnCorpsChoisi())
		{
			Ajouter(R, R->MasterPoseComponent.Get() == Copie ? AvantDe(R) : R->MasterPoseComponent.Get());
		}
		for (FSuiveur& F : Suiveurs)
		{
			USkinnedMeshComponent* M = F.Qui.Get();
			if (M && M->MasterPoseComponent.Get() != Copie)
			{
				M->SetMasterPoseComponent(Copie, true); // le jeu a remis l'animation normale : on reprend la main
			}
		}
	}

	bool AUnCorpsChoisi() const
	{
		for (const FSuiveur& F : Suiveurs)
		{
			if (EstCorpsChoisi(F.Qui.Get()))
			{
				return true;
			}
		}
		return false;
	}

	/** Le corps reste visible sur le cheval meme si la vue 1re personne du soldat l'a cache. */
	void Montrer(ACharacter* C)
	{
		USkeletalMeshComponent* Mesh = C->GetMesh();
		if (!Mesh)
		{
			return;
		}
		MeshPerso = Mesh;
		if (Mesh->bHiddenInGame)
		{
			Mesh->SetHiddenInGame(false); // ChellesWraith recopie cet etat sur le corps choisi
			bMeshMontre = true;
		}
		if (Mesh->bOwnerNoSee)
		{
			Mesh->SetOwnerNoSee(false);
			bMeshOwnerSee = true;
		}
		for (const FSuiveur& F : Suiveurs)
		{
			USkinnedMeshComponent* M = F.Qui.Get();
			if (M && M != Mesh && (EstCorpsChoisi(M) || M->GetName().StartsWith(TEXT("ChellesWraithLook"))))
			{
				if (M->bHiddenInGame)
				{
					M->SetHiddenInGame(false);
				}
				if (M->bOwnerNoSee)
				{
					M->SetOwnerNoSee(false);
				}
			}
		}
	}

	bool Preparer(USkeletalMeshComponent* W)
	{
		ACharacter* C = QuiPerso.Get();
		USkeletalMeshComponent* P = QuiPatron.Get();
		if (!C || !P || !W || !W->SkeletalMesh || !P->SkeletalMesh)
		{
			return false;
		}
		const FReferenceSkeleton& RefP = W->SkeletalMesh->GetRefSkeleton();
		const FReferenceSkeleton& RefS = P->SkeletalMesh->GetRefSkeleton();
		CHELLES_PILOTE_NS::PoseDeReference(RefP, RefCible);
		CHELLES_PILOTE_NS::PoseDeReference(RefS, RefSource);

		UPoseableMeshComponent* Copie = NewObject<UPoseableMeshComponent>(C, NAME_None, RF_Transient);
		Copie->SetupAttachment(W);
		Copie->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copie->SetGenerateOverlapEvents(false);
		Copie->SetCastShadow(false);
		Copie->SetSkeletalMesh(W->SkeletalMesh);
		Copie->SetVisibility(false);
		Copie->RegisterComponent();

		// repere du cavalier du pack vu depuis le corps du personnage (les deux sont accroches au cheval)
		const FTransform V = P->GetComponentTransform().GetRelativeTransform(Copie->GetComponentTransform());
		TMap<FString, int32> OsS, OsP;
		for (int32 i = 0; i < RefS.GetNum(); ++i)
		{
			OsS.Add(CHELLES_PILOTE_NS::OsCommun(RefS.GetBoneName(i)), i);
		}
		for (int32 i = 0; i < RefP.GetNum(); ++i)
		{
			OsP.Add(CHELLES_PILOTE_NS::OsCommun(RefP.GetBoneName(i)), i);
		}
		int32 Trouves = 0;
		OsBassin = INDEX_NONE;
		OsTete = INDEX_NONE;
		OsSource.Init(INDEX_NONE, RefP.GetNum());
		OsEcart.Init(FQuat::Identity, RefP.GetNum());
		for (int32 i = 0; i < RefP.GetNum(); ++i)
		{
			const FString Nom = CHELLES_PILOTE_NS::OsCommun(RefP.GetBoneName(i));
			if (Nom == TEXT("head"))
			{
				OsTete = i;
			}
			const int32* S = OsS.Find(Nom);
			if (!S || (*S == 0 && Nom != TEXT("pelvis")))
			{
				continue;
			}
			OsSource[i] = *S;
			++Trouves;
			if (Nom == TEXT("pelvis"))
			{
				OsBassin = i;
			}
			const FString Enfant = CHELLES_PILOTE_NS::OsDirection(Nom);
			const int32* EP = Enfant.IsEmpty() ? nullptr : OsP.Find(Enfant);
			const int32* ES = Enfant.IsEmpty() ? nullptr : OsS.Find(Enfant);
			if (EP && ES)
			{
				const FVector DirP = (RefCible[*EP].GetLocation() - RefCible[i].GetLocation()).GetSafeNormal();
				const FVector DirS = V.TransformVector(RefSource[*ES].GetLocation() - RefSource[*S].GetLocation()).GetSafeNormal();
				if (!DirP.IsNearlyZero() && !DirS.IsNearlyZero())
				{
					OsEcart[i] = FQuat::FindBetweenNormals(DirP, DirS);
				}
			}
		}
		if (Trouves < 10 || OsBassin == INDEX_NONE)
		{
			UE_LOG(LogTemp, Log, TEXT("[Chevaux] %s : pas assez d'os communs avec le cavalier du pack (%d), il reste comme avant."),
				*W->SkeletalMesh->GetName(), Trouves);
			Copie->DestroyComponent();
			return false;
		}
		PA = Copie;
		MeshPerso = C->GetMesh();
		Racine = W;
		MeshRacine = W->SkeletalMesh;
		MeshPatron = P->SkeletalMesh;
		Suiveurs.Reset();
		Poser(false);
		Reprendre();
		FString Noms;
		for (const FSuiveur& F : Suiveurs)
		{
			if (const USkinnedMeshComponent* M = F.Qui.Get())
			{
				Noms += FString::Printf(TEXT(" %s"), M->SkeletalMesh ? *M->SkeletalMesh->GetName() : *M->GetName());
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[Chevaux] Cavalier %s assis sur le cheval (squelette %s, %d os recopies, %d morceaux :%s)."),
			*C->GetName(), *W->SkeletalMesh->GetName(), Trouves, Suiveurs.Num(), *Noms);
		return true;
	}

	void Poser(bool bSansTete)
	{
		UPoseableMeshComponent* Copie = PA.Get();
		USkeletalMeshComponent* P = QuiPatron.Get();
		if (!Copie || !P || !Copie->SkeletalMesh || !P->SkeletalMesh)
		{
			return;
		}
		const TArray<FTransform>& PoseS = P->GetComponentSpaceTransforms();
		const FReferenceSkeleton& RefP = Copie->SkeletalMesh->GetRefSkeleton();
		const int32 N = RefP.GetNum();
		if (PoseS.Num() != RefSource.Num() || Copie->BoneSpaceTransforms.Num() != N || OsSource.Num() != N)
		{
			return;
		}
		const FTransform V = P->GetComponentTransform().GetRelativeTransform(Copie->GetComponentTransform());
		const TArray<FTransform>& Local = RefP.GetRefBonePose();
		TArray<FTransform> CS;
		CS.SetNum(N);
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Parent = RefP.GetParentIndex(i);
			FTransform T = Parent != INDEX_NONE ? Local[i] * CS[Parent] : Local[i];
			const int32 S = OsSource[i];
			if (S != INDEX_NONE && PoseS.IsValidIndex(S))
			{
				const FTransform Os = PoseS[S] * V;
				const FTransform RefS = RefSource[S] * V;
				const FQuat Delta = Os.GetRotation() * RefS.GetRotation().Inverse();
				T.SetRotation((Delta * OsEcart[i] * RefCible[i].GetRotation()).GetNormalized());
				if (i == OsBassin)
				{
					T.SetLocation(Os.GetLocation()); // bassin du joueur = bassin du cavalier du pack (sur la selle)
				}
			}
			if (bSansTete && i == OsTete)
			{
				T.SetScale3D(FVector(0.001f)); // vue 1re personne : on ne voit pas l'interieur de sa propre tete
			}
			CS[i] = T;
			Copie->BoneSpaceTransforms[i] = Parent != INDEX_NONE ? T.GetRelativeTransform(CS[Parent]) : T;
		}
		Copie->RefreshBoneTransforms();
	}
};
