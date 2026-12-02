// CHELLES 3D - AVANTAGES (2026-12-02, demande Rachid "rendre le jeu plus addictif", niveau 2), UE 4.27.
//
// Des parties differentes a chaque fois :
//  - au debut de chaque manche (arrivee en jeu, nouvelle manche PvP, nouvelle partie du DERNIER REFUGE) et apres
//    chaque mort, le joueur choisit 1 CARTE D'AVANTAGE parmi 3 tirees au hasard (clic sur la carte, 15 s pour choisir) ;
//  - la carte dure jusqu'a la mort ou la manche suivante ;
//  - chaque mort donne 1 POINT DE COMPENSATION (3 au plus) : au prochain tirage, une carte par point est PUISSANTE
//    (effet double). Les points sont utilises a ce tirage : ils ne valent que pour cette manche.
// Le serveur tire et applique les cartes (vitesse, saut, degats reduits, regeneration, munitions, second souffle...).
// RUBIX (ChellesCommerces) et XP (ChellesPouvoirs) sont donnes sur la machine du joueur, par leur nom.
// Aucune touche ajoutee. Reglages : Plugins\ChellesAvantages\Avantages.txt.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AvantagesChelles.generated.h"

class ACharacter;
class APawn;
class APlayerController;
class AController;
class SWidget;
class UDamageType;

namespace EAvantage
{
	enum Type : uint8
	{
		Sprinteur = 0,   // course + Valeur %
		Kangourou,       // saut + Valeur %
		Blinde,          // Valeur % des degats rendus
		Regeneration,    // + Valeur PV par seconde
		Ravitaille,      // + Valeur munitions de mitrailleuse (et 60 % en lance-flammes) tout de suite puis toutes les 90 s
		SecondSouffle,   // une fois : sous 25 % de vie, remonte a Valeur % de vie
		Pactole,         // + Valeur RUBIX tout de suite
		Erudit,          // + Valeur XP tout de suite
		Nombre,
		Aucun = 255
	};
}

struct FReglagesAvantages
{
	bool bActif = true;
	bool bAuDepart = true;        // carte en arrivant dans la partie
	bool bApresMort = true;       // carte a chaque reapparition
	float Delai = 15.f;           // s pour choisir (sinon la 1re carte)
	int32 PointsMax = 3;
	float Normal[EAvantage::Nombre] = { 10.f, 25.f, 10.f, 1.f, 80.f, 50.f, 25.f, 40.f };
	float Puissant[EAvantage::Nombre] = { 20.f, 50.f, 20.f, 2.f, 160.f, 80.f, 60.f, 100.f };
	FString SonCarte = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_Countdown_Cue.UI_Countdown_Cue");
	FString SonChoix = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_LapComplete_Cue.UI_LapComplete_Cue");

	void Lire();
	float Valeur(uint8 Carte, bool bPuissante) const
	{
		return Carte < EAvantage::Nombre ? (bPuissante ? Puissant[Carte] : Normal[Carte]) : 0.f;
	}
};

/** Un relais par joueur (seul son joueur le recoit). */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESAVANTAGES_API ARelaisAvantages : public AActor
{
	GENERATED_BODY()

public:
	ARelaisAvantages();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Le serveur propose 3 cartes (bit i de Puissantes = carte i puissante). */
	UFUNCTION(Client, Reliable)
	void ClientProposer(const TArray<uint8>& Cartes, uint8 Puissantes, float Delai);

	/** Course et saut multiplies (le mouvement est predit sur la machine du joueur). */
	UFUNCTION(Client, Reliable)
	void ClientMouvement(float MultVitesse, float MultSaut);

	/** Carte choisie : effets immediats sur la machine du joueur (RUBIX, XP) et annonce. */
	UFUNCTION(Client, Reliable)
	void ClientCarte(uint8 LaCarte, bool bEstPuissante, const FString& Annonce);

	UFUNCTION(Server, Reliable)
	void ServeurChoisir(uint8 Index);

	/** Carte en cours (Aucun = 255), puissante ou non, points de compensation. */
	UPROPERTY(Replicated)
	uint8 Carte = EAvantage::Aucun;

	UPROPERTY(Replicated)
	bool bPuissante = false;

	UPROPERTY(Replicated)
	int32 Points = 0;

private:
	class AAvantagesChelles* Gestionnaire() const;
};

/** Etat d'un joueur (serveur). */
struct FEtatAvantages
{
	TWeakObjectPtr<ACharacter> Perso;
	bool bAvaitPerso = false;
	bool bMort = false;
	TArray<uint8> Proposees;
	uint8 Masque = 0;
	float FinChoix = -1.f;
	uint8 Carte = EAvantage::Aucun;
	bool bPuissante = false;
	int32 Points = 0;
	float ProchainRavitaillement = 0.f;
	bool bSouffleUtilise = false;
	float VitesseBase = 0.f;
	float SautBase = 0.f;
};

UCLASS(NotPlaceable, Transient)
class CHELLESAVANTAGES_API AAvantagesChelles : public AActor
{
	GENERATED_BODY()

public:
	AAvantagesChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.Avantages [Info|Relire|Tirage|Points N] */
	void Commande(const TArray<FString>& Arguments);

	// ---- Serveur
	void ChoisirServeur(ARelaisAvantages* R, uint8 Index);

	UFUNCTION()
	void JoueurTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur);

	// ---- Machine du joueur
	void ProposerLocal(const TArray<uint8>& Cartes, uint8 Puissantes, float Delai);
	void MouvementLocal(float MultVitesse, float MultSaut);
	void CarteLocale(uint8 Carte, bool bPuissante, const FString& Message);
	/** Clic sur une carte de la fenetre. */
	void Cliquer(int32 Index);

	// ---- Lu par l'ecran
	const FReglagesAvantages& LireReglages() const { return Reglages; }
	static FString NomCarte(uint8 Carte);
	FString TexteCarte(uint8 Carte, bool bPuissante) const;
	FString TexteBandeau() const;
	FString TexteAnnonce() const { return Annonce; }
	float AgeDeLAnnonce() const { return AgeAnnonce; }
	float SecondesPourChoisir() const;
	bool EcranVisible() const;
	APlayerController* PCLocal() const;

private:
	ARelaisAvantages* RelaisDe(APlayerController* PC) const;
	void GererRelais();

	// ---- Serveur
	void TickServeur(float Maintenant);
	void SuivreManches();
	void Proposer(APlayerController* PC, FEtatAvantages& E);
	void Appliquer(APlayerController* PC, FEtatAvantages& E);
	void Retirer(APlayerController* PC, FEtatAvantages& E);
	void MettreAJourRelais(APlayerController* PC, const FEtatAvantages& E);
	void DonnerMunitions(APlayerController* PC, int32 Mitrailleuse, int32 Flammes) const;

	// ---- Machine du joueur
	void JoueurLocal(float Dt);
	void OuvrirFenetre();
	void FermerFenetre();
	void DonnerRubixLocaux(int32 Quantite) const;
	void DonnerXPLocale(int32 Quantite) const;
	void Son(const FString& Chemin, float Volume) const;
	void CreerEcran();
	void RetirerEcran();
	TSharedRef<SWidget> CreerFenetre();

	FReglagesAvantages Reglages;

	UClass* ClassePvP = nullptr;
	UClass* ClasseSurvie = nullptr;
	UClass* ClasseArsenalRelais = nullptr;

	// ---- Etat serveur
	TMap<TWeakObjectPtr<APlayerController>, FEtatAvantages> Etats;
	float ProchainRelais = 0.f;
	float ProchainSuivi = 1.f;
	float ProchaineRegen = 0.f;
	int32 MancheVue = -1;
	int32 VagueVue = -1;

	// ---- Etat local
	TArray<uint8> CartesLocales;
	uint8 PuissantesLocales = 0;
	float FinChoixLocal = -1.f;
	bool bChoixEnAttente = false;
	bool bFenetreOuverte = false;
	bool bCurseurAvant = false;
	TWeakObjectPtr<ACharacter> PersoLocal;
	float VitesseLocale = 0.f;
	float SautLocal = 0.f;
	float MultVitesseLocal = 1.f;
	float MultSautLocal = 1.f;
	FString Annonce;
	float AgeAnnonce = 100.f;
	TSharedPtr<SWidget> Ecran;
	TSharedPtr<SWidget> Fenetre;
};
