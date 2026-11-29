// CHELLES 3D - Les meubles de l'appartement (29/11/2026) : catalogue Meubles.txt, modeles faits par le code,
// achat avec les PIECES (plugin ChellesCommerces, lu par son nom), meubles gagnes, pose / rangement sur le plan.
#include "AppartementMeubles.h"
#include "AppartementChelles.h"
#include "AppartementPiece.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "UObject/UnrealType.h"

using namespace ChellesAppart;
using namespace ChellesAppartPiece;

// ===================================================================================
//  Les modeles faits par le code
// ===================================================================================

namespace
{
	struct FFormeMeuble
	{
		const TCHAR* Nom;
		FVector Taille; // X profondeur (le devant regarde +X), Y largeur, Z hauteur
		bool bSol;
	};

	const FFormeMeuble GFormes[] = {
		{ TEXT("CANAPE"), FVector(90.f, 210.f, 90.f), false },
		{ TEXT("FAUTEUIL"), FVector(85.f, 95.f, 90.f), false },
		{ TEXT("POUF"), FVector(60.f, 60.f, 42.f), false },
		{ TEXT("LIT"), FVector(215.f, 165.f, 100.f), false },
		{ TEXT("TABLE"), FVector(100.f, 160.f, 76.f), false },
		{ TEXT("TABLE_BASSE"), FVector(70.f, 120.f, 42.f), false },
		{ TEXT("CHAISE"), FVector(45.f, 45.f, 92.f), false },
		{ TEXT("LAMPE"), FVector(45.f, 45.f, 175.f), false },
		{ TEXT("TELE"), FVector(45.f, 170.f, 140.f), false },
		{ TEXT("BIBLIOTHEQUE"), FVector(40.f, 120.f, 200.f), false },
		{ TEXT("PLANTE"), FVector(60.f, 60.f, 150.f), false },
		{ TEXT("TAPIS"), FVector(200.f, 300.f, 2.f), true },
		{ TEXT("FRIGO"), FVector(70.f, 75.f, 185.f), false },
		{ TEXT("BUREAU"), FVector(70.f, 140.f, 125.f), false },
		{ TEXT("ARCADE"), FVector(75.f, 70.f, 185.f), false },
		{ TEXT("JUKEBOX"), FVector(60.f, 95.f, 160.f), false },
		{ TEXT("BILLARD"), FVector(140.f, 250.f, 85.f), false },
		{ TEXT("AQUARIUM"), FVector(55.f, 150.f, 135.f), false },
		{ TEXT("SAPIN"), FVector(130.f, 130.f, 230.f), false },
		{ TEXT("STATUE"), FVector(70.f, 70.f, 215.f), false },
		{ TEXT("PUNCHING_BALL"), FVector(70.f, 70.f, 205.f), false },
		{ TEXT("ENCEINTE"), FVector(45.f, 45.f, 115.f), false },
		{ TEXT("NEON"), FVector(25.f, 230.f, 160.f), false },
		{ TEXT("BAR"), FVector(65.f, 200.f, 112.f), false },
		{ TEXT("CHEMINEE"), FVector(60.f, 160.f, 125.f), false },
		{ TEXT("CONSOLE_JEU"), FVector(60.f, 120.f, 130.f), false },
	};

	const FFormeMeuble* FormeParNom(const FString& Nom)
	{
		for (const FFormeMeuble& F : GFormes)
		{
			if (Nom.Equals(F.Nom, ESearchCase::IgnoreCase))
			{
				return &F;
			}
		}
		return nullptr;
	}

	FReglagesMeubles GReglagesMeubles;
	bool GReglagesMeublesLus = false;
	TMap<FName, FVector> GTaillesMaillages;

	const TCHAR* GNomsTropheesMeubles[NombreTrophees] = {
		TEXT("Zombies"), TEXT("Missions"), TEXT("Vague"), TEXT("XP"), TEXT("Heures"), TEXT("Collection") };
	const TCHAR* GRangsMeubles[4] = { TEXT(""), TEXT("BRONZE"), TEXT("ARGENT"), TEXT("OR") };

	bool MeuOui(const FString& V)
	{
		return V.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || V.Equals(TEXT("Yes"), ESearchCase::IgnoreCase)
			|| V.Equals(TEXT("1")) || V.Equals(TEXT("Vrai"), ESearchCase::IgnoreCase) || V.Equals(TEXT("True"), ESearchCase::IgnoreCase);
	}

	float MeuNombre(FString V)
	{
		V.ReplaceInline(TEXT(","), TEXT("."));
		return FCString::Atof(*V);
	}

	/** "0.6, 0.1, 0.1" ou "0,6 0,1 0,1" */
	bool MeuCouleur(FString V, FLinearColor& Sortie)
	{
		V.TrimStartAndEndInline();
		if (V.IsEmpty())
		{
			return false;
		}
		TArray<FString> M;
		if (V.Contains(TEXT(".")))
		{
			V.ParseIntoArray(M, TEXT(","), true);
		}
		else
		{
			V.ParseIntoArrayWS(M); // virgules decimales a la francaise, separees par des espaces
		}
		if (M.Num() < 3)
		{
			return false;
		}
		Sortie = FLinearColor(MeuNombre(M[0]), MeuNombre(M[1]), MeuNombre(M[2]), 1.f);
		return true;
	}

	/** "Zombies BRONZE", "Visites 10", "Cadeau" */
	void MeuCondition(FString V, FMeubleCatalogue& M)
	{
		V.TrimStartAndEndInline();
		if (V.IsEmpty())
		{
			return;
		}
		TArray<FString> Mots;
		V.ParseIntoArrayWS(Mots);
		if (Mots.Num() == 0)
		{
			return;
		}
		if (Mots[0].Equals(TEXT("Cadeau"), ESearchCase::IgnoreCase))
		{
			M.bCadeau = true;
			M.TexteCondition = TEXT("cadeau (caisse du temps de jeu)");
			return;
		}
		if (Mots[0].Equals(TEXT("Visites"), ESearchCase::IgnoreCase))
		{
			M.Visites = FMath::Max(1, Mots.Num() > 1 ? FCString::Atoi(*Mots[1]) : 10);
			M.TexteCondition = FString::Printf(TEXT("rentrer %d fois chez toi"), M.Visites);
			return;
		}
		for (int32 t = 0; t < NombreTrophees; ++t)
		{
			if (Mots[0].Equals(GNomsTropheesMeubles[t], ESearchCase::IgnoreCase))
			{
				M.Trophee = t;
				M.RangVoulu = 1;
				if (Mots.Num() > 1)
				{
					for (int32 r = 1; r <= 3; ++r)
					{
						if (Mots[1].Equals(GRangsMeubles[r], ESearchCase::IgnoreCase))
						{
							M.RangVoulu = r;
						}
					}
				}
				M.TexteCondition = FString::Printf(TEXT("trophée %s %s"), GNomsTropheesMeubles[t], GRangsMeubles[M.RangVoulu]);
				return;
			}
		}
		UE_LOG(LogTemp, Warning, TEXT("[Appartement] Meubles.txt : condition inconnue \"%s\" (Zombies/Missions/Vague/XP/Heures/Collection BRONZE|ARGENT|OR, Visites N, Cadeau)"), *V);
	}

	void MeuAjouter(FReglagesMeubles& R, const FString& Ligne)
	{
		TArray<FString> C;
		Ligne.ParseIntoArray(C, TEXT("|"), false);
		for (FString& X : C)
		{
			X.TrimStartAndEndInline();
		}
		if (C.Num() < 2 || C[0].IsEmpty() || C[1].IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Appartement] Meubles.txt : ligne incomplete \"%s\""), *Ligne);
			return;
		}
		FMeubleCatalogue M;
		M.Forme = C[0];
		M.Nom = C[1].Left(28);
		M.Id = IdMeuble(M.Nom);
		M.Prix = C.Num() > 2 ? FMath::Max(0, FCString::Atoi(*C[2])) : 0;
		if (C.Num() > 3)
		{
			MeuCouleur(C[3], M.Couleur);
		}
		if (C.Num() > 4)
		{
			MeuCondition(C[4], M);
		}
		if (!M.EstMaillage() && !FormeParNom(M.Forme))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Appartement] Meubles.txt : forme inconnue \"%s\" pour %s. Formes : %s"), *M.Forme, *M.Nom, *FormesDisponibles());
			return;
		}
		if (R.Catalogue.ContainsByPredicate([&M](const FMeubleCatalogue& A) { return A.Id == M.Id; }))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Appartement] Meubles.txt : %s est en double (seul le premier compte)"), *M.Nom);
			return;
		}
		R.Catalogue.Add(M);
	}

	/** Le catalogue si Meubles.txt est absent. */
	void MeuDefauts(FReglagesMeubles& R)
	{
		R = FReglagesMeubles();
		R.SonAchat = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_LapComplete_Cue.UI_LapComplete_Cue");
		const TCHAR* Lignes[] = {
			TEXT("CANAPE | Canape rouge | 120 | 0.55, 0.05, 0.06 |"),
			TEXT("TABLE_BASSE | Table basse | 40 | 0.20, 0.10, 0.04 |"),
			TEXT("LAMPE | Lampe | 30 | 1.0, 0.85, 0.5 |"),
			TEXT("TELE | Tele geante | 200 | 0.05, 0.05, 0.06 |"),
			TEXT("LIT | Lit double | 180 | 0.10, 0.25, 0.60 |"),
			TEXT("ARCADE | Borne d'arcade | 350 | 0.60, 0.05, 0.80 |"),
			TEXT("STATUE | Statue d'or | 0 | 1.0, 0.62, 0.05 | Zombies OR"),
			TEXT("SAPIN | Sapin de Noel | 0 | 0.05, 0.40, 0.10 | Cadeau"),
		};
		for (const TCHAR* L : Lignes)
		{
			MeuAjouter(R, L);
		}
		R.Offerts = { IdMeuble(TEXT("Canape rouge")), IdMeuble(TEXT("Table basse")) };
	}
}

FName IdMeuble(const FString& Nom)
{
	FString Id;
	for (const TCHAR C : Nom.ToUpper())
	{
		if (FChar::IsAlnum(C))
		{
			Id.AppendChar(C);
		}
		else if (!Id.IsEmpty() && Id[Id.Len() - 1] != TEXT('_'))
		{
			Id.AppendChar(TEXT('_'));
		}
	}
	Id.RemoveFromEnd(TEXT("_"));
	return Id.IsEmpty() ? NAME_None : FName(*Id);
}

FString FormesDisponibles()
{
	FString S;
	for (const FFormeMeuble& F : GFormes)
	{
		S += S.IsEmpty() ? FString(F.Nom) : FString(TEXT(", ")) + F.Nom;
	}
	return S;
}

const FReglagesMeubles& ReglagesMeubles()
{
	if (!GReglagesMeublesLus)
	{
		RechargerReglagesMeubles();
	}
	return GReglagesMeubles;
}

const FMeubleCatalogue* TrouverMeuble(FName Id)
{
	if (Id.IsNone())
	{
		return nullptr;
	}
	return ReglagesMeubles().Catalogue.FindByPredicate([Id](const FMeubleCatalogue& M) { return M.Id == Id; });
}

FVector TailleMeuble(FName Id)
{
	const FMeubleCatalogue* M = TrouverMeuble(Id);
	if (!M)
	{
		return FVector(60.f, 60.f, 60.f);
	}
	if (const FFormeMeuble* F = FormeParNom(M->Forme))
	{
		return F->Taille;
	}
	if (const FVector* Deja = GTaillesMaillages.Find(Id))
	{
		return *Deja;
	}
	FVector T(100.f, 100.f, 100.f);
	if (UStaticMesh* SM = Cast<UStaticMesh>(FSoftObjectPath(M->Forme).TryLoad()))
	{
		const FBox B = SM->GetBoundingBox();
		T = B.GetSize().ComponentMax(FVector(10.f));
	}
	GTaillesMaillages.Add(Id, T);
	return T;
}

bool MeubleAuSol(FName Id)
{
	const FMeubleCatalogue* M = TrouverMeuble(Id);
	const FFormeMeuble* F = M ? FormeParNom(M->Forme) : nullptr;
	return F && F->bSol;
}

void RechargerReglagesMeubles()
{
	GReglagesMeublesLus = true;
	GTaillesMaillages.Reset();
	FReglagesMeubles& R = GReglagesMeubles;
	const FString Fichier = FPaths::ProjectPluginsDir() / TEXT("ChellesAppartement/Meubles.txt");
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Fichier))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Appartement] %s introuvable : petit catalogue par defaut"), *Fichier);
		MeuDefauts(R);
		return;
	}
	R = FReglagesMeubles();
	R.SonAchat = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_LapComplete_Cue.UI_LapComplete_Cue");
	TArray<FString> Offerts;
	for (FString Ligne : Lignes)
	{
		Ligne.TrimStartAndEndInline();
		if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT("#")) || Ligne.StartsWith(TEXT(";")))
		{
			continue;
		}
		FString Cle, V;
		if (!Ligne.Split(TEXT("="), &Cle, &V))
		{
			continue;
		}
		Cle.TrimStartAndEndInline();
		V.TrimStartAndEndInline();
		auto Est = [&Cle](const TCHAR* Nom) { return Cle.Equals(Nom, ESearchCase::IgnoreCase); };
		if (Est(TEXT("Meuble"))) { MeuAjouter(R, V); }
		else if (Est(TEXT("Actif"))) { R.bActif = MeuOui(V); }
		else if (Est(TEXT("MaxMeubles"))) { R.MaxMeubles = FMath::Clamp(FCString::Atoi(*V), 1, 80); }
		else if (Est(TEXT("Revente"))) { R.PartRevente = FMath::Clamp(MeuNombre(V), 0.f, 1.f); }
		else if (Est(TEXT("Collision"))) { R.bCollision = MeuOui(V); }
		else if (Est(TEXT("Visites"))) { R.bVisites = MeuOui(V); }
		else if (Est(TEXT("SonAchat"))) { R.SonAchat = V; }
		else if (Est(TEXT("SonPose"))) { R.SonPose = V; }
		else if (Est(TEXT("Offerts"))) { V.ParseIntoArray(Offerts, TEXT(","), true); }
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Appartement] Ligne inconnue dans Meubles.txt : %s"), *Ligne);
		}
	}
	for (FString& O : Offerts)
	{
		O.TrimStartAndEndInline();
		const FName Id = IdMeuble(O);
		if (TrouverMeuble(Id))
		{
			R.Offerts.Add(Id);
		}
		else if (!O.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Appartement] Meubles.txt : meuble offert inconnu \"%s\""), *O);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Appartement] Meubles.txt lu : %d meubles au catalogue, %d offerts."), R.Catalogue.Num(), R.Offerts.Num());
}

// ===================================================================================
//  Construction des meubles poses (formes de base, comme le reste de l'appartement)
// ===================================================================================

void AAppartementJoueur::ConstruireMobilier(const TArray<FMeublePose>& Poses)
{
	if (!Mobilier || !bConstruit)
	{
		return;
	}
	TArray<USceneComponent*> Enfants;
	Mobilier->GetChildrenComponents(true, Enfants);
	for (USceneComponent* C : Enfants)
	{
		if (C)
		{
			C->DestroyComponent();
		}
	}
	const int32 Max = ReglagesMeubles().MaxMeubles;
	for (int32 i = 0; i < Poses.Num() && i < Max; ++i)
	{
		ConstruireMeuble(Poses[i], Mobilier);
	}
}

void AAppartementJoueur::ConstruireMeuble(const FMeublePose& Pose, USceneComponent* Parent)
{
	const FMeubleCatalogue* M = TrouverMeuble(Pose.Id);
	if (!M || !Parent)
	{
		return;
	}
	USceneComponent* P = NewObject<USceneComponent>(this);
	P->SetupAttachment(Parent);
	P->SetRelativeLocationAndRotation(FVector(Pose.X, Pose.Y, 0.f), FRotator(0.f, Pose.Yaw, 0.f));
	P->RegisterComponent();
	const bool bCollision = ReglagesMeubles().bCollision && !MeubleAuSol(Pose.Id);
	if (M->EstMaillage())
	{
		UStaticMesh* SM = Cast<UStaticMesh>(FSoftObjectPath(M->Forme).TryLoad());
		if (!SM)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Appartement] Meuble %s : maillage introuvable %s"), *M->Nom, *M->Forme);
			return;
		}
		const FBox B = SM->GetBoundingBox();
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(P);
		C->SetStaticMesh(SM);
		C->SetMobility(EComponentMobility::Movable);
		C->SetRelativeLocation(FVector(-B.GetCenter().X, -B.GetCenter().Y, -B.Min.Z)); // pose au sol, centre
		C->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (bCollision)
		{
			C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		}
		C->SetCanEverAffectNavigation(false);
		C->RegisterComponent();
		return;
	}
	ConstruireForme(M->Forme.ToUpper(), M->Couleur, P, bCollision);
}

void AAppartementJoueur::ConstruireForme(const FString& Forme, const FLinearColor& C, USceneComponent* P, bool bCol)
{
	const FLinearColor Bois(0.22f, 0.11f, 0.05f);
	const FLinearColor Noir(0.02f, 0.02f, 0.025f);
	const FLinearColor Blanc(0.92f, 0.92f, 0.90f);
	const FLinearColor Metal(0.55f, 0.56f, 0.60f);
	const FLinearColor Ecran(0.05f, 0.25f, 0.55f);
	const FLinearColor Clair = C * 1.35f;
	const FRotator Z0 = FRotator::ZeroRotator;
	// Raccourcis : cube / cylindre / sphere / cone, centre et taille en cm (repere du meuble, le devant vers +X)
	auto K = [&](const FVector& Centre, const FVector& Taille, const FLinearColor& Coul, bool bBloque = true, const FRotator& Rot = FRotator::ZeroRotator)
	{
		return Bloc(Cube, Centre, Taille, Coul, bCol && bBloque, Rot, P);
	};
	auto Cy = [&](const FVector& Centre, const FVector& Taille, const FLinearColor& Coul, bool bBloque = true)
	{
		return Bloc(Cylindre, Centre, Taille, Coul, bCol && bBloque, Z0, P);
	};
	auto Sp = [&](const FVector& Centre, const FVector& Taille, const FLinearColor& Coul)
	{
		return Bloc(Sphere, Centre, Taille, Coul, false, Z0, P);
	};
	auto Co = [&](const FVector& Centre, const FVector& Taille, const FLinearColor& Coul, bool bBloque = false)
	{
		return Bloc(Cone, Centre, Taille, Coul, bCol && bBloque, Z0, P);
	};
	auto Pieds = [&](float DX, float DY, float H, float E, const FLinearColor& Coul)
	{
		for (int32 sx = -1; sx <= 1; sx += 2)
		{
			for (int32 sy = -1; sy <= 1; sy += 2)
			{
				K(FVector(sx * DX, sy * DY, H * 0.5f), FVector(E, E, H), Coul, false);
			}
		}
	};

	if (Forme == TEXT("CANAPE") || Forme == TEXT("FAUTEUIL"))
	{
		const bool bCanape = Forme == TEXT("CANAPE");
		const float W = bCanape ? 210.f : 95.f;
		K(FVector(0.f, 0.f, 22.f), FVector(90.f, W, 34.f), C);                       // assise
		K(FVector(-35.f, 0.f, 58.f), FVector(20.f, W, 64.f), C);                     // dossier
		K(FVector(0.f, -W * 0.5f + 9.f, 40.f), FVector(90.f, 18.f, 46.f), Clair);    // accoudoirs
		K(FVector(0.f, W * 0.5f - 9.f, 40.f), FVector(90.f, 18.f, 46.f), Clair);
		const int32 NbCoussins = bCanape ? 2 : 1;
		const float LargeCoussin = (W - 40.f) / NbCoussins;
		for (int32 i = 0; i < NbCoussins; ++i)
		{
			const float Y = -W * 0.5f + 20.f + LargeCoussin * (i + 0.5f);
			K(FVector(8.f, Y, 45.f), FVector(64.f, LargeCoussin - 4.f, 12.f), Clair, false);
		}
		Pieds(38.f, W * 0.5f - 8.f, 6.f, 6.f, Noir);
	}
	else if (Forme == TEXT("POUF"))
	{
		Cy(FVector(0.f, 0.f, 20.f), FVector(60.f, 60.f, 40.f), C);
		Cy(FVector(0.f, 0.f, 41.f), FVector(56.f, 56.f, 3.f), Clair, false);
	}
	else if (Forme == TEXT("LIT"))
	{
		K(FVector(0.f, 0.f, 15.f), FVector(210.f, 165.f, 30.f), Bois);              // cadre
		K(FVector(3.f, 0.f, 40.f), FVector(200.f, 155.f, 20.f), Blanc);             // matelas
		K(FVector(35.f, 0.f, 52.f), FVector(135.f, 158.f, 6.f), C, false);          // couette
		K(FVector(-75.f, -38.f, 56.f), FVector(35.f, 62.f, 12.f), Blanc, false);    // oreillers
		K(FVector(-75.f, 38.f, 56.f), FVector(35.f, 62.f, 12.f), Blanc, false);
		K(FVector(-104.f, 0.f, 50.f), FVector(8.f, 165.f, 100.f), Bois);            // tete de lit
	}
	else if (Forme == TEXT("TABLE") || Forme == TEXT("TABLE_BASSE"))
	{
		const bool bBasse = Forme == TEXT("TABLE_BASSE");
		const FVector T = bBasse ? FVector(70.f, 120.f, 42.f) : FVector(100.f, 160.f, 76.f);
		K(FVector(0.f, 0.f, T.Z - 3.f), FVector(T.X, T.Y, 6.f), C);
		Pieds(T.X * 0.5f - 6.f, T.Y * 0.5f - 6.f, T.Z - 6.f, 6.f, C * 0.7f);
		if (bBasse)
		{
			K(FVector(0.f, 0.f, 10.f), FVector(T.X - 12.f, T.Y - 12.f, 3.f), C * 0.7f, false); // etagere
		}
	}
	else if (Forme == TEXT("CHAISE"))
	{
		K(FVector(0.f, 0.f, 45.f), FVector(45.f, 45.f, 5.f), C);
		Pieds(19.f, 19.f, 43.f, 4.f, C * 0.7f);
		K(FVector(-20.f, 0.f, 70.f), FVector(5.f, 45.f, 45.f), C);
	}
	else if (Forme == TEXT("LAMPE"))
	{
		Cy(FVector(0.f, 0.f, 2.f), FVector(35.f, 35.f, 4.f), Noir, false);
		Cy(FVector(0.f, 0.f, 82.f), FVector(4.f, 4.f, 160.f), Metal);
		Co(FVector(0.f, 0.f, 160.f), FVector(45.f, 45.f, 32.f), C);
		Lampe(FVector(0.f, 0.f, 150.f), 2500.f, FLinearColor(1.f, 0.85f, 0.6f), 550.f, P);
	}
	else if (Forme == TEXT("TELE"))
	{
		K(FVector(0.f, 0.f, 25.f), FVector(45.f, 170.f, 50.f), Bois);               // meuble TV
		K(FVector(-8.f, 0.f, 96.f), FVector(6.f, 150.f, 85.f), C);                  // cadre
		K(FVector(-4.f, 0.f, 96.f), FVector(2.f, 142.f, 77.f), Ecran, false);       // ecran
		K(FVector(-8.f, 0.f, 52.f), FVector(10.f, 30.f, 6.f), C, false);            // pied
	}
	else if (Forme == TEXT("BIBLIOTHEQUE"))
	{
		K(FVector(0.f, -58.f, 100.f), FVector(40.f, 4.f, 200.f), C);
		K(FVector(0.f, 58.f, 100.f), FVector(40.f, 4.f, 200.f), C);
		K(FVector(-18.f, 0.f, 100.f), FVector(4.f, 120.f, 200.f), C * 0.8f);
		const FLinearColor Livres[] = { FLinearColor(0.6f, 0.1f, 0.1f), FLinearColor(0.1f, 0.3f, 0.6f), FLinearColor(0.1f, 0.45f, 0.15f), FLinearColor(0.8f, 0.6f, 0.1f) };
		for (int32 e = 0; e < 5; ++e)
		{
			const float Z = 4.f + e * 48.f;
			K(FVector(0.f, 0.f, Z), FVector(40.f, 116.f, 4.f), C, e == 0);
			if (e < 4)
			{
				for (int32 l = 0; l < 6; ++l)
				{
					const float H = 28.f + ((l * 7 + e * 3) % 4) * 3.f;
					K(FVector(0.f, -45.f + l * 18.f, Z + 2.f + H * 0.5f), FVector(26.f, 14.f, H), Livres[(l + e) % 4], false);
				}
			}
		}
	}
	else if (Forme == TEXT("PLANTE"))
	{
		Cy(FVector(0.f, 0.f, 25.f), FVector(50.f, 50.f, 50.f), FLinearColor(0.75f, 0.35f, 0.15f));
		Sp(FVector(0.f, 0.f, 100.f), FVector(75.f, 75.f, 95.f), C);
		Sp(FVector(12.f, -10.f, 130.f), FVector(45.f, 45.f, 45.f), Clair);
	}
	else if (Forme == TEXT("TAPIS"))
	{
		K(FVector(0.f, 0.f, 1.5f), FVector(200.f, 300.f, 1.f), C, false);
		K(FVector(0.f, 0.f, 2.f), FVector(150.f, 250.f, 1.f), Clair, false);
	}
	else if (Forme == TEXT("FRIGO"))
	{
		K(FVector(0.f, 0.f, 92.f), FVector(70.f, 75.f, 184.f), C);
		K(FVector(36.f, 0.f, 120.f), FVector(1.f, 73.f, 2.f), Noir, false);
		K(FVector(37.f, 28.f, 150.f), FVector(4.f, 4.f, 40.f), Metal, false);
		K(FVector(37.f, 28.f, 70.f), FVector(4.f, 4.f, 50.f), Metal, false);
	}
	else if (Forme == TEXT("BUREAU"))
	{
		K(FVector(0.f, 0.f, 73.f), FVector(70.f, 140.f, 5.f), C);
		K(FVector(0.f, -65.f, 36.f), FVector(66.f, 6.f, 70.f), C * 0.7f);
		K(FVector(0.f, 65.f, 36.f), FVector(66.f, 6.f, 70.f), C * 0.7f);
		K(FVector(-20.f, 0.f, 105.f), FVector(4.f, 70.f, 42.f), Noir, false);      // ecran PC
		K(FVector(-18.f, 0.f, 105.f), FVector(1.f, 64.f, 36.f), Ecran, false);
		K(FVector(-20.f, 0.f, 80.f), FVector(10.f, 8.f, 10.f), Noir, false);
		K(FVector(12.f, 0.f, 77.f), FVector(16.f, 50.f, 2.f), Noir, false);        // clavier
		K(FVector(0.f, 55.f, 100.f), FVector(40.f, 18.f, 45.f), Noir, false);      // tour
	}
	else if (Forme == TEXT("ARCADE"))
	{
		K(FVector(0.f, 0.f, 60.f), FVector(70.f, 70.f, 120.f), C);
		K(FVector(-10.f, 0.f, 150.f), FVector(50.f, 70.f, 60.f), C);
		K(FVector(16.f, 0.f, 140.f), FVector(2.f, 56.f, 42.f), Ecran, false, FRotator(-15.f, 0.f, 0.f));
		K(FVector(-10.f, 0.f, 177.f), FVector(54.f, 72.f, 14.f), FLinearColor(1.f, 0.9f, 0.2f), false); // fronton
		K(FVector(30.f, 0.f, 112.f), FVector(28.f, 66.f, 6.f), Noir, false, FRotator(-10.f, 0.f, 0.f));  // commandes
		Sp(FVector(34.f, -15.f, 118.f), FVector(6.f, 6.f, 6.f), FLinearColor(1.f, 0.1f, 0.1f));
		Sp(FVector(34.f, 10.f, 118.f), FVector(5.f, 5.f, 5.f), FLinearColor(0.1f, 0.6f, 1.f));
		Sp(FVector(34.f, 20.f, 118.f), FVector(5.f, 5.f, 5.f), FLinearColor(0.1f, 1.f, 0.3f));
		Lampe(FVector(40.f, 0.f, 150.f), 600.f, C, 250.f, P);
	}
	else if (Forme == TEXT("JUKEBOX"))
	{
		K(FVector(0.f, 0.f, 60.f), FVector(60.f, 95.f, 120.f), C);
		Cy(FVector(0.f, 0.f, 120.f), FVector(60.f, 95.f, 60.f), Clair, false);
		K(FVector(31.f, 0.f, 75.f), FVector(1.f, 60.f, 50.f), FLinearColor(1.f, 0.7f, 0.2f), false);
		K(FVector(31.f, 0.f, 25.f), FVector(1.f, 70.f, 20.f), Noir, false);
		Lampe(FVector(45.f, 0.f, 100.f), 700.f, FLinearColor(1.f, 0.5f, 0.2f), 250.f, P);
	}
	else if (Forme == TEXT("BILLARD"))
	{
		K(FVector(0.f, 0.f, 65.f), FVector(140.f, 250.f, 30.f), Bois);
		K(FVector(0.f, 0.f, 80.5f), FVector(118.f, 228.f, 2.f), C, false);
		Pieds(55.f, 105.f, 50.f, 14.f, Bois);
		Sp(FVector(0.f, -40.f, 85.f), FVector(6.f, 6.f, 6.f), Blanc);
		Sp(FVector(10.f, 50.f, 85.f), FVector(6.f, 6.f, 6.f), FLinearColor(1.f, 0.8f, 0.f));
		Sp(FVector(-12.f, 56.f, 85.f), FVector(6.f, 6.f, 6.f), FLinearColor(0.8f, 0.05f, 0.05f));
		Sp(FVector(0.f, 62.f, 85.f), FVector(6.f, 6.f, 6.f), Noir);
	}
	else if (Forme == TEXT("AQUARIUM"))
	{
		K(FVector(0.f, 0.f, 35.f), FVector(55.f, 150.f, 70.f), Bois);
		K(FVector(0.f, 0.f, 102.f), FVector(50.f, 145.f, 64.f), C, false);
		K(FVector(0.f, 0.f, 72.f), FVector(48.f, 143.f, 4.f), FLinearColor(0.85f, 0.75f, 0.5f), false); // sable
		const FVector Poissons[] = { FVector(5.f, -40.f, 100.f), FVector(-8.f, 20.f, 115.f), FVector(10.f, 50.f, 90.f) };
		for (const FVector& V : Poissons)
		{
			Sp(V, FVector(14.f, 6.f, 8.f), FLinearColor(1.f, 0.45f, 0.05f));
		}
		K(FVector(0.f, 0.f, 136.f), FVector(55.f, 150.f, 4.f), Noir);
		Lampe(FVector(0.f, 0.f, 120.f), 500.f, FLinearColor(0.3f, 0.7f, 1.f), 250.f, P);
	}
	else if (Forme == TEXT("SAPIN"))
	{
		Cy(FVector(0.f, 0.f, 15.f), FVector(40.f, 40.f, 30.f), FLinearColor(0.6f, 0.1f, 0.1f));
		Cy(FVector(0.f, 0.f, 40.f), FVector(16.f, 16.f, 30.f), Bois);
		Co(FVector(0.f, 0.f, 90.f), FVector(130.f, 130.f, 80.f), C, true);
		Co(FVector(0.f, 0.f, 140.f), FVector(100.f, 100.f, 70.f), C);
		Co(FVector(0.f, 0.f, 185.f), FVector(70.f, 70.f, 60.f), C);
		Sp(FVector(0.f, 0.f, 222.f), FVector(16.f, 16.f, 16.f), FLinearColor(1.f, 0.85f, 0.1f));
		const FLinearColor Boules[] = { FLinearColor(1.f, 0.1f, 0.1f), FLinearColor(0.1f, 0.4f, 1.f), FLinearColor(1.f, 0.8f, 0.1f) };
		for (int32 b = 0; b < 9; ++b)
		{
			const float A = b * 2.4f;
			const float Z = 75.f + (b % 3) * 45.f;
			const float Rayon = 50.f - (b % 3) * 14.f;
			Sp(FVector(FMath::Cos(A) * Rayon, FMath::Sin(A) * Rayon, Z), FVector(9.f, 9.f, 9.f), Boules[b % 3]);
		}
		Lampe(FVector(40.f, 0.f, 120.f), 800.f, FLinearColor(1.f, 0.8f, 0.4f), 300.f, P);
	}
	else if (Forme == TEXT("STATUE"))
	{
		K(FVector(0.f, 0.f, 30.f), FVector(70.f, 70.f, 60.f), Noir);
		Cy(FVector(0.f, 0.f, 95.f), FVector(30.f, 40.f, 70.f), C, false);           // jambes
		Cy(FVector(0.f, 0.f, 150.f), FVector(36.f, 50.f, 50.f), C, false);          // torse
		Sp(FVector(0.f, 0.f, 192.f), FVector(28.f, 28.f, 32.f), C);                 // tete
		Cy(FVector(0.f, -32.f, 175.f), FVector(12.f, 12.f, 60.f), C, false);        // bras leve
		Sp(FVector(0.f, -32.f, 210.f), FVector(16.f, 16.f, 16.f), C);
		Lampe(FVector(60.f, 0.f, 120.f), 1200.f, FLinearColor(1.f, 0.8f, 0.4f), 300.f, P);
	}
	else if (Forme == TEXT("PUNCHING_BALL"))
	{
		Cy(FVector(0.f, 0.f, 3.f), FVector(60.f, 60.f, 6.f), Noir);
		Cy(FVector(0.f, -30.f, 100.f), FVector(6.f, 6.f, 200.f), Metal);
		K(FVector(0.f, -15.f, 198.f), FVector(6.f, 36.f, 6.f), Metal, false);
		Cy(FVector(0.f, 0.f, 135.f), FVector(40.f, 40.f, 100.f), C);
	}
	else if (Forme == TEXT("ENCEINTE"))
	{
		K(FVector(0.f, 0.f, 57.f), FVector(45.f, 45.f, 114.f), Noir);
		Bloc(Cylindre, FVector(23.f, 0.f, 80.f), FVector(30.f, 30.f, 2.f), C, false, FRotator(90.f, 0.f, 0.f), P); // haut-parleur
		Bloc(Cylindre, FVector(23.f, 0.f, 30.f), FVector(20.f, 20.f, 2.f), C, false, FRotator(90.f, 0.f, 0.f), P);
	}
	else if (Forme == TEXT("NEON"))
	{
		K(FVector(0.f, 0.f, 4.f), FVector(25.f, 160.f, 8.f), Noir);
		K(FVector(-5.f, -75.f, 80.f), FVector(4.f, 4.f, 150.f), Metal, false);
		K(FVector(-5.f, 75.f, 80.f), FVector(4.f, 4.f, 150.f), Metal, false);
		K(FVector(-5.f, 0.f, 120.f), FVector(4.f, 230.f, 75.f), Noir, false);
		Texte(TEXT("CHELLES 3D"), FVector(0.f, 0.f, 120.f), 0.f, 46.f, C.ToFColor(true), P);
		Lampe(FVector(40.f, 0.f, 120.f), 1500.f, C, 400.f, P);
	}
	else if (Forme == TEXT("BAR"))
	{
		K(FVector(0.f, 0.f, 52.f), FVector(55.f, 200.f, 104.f), C);
		K(FVector(4.f, 0.f, 108.f), FVector(65.f, 205.f, 6.f), Bois);
		const FLinearColor Bouteilles[] = { FLinearColor(0.1f, 0.4f, 0.1f), FLinearColor(0.5f, 0.2f, 0.05f), FLinearColor(0.7f, 0.7f, 0.8f) };
		for (int32 b = 0; b < 5; ++b)
		{
			Cy(FVector(-10.f, -70.f + b * 35.f, 125.f), FVector(7.f, 7.f, 28.f), Bouteilles[b % 3], false);
		}
	}
	else if (Forme == TEXT("CHEMINEE"))
	{
		K(FVector(0.f, 0.f, 60.f), FVector(60.f, 160.f, 120.f), C);
		K(FVector(25.f, 0.f, 45.f), FVector(12.f, 90.f, 70.f), Noir, false);
		Sp(FVector(25.f, 0.f, 30.f), FVector(30.f, 60.f, 35.f), FLinearColor(1.f, 0.35f, 0.02f));
		Sp(FVector(25.f, 0.f, 40.f), FVector(18.f, 30.f, 30.f), FLinearColor(1.f, 0.8f, 0.1f));
		K(FVector(8.f, 0.f, 123.f), FVector(76.f, 170.f, 6.f), Bois);
		Lampe(FVector(60.f, 0.f, 40.f), 2000.f, FLinearColor(1.f, 0.45f, 0.1f), 450.f, P);
	}
	else if (Forme == TEXT("CONSOLE_JEU"))
	{
		K(FVector(0.f, 0.f, 22.f), FVector(55.f, 120.f, 44.f), Noir);
		K(FVector(-6.f, 0.f, 90.f), FVector(5.f, 110.f, 65.f), Noir, false);
		K(FVector(-3.f, 0.f, 90.f), FVector(2.f, 104.f, 59.f), C, false);
		K(FVector(10.f, -30.f, 48.f), FVector(30.f, 7.f, 6.f), Blanc, false);       // console
		K(FVector(15.f, 25.f, 46.f), FVector(10.f, 16.f, 3.f), Noir, false);        // manette
	}
	else
	{
		K(FVector(0.f, 0.f, 50.f), FVector(60.f, 60.f, 100.f), C); // forme inconnue : une caisse
	}
}

// ===================================================================================
//  Envoi au serveur (pour les visiteurs), meubles gagnes
// ===================================================================================

void AAppartementJoueur::EnvoyerMeubles()
{
	if (!EstLocal() || !Sauvegarde)
	{
		return;
	}
	TArray<uint8> Rangs;
	for (int32 t = 0; t < NombreTrophees; ++t)
	{
		Rangs.Add(uint8(FMath::Clamp(Rang(t), 0, 3)));
	}
	ServeurMeubles(Sauvegarde->MeublesPoses, !Sauvegarde->bPorteFermee, Rangs);
}

void AAppartementJoueur::ServeurMeubles_Implementation(const TArray<FMeublePose>& Poses, bool bOuverte, const TArray<uint8>& Rangs)
{
	TArray<FMeublePose> Propres = Poses;
	Propres.SetNum(FMath::Min(Propres.Num(), ReglagesMeubles().MaxMeubles));
	for (FMeublePose& P : Propres)
	{
		// Un client trafique ne pose pas de meuble hors de la piece
		P.X = FMath::Clamp(P.X, -Longueur * 0.5f, DebutGarage);
		P.Y = FMath::Clamp(P.Y, -Largeur * 0.5f, Largeur * 0.5f);
	}
	MeublesVus = Propres;
	RangsVus = Rangs;
	RangsVus.SetNum(NombreTrophees);
	const bool bFermeture = bPorteOuverte && !bOuverte;
	bPorteOuverte = bOuverte;
	if (!EstLocal())
	{
		ConstruireMobilier(MeublesVus); // serveur : collisions des meubles pour les visiteurs
	}
	if (bFermeture)
	{
		// Porte fermee : les amis en visite rentrent chez eux
		for (TActorIterator<AAppartementJoueur> It(GetWorld()); It; ++It)
		{
			if (It->VisiteChez == Numero && *It != this)
			{
				It->FinVisiteServeur(FinChezMoi);
			}
		}
	}
	ForceNetUpdate();
}

void AAppartementJoueur::VerifierMeublesGagnes(bool bMessage)
{
	if (!Sauvegarde)
	{
		return;
	}
	bool bChange = false;
	for (const FMeubleCatalogue& M : ReglagesMeubles().Catalogue)
	{
		if (!M.EstAGagner() || M.bCadeau || Sauvegarde->MeublesGagnes.Contains(M.Id))
		{
			continue;
		}
		const bool bGagne = (M.Trophee >= 0 && Rang(M.Trophee) >= M.RangVoulu) || (M.Visites > 0 && Sauvegarde->Visites >= M.Visites);
		if (!bGagne)
		{
			continue;
		}
		Sauvegarde->MeublesGagnes.Add(M.Id);
		Sauvegarde->MeublesStock.Add(M.Id);
		bChange = true;
		if (bMessage)
		{
			Message(FString::Printf(TEXT("MEUBLE GAGNÉ : %s ! Pose-le avec la dalle DECORER de ton appartement."), *M.Nom));
			Son(ReglagesAppartement().SonTrophee);
		}
	}
	if (bChange)
	{
		EcrireSauvegarde();
	}
}

FString AAppartementJoueur::DonnerMeuble(const FString& NomOuHasard, const FString& Raison)
{
	if (!Sauvegarde)
	{
		ChargerSauvegarde();
	}
	if (!Sauvegarde)
	{
		return FString();
	}
	const FMeubleCatalogue* M = nullptr;
	const TArray<FMeubleCatalogue>& Cat = ReglagesMeubles().Catalogue;
	if (NomOuHasard.IsEmpty() || NomOuHasard.Equals(TEXT("Hasard"), ESearchCase::IgnoreCase))
	{
		// Au hasard : un meuble a acheter ou un cadeau, de preference un qu'on n'a pas encore
		TArray<const FMeubleCatalogue*> Choix, Nouveaux;
		for (const FMeubleCatalogue& C : Cat)
		{
			if (C.bCadeau || !C.EstAGagner())
			{
				Choix.Add(&C);
				const bool bDeja = EnStock(C.Id) > 0 || Sauvegarde->MeublesPoses.ContainsByPredicate([&C](const FMeublePose& P) { return P.Id == C.Id; });
				if (!bDeja)
				{
					Nouveaux.Add(&C);
				}
			}
		}
		const TArray<const FMeubleCatalogue*>& Liste = Nouveaux.Num() > 0 ? Nouveaux : Choix;
		if (Liste.Num() > 0)
		{
			M = Liste[FMath::RandRange(0, Liste.Num() - 1)];
		}
	}
	else
	{
		M = TrouverMeuble(IdMeuble(NomOuHasard));
		if (!M)
		{
			// Par la forme (ARCADE, LIT...)
			M = Cat.FindByPredicate([&NomOuHasard](const FMeubleCatalogue& C) { return C.Forme.Equals(NomOuHasard, ESearchCase::IgnoreCase); });
		}
	}
	if (!M)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Appartement] Meuble inconnu : %s"), *NomOuHasard);
		return FString();
	}
	Sauvegarde->MeublesStock.Add(M->Id);
	if (M->bCadeau && !Sauvegarde->MeublesGagnes.Contains(M->Id))
	{
		Sauvegarde->MeublesGagnes.Add(M->Id);
	}
	EcrireSauvegarde();
	Message(FString::Printf(TEXT("%s : %s pour ton appartement ! (dalle DECORER pour le poser)"), Raison.IsEmpty() ? TEXT("CADEAU") : *Raison, *M->Nom));
	Son(ReglagesMeubles().SonAchat);
	return M->Nom;
}

int32 AAppartementJoueur::EnStock(FName Id) const
{
	if (!Sauvegarde)
	{
		return 0;
	}
	int32 N = 0;
	for (const FName& S : Sauvegarde->MeublesStock)
	{
		N += S == Id ? 1 : 0;
	}
	return N;
}

// ===================================================================================
//  Pose sur le plan
// ===================================================================================

namespace
{
	/** Boite au sol (repere de l'appartement) d'un meuble tourne. */
	FBox2D BoiteMeuble(FName Id, float X, float Y, float Yaw)
	{
		const FVector T = TailleMeuble(Id);
		const float A = FMath::DegreesToRadians(Yaw);
		const float C = FMath::Abs(FMath::Cos(A));
		const float S = FMath::Abs(FMath::Sin(A));
		const float EX = 0.5f * (C * T.X + S * T.Y);
		const float EY = 0.5f * (S * T.X + C * T.Y);
		return FBox2D(FVector2D(X - EX, Y - EY), FVector2D(X + EX, Y + EY));
	}

	bool Chevauche(const FBox2D& A, const FBox2D& B, float Marge)
	{
		return A.Min.X < B.Max.X - Marge && A.Max.X > B.Min.X + Marge && A.Min.Y < B.Max.Y - Marge && A.Max.Y > B.Min.Y + Marge;
	}
}

bool AAppartementJoueur::PlaceLibre(FName Id, float X, float Y, float Yaw, int32 Ignorer, FString* Raison) const
{
	auto Non = [Raison](const TCHAR* Pourquoi)
	{
		if (Raison)
		{
			*Raison = Pourquoi;
		}
		return false;
	};
	const FBox2D B = BoiteMeuble(Id, X, Y, Yaw);
	const float L2 = Longueur * 0.5f;
	const float W2 = Largeur * 0.5f;
	// Dans le salon (pas dans le garage, pas dans les murs)
	if (B.Min.X < -L2 + 15.f || B.Max.X > DebutGarage - 15.f || B.Min.Y < -W2 + 15.f || B.Max.Y > W2 - 15.f)
	{
		return Non(TEXT("Trop près d'un mur ou du garage"));
	}
	const bool bSol = MeubleAuSol(Id);
	if (!bSol)
	{
		// Les dalles lumineuses, l'arrivee, la garde-robe et la vitrine des trophees restent libres
		for (const FDalle& D : Dalles)
		{
			const FBox2D Z(D.Centre - D.Taille * 0.5f - FVector2D(20.f, 20.f), D.Centre + D.Taille * 0.5f + FVector2D(20.f, 20.f));
			if (Chevauche(B, Z, 0.f))
			{
				return Non(TEXT("Pas sur une dalle lumineuse"));
			}
		}
		const FBox2D ZoneEntree(FVector2D(ArriveeX - 110.f, ArriveeY - 110.f), FVector2D(ArriveeX + 110.f, ArriveeY + 110.f));
		if (Chevauche(B, ZoneEntree, 0.f))
		{
			return Non(TEXT("Pas devant la porte d'entrée"));
		}
		const FBox2D GardeRobe(FVector2D(-1060.f, -W2), FVector2D(260.f, -W2 + 285.f));
		const FBox2D Trophees(FVector2D(-1060.f, W2 - 250.f), FVector2D(260.f, W2));
		if (Chevauche(B, GardeRobe, 0.f) || Chevauche(B, Trophees, 0.f))
		{
			return Non(TEXT("Pas devant la garde-robe ni les trophées"));
		}
		const FVector2D Plantes[] = { FVector2D(-L2 + 70.f, -W2 + 70.f), FVector2D(-L2 + 70.f, W2 - 70.f), FVector2D(DebutGarage - 120.f, -W2 + 70.f), FVector2D(DebutGarage - 120.f, W2 - 70.f) };
		for (const FVector2D& Pl : Plantes)
		{
			if (Chevauche(B, FBox2D(Pl - FVector2D(45.f, 45.f), Pl + FVector2D(45.f, 45.f)), 0.f))
			{
				return Non(TEXT("Une plante est déjà là"));
			}
		}
	}
	if (Sauvegarde)
	{
		for (int32 i = 0; i < Sauvegarde->MeublesPoses.Num(); ++i)
		{
			const FMeublePose& P = Sauvegarde->MeublesPoses[i];
			if (i == Ignorer || bSol || MeubleAuSol(P.Id))
			{
				continue; // on peut poser sur un tapis
			}
			if (Chevauche(B, BoiteMeuble(P.Id, P.X, P.Y, P.Yaw), 2.f))
			{
				return Non(TEXT("Un autre meuble est déjà là"));
			}
		}
	}
	return true;
}

bool AAppartementJoueur::PoserMeuble(FName Id, float X, float Y, float Yaw)
{
	if (!Sauvegarde || EnStock(Id) <= 0)
	{
		return false;
	}
	if (Sauvegarde->MeublesPoses.Num() >= ReglagesMeubles().MaxMeubles)
	{
		MessageDeco(FString::Printf(TEXT("Maximum %d meubles posés : range-en un d'abord."), ReglagesMeubles().MaxMeubles), FLinearColor(1.f, 0.3f, 0.3f));
		return false;
	}
	FString Raison;
	if (!PlaceLibre(Id, X, Y, Yaw, INDEX_NONE, &Raison))
	{
		MessageDeco(Raison, FLinearColor(1.f, 0.3f, 0.3f));
		return false;
	}
	Sauvegarde->MeublesStock.RemoveSingle(Id);
	FMeublePose P;
	P.Id = Id;
	P.X = X;
	P.Y = Y;
	P.Yaw = FRotator::NormalizeAxis(Yaw);
	Sauvegarde->MeublesPoses.Add(P);
	MeubleChoisi = Sauvegarde->MeublesPoses.Num() - 1;
	const FMeubleCatalogue* M = TrouverMeuble(Id);
	MessageDeco(FString::Printf(TEXT("%s posé ! (clique dessus pour le déplacer)"), M ? *M->Nom : TEXT("Meuble")), FLinearColor(0.3f, 1.f, 0.4f));
	Son(ReglagesMeubles().SonPose);
	ApresChangement();
	return true;
}

bool AAppartementJoueur::DeplacerMeuble(int32 Index, float X, float Y, float Yaw)
{
	if (!Sauvegarde || !Sauvegarde->MeublesPoses.IsValidIndex(Index))
	{
		return false;
	}
	FMeublePose& P = Sauvegarde->MeublesPoses[Index];
	FString Raison;
	if (!PlaceLibre(P.Id, X, Y, Yaw, Index, &Raison))
	{
		MessageDeco(Raison, FLinearColor(1.f, 0.3f, 0.3f));
		return false;
	}
	P.X = X;
	P.Y = Y;
	P.Yaw = FRotator::NormalizeAxis(Yaw);
	ApresChangement();
	return true;
}

void AAppartementJoueur::RangerMeuble(int32 Index)
{
	if (!Sauvegarde || !Sauvegarde->MeublesPoses.IsValidIndex(Index))
	{
		return;
	}
	const FName Id = Sauvegarde->MeublesPoses[Index].Id;
	Sauvegarde->MeublesPoses.RemoveAt(Index);
	Sauvegarde->MeublesStock.Add(Id);
	MeubleChoisi = INDEX_NONE;
	const FMeubleCatalogue* M = TrouverMeuble(Id);
	MessageDeco(FString::Printf(TEXT("%s rangé dans tes cartons."), M ? *M->Nom : TEXT("Meuble")), FLinearColor(0.9f, 0.9f, 0.9f));
	ApresChangement();
}

void AAppartementJoueur::AcheterMeuble(FName Id)
{
	const FMeubleCatalogue* M = TrouverMeuble(Id);
	if (!M || !Sauvegarde || M->EstAGagner())
	{
		return;
	}
	if (EnStock(Id) >= 20)
	{
		MessageDeco(TEXT("Tu en as déjà 20 dans tes cartons !"), FLinearColor(1.f, 0.3f, 0.3f));
		return;
	}
	const int32 Avant = PiecesJoueur();
	if (Avant < 0)
	{
		MessageDeco(TEXT("Les PIÈCES ne sont pas installées (Tools\\Commerces\\INSTALLER_COMMERCES.bat)."), FLinearColor(1.f, 0.3f, 0.3f));
		return;
	}
	if (Avant < M->Prix)
	{
		MessageDeco(FString::Printf(TEXT("Pas assez de pièces : il en faut %d (tu en as %d)."), M->Prix, Avant), FLinearColor(1.f, 0.3f, 0.3f));
		return;
	}
	if (M->Prix > 0 && !PayerPieces(M->Prix))
	{
		MessageDeco(TEXT("Achat impossible pour le moment."), FLinearColor(1.f, 0.3f, 0.3f));
		return;
	}
	Sauvegarde->MeublesStock.Add(Id);
	EcrireSauvegarde();
	MeubleEnMain = Id; // directement en main : il n'y a plus qu'a cliquer sur le plan
	YawEnMain = 0.f;
	MeubleChoisi = INDEX_NONE;
	MessageDeco(FString::Printf(TEXT("%s acheté ! Clique sur le plan pour le poser."), *M->Nom), FLinearColor(0.3f, 1.f, 0.4f));
	Son(ReglagesMeubles().SonAchat);
}

void AAppartementJoueur::VendreMeuble(FName Id)
{
	const FMeubleCatalogue* M = TrouverMeuble(Id);
	if (!M || !Sauvegarde || EnStock(Id) <= 0)
	{
		return;
	}
	const int32 Rendu = FMath::FloorToInt(M->Prix * ReglagesMeubles().PartRevente);
	if (Rendu > 0 && PiecesJoueur() < 0)
	{
		MessageDeco(TEXT("Les PIÈCES ne sont pas installées : revente impossible."), FLinearColor(1.f, 0.3f, 0.3f));
		return;
	}
	Sauvegarde->MeublesStock.RemoveSingle(Id);
	if (MeubleEnMain == Id && EnStock(Id) <= 0)
	{
		MeubleEnMain = NAME_None;
	}
	if (Rendu > 0 && GEngine)
	{
		GEngine->Exec(GetWorld(), *FString::Printf(TEXT("Chelles.Commerces Pieces %d"), Rendu));
	}
	EcrireSauvegarde();
	MessageDeco(FString::Printf(TEXT("%s revendu : +%d pièces."), *M->Nom, Rendu), FLinearColor(1.f, 0.85f, 0.3f));
}

void AAppartementJoueur::ChangerPorte()
{
	if (!Sauvegarde)
	{
		return;
	}
	Sauvegarde->bPorteFermee = !Sauvegarde->bPorteFermee;
	MessageDeco(Sauvegarde->bPorteFermee ? TEXT("Porte FERMÉE : personne ne peut venir chez toi.")
		: TEXT("Porte OUVERTE : les autres joueurs peuvent venir visiter."), FLinearColor(1.f, 0.7f, 0.2f));
	EcrireSauvegarde();
	EnvoyerMeubles();
}

void AAppartementJoueur::ApresChangement()
{
	if (!Sauvegarde)
	{
		return;
	}
	ConstruireMobilier(Sauvegarde->MeublesPoses);
	EcrireSauvegarde();
	EnvoyerMeubles();
}

void AAppartementJoueur::MessageDeco(const FString& Texte, const FLinearColor& Couleur)
{
	TexteMsgDeco = Texte;
	CouleurMsgDeco = Couleur;
	if (!FenetreDeco.IsValid())
	{
		Message(Texte);
	}
}

// ===================================================================================
//  Pieces (plugin ChellesCommerces, lu par son nom : aucun lien entre les plugins)
// ===================================================================================

int32 AAppartementJoueur::PiecesJoueur() const
{
	UWorld* Monde = GetWorld();
	UClass* Classe = FindObject<UClass>(ANY_PACKAGE, TEXT("CommercesChelles"));
	if (!Monde || !Classe)
	{
		return -1;
	}
	for (TActorIterator<AActor> It(Monde, Classe); It; ++It)
	{
		FObjectPropertyBase* P = FindFProperty<FObjectPropertyBase>(It->GetClass(), TEXT("Sauvegarde"));
		UObject* Sauv = P ? P->GetObjectPropertyValue_InContainer(*It) : nullptr;
		FIntProperty* N = Sauv ? FindFProperty<FIntProperty>(Sauv->GetClass(), TEXT("Pieces")) : nullptr;
		return N ? N->GetPropertyValue_InContainer(Sauv) : -1;
	}
	return -1;
}

bool AAppartementJoueur::PayerPieces(int32 Prix)
{
	const int32 Avant = PiecesJoueur();
	if (Avant < Prix || !GEngine)
	{
		return false;
	}
	// La commande console du plugin Commerces retire les pieces ET les sauvegarde
	GEngine->Exec(GetWorld(), *FString::Printf(TEXT("Chelles.Commerces Pieces %d"), -Prix));
	return PiecesJoueur() == Avant - Prix;
}

FString AAppartementJoueur::ResumeMeubles() const
{
	if (!Sauvegarde)
	{
		return FString();
	}
	FString S = FString::Printf(TEXT(" Meubles : %d poses, %d en cartons, porte %s, %d visiteur(s) ici, %d pieces."),
		Sauvegarde->MeublesPoses.Num(), Sauvegarde->MeublesStock.Num(), Sauvegarde->bPorteFermee ? TEXT("fermee") : TEXT("ouverte"),
		Visiteurs.Num(), PiecesJoueur());
	for (const FMeublePose& P : Sauvegarde->MeublesPoses)
	{
		S += FString::Printf(TEXT("\n  meuble %s en (%.0f, %.0f) %.0f deg"), *P.Id.ToString(), P.X, P.Y, P.Yaw);
	}
	return S;
}
