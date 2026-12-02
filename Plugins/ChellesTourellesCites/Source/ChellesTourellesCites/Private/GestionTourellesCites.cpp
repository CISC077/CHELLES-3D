// CHELLES 3D - Tourelles des cites : gestionnaire (trouve les grandes cites, pose les tourelles, tirs du joueur, reseau)
#include "TourellesCites.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"

namespace
{
	const float SansSol = -1.0e9f;

	UObject* CitesLireObjet(UObject* Objet, FName Nom)
	{
		FObjectPropertyBase* P = Objet ? FindFProperty<FObjectPropertyBase>(Objet->GetClass(), Nom) : nullptr;
		return P ? P->GetObjectPropertyValue_InContainer(Objet) : nullptr;
	}

	bool CitesLireEntier(UObject* Objet, FName Nom, int64& Valeur)
	{
		FNumericProperty* P = Objet ? FindFProperty<FNumericProperty>(Objet->GetClass(), Nom) : nullptr;
		if (!P)
		{
			return false;
		}
		const void* Adresse = P->ContainerPtrToValuePtr<void>(Objet);
		Valeur = P->IsFloatingPoint() ? int64(P->GetFloatingPointPropertyValue(Adresse)) : P->GetSignedIntPropertyValue(Adresse);
		return true;
	}

	bool CitesLireBool(UObject* Objet, FName Nom, bool& Valeur)
	{
		FBoolProperty* P = Objet ? FindFProperty<FBoolProperty>(Objet->GetClass(), Nom) : nullptr;
		if (!P)
		{
			return false;
		}
		Valeur = P->GetPropertyValue_InContainer(Objet);
		return true;
	}

	/** Union-find tout simple pour regrouper les cases. */
	int32 CitesRacine(TArray<int32>& Parent, int32 i)
	{
		while (Parent[i] != i)
		{
			Parent[i] = Parent[Parent[i]];
			i = Parent[i];
		}
		return i;
	}

	void CitesUnir(TArray<int32>& Parent, int32 A, int32 B)
	{
		A = CitesRacine(Parent, A);
		B = CitesRacine(Parent, B);
		if (A != B)
		{
			Parent[B] = A;
		}
	}

	/** Une grande cite trouvee. */
	struct FCiteTrouvee
	{
		TArray<int32> Cases;
		FVector2D Centre = FVector2D::ZeroVector;
		float Surface = 0.f;
		float HauteurMax = 0.f;
		int32 Immeubles = 0;
		int32 Racine = INDEX_NONE;
	};
}

// =====================================================================================================
// Relais reseau
// =====================================================================================================

ARelaisTourellesCites::ARelaisTourellesCites()
{
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	NetUpdateFrequency = 1.f;
	SetReplicatingMovement(false);
	SetActorHiddenInGame(true);
	PrimaryActorTick.bCanEverTick = false;
}

void ARelaisTourellesCites::ServeurCoup_Implementation(ATourelleCite* Tourelle, FVector_NetQuantize Point)
{
	// Anti-abus : 15 coups par seconde au maximum par joueur
	UWorld* W = GetWorld();
	const float Maintenant = W ? W->GetTimeSeconds() : 0.f;
	if (Maintenant - DebutSeconde > 1.f)
	{
		DebutSeconde = Maintenant;
		CoupsSeconde = 0;
	}
	if (++CoupsSeconde > 15 || !W)
	{
		return;
	}
	for (TActorIterator<AGestionTourellesCites> It(W); It; ++It)
	{
		It->CoupRecuServeur(this, Tourelle, Point);
		return;
	}
}

// =====================================================================================================
// Gestionnaire
// =====================================================================================================

AGestionTourellesCites::AGestionTourellesCites()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetActorHiddenInGame(true);
}

void AGestionTourellesCites::BeginPlay()
{
	Super::BeginPlay();
	RelireReglagesTourellesCites();
	DebutAttente = GetWorld()->GetTimeSeconds();
	Etape = GetNetMode() == NM_Client ? EEtapeTourellesCites::Fini : EEtapeTourellesCites::Attente; // les clients recoivent les tourelles du serveur
}

FString AGestionTourellesCites::NomCarte() const
{
	return GetWorld() ? UWorld::RemovePIEPrefix(GetWorld()->GetMapName()) : FString();
}

FString AGestionTourellesCites::CheminCache() const
{
	return FPaths::Combine(DossierTourellesCites(), TEXT("Places_automatiques.txt"));
}

void AGestionTourellesCites::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float Maintenant = W->GetTimeSeconds();

	if (GetNetMode() != NM_Client && Maintenant >= ProchainRelais)
	{
		ProchainRelais = Maintenant + 1.f;
		GererRelais();
	}
	if (Maintenant >= ProchainEntretien)
	{
		ProchainEntretien = Maintenant + 2.f;
		Entretenir();
	}
	if (GetNetMode() != NM_DedicatedServer && ReglagesTourellesCites().bActif)
	{
		SuivreTirLocal();
	}

	switch (Etape)
	{
	case EEtapeTourellesCites::Attente:
		// On laisse 4 s au decor pour finir de charger
		if (Maintenant - DebutAttente >= 4.f)
		{
			LancerRecherche();
		}
		break;
	case EEtapeTourellesCites::Balayage:
	{
		// Quelques centaines de sondages par image : pas de gros a-coup au demarrage
		const int32 Total = NX * NY;
		const int32 Fin = FMath::Min(Total, Prochaine + 900);
		for (; Prochaine < Fin; ++Prochaine)
		{
			const int32 IX = Prochaine % NX;
			const int32 IY = Prochaine / NX;
			Hauteurs[Prochaine] = Sonder(Zone.Min.X + (IX + 0.5f) * Case, Zone.Min.Y + (IY + 0.5f) * Case);
		}
		if (Prochaine >= Total)
		{
			Analyser();
			Etape = EEtapeTourellesCites::Fini;
		}
		break;
	}
	default:
		break;
	}
}

void AGestionTourellesCites::LancerRecherche()
{
	const FReglagesTourellesCites& R = ReglagesTourellesCites();
	Etape = EEtapeTourellesCites::Fini;
	if (!R.bActif)
	{
		UE_LOG(LogTemp, Log, TEXT("[TourellesCites] Desactivees (Actif=Non)."));
		return;
	}
	TArray<FPlaceTourelleCite> Auto;
	if (!R.bAuto || R.MaxCites <= 0)
	{
		Poser(Auto);
		return;
	}
	if (LireCache(Auto))
	{
		UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %d places reprises de Places_automatiques.txt"), Auto.Num());
		Poser(Auto);
		return;
	}
	if (!CalculerZone())
	{
		UE_LOG(LogTemp, Warning, TEXT("[TourellesCites] Zone de recherche introuvable : seules les places ecrites a la main sont posees."));
		Poser(Auto);
		return;
	}
	Prochaine = 0;
	Etape = EEtapeTourellesCites::Balayage;
	UE_LOG(LogTemp, Log, TEXT("[TourellesCites] Recherche des grandes cites : %d x %d cases de %.0f m (une seule fois, puis garde dans Places_automatiques.txt)"),
		NX, NY, Case / 100.f);
}

// -----------------------------------------------------------------------------------------------------
// Recherche des grandes cites
// -----------------------------------------------------------------------------------------------------

bool AGestionTourellesCites::CalculerZone()
{
	UWorld* W = GetWorld();
	const FReglagesTourellesCites& R = ReglagesTourellesCites();
	FBox Boite(ForceInit);
	for (TActorIterator<ANavMeshBoundsVolume> It(W); It; ++It)
	{
		Boite += It->GetComponentsBoundingBox(true);
	}
	FVector Depart = FVector::ZeroVector;
	bool bDepart = false;
	for (TActorIterator<APlayerStart> It(W); It; ++It)
	{
		Depart = It->GetActorLocation();
		bDepart = true;
		break;
	}
	const FVector Rayon(R.RayonRecherche, R.RayonRecherche, 50000.f);
	if (!Boite.IsValid)
	{
		if (!bDepart)
		{
			return false;
		}
		Boite = FBox(Depart - Rayon, Depart + Rayon);
	}
	else if (bDepart)
	{
		// Une NavMesh immense : on reste quand meme dans le rayon de recherche
		Boite = Boite.Overlap(FBox(Depart - Rayon, Depart + Rayon));
		if (!Boite.IsValid)
		{
			Boite = FBox(Depart - Rayon, Depart + Rayon);
		}
	}
	Zone = Boite;
	Case = R.TailleCase;
	const FVector Taille = Zone.GetSize();
	NX = FMath::Max(1, FMath::CeilToInt(Taille.X / Case));
	NY = FMath::Max(1, FMath::CeilToInt(Taille.Y / Case));
	while ((int64)NX * (int64)NY > 300000)
	{
		Case *= 1.25f;
		NX = FMath::Max(1, FMath::CeilToInt(Taille.X / Case));
		NY = FMath::Max(1, FMath::CeilToInt(Taille.Y / Case));
	}
	Hauteurs.Init(SansSol, NX * NY);
	return true;
}

bool AGestionTourellesCites::AIgnorer(const FHitResult& Impact) const
{
	const UPrimitiveComponent* C = Impact.GetComponent();
	if (C && C->IsA(UInstancedStaticMeshComponent::StaticClass()))
	{
		return true; // arbres, buissons (Foliage) : jamais des immeubles
	}
	const AActor* A = Impact.GetActor();
	if (!A)
	{
		return false;
	}
	if (A->IsA(ATourelleCite::StaticClass()) || A->IsA(APawn::StaticClass()))
	{
		return true;
	}
	const FString NomActeur = A->GetName();
	const FString NomComposant = C ? C->GetName() : FString();
	const FString NomModele = C ? C->GetDetailedInfo() : FString();
	for (const FString& Mot : ReglagesTourellesCites().NomsIgnores)
	{
		if (NomActeur.Contains(Mot) || NomComposant.Contains(Mot) || NomModele.Contains(Mot))
		{
			return true;
		}
	}
	return false;
}

float AGestionTourellesCites::Sonder(float X, float Y) const
{
	UWorld* W = GetWorld();
	const FVector Haut(X, Y, Zone.Max.Z + 3000.f);
	const FVector Bas(X, Y, Zone.Min.Z - 3000.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SondageCites), true);
	const FCollisionObjectQueryParams Types(ECC_WorldStatic);
	for (int32 Essai = 0; Essai < 4; ++Essai)
	{
		FHitResult Impact;
		if (!W->LineTraceSingleByObjectType(Impact, Haut, Bas, Types, Params))
		{
			return SansSol;
		}
		if (AIgnorer(Impact) && Impact.GetComponent())
		{
			Params.AddIgnoredComponent(Impact.GetComponent());
			continue;
		}
		return Impact.ImpactPoint.Z;
	}
	return SansSol;
}

void AGestionTourellesCites::Analyser()
{
	const FReglagesTourellesCites& R = ReglagesTourellesCites();
	UWorld* W = GetWorld();
	const int32 Total = NX * NY;
	auto Indice = [this](int32 IX, int32 IY) { return IY * NX + IX; };

	// 1) Le sol autour de chaque case = le point le plus bas a 45 m a la ronde (rues, pelouses entre les immeubles)
	const int32 Fenetre = FMath::Max(2, FMath::CeilToInt(4500.f / Case));
	TArray<float> Lignes;
	Lignes.Init(SansSol, Total);
	for (int32 IY = 0; IY < NY; ++IY)
	{
		for (int32 IX = 0; IX < NX; ++IX)
		{
			float Min = TNumericLimits<float>::Max();
			for (int32 DX = FMath::Max(0, IX - Fenetre); DX <= FMath::Min(NX - 1, IX + Fenetre); ++DX)
			{
				const float H = Hauteurs[Indice(DX, IY)];
				if (H > SansSol && H < Min)
				{
					Min = H;
				}
			}
			Lignes[Indice(IX, IY)] = Min < TNumericLimits<float>::Max() ? Min : SansSol;
		}
	}
	TArray<float> Sol;
	Sol.Init(SansSol, Total);
	for (int32 IX = 0; IX < NX; ++IX)
	{
		for (int32 IY = 0; IY < NY; ++IY)
		{
			float Min = TNumericLimits<float>::Max();
			for (int32 DY = FMath::Max(0, IY - Fenetre); DY <= FMath::Min(NY - 1, IY + Fenetre); ++DY)
			{
				const float H = Lignes[Indice(IX, DY)];
				if (H > SansSol && H < Min)
				{
					Min = H;
				}
			}
			Sol[Indice(IX, IY)] = Min < TNumericLimits<float>::Max() ? Min : SansSol;
		}
	}

	// 2) Cases "immeuble haut"
	TArray<float> Elevation;
	Elevation.Init(0.f, Total);
	TArray<bool> Haut;
	Haut.Init(false, Total);
	int32 NbHautes = 0;
	for (int32 i = 0; i < Total; ++i)
	{
		if (Hauteurs[i] > SansSol && Sol[i] > SansSol)
		{
			Elevation[i] = Hauteurs[i] - Sol[i];
			Haut[i] = Elevation[i] >= R.HauteurMin && Elevation[i] <= 15000.f;
			NbHautes += Haut[i] ? 1 : 0;
		}
	}

	// 3) Regroupement : immeubles (cases collees) puis cites (immeubles proches les uns des autres)
	TArray<int32> Immeuble;
	TArray<int32> Cite;
	Immeuble.SetNum(Total);
	Cite.SetNum(Total);
	for (int32 i = 0; i < Total; ++i)
	{
		Immeuble[i] = i;
		Cite[i] = i;
	}
	const int32 Lien = FMath::Max(1, FMath::CeilToInt(R.DistanceRegroupement / Case));
	for (int32 IY = 0; IY < NY; ++IY)
	{
		for (int32 IX = 0; IX < NX; ++IX)
		{
			const int32 i = Indice(IX, IY);
			if (!Haut[i])
			{
				continue;
			}
			for (int32 DY = 0; DY <= Lien; ++DY)
			{
				for (int32 DX = -Lien; DX <= Lien; ++DX)
				{
					if (DY == 0 && DX <= 0)
					{
						continue;
					}
					const int32 JX = IX + DX;
					const int32 JY = IY + DY;
					if (JX < 0 || JX >= NX || JY >= NY || DX * DX + DY * DY > Lien * Lien)
					{
						continue;
					}
					const int32 j = Indice(JX, JY);
					if (!Haut[j])
					{
						continue;
					}
					CitesUnir(Cite, i, j);
					if (FMath::Abs(DX) <= 1 && DY <= 1)
					{
						CitesUnir(Immeuble, i, j);
					}
				}
			}
		}
	}
	TMap<int32, FCiteTrouvee> ParRacine;
	TMap<int32, TSet<int32>> ImmeublesParCite;
	for (int32 i = 0; i < Total; ++i)
	{
		if (!Haut[i])
		{
			continue;
		}
		const int32 Rac = CitesRacine(Cite, i);
		FCiteTrouvee& C = ParRacine.FindOrAdd(Rac);
		C.Racine = Rac;
		C.Cases.Add(i);
		C.Centre += FVector2D(Zone.Min.X + ((i % NX) + 0.5f) * Case, Zone.Min.Y + ((i / NX) + 0.5f) * Case);
		C.HauteurMax = FMath::Max(C.HauteurMax, Elevation[i]);
		ImmeublesParCite.FindOrAdd(Rac).Add(CitesRacine(Immeuble, i));
	}
	TArray<FCiteTrouvee> Cites;
	for (TPair<int32, FCiteTrouvee>& Paire : ParRacine)
	{
		FCiteTrouvee& C = Paire.Value;
		C.Centre /= (float)C.Cases.Num();
		C.Surface = C.Cases.Num() * FMath::Square(Case / 100.f);
		C.Immeubles = ImmeublesParCite.FindRef(Paire.Key).Num();
		if (C.Surface >= R.SurfaceMin && C.Immeubles >= R.ImmeublesMin)
		{
			Cites.Add(C);
		}
	}
	Cites.Sort([](const FCiteTrouvee& A, const FCiteTrouvee& B) { return A.Surface > B.Surface; });
	if (Cites.Num() > R.MaxCites)
	{
		Cites.SetNum(R.MaxCites);
	}

	// 4) Places devant chaque cite : on part du centre, on sort de la cite et on avance un peu devant la facade
	FVector2D Depart(Zone.GetCenter());
	for (TActorIterator<APlayerStart> It(W); It; ++It)
	{
		Depart = FVector2D(It->GetActorLocation());
		break;
	}
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent<UNavigationSystemV1>(W);
	const bool bNavMesh = Nav && Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) != nullptr;

	TArray<int32> CiteDeCase;
	CiteDeCase.Init(INDEX_NONE, Total);
	for (int32 k = 0; k < Cites.Num(); ++k)
	{
		for (int32 i : Cites[k].Cases)
		{
			CiteDeCase[i] = k;
		}
	}
	auto CaseDe = [this](const FVector2D& P) -> int32
	{
		const int32 IX = FMath::FloorToInt((P.X - Zone.Min.X) / Case);
		const int32 IY = FMath::FloorToInt((P.Y - Zone.Min.Y) / Case);
		return (IX >= 0 && IX < NX && IY >= 0 && IY < NY) ? IY * NX + IX : INDEX_NONE;
	};

	TArray<FPlaceTourelleCite> Places;
	RapportCites.Reset();
	for (int32 k = 0; k < Cites.Num(); ++k)
	{
		const FCiteTrouvee& C = Cites[k];
		struct FCandidat
		{
			FPlaceTourelleCite Place;
			FVector2D Sens;
		};
		TArray<FCandidat> Candidats;
		const float RayonMax = 60000.f;
		for (int32 d = 0; d < 24; ++d)
		{
			const float Angle = d * 15.f;
			const FVector2D Sens(FMath::Cos(FMath::DegreesToRadians(Angle)), FMath::Sin(FMath::DegreesToRadians(Angle)));
			float Dernier = -1.f;
			for (float T = 0.f; T < RayonMax; T += Case * 0.5f)
			{
				const int32 i = CaseDe(C.Centre + Sens * T);
				if (i == INDEX_NONE)
				{
					break;
				}
				if (CiteDeCase[i] == k)
				{
					Dernier = T;
				}
				else if (Dernier >= 0.f && T - Dernier > R.DistanceRegroupement)
				{
					break;
				}
			}
			if (Dernier < 0.f)
			{
				continue;
			}
			const FVector2D P2 = C.Centre + Sens * (Dernier + Case * 0.5f + R.DistanceDevant);
			const int32 i = CaseDe(P2);
			if (i == INDEX_NONE || Haut[i] || Hauteurs[i] <= SansSol || Elevation[i] > 300.f)
			{
				continue; // pas sur un sol degage
			}
			FVector P(P2.X, P2.Y, Hauteurs[i]);
			if (bNavMesh)
			{
				FNavLocation SurNav;
				if (!Nav->ProjectPointToNavigation(P, SurNav, FVector(250.f, 250.f, 400.f)))
				{
					continue; // un endroit ou on ne peut pas marcher (eau, voie ferree...)
				}
				P = SurNav.Location;
				// la NavMesh flotte un peu au-dessus du sol : on repose la tourelle par terre
				FHitResult ImpactSol;
				FCollisionQueryParams ParamsSol(SCENE_QUERY_STAT(SolTourelleCite), false);
				if (W->LineTraceSingleByObjectType(ImpactSol, P + FVector(0.f, 0.f, 150.f), P - FVector(0.f, 0.f, 400.f), FCollisionObjectQueryParams(ECC_WorldStatic), ParamsSol))
				{
					P.Z = ImpactSol.ImpactPoint.Z;
				}
			}
			if (EstInterdit(P))
			{
				continue;
			}
			FCandidat Cand;
			Cand.Place.Position = P;
			Cand.Place.Cap = Angle; // elle regarde vers l'exterieur de la cite
			Cand.Sens = Sens;
			Candidats.Add(Cand);
		}
		// 1re tourelle : du cote d'ou arrivent les joueurs. Les suivantes : le plus loin possible des autres.
		const FVector2D VersJoueurs = (Depart - C.Centre).GetSafeNormal();
		TArray<FVector2D> SensChoisis;
		int32 Posees = 0;
		while (Posees < R.TourellesParCite && Candidats.Num() > 0)
		{
			int32 Meilleur = INDEX_NONE;
			float MeilleurScore = -TNumericLimits<float>::Max();
			for (int32 c = 0; c < Candidats.Num(); ++c)
			{
				float Score;
				if (SensChoisis.Num() == 0)
				{
					Score = FVector2D::DotProduct(Candidats[c].Sens, VersJoueurs);
				}
				else
				{
					Score = TNumericLimits<float>::Max();
					for (const FVector2D& S : SensChoisis)
					{
						Score = FMath::Min(Score, 1.f - FVector2D::DotProduct(Candidats[c].Sens, S));
					}
				}
				bool bTropPres = false;
				for (const FPlaceTourelleCite& Deja : Places)
				{
					if (FVector::Dist2D(Deja.Position, Candidats[c].Place.Position) < R.EcartMin)
					{
						bTropPres = true;
						break;
					}
				}
				if (!bTropPres && Score > MeilleurScore)
				{
					MeilleurScore = Score;
					Meilleur = c;
				}
			}
			if (Meilleur == INDEX_NONE)
			{
				break;
			}
			Places.Add(Candidats[Meilleur].Place);
			SensChoisis.Add(Candidats[Meilleur].Sens);
			Candidats.RemoveAtSwap(Meilleur);
			++Posees;
		}
		RapportCites.Add(FString::Printf(TEXT("# Cite %d : %d immeubles hauts, %.0f m2, jusqu'a %.0f m de haut, centre X=%.0f Y=%.0f -> %d tourelle(s)"),
			k + 1, C.Immeubles, C.Surface, C.HauteurMax / 100.f, C.Centre.X, C.Centre.Y, Posees));
	}
	UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %d cases d'immeubles hauts, %d grande(s) cite(s), %d tourelle(s) automatique(s)."),
		NbHautes, Cites.Num(), Places.Num());
	for (const FString& Ligne : RapportCites)
	{
		UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %s"), *Ligne);
	}
	Hauteurs.Empty();
	EcrireCache(Places);
	Poser(Places);
}

bool AGestionTourellesCites::LireCache(TArray<FPlaceTourelleCite>& Places) const
{
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *CheminCache()))
	{
		return false;
	}
	bool bBonneCarte = false;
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
		if (Cle.Equals(TEXT("Carte"), ESearchCase::IgnoreCase))
		{
			bBonneCarte = Valeur.Equals(NomCarte(), ESearchCase::IgnoreCase);
		}
		else if (Cle.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
		{
			TArray<FString> M;
			Valeur.ParseIntoArray(M, TEXT(","), true);
			if (M.Num() >= 3)
			{
				FPlaceTourelleCite P;
				P.Position = FVector(FCString::Atof(*M[0]), FCString::Atof(*M[1]), FCString::Atof(*M[2]));
				P.Cap = M.Num() >= 4 ? FCString::Atof(*M[3]) : 0.f;
				Places.Add(P);
			}
		}
	}
	if (!bBonneCarte)
	{
		Places.Reset();
		return false; // fichier fait pour une autre carte : on recherche a nouveau
	}
	return true;
}

void AGestionTourellesCites::EcrireCache(const TArray<FPlaceTourelleCite>& Places) const
{
	FString Texte;
	Texte += TEXT("# CHELLES 3D - Places des tourelles trouvees AUTOMATIQUEMENT devant les grandes cites.\r\n");
	Texte += TEXT("# Fichier fabrique par le jeu le ") + FDateTime::Now().ToString(TEXT("%d/%m/%Y a %Hh%M")) + TEXT(".\r\n");
	Texte += TEXT("# Pour relancer la recherche : supprimez ce fichier (ou console touche 2 : Chelles.Tourelles Rechercher).\r\n");
	Texte += TEXT("# Pour enlever UNE tourelle : allez a cote en jeu puis console : Chelles.Tourelles Retirer\r\n");
	Texte += TEXT("# Auto=X,Y,Z,Direction (coordonnees Unreal en cm)\r\n");
	for (const FString& Ligne : RapportCites)
	{
		Texte += Ligne + TEXT("\r\n");
	}
	Texte += TEXT("Carte=") + NomCarte() + TEXT("\r\n");
	for (const FPlaceTourelleCite& P : Places)
	{
		Texte += FString::Printf(TEXT("Auto=%.0f,%.0f,%.0f,%.0f\r\n"), P.Position.X, P.Position.Y, P.Position.Z, P.Cap);
	}
	if (!FFileHelper::SaveStringToFile(Texte, *CheminCache(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogTemp, Warning, TEXT("[TourellesCites] Impossible d'ecrire %s (la recherche sera refaite au prochain lancement)."), *CheminCache());
	}
}

bool AGestionTourellesCites::EstInterdit(const FVector& P) const
{
	for (const FInterditTourelleCite& I : ReglagesTourellesCites().Interdits)
	{
		if (FVector2D::DistSquared(FVector2D(P), I.Centre) <= FMath::Square(I.Rayon))
		{
			return true;
		}
	}
	return false;
}

ATourelleCite* AGestionTourellesCites::PoserUne(const FPlaceTourelleCite& Place)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return GetWorld()->SpawnActor<ATourelleCite>(ATourelleCite::StaticClass(), Place.Position, FRotator(0.f, Place.Cap, 0.f), Params);
}

void AGestionTourellesCites::Poser(const TArray<FPlaceTourelleCite>& Auto)
{
	int32 NbAuto = 0;
	int32 NbMain = 0;
	for (const FPlaceTourelleCite& P : Auto)
	{
		if (!EstInterdit(P.Position) && PoserUne(P))
		{
			++NbAuto;
		}
	}
	for (const FPlaceTourelleCite& P : ReglagesTourellesCites().Places)
	{
		if (PoserUne(P))
		{
			++NbMain;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %d tourelle(s) posee(s) : %d devant les cites (auto) + %d a la main (Tourelles.txt)."),
		NbAuto + NbMain, NbAuto, NbMain);
}

// -----------------------------------------------------------------------------------------------------
// Tirs du joueur local (armes du kit FPS_Game : on voit les munitions baisser, comme ChellesArmes)
// -----------------------------------------------------------------------------------------------------

void AGestionTourellesCites::SuivreTirLocal()
{
	APlayerController* PC = PCLocal();
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	UWorld* W = GetWorld();
	if (!Pion || !W)
	{
		ArmeSuivie.Reset();
		MunitionsVues = -1;
		return;
	}
	AActor* Arme = Cast<AActor>(CitesLireObjet(Pion, TEXT("EquippedWeapon")));
	if (Arme != ArmeSuivie.Get())
	{
		ArmeSuivie = Arme;
		MunitionsVues = -1;
	}
	if (!Arme)
	{
		return;
	}
	bool bTir = false;
	bool bInfini = false;
	CitesLireBool(Arme, TEXT("InfiniteAmmo"), bInfini);
	int64 Munitions = 0;
	if (!bInfini && CitesLireEntier(Arme, TEXT("AmmoCurrent"), Munitions))
	{
		bTir = MunitionsVues >= 0 && Munitions < MunitionsVues;
		MunitionsVues = Munitions;
	}
	else
	{
		// munitions infinies (ou couteau) : clic gauche, 8 coups par seconde au plus
		const float Maintenant = W->GetTimeSeconds();
		bTir = PC->IsInputKeyDown(EKeys::LeftMouseButton) && Maintenant - DernierTirClic >= 0.12f;
		if (bTir)
		{
			DernierTirClic = Maintenant;
		}
	}
	if (bTir && !PC->bShowMouseCursor && !W->IsPaused())
	{
		TirLocal(PC, Pion);
	}
}

void AGestionTourellesCites::TirLocal(APlayerController* PC, APawn* Pion)
{
	FVector Camera;
	FRotator Regard;
	PC->GetPlayerViewPoint(Camera, Regard);
	float Portee = ReglagesTourellesCites().PorteeTirJoueur;
	if (const AActor* Arme = ArmeSuivie.Get())
	{
		const FString Nom = Arme->GetClass()->GetName();
		if (Nom.Contains(TEXT("Knife")) || Nom.Contains(TEXT("Couteau")) || Nom.Contains(TEXT("Sword")) || Nom.Contains(TEXT("Melee")))
		{
			Portee = 350.f;
		}
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TirJoueurTourelleCite), false, Pion);
	TArray<AActor*> Attaches;
	Pion->GetAttachedActors(Attaches);
	Params.AddIgnoredActors(Attaches);
	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_WorldStatic);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	Types.AddObjectTypesToQuery(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_PhysicsBody);
	Types.AddObjectTypesToQuery(ECC_Vehicle);
	FHitResult Impact;
	if (!GetWorld()->LineTraceSingleByObjectType(Impact, Camera, Camera + Regard.Vector() * Portee, Types, Params))
	{
		return;
	}
	ATourelleCite* Tourelle = Cast<ATourelleCite>(Impact.GetActor());
	if (!Tourelle || Tourelle->EstDetruite())
	{
		return;
	}
	if (HasAuthority() && GetNetMode() != NM_Client)
	{
		Tourelle->RecevoirCoup(1.f, 1, Pion);
	}
	else if (ARelaisTourellesCites* R = RelaisDe(PC))
	{
		R->ServeurCoup(Tourelle, Impact.ImpactPoint);
	}
}

void AGestionTourellesCites::CoupRecuServeur(ARelaisTourellesCites* Relais, ATourelleCite* Tourelle, const FVector& Point)
{
	APlayerController* PC = Relais ? Cast<APlayerController>(Relais->GetOwner()) : nullptr;
	APawn* Pion = PC ? PC->GetPawn() : nullptr;
	if (!IsValid(Tourelle) || !Pion)
	{
		return;
	}
	// Le serveur verifie un minimum : le point touche est bien sur la tourelle et a portee du tireur
	if (FVector::Dist(Point, Tourelle->Centre()) > 400.f * Tourelle->GetActorScale3D().X
		|| FVector::Dist(Pion->GetActorLocation(), Point) > ReglagesTourellesCites().PorteeTirJoueur + 1000.f)
	{
		return;
	}
	Tourelle->RecevoirCoup(1.f, 1, Pion);
}

// -----------------------------------------------------------------------------------------------------
// Reseau / entretien
// -----------------------------------------------------------------------------------------------------

APlayerController* AGestionTourellesCites::PCLocal() const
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

ARelaisTourellesCites* AGestionTourellesCites::RelaisDe(const APlayerController* PC) const
{
	UWorld* W = GetWorld();
	if (!PC || !W)
	{
		return nullptr;
	}
	for (TActorIterator<ARelaisTourellesCites> It(W); It; ++It)
	{
		if (It->GetOwner() == PC)
		{
			return *It;
		}
	}
	return nullptr;
}

void AGestionTourellesCites::GererRelais()
{
	UWorld* W = GetWorld();
	if (!W || GetNetMode() == NM_Standalone)
	{
		return; // en solo, pas besoin de reseau
	}
	TArray<APlayerController*> Servis;
	TArray<ARelaisTourellesCites*> Relais;
	for (TActorIterator<ARelaisTourellesCites> It(W); It; ++It)
	{
		Relais.Add(*It);
	}
	for (ARelaisTourellesCites* R : Relais)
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
		if (!PC || Servis.Contains(PC) || PC->IsLocalController())
		{
			continue; // l'hote n'a pas besoin de relais
		}
		FActorSpawnParameters Params;
		Params.Owner = PC;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		W->SpawnActor<ARelaisTourellesCites>(ARelaisTourellesCites::StaticClass(), FTransform::Identity, Params);
	}
}

void AGestionTourellesCites::Entretenir()
{
	// Le plugin d'optimisation peut geler ce qui est loin : nos tourelles doivent rester eveillees
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<ATourelleCite> It(W); It; ++It)
		{
			if (!It->IsActorTickEnabled())
			{
				It->SetActorTickEnabled(true);
			}
		}
	}
	if (!IsActorTickEnabled())
	{
		SetActorTickEnabled(true);
	}
}

// -----------------------------------------------------------------------------------------------------
// Console (touche 2 / ²) : Chelles.Tourelles ...
// -----------------------------------------------------------------------------------------------------

void AGestionTourellesCites::AjouterLigneReglages(const FString& Ligne) const
{
	const FString Chemin = FPaths::Combine(DossierTourellesCites(), TEXT("Tourelles.txt"));
	FFileHelper::SaveStringToFile(TEXT("\r\n") + Ligne + TEXT("\r\n"), *Chemin, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
		&IFileManager::Get(), FILEWRITE_Append);
}

ATourelleCite* AGestionTourellesCites::LaPlusProche(const FVector& Point, float RayonMax) const
{
	ATourelleCite* Choix = nullptr;
	float Meilleure = FMath::Square(RayonMax);
	for (TActorIterator<ATourelleCite> It(GetWorld()); It; ++It)
	{
		const float D = FVector::DistSquared(It->GetActorLocation(), Point);
		if (D < Meilleure)
		{
			Meilleure = D;
			Choix = *It;
		}
	}
	return Choix;
}

void AGestionTourellesCites::Message(const FString& Texte) const
{
	UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %s"), *Texte);
	if (GEngine && GetNetMode() != NM_DedicatedServer)
	{
		GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor(255, 90, 20), Texte);
	}
}

void AGestionTourellesCites::Commande(const TArray<FString>& Arguments)
{
	const FString Ordre = Arguments.Num() > 0 ? Arguments[0] : FString(TEXT("Info"));
	auto Est = [&Ordre](const TCHAR* Mot) { return Ordre.Equals(Mot, ESearchCase::IgnoreCase); };
	const bool bServeur = GetNetMode() != NM_Client;
	APlayerController* PC = PCLocal();
	APawn* Pion = PC ? PC->GetPawn() : nullptr;

	if (Est(TEXT("Relire")))
	{
		RelireReglagesTourellesCites();
		Message(TEXT("Tourelles.txt relu (les nouvelles places Place= arrivent au prochain lancement)."));
		return;
	}
	if (Est(TEXT("0")) || Est(TEXT("1")))
	{
		Message(TEXT("Pour couper / remettre les tourelles : Actif=Non / Actif=Oui dans Tourelles.txt puis Chelles.Tourelles Relire."));
		return;
	}
	if (!bServeur && !Est(TEXT("Info")) && !Est(TEXT("Liste")))
	{
		Message(TEXT("Commande reservee a l'hote de la partie (ou au jeu en solo)."));
		return;
	}
	if (Est(TEXT("Ici")))
	{
		if (!Pion)
		{
			return;
		}
		// posee 3 m devant le joueur, au sol, tournee dans le sens ou il regarde
		const FVector Devant = Pion->GetActorLocation() + Pion->GetActorForwardVector().GetSafeNormal2D() * 300.f;
		FVector P = Devant;
		FHitResult Sol;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(IciTourelleCite), false, Pion);
		if (GetWorld()->LineTraceSingleByObjectType(Sol, Devant + FVector(0.f, 0.f, 200.f), Devant - FVector(0.f, 0.f, 1000.f),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			P = Sol.ImpactPoint;
		}
		FPlaceTourelleCite Place;
		Place.Position = P;
		Place.Cap = Pion->GetActorRotation().Yaw;
		Place.bManuelle = true;
		PoserUne(Place);
		const FString Ligne = FString::Printf(TEXT("Place=%.0f,%.0f,%.0f,%.0f"), P.X, P.Y, P.Z, Place.Cap);
		AjouterLigneReglages(Ligne);
		Message(TEXT("Tourelle posee et ajoutee a Tourelles.txt : ") + Ligne);
		return;
	}
	if (Est(TEXT("Retirer")))
	{
		ATourelleCite* T = Pion ? LaPlusProche(Pion->GetActorLocation(), 2500.f) : nullptr;
		if (!T)
		{
			Message(TEXT("Aucune tourelle a moins de 25 m."));
			return;
		}
		const FVector P = T->GetActorLocation();
		T->Destroy();
		const FString Ligne = FString::Printf(TEXT("Interdit=%.0f,%.0f,6"), P.X, P.Y);
		AjouterLigneReglages(Ligne);
		Message(TEXT("Tourelle retiree pour de bon (ajoute a Tourelles.txt : ") + Ligne + TEXT(")."));
		return;
	}
	if (Est(TEXT("Boum")) || Est(TEXT("Reparer")))
	{
		ATourelleCite* T = Pion ? LaPlusProche(Pion->GetActorLocation(), 10000.f) : nullptr;
		if (!T)
		{
			Message(TEXT("Aucune tourelle a moins de 100 m."));
			return;
		}
		if (Est(TEXT("Boum")))
		{
			T->Detruire();
		}
		else
		{
			T->Reparer();
		}
		Message(T->Resume());
		return;
	}
	if (Est(TEXT("Rechercher")))
	{
		IFileManager::Get().Delete(*CheminCache(), false, true, true);
		for (TActorIterator<ATourelleCite> It(GetWorld()); It; ++It)
		{
			It->Destroy();
		}
		RelireReglagesTourellesCites();
		Etape = EEtapeTourellesCites::Attente;
		DebutAttente = GetWorld()->GetTimeSeconds() - 3.f;
		Message(TEXT("Nouvelle recherche des grandes cites lancee (quelques secondes)..."));
		return;
	}
	if (Est(TEXT("Liste")))
	{
		for (TActorIterator<ATourelleCite> It(GetWorld()); It; ++It)
		{
			UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %s"), *It->Resume());
		}
		for (const FString& Ligne : RapportCites)
		{
			UE_LOG(LogTemp, Log, TEXT("[TourellesCites] %s"), *Ligne);
		}
		Message(TEXT("Liste des tourelles ecrite dans le journal (Saved\\Logs, lignes [TourellesCites])."));
		return;
	}

	// Info
	int32 Nb = 0;
	int32 Detruites = 0;
	ATourelleCite* Proche = nullptr;
	for (TActorIterator<ATourelleCite> It(GetWorld()); It; ++It)
	{
		++Nb;
		Detruites += It->EstDetruite() ? 1 : 0;
	}
	if (Pion)
	{
		Proche = LaPlusProche(Pion->GetActorLocation(), 1.0e7f);
	}
	FString Texte = FString::Printf(TEXT("Tourelles des cites : %d (%d detruites)%s."), Nb, Detruites,
		Etape == EEtapeTourellesCites::Balayage ? TEXT(", recherche des cites en cours") : TEXT(""));
	if (Proche && Pion)
	{
		Texte += FString::Printf(TEXT(" La plus proche est a %.0f m."), FVector::Dist(Proche->GetActorLocation(), Pion->GetActorLocation()) / 100.f);
	}
	Message(Texte);
}
