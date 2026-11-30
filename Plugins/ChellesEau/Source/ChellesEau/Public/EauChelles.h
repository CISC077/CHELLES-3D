// CHELLES 3D - Eau vivante : les objets physiques flottent sur la riviere et le lac, la riviere les emporte.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObjetFlottantChelles.h"
#include "EauChelles.generated.h"

class UPrimitiveComponent;

/** Gestionnaire pose tout seul au lancement de la map (un par monde). Calcule uniquement sur le serveur / en solo. */
UCLASS(NotPlaceable, Transient)
class CHELLESEAU_API AEauChelles : public AActor
{
	GENERATED_BODY()

public:
	AEauChelles();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.Eau [Info|Objet sorte|Aller|Lac|Relire|Vitesse N|Vider] */
	void Commande(const TArray<FString>& Arguments, FOutputDevice& Sortie);

	/** Ce que l'eau fait a un point du monde */
	struct FSonde
	{
		bool bEau = false;          // le point est au-dessus de l'eau (vue du ciel)
		bool bRiviere = false;
		float Surface = 0.f;        // hauteur de la surface (monde, cm)
		FVector Courant = FVector::ZeroVector; // vitesse de l'eau (cm/s)
		int32 Segment = INDEX_NONE; // segment de riviere le plus proche
		int32 Troncon = INDEX_NONE;
		float T = 0.f;              // position sur ce segment (0..1, hors bornes = avant/apres)
		float Lateral = 0.f;        // distance au milieu de la riviere (cm, signee)
		float DemiLargeur = 0.f;
		bool bApresFinTroncon = false; // juste apres la fin d'un morceau (route au-dessus ou fin de la riviere)
	};
	bool Sonder(const FVector& Point, FSonde& Sonde) const;

private:
	struct FReglages
	{
		bool bActif = true;
		float Vitesse = 140.f;
		float VitesseLac = 25.f;
		float Vagues = 3.f;
		float Enfoncement = 0.3f;
		float EnfoncementMax = 6.f;
		int32 ObjetsRiviere = 5;
		int32 ObjetsLac = 1;
		bool bToutFlotte = true;
		float MasseMax = 800.f;
		int32 MaxFlottants = 40;
		float DureeObjet = 600.f;
	};

	struct FFlottant
	{
		TWeakObjectPtr<UPrimitiveComponent> Corps;
		float HorsEau = 0.f;
		float Phase = 0.f;
		bool bAuto = false;
	};

	FReglages R;

	// riviere (monde)
	TArray<FVector> Points;
	TArray<float> DemiL;
	TArray<int32> Debuts;
	FBox BoiteRiviere;
	bool bRiviere = false;

	// lac (monde)
	TArray<FVector2D> Bord;
	FVector LacCentre = FVector::ZeroVector;
	float RayonLac = 0.f;
	FBox BoiteLac;
	bool bLac = false;

	TArray<FFlottant> Flottants;
	TArray<TWeakObjectPtr<AObjetFlottantChelles>> Lances;

	float Temps = 0.f;
	float ProchaineRecherche = 0.f;
	int32 Recherches = 0;
	float ProchainScan = 0.f;
	bool bAutosPoses = false;

	bool Autorite() const;
	void LireReglages();
	bool TrouverEau();
	void Scanner();
	void Ajouter(UPrimitiveComponent* Corps, bool bAuto);
	bool Pousser(FFlottant& F, float Dt);
	void PoserAutos();
	FVector PointAuHasard(bool bLacPlutot) const;
	AObjetFlottantChelles* Lacher(uint8 Sorte, const FVector& Lieu, bool bAuto);
	bool DansLac(const FVector& P) const;
	void Dire(const FString& Texte, FOutputDevice& Sortie) const;
};
