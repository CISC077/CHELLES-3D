// CHELLES 3D - Six chevaux en liberte dans les parcs et les forets (30/11/2026)
//
//  AChevauxChef  : un seul dans la partie, cree par le serveur (ou le jeu solo).
//                  Il cherche les zones de verdure de la carte, fait apparaitre les 6 chevaux
//                  (pack HorseStarterKit, ils se laissent monter), les promene, et dit a tous
//                  les joueurs quelle robe (couleur) a chaque cheval.
//  AChevalRelais : un par joueur, appartient a son PlayerController. Touche E du joueur
//                  -> le serveur le fait monter / descendre.
//
//  Reglages : Plugins\ChellesChevaux\Chevaux.txt (pas besoin de recompiler).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChevauxChelles.generated.h"

class APawn;
class APlayerController;
class UMaterialInterface;

/** La robe (couleur) d'un cheval : parametres du materiau M_Cheval_Robe + vitesse. */
USTRUCT()
struct FRobeCheval
{
	GENERATED_BODY()

	UPROPERTY() FString Nom;
	/** Texture de depart (pack HorseStarterKit) */
	UPROPERTY() FString Texture;
	/** Materiau de la criniere (vide = celui du pack) */
	UPROPERTY() FString Criniere;
	/** 0 = couleurs de la texture, 1 = en gris (puis teinte) */
	UPROPERTY() float Desaturer = 0.f;
	/** 0..1 : assombrit les parties foncees (pie noir et blanc) */
	UPROPERTY() float Contraste = 0.f;
	UPROPERTY() FLinearColor Teinte = FLinearColor::White;
	UPROPERTY() float Luminosite = 1.f;
	/** 0 = pas de taches, 1 = taches (mouchete) */
	UPROPERTY() float Taches = 0.f;
	UPROPERTY() FLinearColor CouleurTaches = FLinearColor::Black;
	UPROPERTY() float TachesEchelle = 8.f;
	UPROPERTY() float TachesSeuil = 0.6f;
	/** x1 = normal, x2 = deux fois plus rapide */
	UPROPERTY() float Vitesse = 1.f;
};

/** Ce que tous les joueurs doivent savoir d'un cheval (repliqué). */
USTRUCT()
struct FChevalEtat
{
	GENERATED_BODY()

	UPROPERTY() APawn* Cheval = nullptr;
	UPROPERTY() FRobeCheval Robe;
	UPROPERTY() bool bMonte = false;
};

/** Donnees serveur seulement (promenade). */
struct FChevalServeur
{
	TWeakObjectPtr<APawn> Cheval;
	TWeakObjectPtr<APawn> Cavalier;            // le personnage du joueur, cache pendant qu'il est en selle
	TWeakObjectPtr<APlayerController> Joueur;
	TArray<TWeakObjectPtr<AActor>> ActeursCaches;
	int32 Zone = INDEX_NONE;
	TArray<FVector> Chemin;
	int32 Etape = 0;
	float Pause = 0.f;
	float VitesseBalade = 180.f;
	float VitesseBase = 600.f;   // MaxWalkSpeed d'origine du pack
	float AccelBase = 2048.f;
	float VitesseMonte = 0.f;    // vitesse envoyee par le cavalier (0 = rien recu)
	FVector DernierePos = FVector::ZeroVector;
	float TempsBloque = 0.f;
	int32 Blocages = 0;
	float LoinDepuis = 0.f;
};

/** Une zone verte (parc, foret) trouvee sur la carte. */
struct FZoneVerte
{
	TArray<FIntPoint> Cellules;
	TSet<FIntPoint> Ensemble;
	FVector Centre = FVector::ZeroVector;
};

struct FReglagesChevaux
{
	bool bActif = true;
	FString ClasseCheval = TEXT("/Game/HorseStarterKit/Blueprint/BP_Rideable_LightBrown_Horse.BP_Rideable_LightBrown_Horse_C");
	FString Materiau = TEXT("/Game/Chelles/Chevaux/M_Cheval_Robe.M_Cheval_Robe");
	TArray<FRobeCheval> Robes;
	int32 ChevauxParZone = 2;
	float CelluleMetres = 10.f;
	float RayonArbresMetres = 35.f;
	int32 ArbresMin = 2;
	float TailleMinZoneM2 = 2500.f;
	float PenteMax = 0.82f; // Z minimum de la normale du sol
	TArray<FString> MotsArbres;
	TArray<FString> MotsSolVert;
	TArray<FString> MotsInterdits;
	TArray<FVector> ZonesManuelles; // X, Y en cm, Z = rayon en cm
	bool bPresMairie = false;       // 03/12 : tous les chevaux dans le parc de la mairie
	float RayonMairie = 13000.f;    // cm
	FString MotMairie = TEXT("mairie");
	float VitesseBalade = 170.f;
	float VitesseTrot = 380.f;
	float ChanceTrot = 0.25f;
	float PauseMin = 4.f;
	float PauseMax = 14.f;
	float DistanceMonter = 450.f;
	bool bSelleSeulementMonte = true;
};

/** Ou en est la recherche des zones vertes (serveur) */
enum class EEtapeChevaux : uint8 { Attente, Arbres, Traces, Zones, Pret };

UCLASS(NotPlaceable)
class CHELLESCHEVAUX_API AChevauxChef : public AActor
{
	GENERATED_BODY()

public:
	AChevauxChef();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool EstServeur() const { return GetLocalRole() == ROLE_Authority; }

	/** Serveur : le joueur PC monte sur le cheval libre le plus proche / descend. */
	void Monter(APlayerController* PC);
	void Descendre(APlayerController* PC);
	/** Serveur : vitesse choisie par le cavalier (le pack change la vitesse sur sa machine). */
	void VitesseCavalier(APlayerController* PC, float Vitesse);

	/** Tous : le cheval de la liste, ou null */
	const FChevalEtat* EtatDe(const APawn* Pion) const;
	/** Tous : cheval libre le plus proche (moins de Distance cm) */
	APawn* ChevalLibreProche(const FVector& Lieu, float Distance) const;
	float DistanceMonter() const { return DistanceMonterRep; }

	/** Console */
	void Info() const;
	void AmenerPres(APawn* Joueur);
	void Relire();

	UPROPERTY(Replicated)
	TArray<FChevalEtat> Chevaux;

	UPROPERTY(Replicated)
	float DistanceMonterRep = 450.f;

	UPROPERTY(Replicated)
	bool bSelleSeulementMonte = true;

private:
	FReglagesChevaux Reglages;

	// --- Recherche des zones vertes (serveur, etalee sur plusieurs images) ---
	EEtapeChevaux Etape = EEtapeChevaux::Attente;
	float AttenteDepart = 2.f;
	FBox Limites;
	int32 NbX = 0, NbY = 0, Prochaine = 0;
	float Cellule = 1000.f;
	TMap<FIntPoint, uint16> ArbresProches;
	TMap<FIntPoint, float> SolTout;      // toute cellule de sol (pas route, pas eau) -> hauteur
	TMap<FIntPoint, float> SolHerbe;     // sol vert (herbe, terre) -> hauteur
	TMap<FIntPoint, float> SolVert;      // sol vert pres des arbres (parc, foret) -> hauteur
	TArray<FZoneVerte> Zones;

	void PreparerRecherche();
	void CompterArbres();
	void TracerUnPeu(int32 Combien);
	void FormerZones();
	void ZonesDepuis(const TMap<FIntPoint, float>& Sol, int32 Minimum);
	bool TrouverMairie(FVector& Centre, FBox& Boite) const;
	bool ZoneMairie();
	FIntPoint CelluleDe(const FVector& P) const;
	FVector CentreCellule(const FIntPoint& C) const;
	FVector PointSol(const FIntPoint& C) const;

	// --- Chevaux (serveur) ---
	TArray<FChevalServeur> Serveur;
	void FaireApparaitre();
	APawn* FaireApparaitreUn(int32 Index);
	float ProchaineReapparition = 0.f;
	void Promener(FChevalServeur& S, float Dt);
	void NouveauBut(FChevalServeur& S);
	bool CheminVers(const FZoneVerte& Z, const FIntPoint& De, const FIntPoint& A, TArray<FVector>& Sortie) const;
	FIntPoint CelluleProcheDansZone(const FZoneVerte& Z, const FVector& P, float& DistanceCm) const;
	void VerifierCavaliers();
	void RemettreCavalier(FChevalServeur& S, bool bPossederPC);
	FChevalServeur* ServeurDe(const APawn* Cheval);
	int32 IndexDe(const APawn* Cheval) const;
	void GererRelais();
	float ProchainRelais = 0.f;

	// --- Apparence (toutes les machines sauf serveur dedie) ---
	TMap<TWeakObjectPtr<APawn>, FString> RobesAppliquees;
	TMap<TWeakObjectPtr<APawn>, bool> MonteVu;
	TMap<TWeakObjectPtr<APawn>, float> FinMontee;
	TSet<TWeakObjectPtr<AActor>> CollisionCoupee;
	float ProchaineApparence = 0.f;
	void MettreApparence();
	void AppliquerRobe(APawn* Cheval, const FRobeCheval& Robe);
	void MontrerCavalier(APawn* Cheval, bool bMonte);
	UPROPERTY(Transient) UMaterialInterface* MateriauRobe = nullptr;
	bool bMateriauCherche = false;
	bool bAvisSlots = false;
};

/** Un par joueur : la touche E et la vitesse du cheval montee passent par lui. */
UCLASS(NotPlaceable)
class CHELLESCHEVAUX_API AChevalRelais : public AActor
{
	GENERATED_BODY()

public:
	AChevalRelais();
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(Server, Reliable)
	void ServeurMonterOuDescendre();

	UFUNCTION(Server, Unreliable)
	void ServeurVitesse(float Vitesse);

	UFUNCTION(Client, Reliable)
	void ClientAvis(const FString& Texte);

private:
	bool bClavierLie = false;
	float DernierAppui = -10.f;
	float DerniereVitesseEcrite = -1.f;
	float VitesseDuPack = -1.f;
	float DerniereVitesseEnvoyee = -1.f;
	float ProchainConseil = 0.f;
	TWeakObjectPtr<APawn> ChevalVu;

	AChevauxChef* Chef() const;
	APlayerController* PCLocal() const;
	void ToucheE();
	void SuivreVitesse(APawn* Cheval, const FChevalEtat& Etat);
	void RetirerToucheDuPack(APawn* Cheval);
};
