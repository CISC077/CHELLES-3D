// CHELLES 3D - Eau vivante : flottaison + courant de la riviere + tourbillon du lac.
#include "EauChelles.h"
#include "ObjetFlottantChelles.h"
#include "EauTrace.h"

#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogChellesEau, Log, All);

namespace
{
	bool EauEstOui(const FString& Texte)
	{
		return Texte.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || Texte.Equals(TEXT("1")) || Texte.Equals(TEXT("true"), ESearchCase::IgnoreCase)
			|| Texte.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
	}
}

AEauChelles::AEauChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bReplicates = false;
	SetCanBeDamaged(false);
	BoiteRiviere.Init();
	BoiteLac.Init();
}

bool AEauChelles::Autorite() const
{
	const UWorld* Monde = GetWorld();
	return Monde && Monde->GetNetMode() != NM_Client;
}

void AEauChelles::BeginPlay()
{
	Super::BeginPlay();
	LireReglages();
	ProchaineRecherche = 1.f;
	if (!Autorite())
	{
		// chez un joueur connecte au serveur : le serveur calcule tout, les objets arrivent par le reseau
		SetActorTickEnabled(false);
	}
}

void AEauChelles::LireReglages()
{
	R = FReglages();
	const FString Chemin = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesEau"), TEXT("Eau.txt"));
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
	{
		UE_LOG(LogChellesEau, Warning, TEXT("[Eau] %s introuvable : reglages par defaut."), *Chemin);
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
		const int32 I = FMath::RoundToInt(N);
		auto Est = [&Cle](const TCHAR* Nom) { return Cle.Equals(Nom, ESearchCase::IgnoreCase); };

		if (Est(TEXT("Active"))) R.bActif = EauEstOui(Valeur);
		else if (Est(TEXT("Vitesse"))) R.Vitesse = FMath::Clamp(N, 0.f, 2000.f);
		else if (Est(TEXT("VitesseLac"))) R.VitesseLac = FMath::Clamp(N, 0.f, 500.f);
		else if (Est(TEXT("Vagues"))) R.Vagues = FMath::Clamp(N, 0.f, 30.f);
		else if (Est(TEXT("Enfoncement"))) R.Enfoncement = FMath::Clamp(N, 0.05f, 0.9f);
		else if (Est(TEXT("EnfoncementMax"))) R.EnfoncementMax = FMath::Clamp(N, 1.f, 100.f);
		else if (Est(TEXT("ObjetsRiviere"))) R.ObjetsRiviere = FMath::Clamp(I, 0, 30);
		else if (Est(TEXT("ObjetsLac"))) R.ObjetsLac = FMath::Clamp(I, 0, 10);
		else if (Est(TEXT("ToutFlotte"))) R.bToutFlotte = EauEstOui(Valeur);
		else if (Est(TEXT("MasseMax"))) R.MasseMax = FMath::Clamp(N, 1.f, 100000.f);
		else if (Est(TEXT("MaxFlottants"))) R.MaxFlottants = FMath::Clamp(I, 1, 300);
		else if (Est(TEXT("DureeObjet"))) R.DureeObjet = FMath::Clamp(N, 10.f, 36000.f);
	}
}

bool AEauChelles::TrouverEau()
{
	using namespace ChellesEauTrace;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		UStaticMeshComponent* Composant = It->GetStaticMeshComponent();
		UStaticMesh* Mesh = Composant ? Composant->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			continue;
		}
		const FString Nom = Mesh->GetName();
		const bool bEstRiviere = Nom.Equals(TEXT("SM_Riviere_Eau")) || Nom.Equals(TEXT("SM_Riviere_EauVive"));
		const bool bEstLac = Nom.Equals(TEXT("SM_Lac_Eau")) || Nom.Equals(TEXT("SM_Lac_EauVive"));
		if ((!bEstRiviere || bRiviere) && (!bEstLac || bLac))
		{
			continue;
		}
		const bool bVive = Nom.EndsWith(TEXT("Vive"));
		const float* Min = bEstRiviere ? (bVive ? RiviereViveMin : RiviereMin) : (bVive ? LacViveMin : LacMin);
		// l'importeur peut decaler le modele : on recale avec le coin minimum attendu
		const FVector Recalage = Mesh->GetBoundingBox().Min - FVector(Min[0], Min[1], Min[2]);
		const FTransform T = Composant->GetComponentTransform();
		const float Echelle = T.GetScale3D().X;

		if (bEstRiviere)
		{
			Points.Reset(NombrePoints);
			DemiL.Reset(NombrePoints);
			BoiteRiviere.Init();
			for (int32 i = 0; i < NombrePoints; ++i)
			{
				const FVector P = T.TransformPosition(FVector(ChellesEauTrace::Points[i][0], ChellesEauTrace::Points[i][1], ChellesEauTrace::Points[i][2]) + Recalage);
				Points.Add(P);
				DemiL.Add(ChellesEauTrace::Points[i][3] * Echelle);
				BoiteRiviere += P;
			}
			BoiteRiviere = BoiteRiviere.ExpandBy(1500.f);
			Debuts.Reset();
			for (int32 i = 0; i <= NombreTroncons; ++i)
			{
				Debuts.Add(ChellesEauTrace::Debuts[i]);
			}
			bRiviere = true;
			UE_LOG(LogChellesEau, Log, TEXT("[Eau] riviere trouvee (%s) : %d points, %d morceaux, de (%.0f, %.0f) a (%.0f, %.0f) m"),
				*Nom, Points.Num(), NombreTroncons, Points[0].X / 100.f, Points[0].Y / 100.f, Points.Last().X / 100.f, Points.Last().Y / 100.f);
		}
		else
		{
			LacCentre = T.TransformPosition(FVector(ChellesEauTrace::LacCentre[0], ChellesEauTrace::LacCentre[1], ChellesEauTrace::LacCentre[2]) + Recalage);
			Bord.Reset(NombreBord);
			BoiteLac.Init();
			RayonLac = 0.f;
			for (int32 i = 0; i < NombreBord; ++i)
			{
				const FVector P = T.TransformPosition(FVector(LacBord[i][0], LacBord[i][1], ChellesEauTrace::LacCentre[2]) + Recalage);
				Bord.Add(FVector2D(P.X, P.Y));
				BoiteLac += P;
				RayonLac = FMath::Max(RayonLac, FVector::Dist2D(P, LacCentre));
			}
			BoiteLac = BoiteLac.ExpandBy(500.f);
			bLac = true;
			UE_LOG(LogChellesEau, Log, TEXT("[Eau] lac trouve (%s) : centre (%.0f, %.0f) m, rayon %.0f m"),
				*Nom, LacCentre.X / 100.f, LacCentre.Y / 100.f, RayonLac / 100.f);
		}
	}
	return bRiviere || bLac;
}

bool AEauChelles::DansLac(const FVector& P) const
{
	// point dans le polygone du bord (regle du nombre de croisements)
	bool bDedans = false;
	const int32 N = Bord.Num();
	for (int32 i = 0, j = N - 1; i < N; j = i++)
	{
		const FVector2D& A = Bord[i];
		const FVector2D& B = Bord[j];
		if (((A.Y > P.Y) != (B.Y > P.Y)) && (P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X))
		{
			bDedans = !bDedans;
		}
	}
	return bDedans;
}

bool AEauChelles::Sonder(const FVector& P, FSonde& S) const
{
	S = FSonde();
	if (bRiviere && BoiteRiviere.IsInsideXY(P))
	{
		float Meilleur = BIG_NUMBER;
		for (int32 t = 0; t + 1 < Debuts.Num(); ++t)
		{
			for (int32 i = Debuts[t]; i + 1 < Debuts[t + 1]; ++i)
			{
				const FVector2D A(Points[i].X, Points[i].Y);
				const FVector2D AB(Points[i + 1].X - A.X, Points[i + 1].Y - A.Y);
				const FVector2D AP(P.X - A.X, P.Y - A.Y);
				const float L2 = AB.SizeSquared();
				if (L2 < 1.f)
				{
					continue;
				}
				const float Tb = FVector2D::DotProduct(AP, AB) / L2;
				const FVector2D Q = A + AB * FMath::Clamp(Tb, 0.f, 1.f);
				const float D2 = FVector2D::DistSquared(FVector2D(P.X, P.Y), Q);
				if (D2 < Meilleur)
				{
					Meilleur = D2;
					S.Segment = i;
					S.Troncon = t;
					S.T = Tb;
				}
			}
		}
		if (S.Segment != INDEX_NONE)
		{
			const int32 i = S.Segment;
			const float Tc = FMath::Clamp(S.T, 0.f, 1.f);
			const FVector Q = FMath::Lerp(Points[i], Points[i + 1], Tc);
			const FVector Dir = (Points[i + 1] - Points[i]).GetSafeNormal2D();
			S.Lateral = Dir.X * (P.Y - Q.Y) - Dir.Y * (P.X - Q.X);
			S.DemiLargeur = FMath::Lerp(DemiL[i], DemiL[i + 1], Tc);
			S.Surface = Q.Z;
			const bool bPremier = (i == Debuts[S.Troncon]);
			const bool bDernier = (i + 2 == Debuts[S.Troncon + 1]);
			const float Longueur = FVector::Dist2D(Points[i], Points[i + 1]);
			const float Avant = -S.T * Longueur;          // cm avant le debut du segment
			const float Apres = (S.T - 1.f) * Longueur;   // cm apres la fin du segment
			S.bApresFinTroncon = bDernier && Apres > 30.f;
			const bool bDansLongueur = !(bPremier && Avant > 30.f) && !S.bApresFinTroncon;
			if (bDansLongueur && FMath::Abs(S.Lateral) <= S.DemiLargeur + 25.f)
			{
				S.bEau = true;
				S.bRiviere = true;
				// plus vite au milieu, plus lent pres des bords
				const float Rel = FMath::Clamp(FMath::Abs(S.Lateral) / FMath::Max(S.DemiLargeur, 50.f), 0.f, 1.f);
				S.Courant = Dir * (R.Vitesse * (0.35f + 0.65f * (1.f - Rel * Rel)));
				// on ramene doucement vers le milieu (les berges n'ont pas de collision)
				if (Rel > 0.55f)
				{
					const FVector Gauche(-Dir.Y, Dir.X, 0.f);
					const float Ramene = FMath::Min(80.f, (FMath::Abs(S.Lateral) - 0.55f * S.DemiLargeur) * 0.5f);
					S.Courant -= Gauche * FMath::Sign(S.Lateral) * Ramene;
				}
				return true;
			}
		}
	}
	if (bLac && BoiteLac.IsInsideXY(P) && DansLac(P))
	{
		S.bEau = true;
		S.bRiviere = false;
		S.Surface = LacCentre.Z;
		const FVector2D Rayon(P.X - LacCentre.X, P.Y - LacCentre.Y);
		const float Dist = Rayon.Size();
		if (Dist > 1.f)
		{
			const FVector2D Tangente(-Rayon.Y / Dist, Rayon.X / Dist);
			const float V = R.VitesseLac * FMath::Clamp(Dist / FMath::Max(RayonLac, 100.f), 0.f, 1.f);
			S.Courant = FVector(Tangente.X * V, Tangente.Y * V, 0.f);
			// un peu vers le centre pour ne pas rester colle au bord
			if (Dist > RayonLac * 0.7f)
			{
				S.Courant -= FVector(Rayon.X / Dist, Rayon.Y / Dist, 0.f) * 25.f;
			}
		}
		return true;
	}
	return false;
}

void AEauChelles::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!R.bActif || !Autorite())
	{
		return;
	}
	Temps += DeltaSeconds;

	if (!bRiviere && !bLac)
	{
		if (Temps < ProchaineRecherche || Recherches >= 20)
		{
			return;
		}
		ProchaineRecherche = Temps + 3.f;
		++Recherches;
		if (!TrouverEau())
		{
			if (Recherches >= 20)
			{
				UE_LOG(LogChellesEau, Warning, TEXT("[Eau] ni riviere ni lac dans cette map (SM_Riviere_Eau / SM_Lac_Eau introuvables) : rien a faire."));
			}
			return;
		}
	}

	if (!bAutosPoses && Temps > 4.f)
	{
		bAutosPoses = true;
		PoserAutos();
	}

	if (Temps >= ProchainScan)
	{
		ProchainScan = Temps + 0.5f;
		Scanner();
	}

	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	for (int32 i = Flottants.Num() - 1; i >= 0; --i)
	{
		if (!Pousser(Flottants[i], Dt))
		{
			Flottants.RemoveAtSwap(i);
		}
	}
}

void AEauChelles::Scanner()
{
	if (Flottants.Num() >= R.MaxFlottants)
	{
		return;
	}
	FBox Boite(ForceInit);
	if (bRiviere) Boite += BoiteRiviere;
	if (bLac) Boite += BoiteLac;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (!A || A == this || A->IsPendingKillPending() || A->IsA<APawn>() || A->GetAttachParentActor())
		{
			continue;
		}
		UPrimitiveComponent* Corps = Cast<UPrimitiveComponent>(A->GetRootComponent());
		if (!Corps || !Corps->IsSimulatingPhysics())
		{
			continue;
		}
		const bool bNotre = A->IsA<AObjetFlottantChelles>();
		if (!bNotre && !R.bToutFlotte)
		{
			continue;
		}
		const FVector P = Corps->Bounds.Origin;
		if (!Boite.IsInsideXY(P))
		{
			continue;
		}
		FSonde S;
		if (!Sonder(P, S) || P.Z > S.Surface + 3000.f || P.Z < S.Surface - 1000.f)
		{
			continue;
		}
		if (!bNotre && Corps->GetMass() > R.MasseMax)
		{
			continue;
		}
		Ajouter(Corps, bNotre && Cast<AObjetFlottantChelles>(A)->bAuto);
		if (Flottants.Num() >= R.MaxFlottants)
		{
			return;
		}
	}
}

void AEauChelles::Ajouter(UPrimitiveComponent* Corps, bool bAuto)
{
	for (const FFlottant& F : Flottants)
	{
		if (F.Corps.Get() == Corps)
		{
			return;
		}
	}
	FFlottant F;
	F.Corps = Corps;
	F.Phase = FMath::FRandRange(0.f, 2.f * PI);
	F.bAuto = bAuto;
	Flottants.Add(F);
	UE_LOG(LogChellesEau, Verbose, TEXT("[Eau] %s flotte"), *GetNameSafe(Corps->GetOwner()));
}

bool AEauChelles::Pousser(FFlottant& F, float Dt)
{
	UPrimitiveComponent* Corps = F.Corps.Get();
	if (!Corps || Corps->IsPendingKill() || !Corps->IsSimulatingPhysics())
	{
		return false;
	}
	const FBoxSphereBounds& Bo = Corps->Bounds;
	const FVector P = Bo.Origin;
	FSonde S;
	Sonder(P, S);

	if (!S.bEau)
	{
		// fin d'un morceau de riviere : une rue passe au-dessus -> l'objet passe dessous et ressort de l'autre cote
		if (S.bApresFinTroncon && FMath::Abs(S.Lateral) < S.DemiLargeur + 200.f && P.Z < S.Surface + 300.f)
		{
			FVector Cible;
			bool bRecommencer = false;
			if (S.Troncon + 1 < Debuts.Num() - 1)
			{
				Cible = Points[Debuts[S.Troncon + 1] + 1];
			}
			else if (F.bAuto)
			{
				Cible = Points[1 + FMath::RandRange(0, 3)];   // bout de la riviere : on repart du debut
				bRecommencer = true;
			}
			else
			{
				F.HorsEau += Dt;
				return F.HorsEau < 2.f;
			}
			Corps->SetWorldLocation(Cible + FVector(0.f, 0.f, Bo.BoxExtent.Z + 15.f), false, nullptr, ETeleportType::TeleportPhysics);
			if (bRecommencer)
			{
				Corps->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Corps->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
			}
			F.HorsEau = 0.f;
			return true;
		}
		F.HorsEau += Dt;
		if (F.bAuto)
		{
			// objet de la riviere sorti de l'eau (pousse, tire dessus...) : il revient au bout de 20 s
			if (F.HorsEau > 20.f)
			{
				Corps->SetWorldLocation(PointAuHasard(false) + FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
				Corps->SetPhysicsLinearVelocity(FVector::ZeroVector);
				F.HorsEau = 0.f;
			}
			return true;
		}
		return F.HorsEau < 2.f;
	}
	F.HorsEau = 0.f;

	// ---- flottaison : on tient l'objet un peu enfonce dans l'eau, il monte et descend avec les vagues
	const float G = FMath::Max(-GetWorld()->GetGravityZ(), 100.f);
	const float Demi = FMath::Max(Bo.BoxExtent.Z, 5.f);
	const float Vague = R.Vagues * FMath::Sin(Temps * 1.4f + F.Phase);
	const float Profondeur = S.Surface + Vague - (P.Z - Demi);
	if (Profondeur <= 0.f)
	{
		return true;      // au-dessus de l'eau (il tombe) : rien
	}
	const float Cible = FMath::Clamp(R.Enfoncement * 2.f * Demi, 1.f, R.EnfoncementMax);
	const FVector V = Corps->GetPhysicsLinearVelocity();
	FVector Acc;
	Acc.Z = G * FMath::Clamp(Profondeur / Cible, 0.f, 3.f) - 8.f * V.Z;
	// ---- courant : l'eau entraine l'objet a sa vitesse (frottement de l'eau)
	Acc.X = (S.Courant.X - V.X) * 1.5f;
	Acc.Y = (S.Courant.Y - V.Y) * 1.5f;
	Corps->AddForce(Acc, NAME_None, true);
	// l'eau freine les tonneaux et fait tourner doucement l'objet sur lui-meme
	const FVector W = Corps->GetPhysicsAngularVelocityInRadians();
	Corps->AddTorqueInRadians(-W * 1.5f + FVector(0.f, 0.f, 0.4f * FMath::Sin(Temps * 0.4f + F.Phase)), NAME_None, true);
	return true;
}

FVector AEauChelles::PointAuHasard(bool bLacPlutot) const
{
	if ((bLacPlutot || !bRiviere) && bLac)
	{
		const float A = FMath::FRandRange(0.f, 2.f * PI);
		const float D = FMath::FRandRange(0.f, RayonLac * 0.45f);
		return LacCentre + FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f);
	}
	if (!bRiviere)
	{
		return GetActorLocation();
	}
	// un morceau au hasard (les longs plus souvent), loin des bouts
	const int32 Total = Points.Num();
	for (int32 Essai = 0; Essai < 20; ++Essai)
	{
		const int32 i = FMath::RandRange(0, Total - 2);
		int32 t = 0;
		while (t + 1 < Debuts.Num() && Debuts[t + 1] <= i) ++t;
		if (i < Debuts[t] + 3 || i > Debuts[t + 1] - 5)
		{
			continue;
		}
		const FVector Dir = (Points[i + 1] - Points[i]).GetSafeNormal2D();
		const FVector Gauche(-Dir.Y, Dir.X, 0.f);
		return Points[i] + Gauche * DemiL[i] * FMath::FRandRange(-0.3f, 0.3f);
	}
	return Points[Total / 3];
}

void AEauChelles::PoserAutos()
{
	int32 Poses = 0;
	if (bRiviere)
	{
		for (int32 k = 0; k < R.ObjetsRiviere; ++k)
		{
			if (Lacher(uint8(k % ChellesSorte::NombreSortes), PointAuHasard(false) + FVector(0.f, 0.f, 80.f), true)) ++Poses;
		}
	}
	if (bLac)
	{
		for (int32 k = 0; k < R.ObjetsLac; ++k)
		{
			if (Lacher(k % 2 == 0 ? ChellesSorte::Ballon : ChellesSorte::Bouee, PointAuHasard(true) + FVector(0.f, 0.f, 80.f), true)) ++Poses;
		}
	}
	UE_LOG(LogChellesEau, Log, TEXT("[Eau] %d objet(s) poses sur l'eau (descendent la riviere en boucle)."), Poses);
}

AObjetFlottantChelles* AEauChelles::Lacher(uint8 Sorte, const FVector& Lieu, bool bAuto)
{
	if (!Autorite())
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Rot(Sorte == ChellesSorte::Rondin ? 90.f : 0.f, FMath::FRandRange(0.f, 360.f), 0.f);
	AObjetFlottantChelles* Objet = GetWorld()->SpawnActor<AObjetFlottantChelles>(AObjetFlottantChelles::StaticClass(), Lieu, Rot, Params);
	if (!Objet)
	{
		return nullptr;
	}
	Objet->bAuto = bAuto;
	Objet->Choisir(Sorte);
	if (!bAuto)
	{
		Objet->SetLifeSpan(R.DureeObjet);
	}
	Lances.Add(Objet);
	FSonde S;
	if (Objet->GetCorps() && Sonder(Lieu, S))
	{
		Ajouter(Objet->GetCorps(), bAuto);
	}
	return Objet;
}

void AEauChelles::Dire(const FString& Texte, FOutputDevice& Sortie) const
{
	Sortie.Log(Texte);
	UE_LOG(LogChellesEau, Log, TEXT("%s"), *Texte);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		PC->ClientMessage(Texte);
	}
#if !UE_BUILD_SHIPPING
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Cyan, Texte);
	}
#endif
}

void AEauChelles::Commande(const TArray<FString>& Arguments, FOutputDevice& Sortie)
{
	const FString Quoi = Arguments.Num() > 0 ? Arguments[0] : TEXT("Info");
	APawn* Joueur = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);

	if (Quoi.Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
	{
		LireReglages();
		Dire(FString::Printf(TEXT("[Eau] Eau.txt relu : courant %.0f cm/s, vagues %.0f cm, %s."), R.Vitesse, R.Vagues, R.bActif ? TEXT("active") : TEXT("ARRETEE")), Sortie);
		return;
	}
	if (Quoi.Equals(TEXT("Vitesse"), ESearchCase::IgnoreCase) && Arguments.Num() > 1)
	{
		R.Vitesse = FMath::Clamp(FCString::Atof(*Arguments[1]), 0.f, 2000.f);
		Dire(FString::Printf(TEXT("[Eau] courant de la riviere : %.0f cm/s"), R.Vitesse), Sortie);
		return;
	}
	if (!Autorite())
	{
		Dire(TEXT("[Eau] en multijoueur, c'est le serveur qui gere l'eau : commande possible seulement en solo."), Sortie);
		return;
	}
	if (!bRiviere && !bLac)
	{
		TrouverEau();
	}
	if (Quoi.Equals(TEXT("Info"), ESearchCase::IgnoreCase))
	{
		FString Texte = FString::Printf(TEXT("[Eau] riviere %s, lac %s, %d objet(s) sur l'eau, courant %.0f cm/s."),
			bRiviere ? TEXT("OK") : TEXT("introuvable"), bLac ? TEXT("OK") : TEXT("introuvable"), Flottants.Num(), R.Vitesse);
		if (Joueur && bRiviere)
		{
			FSonde S;
			const bool bDedans = Sonder(Joueur->GetActorLocation(), S);
			Texte += bDedans ? FString(TEXT(" Vous etes dans l'eau."))
				: S.Segment == INDEX_NONE ? FString(TEXT(" L'eau est loin d'ici : tapez Chelles.Eau Aller."))
				: FString::Printf(TEXT(" Eau la plus proche a environ %.0f m."), FMath::Max(0.f, FMath::Abs(S.Lateral) - S.DemiLargeur) / 100.f);
		}
		Dire(Texte, Sortie);
		return;
	}
	if (Quoi.Equals(TEXT("Objet"), ESearchCase::IgnoreCase))
	{
		if (!Joueur)
		{
			Dire(TEXT("[Eau] pas de joueur."), Sortie);
			return;
		}
		FVector Oeil;
		FRotator Regard;
		if (PC)
		{
			PC->GetPlayerViewPoint(Oeil, Regard);
		}
		else
		{
			Regard = Joueur->GetActorRotation();
		}
		const FVector Devant = FRotator(0.f, Regard.Yaw, 0.f).Vector();
		const FVector Lieu = Joueur->GetActorLocation() + Devant * 250.f + FVector(0.f, 0.f, 120.f);
		const uint8 Sorte = AObjetFlottantChelles::SorteDepuisNom(Arguments.Num() > 1 ? Arguments[1] : FString());
		if (!Lacher(Sorte, Lieu, false))
		{
			Dire(TEXT("[Eau] objet impossible a poser ici."), Sortie);
			return;
		}
		FSonde S;
		Dire(Sonder(FVector(Lieu.X, Lieu.Y, Lieu.Z), S)
			? FString::Printf(TEXT("[Eau] %s lache dans l'eau : regardez-le partir !"), *AObjetFlottantChelles::NomSorte(Sorte))
			: FString::Printf(TEXT("[Eau] %s lache... mais pas dans l'eau. Tapez Chelles.Eau Aller pour aller au bord de la riviere."), *AObjetFlottantChelles::NomSorte(Sorte)), Sortie);
		return;
	}
	if (Quoi.Equals(TEXT("Aller"), ESearchCase::IgnoreCase) || Quoi.Equals(TEXT("Lac"), ESearchCase::IgnoreCase))
	{
		if (!Joueur)
		{
			Dire(TEXT("[Eau] pas de joueur."), Sortie);
			return;
		}
		const bool bVersLac = Quoi.Equals(TEXT("Lac"), ESearchCase::IgnoreCase);
		FVector Lieu;
		FRotator Regard(0.f);
		if (bVersLac && bLac)
		{
			// au bord sud du lac, on regarde le centre
			Lieu = LacCentre + FVector(0.f, RayonLac + 400.f, 0.f);
			Regard = (LacCentre - Lieu).Rotation();
		}
		else if (bRiviere)
		{
			// au bord de la riviere la plus proche du joueur
			FSonde S;
			FVector Ref = Joueur->GetActorLocation();
			Sonder(Ref, S);
			int32 i = S.Segment;
			if (i == INDEX_NONE || FMath::Abs(S.Lateral) > 30000.f)
			{
				i = Points.Num() / 3;
			}
			const FVector Dir = (Points[i + 1] - Points[i]).GetSafeNormal2D();
			const FVector Gauche(-Dir.Y, Dir.X, 0.f);
			Lieu = Points[i] + Gauche * (DemiL[i] + 350.f);
			Regard = (-Gauche).Rotation();
		}
		else
		{
			Dire(TEXT("[Eau] pas d'eau dans cette map."), Sortie);
			return;
		}
		Lieu.Z += 150.f;
		Joueur->TeleportTo(Lieu, FRotator(0.f, Regard.Yaw, 0.f));
		if (PC)
		{
			PC->SetControlRotation(FRotator(-15.f, Regard.Yaw, 0.f));
		}
		Dire(bVersLac ? TEXT("[Eau] vous etes au bord du lac. Chelles.Eau Objet pour lancer un objet.")
			: TEXT("[Eau] vous etes au bord de la riviere. Chelles.Eau Objet pour lancer un objet dans le courant."), Sortie);
		return;
	}
	if (Quoi.Equals(TEXT("Vider"), ESearchCase::IgnoreCase))
	{
		int32 N = 0;
		for (const TWeakObjectPtr<AObjetFlottantChelles>& O : Lances)
		{
			if (O.IsValid() && !O->bAuto)
			{
				O->Destroy();
				++N;
			}
		}
		Lances.RemoveAll([](const TWeakObjectPtr<AObjetFlottantChelles>& O) { return !O.IsValid() || O->IsPendingKillPending(); });
		Dire(FString::Printf(TEXT("[Eau] %d objet(s) lache(s) enleve(s)."), N), Sortie);
		return;
	}
	Dire(TEXT("[Eau] commandes : Chelles.Eau Info | Objet [caisse|ballon|rondin|bouee] | Aller | Lac | Relire | Vitesse N | Vider"), Sortie);
}
