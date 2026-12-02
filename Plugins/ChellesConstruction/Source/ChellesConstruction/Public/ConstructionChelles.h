// CHELLES 3D - Mode CONSTRUCTION : murs, sols, rampes et toits poses sur une grille, en bois / brique / metal.
// Lance par le bouton CONSTRUCTION du menu (commande console "Chelles.Construction 1"). Solo.
// Mecanique de genre originale CHELLES 3D : noms, couleurs et interface propres au projet.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ConstructionChelles.generated.h"

class APlayerController;
class UInputComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class SWidget;
class AConstructionChelles;

namespace ChellesConstruction
{
	/** Outils de la barre (touches 1 a 5). */
	enum EOutil : int32
	{
		Mur, Sol, Rampe, Toit, Pioche,
		NombreOutils
	};

	enum EMateriau : int32
	{
		Bois, Brique, Metal,
		NombreMateriaux
	};

	const TCHAR* NomOutil(int32 Outil);
	const TCHAR* NomMateriau(int32 Materiau);
	FLinearColor CouleurMateriau(int32 Materiau);
	int32 NombreVariantes(int32 Piece);
	const TCHAR* NomVariante(int32 Piece, int32 Variante);
}

/** Un morceau de construction (mur, sol, rampe, toit). Aussi utilise comme FANTOME (apercu en fil de fer). */
UCLASS(NotPlaceable, Transient)
class CHELLESCONSTRUCTION_API AMorceauConstruction : public AActor
{
	GENERATED_BODY()

public:
	AMorceauConstruction();

	/** A appeler juste apres l'apparition. */
	void Configurer(int32 InPiece, int32 InVariante, int32 InMateriau, float InCase, float InHauteur, float InPVMax, bool bInFantome);
	void ChangerVariante(int32 NouvelleVariante);
	/** Fantome : couleur du fil de fer (bleu = possible, rouge = impossible). */
	void Teinter(const FLinearColor& Couleur);
	/** Degats (armes, pioche). Detruit le morceau a 0 PV et previent le chef de chantier. */
	void Frapper(float Degats);
	FBox Boite() const;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	int32 GetPiece() const { return Piece; }
	int32 GetVariante() const { return Variante; }
	int32 GetMateriau() const { return Materiau; }
	float GetPV() const { return PV; }
	float GetPVMax() const { return PVMax; }

	// Renseignes par le chef de chantier
	float Base = 0.f;
	bool bAncre = false;
	FString Cle;
	TWeakObjectPtr<AConstructionChelles> Chef;

private:
	void Construire();
	void AjouterBoite(const FVector& Centre, const FVector& Taille, const FRotator& Rot = FRotator::ZeroRotator);
	void AjouterBarre(const FVector& Centre, const FVector& Taille, const FRotator& Rot);
	void MajCouleur();

	int32 Piece = 0;
	int32 Variante = 0;
	int32 Materiau = 0;
	float Case = 400.f;
	float Hauteur = 400.f;
	float PV = 100.f;
	float PVMax = 100.f;
	bool bFantome = false;
	FLinearColor Teinte = FLinearColor::White;

	UPROPERTY(Transient)
	USceneComponent* Racine = nullptr;
	UPROPERTY(Transient)
	TArray<UStaticMeshComponent*> Morceaux;
	UPROPERTY(Transient)
	UMaterialInstanceDynamic* Matiere = nullptr;
	UPROPERTY(Transient)
	UStaticMesh* Cube = nullptr;
};

/** Chef de chantier : outils, apercu, stock de materiaux, sauvegarde, HUD. Un seul par partie. */
UCLASS(NotPlaceable, Transient)
class CHELLESCONSTRUCTION_API AConstructionChelles : public AActor
{
	GENERATED_BODY()

public:
	AConstructionChelles();

	static AConstructionChelles* Trouver(UWorld* Monde);
	static AConstructionChelles* Activer(UWorld* Monde);
	static void Arreter(UWorld* Monde);
	/** Console : Chelles.Construction [1|0|Effacer|Stock N|Relire|Info] */
	static void Commande(UWorld* Monde, const TArray<FString>& Arguments);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float Delta) override;

	// ------------------------------------------------ pour le HUD
	int32 GetOutil() const { return Outil; }
	int32 GetMateriauChoisi() const { return MateriauChoisi; }
	int32 GetStock(int32 M) const { return Stocks.IsValidIndex(M) ? Stocks[M] : 0; }
	int32 GetCout() const { return Cout; }
	bool OutilEnMain() const { return bEnMain; }
	bool StockInfini() const { return bInfini; }
	int32 NombrePieces() const;
	FString TexteMessage() const;
	FString TexteAide() const;
	FString TexteCible() const { return Cible; }
	FString NomToucheOutil() const;

	/** Appele par un morceau detruit par des degats. */
	void MorceauDetruit(AMorceauConstruction* Morceau);

private:
	// ------------------------------------------------ entrees
	void BrancherEntrees(APlayerController* PC);
	void Debrancher();
	void BasculerOutil();
	void ChoisirOutil(int32 NouvelOutil);
	void Outil1() { ChoisirOutil(ChellesConstruction::Mur); }
	void Outil2() { ChoisirOutil(ChellesConstruction::Sol); }
	void Outil3() { ChoisirOutil(ChellesConstruction::Rampe); }
	void Outil4() { ChoisirOutil(ChellesConstruction::Toit); }
	void Outil5() { ChoisirOutil(ChellesConstruction::Pioche); }
	void MoletteHaut();
	void MoletteBas();
	void Tourner();
	void ClicGaucheAppui();
	void ClicGaucheLache();
	void ClicDroitAppui();
	void ClicDroitLache() {}
	bool Maj() const;

	// ------------------------------------------------ chantier
	APlayerController* Joueur() const;
	bool Vue(FVector& Lieu, FRotator& Rot) const;
	struct FCible
	{
		bool bTrouvee = false;
		bool bPossible = false;
		int32 Piece = 0;
		int32 Variante = 0;
		FTransform Transfo;
		FString Cle;
		float Base = 0.f;
		bool bAncre = false;
		FString Raison;
	};
	void CalculerCible(FCible& C);
	float SolSous(const FVector& Point, AMorceauConstruction** MorceauSol) const;
	AMorceauConstruction* MorceauVise(float Portee) const;
	bool Touche(const FBox& Boite, const AMorceauConstruction* Sauf) const;
	void Poser();
	void Recolter();
	void Demonter();
	void Editer();
	void Retirer(AMorceauConstruction* Morceau, bool bRembourser);
	void VerifierSolidite();
	AMorceauConstruction* CreerMorceau(int32 Piece, int32 Variante, int32 Materiau, const FTransform& Transfo, float BaseZ, bool bAncreSol, const FString& CleCase, float PVDepart);
	void MajFantome();
	void Message(const FString& Texte);
	void Ajouter(int32 Materiau, int32 Quantite);

	// ------------------------------------------------ reglages (Construction.txt du plugin) et sauvegarde
	void LireReglages();
	FString FichierSauvegarde() const;
	void Sauver();
	void Charger(bool bAvecMorceaux);
	void ToutEffacer();

	float Case = 400.f;
	float Hauteur = 400.f;
	float Portee = 1000.f;
	int32 Cout = 10;
	int32 Remboursement = 50;
	int32 Maximum = 999;
	TArray<int32> StocksDepart;
	TArray<float> PVMateriaux;
	TArray<int32> Recoltes;
	float DegatsPioche = 50.f;
	bool bInfini = false;
	bool bSauvegarde = true;
	FKey ToucheOutil;
	bool bAvecAlt = true;

	// ------------------------------------------------ etat
	int32 Outil = ChellesConstruction::Mur;
	int32 MateriauChoisi = ChellesConstruction::Bois;
	int32 Tour = 0;
	TArray<int32> Stocks;
	bool bEnMain = false;
	bool bOutilPousse = false;
	bool bClicGauche = false;
	double DernierCoup = 0.0;
	FString DerniereCle;
	TWeakObjectPtr<APlayerController> PCBranche;
	bool bModifie = false;
	double DernierChangement = 0.0;
	bool bSoliditeAVerifier = false;
	double HeureSolidite = 0.0;

	UPROPERTY(Transient)
	UInputComponent* EntreesBase = nullptr;
	UPROPERTY(Transient)
	UInputComponent* EntreesOutil = nullptr;
	UPROPERTY(Transient)
	AMorceauConstruction* Fantome = nullptr;
	UPROPERTY(Transient)
	TArray<AMorceauConstruction*> Pieces;

	TMap<FString, TWeakObjectPtr<AMorceauConstruction>> Occupe;
	FCible CibleActuelle;
	FString Cible;
	FString TexteMsg;
	double FinMessage = 0.0;

	TSharedPtr<SWidget> Hud;
};
