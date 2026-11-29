// CHELLES 3D - Caisse du temps de jeu (2026-11-29, demande Rachid "temps passe recompense"), UE 4.27.
//
// Toutes les 30 minutes de jeu, une CAISSE DE BUTIN apparait devant le joueur :
//  - le temps est compte sur le PC du joueur (Saved\SaveGames\ChellesCaisseTemps.sav), seulement quand il joue
//    vraiment : pas en pause, pas dans un menu (souris visible), pas s'il reste sans bouger plus de 3 minutes ;
//  - le temps deja fait est garde d'une partie a l'autre (25 min aujourd'hui + 5 min demain = une caisse) ;
//  - c'est le SERVEUR (VPS, ou le PC en solo) qui pose la caisse, tire sa rarete (commune, rare, legendaire)
//    et donne la vie / les munitions ; les PIECES (plugin ChellesCommerces) et l'XP (ChellesPouvoirs) sont
//    ajoutees sur le PC du joueur, la ou elles sont sauvegardees ;
//  - la caisse s'ouvre toute seule quand on passe dessus : AUCUNE touche a apprendre.
// Ne depend d'aucun autre plugin a la compilation : pieces, XP et munitions sont donnees par leur nom.
// Reglages : Plugins\ChellesCaisseTemps\CaisseTemps.txt (Bloc-notes, pas besoin de recompiler).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "CaisseTempsTypes.h"
#include "CaisseTempsChelles.generated.h"

class APawn;
class APlayerController;
class SWidget;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/** Temps de jeu du joueur, sauvegarde sur sa machine. */
UCLASS()
class CHELLESCAISSETEMPS_API UCaisseTempsSauvegarde : public USaveGame
{
	GENERATED_BODY()

public:
	/** Secondes jouees depuis la derniere caisse. */
	UPROPERTY()
	float Secondes = 0.f;

	/** Nombre de caisses gagnees depuis le debut. */
	UPROPERTY()
	int32 Caisses = 0;

	/** Une caisse gagnee pas encore ouverte (elle revient a la prochaine partie). */
	UPROPERTY()
	bool bCaisseEnAttente = false;

	UPROPERTY()
	int32 TotalPieces = 0;

	UPROPERTY()
	int32 TotalXP = 0;

	UPROPERTY()
	double SecondesTotal = 0.0;
};

/** La caisse posee au sol, vue seulement par son joueur. */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESCAISSETEMPS_API ACaisseTemps : public AActor
{
	GENERATED_BODY()

public:
	ACaisseTemps();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(ReplicatedUsing = OnRep_Etat)
	uint8 Rarete = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Etat)
	bool bOuvert = false;

	/** Serveur : ouvre la caisse (elle disparait quelques secondes apres). */
	void Ouvrir();

	FVector Centre() const;

	/** Serveur : secondes passees loin de son joueur. */
	float TempsLoin = 0.f;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnRep_Etat();

private:
	void Habiller();
	void Colorer(UStaticMeshComponent* C, const FLinearColor& Couleur);

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	USceneComponent* Racine;

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	UStaticMeshComponent* Modele;

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	UStaticMeshComponent* Colonne;

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	UPointLightComponent* Lumiere;

	float Temps = 0.f;
	bool bHabille = false;
	bool bHabilleOuvert = false;
	bool bSonJoue = false;
};

/** Un relais par joueur, cree par le serveur (existe aussi en solo). */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESCAISSETEMPS_API ARelaisCaisseTemps : public AActor
{
	GENERATED_BODY()

public:
	ARelaisCaisseTemps();

	/** Le joueur a fini ses 30 minutes : Numero = numero de sa caisse (1, 2, 3...). */
	UFUNCTION(Server, Reliable)
	void ServeurDemanderCaisse(int32 Numero, bool bTest);

	/** La caisse est posee (bRappel = elle a suivi le joueur). */
	UFUNCTION(Client, Reliable)
	void ClientCaisseArrivee(uint8 Rarete, bool bRappel);

	/** La caisse est ouverte : pieces et XP a ajouter sur la machine du joueur. */
	UFUNCTION(Client, Reliable)
	void ClientRecompense(uint8 Rarete, int32 Pieces, int32 XP, const FString& Texte);

	// ---- Etat serveur
	TWeakObjectPtr<ACaisseTemps> Caisse;
	int32 DernierNumero = 0;
	float DerniereCaisse = -1.f;

private:
	class ACaisseTempsChelles* Gestionnaire() const;
};

UCLASS(NotPlaceable, Transient)
class CHELLESCAISSETEMPS_API ACaisseTempsChelles : public AActor
{
	GENERATED_BODY()

public:
	ACaisseTempsChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.CaisseTemps [Info|Relire|Caisse|Temps N] */
	void Commande(const TArray<FString>& Arguments);

	// ---- Serveur (appele par le relais)
	void DemanderCaisseServeur(ARelaisCaisseTemps* R, int32 Numero, bool bTest);

	// ---- Machine du joueur (appele par le relais)
	void CaisseArriveeLocale(uint8 Rarete, bool bRappel);
	void RecompenseLocale(uint8 Rarete, int32 Pieces, int32 XP, const FString& Texte);

	// ---- Lu par l'ecran (Slate)
	const ChellesCaisseTemps::FReglagesCaisseTemps& LireReglages() const { return Reglages; }
	FString TexteCompteur() const;
	FLinearColor CouleurCompteur() const;
	float Progression() const;
	FString TexteAnnonce() const { return Annonce; }
	FString TexteDetail() const { return Detail; }
	FLinearColor CouleurAnnonce() const { return CouleurAnn; }
	float AgeAnnonce() const { return AgeAnn; }
	bool EcranVisible() const;

private:
	// ---- Reseau
	APlayerController* PCLocal() const;
	ARelaisCaisseTemps* RelaisDe(APlayerController* PC) const;
	void GererRelais();

	// ---- Serveur
	void GererCaisses(float Dt);
	bool PoserCaisse(ARelaisCaisseTemps* R, ACaisseTemps* Existante);
	void OuvrirCaisse(ARelaisCaisseTemps* R, ACaisseTemps* C);
	bool Soigner(APawn* Pion) const;
	int32 AjouterMunitions(APlayerController* PC, const TCHAR* Propriete, int32 Quantite) const;

	// ---- Joueur local
	void JoueurLocal(float Dt);
	bool EnJeu(APlayerController* PC) const;
	bool Absent(APlayerController* PC, float Maintenant);
	void DonnerPiecesLocales(int32 Quantite);
	void DonnerXPLocale(int32 Quantite);
	bool DonnerMeubleLocal();
	void Charger();
	void Sauver();
	FString NomSauvegarde() const;
	void Son(const FString& Chemin, float Volume) const;
	void Annoncer(const FString& Titre, const FString& Texte, const FLinearColor& Couleur);
	void CreerEcran();
	void RetirerEcran();
	ACaisseTemps* MaCaisse() const;

	ChellesCaisseTemps::FReglagesCaisseTemps Reglages;

	UPROPERTY(Transient)
	UCaisseTempsSauvegarde* Sauvegarde = nullptr;

	// ---- Etat serveur
	float ProchainRelais = 0.f;
	float ProchainControle = 0.f;

	// ---- Etat local
	float AttenteDepart = 10.f;     // s apres le Play avant de compter / redemander une caisse
	bool bModifie = false;
	float ProchaineSauvegarde = 30.f;
	float ProchaineDemande = 0.f;
	bool bCaisseVue = false;        // le serveur a confirme que la caisse est posee
	bool bTestDemande = false;
	bool bAbsent = false;
	bool bEnJeu = false;
	float DerniereActivite = 0.f;
	FVector DernierLieu = FVector::ZeroVector;
	FRotator DerniereVue = FRotator::ZeroRotator;
	FString Annonce;
	FString Detail;
	FLinearColor CouleurAnn = FLinearColor::White;
	float AgeAnn = 100.f;
	TSharedPtr<SWidget> Ecran;
};
