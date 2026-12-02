// CHELLES 3D - SOUTIEN (2026-12-02, demande Rachid "rendre le jeu plus addictif", niveau 1), UE 4.27.
//
// Recompenser autre chose que les eliminations : chaque geste utile pour l'equipe rapporte des RUBIX
// (la monnaie du jeu, tenue par le plugin ChellesCommerces et gardee d'une partie a l'autre) :
//  - REANIMER un ami (Dernier Refuge F7, PvP avec le kit de survie)       -> lu sur les relais de ces plugins ;
//  - SOIGNER un ami avec le kit de soin (ChellesAccessoires, touche 0)    -> le kit soigne l'ami blesse tout pres ;
//  - PARTAGER DES MUNITIONS : prendre une caisse de munitions pres d'amis -> ils recoivent aussi des munitions ;
//  - RESTER SUR L'OBJECTIF (Mairie a defendre, Dernier Refuge pendant une vague, zone taguee ChellesObjectif)
//    -> RUBIX toutes les 10 s, x2 ;
//  - MARQUER un ennemi : viser un ennemi (clic droit maintenu) un court instant -> un repere orange le montre a
//    tout le monde ; s'il est tue par un autre joueur, celui qui l'a marque gagne des RUBIX.
// Rien a poser dans la carte, AUCUNE touche en plus. Aucun autre plugin n'est necessaire pour compiler :
// tout est lu par le nom (reflexion). Les compteurs de chaque joueur (soins, reanimations...) servent aussi a
// l'ecran de fin de manche (niveau 3).
// Reglages : Plugins\ChellesSoutien\Soutien.txt (Bloc-notes, pas besoin de recompiler).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoutienChelles.generated.h"

class APawn;
class APlayerController;
class AController;
class SWidget;
class UDamageType;

/** Les gestes de soutien (aussi l'ordre des compteurs). */
namespace EGesteSoutien
{
	enum Type : uint8
	{
		Reanimation = 0,
		Soin,
		Munitions,
		Objectif,
		Marquage,
		Autre
	};
}

/** Reglages lus dans Soutien.txt. */
struct FReglagesSoutien
{
	bool bActif = true;
	bool bAfficher = true;

	// RUBIX par geste
	int32 GainReanimation = 15;
	int32 GainSoin = 8;
	int32 GainMunitions = 6;      // par ami servi (au plus MunitionsAmisMax)
	int32 GainObjectif = 3;       // toutes les ObjectifIntervalle secondes, puis x ObjectifMultiplicateur
	int32 GainMarquage = 4;

	// Objectif
	float ObjectifRayon = 1500.f;     // cm
	float ObjectifIntervalle = 10.f;  // s
	float ObjectifMultiplicateur = 2.f;
	bool bObjectifMairie = true;
	bool bObjectifRefuge = true;
	bool bObjectifZones = true;       // acteurs tagues ChellesObjectif dans la carte

	// Munitions partagees
	float MunitionsRayon = 1000.f;    // cm autour de celui qui prend la caisse
	int32 MunitionsMitrailleuse = 50;
	int32 MunitionsFlammes = 35;
	int32 MunitionsAmisMax = 3;

	// Marquage
	bool bMarquage = true;
	float MarquageVisee = 0.6f;       // s a viser le meme ennemi
	float MarquageDuree = 12.f;       // s que dure le repere
	float MarquagePortee = 8000.f;    // cm
	int32 MarquageMax = 3;            // reperes en meme temps par joueur
	bool bMarquageMemeSiTuLeTues = false;

	// Sons
	FString SonSoutien = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_LapComplete_Cue.UI_LapComplete_Cue");
	FString SonMarque = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_Countdown_Cue.UI_Countdown_Cue");

	/** Lit Plugins\ChellesSoutien\Soutien.txt (les cles absentes gardent leur valeur par defaut). */
	void Lire();
};

/** Un relais par joueur, cree par le serveur (existe aussi en solo). Vu par tous (ecran de fin de manche). */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESSOUTIEN_API ARelaisSoutien : public AActor
{
	GENERATED_BODY()

public:
	ARelaisSoutien();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** La machine du joueur a vise un ennemi assez longtemps : le serveur le marque pour tout le monde. */
	UFUNCTION(Server, Reliable)
	void ServeurMarquer(AActor* Cible);

	/** Le serveur annonce un geste de soutien recompense : la machine du joueur ajoute les RUBIX et l'affiche. */
	UFUNCTION(Client, Reliable)
	void ClientSoutien(uint8 Geste, int32 Rubix, const FString& Detail);

	UPROPERTY(Replicated)
	FString Nom;

	/** Compteurs de la partie, dans l'ordre d'EGesteSoutien (Objectif = secondes passees dessus). */
	UPROPERTY(Replicated)
	TArray<int32> Compteurs;

	UPROPERTY(Replicated)
	int32 RubixSoutien = 0;

	/** Le joueur est sur un objectif en ce moment (affiche "SUR L'OBJECTIF x2"). */
	UPROPERTY(Replicated)
	bool bSurObjectif = false;

	int32 Compteur(uint8 Geste) const { return Compteurs.IsValidIndex(Geste) ? Compteurs[Geste] : 0; }

private:
	class ASoutienChelles* Gestionnaire() const;
};

/** Repere pose sur un ennemi marque. Replique a tous ; disparait au bout de MarquageDuree secondes. */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESSOUTIEN_API AMarqueSoutien : public AActor
{
	GENERATED_BODY()

public:
	AMarqueSoutien();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;

	UPROPERTY(Replicated)
	AActor* Cible = nullptr;

	UPROPERTY(Replicated)
	FString NomMarqueur;

	// ---- Serveur
	TWeakObjectPtr<APlayerController> Marqueur;
	TWeakObjectPtr<AController> DernierTireur;
	float HeureCoup = -100.f;

	void Ecouter(AActor* Ennemi);

	UFUNCTION()
	void QuandTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur);
};

/** Gestionnaire, un par machine (ajoute tout seul au Play). */
UCLASS(NotPlaceable, Transient)
class CHELLESSOUTIEN_API ASoutienChelles : public AActor
{
	GENERATED_BODY()

public:
	ASoutienChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Serveur. Porte d'entree pour les autres plugins (appelee par son nom) : Joueur a fait Fois fois le geste Action
	 * ("Reanimation", "Soin", "Munitions", "Objectif", "Marquage").
	 */
	UFUNCTION()
	void SignalerSoutien(APlayerController* Joueur, const FString& Action, int32 Fois);

	/** Console : Chelles.Soutien [Info|Relire|Test] */
	void Commande(const TArray<FString>& Arguments);

	// ---- Serveur
	void MarquerServeur(ARelaisSoutien* R, AActor* Cible);
	// ---- Machine du joueur
	void SoutienLocal(uint8 Geste, int32 Rubix, const FString& Detail);

	// ---- Lu par l'ecran
	const FReglagesSoutien& LireReglages() const { return Reglages; }
	FString TexteAnnonce() const { return Annonce; }
	FString TexteGainAnnonce() const { return GainAnnonce; }
	float AgeDeLAnnonce() const { return AgeAnnonce; }
	bool SurObjectif() const;
	bool EcranVisible() const;
	APlayerController* PCLocal() const;
	/** Reperes a dessiner (ennemis marques encore vivants). */
	void Reperes(TArray<AMarqueSoutien*>& Liste) const;

	static bool EstEnnemi(const AActor* Acteur);
	static bool EstMort(const AActor* Acteur);
	static FString NomGeste(uint8 Geste);

private:
	// ---- Reseau
	ARelaisSoutien* RelaisDe(APlayerController* PC) const;
	void GererRelais();
	void TrouverClasses();

	// ---- Serveur
	void Recompenser(APlayerController* PC, uint8 Geste, int32 Fois, const FString& Detail);
	void SuivreReanimations();
	void SuivreCaisses();
	void SuivreObjectifs(float Dt);
	void SuivreMarques();
	bool CentreObjectif(TArray<FVector>& Centres) const;
	int32 DonnerMunitions(APlayerController* PC, const TCHAR* Propriete, int32 Quantite) const;

	// ---- Machine du joueur
	void JoueurLocal(float Dt);
	void Viser(APlayerController* PC, float Dt);
	void DonnerRubixLocaux(int32 Quantite, const FString& Raison) const;
	void Son(const FString& Chemin, float Volume) const;
	void CreerEcran();
	void RetirerEcran();

	FReglagesSoutien Reglages;

	// Classes des autres plugins (trouvees par leur nom, nullptr si le plugin est absent)
	UClass* ClasseSurvieRelais = nullptr;
	UClass* ClassePvPRelais = nullptr;
	UClass* ClasseCaisseMunitions = nullptr;
	UClass* ClasseArsenalRelais = nullptr;
	UClass* ClasseMissions = nullptr;
	UClass* ClasseSurvie = nullptr;
	UClass* ClasseStandRefuge = nullptr;

	// ---- Etat serveur
	TMap<TWeakObjectPtr<AActor>, int32> Releves;      // relais Survie / PvP -> reanimations deja comptees
	TMap<TWeakObjectPtr<AActor>, bool> Caisses;       // caisse de munitions -> vide ?
	TMap<TWeakObjectPtr<APlayerController>, float> TempsObjectif;
	TMap<TWeakObjectPtr<APlayerController>, float> DernierMarquage;
	TArray<TWeakObjectPtr<AActor>> Zones;              // acteurs tagues ChellesObjectif
	float ProchainesZones = 0.f;
	float ProchainRelais = 0.f;
	float ProchainSuivi = 1.f;

	// ---- Etat local
	TWeakObjectPtr<AActor> CibleVisee;
	float TempsVisee = 0.f;
	float ProchaineVisee = 0.f;
	TWeakObjectPtr<AActor> DejaDemande;
	FString Annonce;
	FString GainAnnonce;
	float AgeAnnonce = 100.f;
	TSharedPtr<SWidget> Ecran;
};
