// CHELLES 3D - RYTHME (2026-12-02, demande Rachid "rendre le jeu plus addictif", niveau 3), UE 4.27.
//
// Rendre les moments de plaisir plus denses :
//  - REAPPARITION RAPIDE : 3 s apres la mort (compte a rebours a l'ecran) en balade libre et en PvP.
//    Le DERNIER REFUGE garde ses regles (les morts reviennent entre deux vagues) ;
//  - RETOUR DE KILL : "ELIMINE", series (DOUBLE, TRIPLE...), croix au centre, son et petite secousse ;
//  - EVENEMENTS SURPRISE de temps en temps : LARGAGE (une caisse tombe du ciel pres des joueurs : RUBIX, vie,
//    munitions), BROUILLARD (1 minute), ADRENALINE (tout le monde court plus vite 45 s) ;
//  - ECRAN DE FIN DE MANCHE (PvP, Dernier Refuge) : qui a fait le plus d'eliminations, de soins, de reanimations,
//    de temps sur l'objectif, de munitions fournies, de marquages (compteurs de ChellesSoutien).
// Aucune touche ajoutee, aucun autre plugin necessaire pour compiler (tout est lu par le nom).
// Reglages : Plugins\ChellesRythme\Rythme.txt.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RythmeChelles.generated.h"

class APawn;
class APlayerController;
class AController;
class SWidget;
class UDamageType;
class UStaticMeshComponent;
class UPointLightComponent;
class AExponentialHeightFog;

namespace EEvenementRythme
{
	enum Type : uint8
	{
		Largage = 0,
		Brouillard,
		Adrenaline,
		Nombre,
		LargageOuvert = 10,
		Fin = 11
	};
}

struct FReglagesRythme
{
	bool bActif = true;
	// Reapparition
	bool bReapparition = true;
	float DelaiReapparition = 3.f;
	// Kills
	bool bRetourKill = true;
	float Secousse = 0.5f;        // 0 = pas de secousse
	float SerieSecondes = 4.f;
	// Evenements
	bool bEvenements = true;
	float PremierEvenement = 300.f;  // s apres le debut
	float EcartMin = 480.f;          // s entre deux evenements
	float EcartMax = 900.f;
	bool bLargage = true;
	bool bBrouillard = true;
	bool bAdrenaline = true;
	int32 LargageRubix = 40;
	int32 LargageMunitions = 100;
	float LargageDuree = 180.f;
	float BrouillardDuree = 60.f;
	float BrouillardDensite = 0.05f;
	float AdrenalineDuree = 45.f;
	float AdrenalineVitesse = 1.3f;
	// Ecran de fin
	bool bEcranFin = true;
	float EcranFinDuree = 12.f;
	// Sons
	FString SonKill = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_Countdown_Cue.UI_Countdown_Cue");
	FString SonEvenement = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_LapComplete_Cue.UI_LapComplete_Cue");

	void Lire();
};

/** Un relais par joueur, vu par tous (eliminations pour l'ecran de fin). */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESRYTHME_API ARelaisRythme : public AActor
{
	GENERATED_BODY()

public:
	ARelaisRythme();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(Client, Reliable)
	void ClientKill(bool bZombie, int32 Serie);

	UFUNCTION(Client, Reliable)
	void ClientMort(float Delai);

	UFUNCTION(Client, Reliable)
	void ClientEvenement(uint8 Type, float Duree, FVector Lieu, const FString& Texte);

	UPROPERTY(Replicated)
	FString Nom;

	UPROPERTY(Replicated)
	int32 Kills = 0;

	UPROPERTY(Replicated)
	int32 Morts = 0;

private:
	class ARythmeChelles* Gestionnaire() const;
};

/** Caisse larguee : tombe du ciel, s'ouvre quand un joueur passe dessus. */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESRYTHME_API ALargageRythme : public AActor
{
	GENERATED_BODY()

public:
	ALargageRythme();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Largage")
	UStaticMeshComponent* Caisse;

	UPROPERTY(VisibleAnywhere, Category = "Largage")
	UPointLightComponent* Lumiere;

	/** Altitude du sol (serveur) : la caisse descend jusque-la. */
	float Sol = 0.f;

	UPROPERTY(Replicated)
	bool bPose = false;

	UPROPERTY(Replicated)
	bool bOuvert = false;

protected:
	virtual void BeginPlay() override;
};

/** Etat d'un joueur (serveur). */
struct FEtatRythme
{
	bool bAvaitPerso = false;
	float MortA = -1.f;
	float DernierKill = -100.f;
	int32 Serie = 0;
};

/** Ennemi touche par un joueur (serveur). */
struct FCibleRythme
{
	TWeakObjectPtr<AController> Tireur;
	float Heure = 0.f;
	bool bZombie = false;
};

UCLASS(NotPlaceable, Transient)
class CHELLESRYTHME_API ARythmeChelles : public AActor
{
	GENERATED_BODY()

public:
	ARythmeChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.Rythme [Info|Relire|Bilan|Largage|Brouillard|Adrenaline] */
	void Commande(const TArray<FString>& Arguments);

	UFUNCTION()
	void EnnemiTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur);

	// ---- Machine du joueur (appele par le relais)
	void KillLocal(bool bZombie, int32 Serie);
	void MortLocale(float Delai);
	void EvenementLocal(uint8 Type, float Duree, FVector Lieu, const FString& Texte);

	// ---- Lu par l'ecran
	FString TexteGrand() const { return Grand; }
	FString TextePetit() const { return Petit; }
	FLinearColor CouleurGrand() const { return Couleur; }
	float AgeDuTexte() const { return AgeTexte; }
	float AgeDuKill() const { return AgeKill; }
	FString TexteReapparition() const;
	FString TexteBilan() const { return Bilan; }
	bool BilanVisible() const { return AgeBilan < Reglages.EcranFinDuree && !Bilan.IsEmpty(); }
	bool EcranVisible() const;
	APlayerController* PCLocal() const;
	void Largages(TArray<ALargageRythme*>& Liste) const;

	static bool EstEnnemi(const AActor* Acteur);
	static bool EstMort(const AActor* Acteur);

private:
	ARelaisRythme* RelaisDe(APlayerController* PC) const;
	void GererRelais();

	// ---- Serveur
	void TickServeur(float Maintenant);
	void SuivreEnnemis();
	void VerifierMorts(float Maintenant);
	void Reapparitions(float Maintenant);
	bool RefugeEnCours() const;
	void Evenements(float Maintenant);
	void Lancer(uint8 Type);
	void SuivreLargages();
	void OuvrirLargage(ALargageRythme* L, APlayerController* PC);
	void Adrenaline(float Multiplicateur);
	void Annoncer(uint8 Type, float Duree, const FVector& Lieu, const FString& Texte);

	// ---- Machine du joueur
	void JoueurLocal(float Dt);
	void SuivreFinsDeManche();
	void Photographier();
	void FaireBilan(const FString& Titre);
	void Brouillard(bool bAllumer);
	void VitesseLocale(float Multiplicateur);
	void DonnerRubixLocaux(int32 Quantite, const FString& Raison) const;
	void Son(const FString& Chemin, float Volume) const;
	void Afficher(const FString& LeGrand, const FString& LePetit, const FLinearColor& LaCouleur);
	void CreerEcran();
	void RetirerEcran();

	FReglagesRythme Reglages;
	UClass* ClassePvP = nullptr;
	UClass* ClasseSurvie = nullptr;
	UClass* ClasseArsenalRelais = nullptr;
	UClass* ClasseRelaisSoutien = nullptr;

	// ---- Etat serveur
	TMap<TWeakObjectPtr<APlayerController>, FEtatRythme> Etats;
	TMap<TWeakObjectPtr<AActor>, FCibleRythme> Cibles;
	float ProchainRelais = 0.f;
	float ProchainSuivi = 1.f;
	float ProchainEnnemis = 1.f;
	float ProchainEvenement = -1.f;
	float FinAdrenaline = -1.f;
	int32 DernierEvenement = -1;

	// ---- Etat local
	FString Grand;
	FString Petit;
	FLinearColor Couleur = FLinearColor::White;
	float AgeTexte = 100.f;
	float AgeKill = 100.f;
	float FinReapparition = -1.f;
	float FinBrouillard = -1.f;
	float FinVitesse = -1.f;
	float MultVitesse = 1.f;
	TWeakObjectPtr<APawn> PionVitesse;
	float RetourSecousse = -1.f;
	TArray<TPair<TWeakObjectPtr<UActorComponent>, float>> Brouillards; // densites d'origine
	TWeakObjectPtr<AExponentialHeightFog> BrouillardAjoute;
	FString Bilan;
	float AgeBilan = 1000.f;
	int32 EtatPvPVu = -1;
	int32 EtatSurvieVu = -1;
	TMap<FString, TArray<int32>> Photo; // compteurs de chacun au debut de la manche
	TSharedPtr<SWidget> Ecran;
};
