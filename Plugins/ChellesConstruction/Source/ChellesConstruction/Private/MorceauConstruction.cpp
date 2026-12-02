// CHELLES 3D - Mode CONSTRUCTION : un morceau (mur, sol, rampe, toit) fait de cubes du moteur, ou son fantome en fil de fer.
#include "ConstructionChelles.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"
#include "Engine/EngineTypes.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace ChellesConstructionMorceau
{
	static const TCHAR* CheminCube = TEXT("/Engine/BasicShapes/Cube.Cube");
	static const TCHAR* CheminMatiere = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	static const float Epaisseur = 20.f;
	static const float EpaisseurFil = 5.f;
}

namespace ChellesConstruction
{
	const TCHAR* NomOutil(int32 O)
	{
		switch (O)
		{
		case Mur:    return TEXT("MUR");
		case Sol:    return TEXT("SOL");
		case Rampe:  return TEXT("RAMPE");
		case Toit:   return TEXT("TOIT");
		case Pioche: return TEXT("PIOCHE");
		default:     return TEXT("");
		}
	}

	const TCHAR* NomMateriau(int32 M)
	{
		switch (M)
		{
		case Bois:   return TEXT("BOIS");
		case Brique: return TEXT("BRIQUE");
		case Metal:  return TEXT("MÉTAL");
		default:     return TEXT("");
		}
	}

	FLinearColor CouleurMateriau(int32 M)
	{
		switch (M)
		{
		case Bois:   return FLinearColor(0.34f, 0.18f, 0.07f);
		case Brique: return FLinearColor(0.50f, 0.13f, 0.07f);
		case Metal:  return FLinearColor(0.42f, 0.46f, 0.52f);
		default:     return FLinearColor::White;
		}
	}

	int32 NombreVariantes(int32 P)
	{
		switch (P)
		{
		case Mur:   return 3;
		case Sol:   return 2;
		case Rampe: return 2;
		case Toit:  return 2;
		default:    return 1;
		}
	}

	const TCHAR* NomVariante(int32 P, int32 V)
	{
		if (P == Mur)
		{
			return V == 1 ? TEXT("MUR AVEC PORTE") : (V == 2 ? TEXT("MUR AVEC FENÊTRE") : TEXT("MUR PLEIN"));
		}
		if (P == Sol)
		{
			return V == 1 ? TEXT("SOL AVEC TRAPPE") : TEXT("SOL PLEIN");
		}
		if (P == Rampe)
		{
			return V == 1 ? TEXT("RAMPE (SENS INVERSÉ)") : TEXT("RAMPE");
		}
		if (P == Toit)
		{
			return V == 1 ? TEXT("TOIT À UNE PENTE") : TEXT("TOIT À DEUX PENTES");
		}
		return TEXT("");
	}
}

using namespace ChellesConstruction;

AMorceauConstruction::AMorceauConstruction()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(true);
	Racine = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	Racine->SetMobility(EComponentMobility::Movable);
	RootComponent = Racine;
}

void AMorceauConstruction::Configurer(int32 InPiece, int32 InVariante, int32 InMateriau, float InCase, float InHauteur, float InPVMax, bool bInFantome)
{
	Piece = FMath::Clamp(InPiece, 0, (int32)Toit);
	Variante = FMath::Clamp(InVariante, 0, NombreVariantes(Piece) - 1);
	Materiau = FMath::Clamp(InMateriau, 0, (int32)NombreMateriaux - 1);
	Case = FMath::Max(InCase, 100.f);
	Hauteur = FMath::Max(InHauteur, 100.f);
	PVMax = FMath::Max(InPVMax, 1.f);
	PV = PVMax;
	bFantome = bInFantome;
	SetCanBeDamaged(!bFantome);
	Teinte = bFantome ? FLinearColor(0.15f, 0.65f, 1.f) : CouleurMateriau(Materiau);
	Construire();
}

void AMorceauConstruction::ChangerVariante(int32 NouvelleVariante)
{
	const int32 N = NombreVariantes(Piece);
	const int32 V = ((NouvelleVariante % N) + N) % N;
	if (V == Variante && Morceaux.Num() > 0)
	{
		return;
	}
	Variante = V;
	Construire();
}

void AMorceauConstruction::Teinter(const FLinearColor& Couleur)
{
	if (Teinte.Equals(Couleur))
	{
		return;
	}
	Teinte = Couleur;
	MajCouleur();
}

FBox AMorceauConstruction::Boite() const
{
	FBox B(ForceInit);
	for (const UStaticMeshComponent* C : Morceaux)
	{
		if (C)
		{
			B += C->Bounds.GetBox();
		}
	}
	return B;
}

void AMorceauConstruction::Construire()
{
	using namespace ChellesConstructionMorceau;
	for (UStaticMeshComponent* C : Morceaux)
	{
		if (C)
		{
			C->DestroyComponent();
		}
	}
	Morceaux.Reset();
	if (!Cube)
	{
		Cube = LoadObject<UStaticMesh>(nullptr, CheminCube);
	}
	if (!Matiere)
	{
		if (UMaterialInterface* Base0 = LoadObject<UMaterialInterface>(nullptr, CheminMatiere))
		{
			Matiere = UMaterialInstanceDynamic::Create(Base0, this);
		}
	}
	if (!Cube)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Construction] Cube du moteur introuvable (%s)"), CheminCube);
		return;
	}

	const float S = Case;
	const float H = Hauteur;
	const float E = Epaisseur;
	const float Ds = S * 0.5f;
	const float Dh = H * 0.5f;

	switch (Piece)
	{
	case Mur:
	{
		// Le mur est mince en X, large en Y, haut en Z. Origine = centre du mur.
		if (Variante == 1)
		{
			const float Lp = S * 0.30f; // largeur de la porte
			const float Hp = H * 0.60f; // hauteur de la porte
			const float Cote = (S - Lp) * 0.5f;
			AjouterBoite(FVector(0.f, -Ds + Cote * 0.5f, 0.f), FVector(E, Cote, H));
			AjouterBoite(FVector(0.f, Ds - Cote * 0.5f, 0.f), FVector(E, Cote, H));
			AjouterBoite(FVector(0.f, 0.f, -Dh + Hp + (H - Hp) * 0.5f), FVector(E, Lp, H - Hp));
		}
		else if (Variante == 2)
		{
			const float Lf = S * 0.40f;  // largeur de la fenetre
			const float Bas = H * 0.35f; // allege
			const float Haut = H * 0.75f;
			const float Cote = (S - Lf) * 0.5f;
			AjouterBoite(FVector(0.f, -Ds + Cote * 0.5f, 0.f), FVector(E, Cote, H));
			AjouterBoite(FVector(0.f, Ds - Cote * 0.5f, 0.f), FVector(E, Cote, H));
			AjouterBoite(FVector(0.f, 0.f, -Dh + Bas * 0.5f), FVector(E, Lf, Bas));
			AjouterBoite(FVector(0.f, 0.f, -Dh + Haut + (H - Haut) * 0.5f), FVector(E, Lf, H - Haut));
		}
		else
		{
			AjouterBoite(FVector::ZeroVector, FVector(E, S, H));
		}
		break;
	}
	case Sol:
	{
		// Dalle centree sur la ligne du niveau
		if (Variante == 1)
		{
			const float T = S * 0.40f; // trappe
			const float Bord = (S - T) * 0.5f;
			AjouterBoite(FVector(-Ds + Bord * 0.5f, 0.f, 0.f), FVector(Bord, S, E));
			AjouterBoite(FVector(Ds - Bord * 0.5f, 0.f, 0.f), FVector(Bord, S, E));
			AjouterBoite(FVector(0.f, -Ds + Bord * 0.5f, 0.f), FVector(T, Bord, E));
			AjouterBoite(FVector(0.f, Ds - Bord * 0.5f, 0.f), FVector(T, Bord, E));
		}
		else
		{
			AjouterBoite(FVector::ZeroVector, FVector(S, S, E));
		}
		break;
	}
	case Rampe:
	{
		// Monte vers +X de l'acteur (la variante 1 retourne le sens). Origine = centre de la case, mi-hauteur.
		const float Angle = FMath::RadiansToDegrees(FMath::Atan2(H, S));
		const float Longueur = FMath::Sqrt(S * S + H * H) + E;
		AjouterBoite(FVector::ZeroVector, FVector(Longueur, S, E), FRotator(Variante == 1 ? -Angle : Angle, 0.f, 0.f));
		break;
	}
	case Toit:
	default:
	{
		// Origine = centre de la case, au niveau du bas du toit
		const float Monte = S * 0.375f;
		if (Variante == 1)
		{
			const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Monte, S));
			const float Longueur = FMath::Sqrt(S * S + Monte * Monte) + E;
			AjouterBoite(FVector(0.f, 0.f, Monte * 0.5f), FVector(Longueur, S, E * 0.75f), FRotator(Angle, 0.f, 0.f));
		}
		else
		{
			const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Monte, Ds));
			const float Longueur = FMath::Sqrt(Ds * Ds + Monte * Monte) + E;
			AjouterBoite(FVector(-S * 0.25f, 0.f, Monte * 0.5f), FVector(Longueur, S, E * 0.75f), FRotator(Angle, 0.f, 0.f));
			AjouterBoite(FVector(S * 0.25f, 0.f, Monte * 0.5f), FVector(Longueur, S, E * 0.75f), FRotator(-Angle, 0.f, 0.f));
		}
		break;
	}
	}
	MajCouleur();
}

void AMorceauConstruction::AjouterBoite(const FVector& Centre, const FVector& Taille, const FRotator& Rot)
{
	if (!bFantome)
	{
		AjouterBarre(Centre, Taille, Rot);
		return;
	}
	// Fantome : seulement les 12 aretes de la boite, pour voir a travers
	const float F = ChellesConstructionMorceau::EpaisseurFil;
	const FVector D = Taille * 0.5f;
	const FQuat Q = Rot.Quaternion();
	for (int32 a = -1; a <= 1; a += 2)
	{
		for (int32 b = -1; b <= 1; b += 2)
		{
			AjouterBarre(Centre + Q.RotateVector(FVector(0.f, a * D.Y, b * D.Z)), FVector(Taille.X, F, F), Rot);
			AjouterBarre(Centre + Q.RotateVector(FVector(a * D.X, 0.f, b * D.Z)), FVector(F, Taille.Y, F), Rot);
			AjouterBarre(Centre + Q.RotateVector(FVector(a * D.X, b * D.Y, 0.f)), FVector(F, F, Taille.Z), Rot);
		}
	}
}

void AMorceauConstruction::AjouterBarre(const FVector& Centre, const FVector& Taille, const FRotator& Rot)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Cube);
	C->SetupAttachment(Racine);
	C->SetRelativeTransform(FTransform(Rot, Centre, Taille / 100.f));
	if (bFantome)
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetGenerateOverlapEvents(false);
	}
	else
	{
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		C->SetGenerateOverlapEvents(false);
		// Les rampes a 45 degres doivent rester praticables a pied
		C->SetWalkableSlopeOverride(FWalkableSlopeOverride(EWalkableSlopeBehavior::WalkableSlope_Increase, 55.f));
	}
	if (Matiere)
	{
		C->SetMaterial(0, Matiere);
	}
	C->RegisterComponent();
	Morceaux.Add(C);
}

void AMorceauConstruction::MajCouleur()
{
	if (!Matiere)
	{
		return;
	}
	FLinearColor C = Teinte;
	if (!bFantome)
	{
		// Plus le morceau est abime, plus il est sombre
		const float Etat = PVMax > 0.f ? FMath::Clamp(PV / PVMax, 0.f, 1.f) : 1.f;
		C = Teinte * (0.35f + 0.65f * Etat);
		C.A = 1.f;
	}
	Matiere->SetVectorParameterValue(TEXT("Color"), C);
}

void AMorceauConstruction::Frapper(float Degats)
{
	if (bFantome || Degats <= 0.f || IsPendingKill())
	{
		return;
	}
	PV -= Degats;
	if (PV > 0.f)
	{
		MajCouleur();
		return;
	}
	PV = 0.f;
	if (AConstructionChelles* C = Chef.Get())
	{
		C->MorceauDetruit(this);
	}
	else
	{
		Destroy();
	}
}

float AMorceauConstruction::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Recu = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	Frapper(Recu);
	return Recu;
}
