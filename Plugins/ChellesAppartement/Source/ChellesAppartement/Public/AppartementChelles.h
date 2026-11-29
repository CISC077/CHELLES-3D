// CHELLES 3D - L'APPARTEMENT DU JOUEUR (26/11/2026)
//
// Touche F1 (Appartement.txt) : on rentre chez soi, F1 ou la porte SORTIE : on revient au meme endroit du quartier.
//  - GARDE-ROBE : les skins que le joueur a portes (rangees automatiquement a chaque visite), dalle HABILLAGE.
//  - GARAGE     : les vehicules que le joueur a conduits (voiture volee, motoneige, drone...), dalles PARTIR EN ...
//  - TROPHEES   : zombies tues, missions reussies, meilleure vague du Refuge, XP, temps de jeu, collection.
// Un appartement par joueur, cache tres haut dans le ciel : personne d'autre ne le voit.
// Tout est construit par le code avec les formes de base d'Unreal : aucun fichier .uasset, aucune carte a modifier.
//
// 29/11/2026 - APPARTEMENT A DECORER :
//  - dalle bleue DECORER : catalogue de meubles (Meubles.txt) a acheter avec les PIECES (ChellesCommerces)
//    ou a gagner avec les trophees / les visites, et plan vu de dessus pour les poser, tourner, ranger ;
//  - dalle orange VISITER : en multijoueur, aller voir l'appartement d'un autre joueur (s'il laisse sa porte ouverte).
#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "AppartementMeubles.h"
#include "AppartementChelles.generated.h"

class ACharacter;
class AController;
class APawn;
class APlayerController;
class APlayerState;
class SPlanAppartement;
class SVerticalBox;
class SWidget;
class UGameViewportClient;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

namespace ChellesAppart
{
	/** Les trophees de la vitrine (l'ordre = l'ordre des socles). */
	enum ETrophee : uint8
	{
		Zombies = 0,
		Missions,
		Vague,
		XP,
		Heures,
		Collection,
		NombreTrophees
	};

	/** Ce que le serveur envoie au joueur. */
	enum ECompteur : uint8
	{
		CompteZombie = 0,
		CompteMission = 1,
		CompteVague = 2
	};

	/** Ce que fait une dalle lumineuse au sol. */
	enum EDalle : uint8
	{
		DalleSortie = 0,
		DalleHabillage = 1,
		DalleDepart = 2,
		DalleDecorer = 3,
		DalleVisiter = 4
	};

	/** Ou va un visiteur quand sa visite se termine. */
	enum EFinVisite : uint8
	{
		FinSurPlace = 0, // mort, changement de personnage : on ne le deplace pas
		FinDansLaRue = 1, // F1 : retour a l'endroit du quartier d'ou il etait rentre chez lui
		FinChezMoi = 2    // porte SORTIE de l'ami : retour dans son propre appartement
	};
}

/** Une dalle PARTIR EN ... du garage : nom du mode de la roue (ChellesRoue) + nom affiche. */
struct FDepartAppartement
{
	FString Mode;
	FString Nom;
};

/** Appartement.txt (Bloc-notes, sans recompiler). */
struct CHELLESAPPARTEMENT_API FReglagesAppartement
{
	bool bActif = true;
	TArray<FKey> Touches;
	/** Ou est cache l'appartement (cm). Chaque joueur a le sien, decale de Ecart sur Y. */
	FVector Position = FVector(0.f, 0.f, 200000.f);
	float Ecart = 5000.f;
	FString Titre = TEXT("MON APPARTEMENT");
	bool bAnimerMannequins = true;
	int32 PlacesGardeRobe = 6;
	int32 PlacesGarage = 4;
	float TailleMaxVehicule = 800.f;
	TArray<FDepartAppartement> Departs;
	/** Bronze, argent, or de chaque trophee. */
	int32 Seuils[ChellesAppart::NombreTrophees][3];
	FLinearColor CouleurSol = FLinearColor(0.32f, 0.18f, 0.09f);
	FLinearColor CouleurMurs = FLinearColor(0.85f, 0.80f, 0.70f);
	FLinearColor CouleurGarage = FLinearColor(0.10f, 0.10f, 0.11f);
	FLinearColor CouleurNeon = FLinearColor(0.10f, 0.75f, 1.00f);
	float Lumiere = 8000.f;
	bool bMessages = true;
	FString SonTrophee;
	FString SonPorte;
};

CHELLESAPPARTEMENT_API const FReglagesAppartement& ReglagesAppartement();
CHELLESAPPARTEMENT_API void RechargerReglagesAppartement();

/** Un morceau d'un skin ou d'un vehicule range (corps, tete, roue...). */
USTRUCT()
struct FMorceauAppartement
{
	GENERATED_BODY()

	/** Chemin du SkeletalMesh ou du StaticMesh. */
	UPROPERTY(SaveGame)
	FString Maillage;

	UPROPERTY(SaveGame)
	bool bSquelette = true;

	UPROPERTY(SaveGame)
	TArray<FString> Materiaux;

	/** Place par rapport aux pieds du personnage (ou au centre du vehicule). */
	UPROPERTY(SaveGame)
	FTransform Place;

	/** Animation (Animation Blueprint) du corps, pour que le mannequin ne soit pas fige en T. */
	UPROPERTY(SaveGame)
	FString Anim;
};

/** Un skin ou un vehicule range dans l'appartement. */
USTRUCT()
struct FPieceAppartement
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FString Nom;

	UPROPERTY(SaveGame)
	TArray<FMorceauAppartement> Morceaux;

	/** Pour ne pas ranger deux fois la meme chose. */
	FString Cle() const;
};

/** Un meuble pose dans l'appartement (repere de l'appartement, cm et degres). */
USTRUCT()
struct FMeublePose
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FName Id;

	UPROPERTY(SaveGame)
	float X = 0.f;

	UPROPERTY(SaveGame)
	float Y = 0.f;

	UPROPERTY(SaveGame)
	float Yaw = 0.f;
};

/** Une porte de l'annuaire des appartements (pour la liste VISITER). */
USTRUCT()
struct FPorteAppartement
{
	GENERATED_BODY()

	UPROPERTY()
	FString Nom;

	UPROPERTY()
	int32 Numero = 0;

	UPROPERTY()
	bool bOuverte = true;

	UPROPERTY()
	int32 Meubles = 0;

	UPROPERTY()
	int32 Visiteurs = 0;

	UPROPERTY()
	APlayerState* Joueur = nullptr;
};

/** Sauvegarde de l'appartement, sur le PC du joueur (Saved\SaveGames\ChellesAppartement.sav). */
UCLASS()
class CHELLESAPPARTEMENT_API UAppartementSauvegarde : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	int32 ZombiesTues = 0;

	UPROPERTY(SaveGame)
	int32 MissionsReussies = 0;

	UPROPERTY(SaveGame)
	int32 MeilleureVague = 0;

	UPROPERTY(SaveGame)
	int32 Visites = 0;

	/** Nombre de skins + vehicules differents ranges depuis le debut. */
	UPROPERTY(SaveGame)
	int32 Collection = 0;

	/** Rang deja annonce de chaque trophee (0 = rien, 1 bronze, 2 argent, 3 or). */
	UPROPERTY(SaveGame)
	TArray<int32> RangsAnnonces;

	UPROPERTY(SaveGame)
	TArray<FPieceAppartement> GardeRobe;

	UPROPERTY(SaveGame)
	TArray<FPieceAppartement> Garage;

	// ---- 29/11 : meubles ----
	/** Meubles possedes mais pas poses (un element = un meuble). */
	UPROPERTY(SaveGame)
	TArray<FName> MeublesStock;

	UPROPERTY(SaveGame)
	TArray<FMeublePose> MeublesPoses;

	/** Meubles "a gagner" deja donnes (une seule fois chacun). */
	UPROPERTY(SaveGame)
	TArray<FName> MeublesGagnes;

	UPROPERTY(SaveGame)
	bool bMeublesOfferts = false;

	/** Porte fermee : personne ne peut venir visiter. */
	UPROPERTY(SaveGame)
	bool bPorteFermee = false;
};

/** Un par joueur : son appartement (murs, garde-robe, garage, trophees) et la touche F1. */
UCLASS(NotPlaceable, Transient)
class CHELLESAPPARTEMENT_API AAppartementJoueur : public AActor
{
	GENERATED_BODY()

public:
	AAppartementJoueur();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Le proprietaire, et les amis en visite, recoivent l'appartement ; les autres joueurs non. */
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;

	/** Numero de l'appartement (place dans le ciel). */
	UPROPERTY(ReplicatedUsing = QuandNumero)
	int32 Numero = 0;

	/** Vrai quand le joueur est chez lui. */
	UPROPERTY(ReplicatedUsing = QuandDedans)
	bool bDedans = false;

	// ---- 29/11 : meubles et visites ----
	/** Les meubles poses, envoyes par le proprietaire (pour les visiteurs et les collisions du serveur). */
	UPROPERTY(ReplicatedUsing = QuandMeubles)
	TArray<FMeublePose> MeublesVus;

	/** Les amis en visite ici (pour qu'ils voient l'appartement). */
	UPROPERTY(ReplicatedUsing = QuandVisiteurs)
	TArray<APlayerState*> Visiteurs;

	/** Les trophees du proprietaire (0 a 3), pour les montrer aux visiteurs. */
	UPROPERTY(ReplicatedUsing = QuandVitrine)
	TArray<uint8> RangsVus;

	UPROPERTY(ReplicatedUsing = QuandVitrine)
	FString NomProprio;

	UPROPERTY(Replicated)
	bool bPorteOuverte = true;

	/** Numero de l'appartement ou ce joueur est en visite (-1 = aucun). */
	UPROPERTY(ReplicatedUsing = QuandVisite)
	int32 VisiteChez = INDEX_NONE;

	UFUNCTION()
	void QuandMeubles();

	UFUNCTION()
	void QuandVisiteurs();

	UFUNCTION()
	void QuandVitrine();

	UFUNCTION()
	void QuandVisite();

	UFUNCTION(Server, Reliable)
	void ServeurMeubles(const TArray<FMeublePose>& Poses, bool bOuverte, const TArray<uint8>& Rangs);

	UFUNCTION(Server, Reliable)
	void ServeurVisiter(int32 NumeroAmi);

	UFUNCTION(Server, Reliable)
	void ServeurRentrerChezMoi();

	/** Fenetre DECORER (Onglet 0) / VISITER (Onglet 1). */
	void OuvrirDeco(int32 Onglet);
	void FermerDeco();
	bool DecoOuverte() const { return FenetreDeco.IsValid(); }

	/** Console / autres plugins : donne un meuble (nom du catalogue, ou "Hasard"). Renvoie son nom, vide si rien. */
	FString DonnerMeuble(const FString& NomOuHasard, const FString& Raison);
	FString ResumeMeubles() const;

	/** Serveur : fin de la visite de ce joueur chez un ami. */
	void FinVisiteServeur(uint8 Ou);

	UFUNCTION()
	void QuandNumero();

	UFUNCTION()
	void QuandDedans();

	UFUNCTION(Server, Reliable)
	void ServeurEntrer();

	UFUNCTION(Server, Reliable)
	void ServeurSortir();

	/** Le serveur compte un exploit pour ce joueur (sa sauvegarde est sur son PC). */
	UFUNCTION(Client, Reliable)
	void ClientCompter(uint8 Quoi, int32 Quantite);

	UFUNCTION(Client, Reliable)
	void ClientMessage(const FString& Texte);

	/** Vrai sur le PC du joueur a qui appartient cet appartement. */
	bool EstLocal() const;

	/** Touche F1 / console : rentrer ou sortir. */
	void EntrerOuSortir();
	void Sortir(const FString& ModeApres);

	FString Resume() const;
	void ViderRangements();
	void TrophesDeTest();

	/** Serveur : un zombie tue par ce joueur, une mission reussie, une vague atteinte. */
	void ServeurCompter(uint8 Quoi, int32 Quantite);

private:
	// ---- Construction (sur toutes les machines : le serveur a besoin des murs et du sol) ----
	void Placer();
	void Construire();
	UStaticMeshComponent* Bloc(UStaticMesh* Forme, const FVector& Centre, const FVector& Taille, const FLinearColor& Couleur,
		bool bCollision = true, const FRotator& Rotation = FRotator::ZeroRotator, USceneComponent* Parent = nullptr);
	UTextRenderComponent* Texte(const FString& Contenu, const FVector& Lieu, float Yaw, float Taille, const FColor& Couleur,
		USceneComponent* Parent = nullptr);
	UPointLightComponent* Lampe(const FVector& Lieu, float Intensite, const FLinearColor& Couleur, float Rayon,
		USceneComponent* Parent = nullptr);
	UMaterialInstanceDynamic* Peinture(const FLinearColor& Couleur);
	void AjouterDalle(uint8 Type, const FVector2D& Centre, const FVector2D& Taille, const FString& Mode, const FString& Titre,
		const FLinearColor& Couleur);
	void MettreAJourVisibilite();

	// ---- Rangements (sur le PC du joueur seulement) ----
	void ChargerSauvegarde();
	void EcrireSauvegarde();
	bool Capturer(APawn* Pion, bool bVehicule, FPieceAppartement& Sortie) const;
	bool Ranger(TArray<FPieceAppartement>& Liste, const FPieceAppartement& Piece, int32 Max);
	void SurveillerVehicule();
	void RemplirTout();
	void ViderExpositions();
	void Exposer(const FPieceAppartement& Piece, USceneComponent* Socle, const FVector& TailleMax, bool bAnimer);
	void RemplirVitrine();
	int32 Valeur(int32 Trophee) const;
	int32 Rang(int32 Trophee) const;
	void AnnoncerTrophees(bool bMessage);
	void LireXP();
	void VerifierDalles();
	void Message(const FString& Texte);
	void Son(const FString& Chemin);

	// ---- Serveur ----
	void TickServeur();

	// ---- 29/11 : meubles (AppartementMeubles.cpp) ----
	friend class SPlanAppartement;
	friend class SFenetreDecoAppartement;
	void ConstruireMobilier(const TArray<FMeublePose>& Poses);
	void ConstruireMeuble(const FMeublePose& Pose, USceneComponent* Parent);
	void ConstruireForme(const FString& Forme, const FLinearColor& Couleur, USceneComponent* P, bool bCollision);
	void EnvoyerMeubles();
	void VerifierMeublesGagnes(bool bMessage);
	int32 EnStock(FName Id) const;
	bool PlaceLibre(FName Id, float X, float Y, float Yaw, int32 Ignorer, FString* Raison = nullptr) const;
	bool PoserMeuble(FName Id, float X, float Y, float Yaw);
	bool DeplacerMeuble(int32 Index, float X, float Y, float Yaw);
	void RangerMeuble(int32 Index);
	void AcheterMeuble(FName Id);
	void VendreMeuble(FName Id);
	void ChangerPorte();
	void ApresChangement();
	void MessageDeco(const FString& Texte, const FLinearColor& Couleur);
	int32 PiecesJoueur() const;
	bool PayerPieces(int32 Prix);

	// ---- 29/11 : fenetre DECORER / VISITER (AppartementDeco.cpp) ----
	TSharedRef<SWidget> CreerFenetreDeco();
	TSharedRef<SWidget> CreerListeMeubles();
	void RemplirVisites();

	// ---- 29/11 : visites (AppartementVisite.cpp) ----
	AAppartementJoueur* Hote() const;
	bool DansPiece(const FVector& Monde, float Marge) const;
	bool TeleporterArrivee(APawn* Pion) const;
	bool EstVisiteurLocal() const;
	void TickVisiteServeur();
	void VerifierDallesVisite();
	void ConstruireVitrineVisiteur();

	UPROPERTY(Transient)
	USceneComponent* Mobilier = nullptr;

	UPROPERTY(Transient)
	USceneComponent* VitrineVue = nullptr;

	TSharedPtr<SWidget> FenetreDeco;
	TSharedPtr<SVerticalBox> ListeVisites;
	int32 OngletDeco = 0;
	bool bCurseurAvantDeco = false;
	/** Meuble choisi dans le catalogue, a poser sur le plan (None = rien). */
	FName MeubleEnMain;
	float YawEnMain = 0.f;
	/** Meuble pose selectionne sur le plan (-1 = aucun). */
	int32 MeubleChoisi = INDEX_NONE;
	FString TexteMsgDeco;
	FLinearColor CouleurMsgDeco = FLinearColor::White;
	mutable TWeakObjectPtr<AAppartementJoueur> HoteCache;
	TWeakObjectPtr<APawn> PionVisite;

	UPROPERTY(Transient)
	USceneComponent* Racine = nullptr;

	/** Ce qui est refait a chaque visite (mannequins, vehicules, coupes). */
	UPROPERTY(Transient)
	USceneComponent* Expositions = nullptr;

	UPROPERTY(Transient)
	TMap<uint32, UMaterialInstanceDynamic*> Peintures;

	UPROPERTY(Transient)
	UStaticMesh* Cube = nullptr;

	UPROPERTY(Transient)
	UStaticMesh* Cylindre = nullptr;

	UPROPERTY(Transient)
	UStaticMesh* Cone = nullptr;

	UPROPERTY(Transient)
	UStaticMesh* Sphere = nullptr;

	UPROPERTY(Transient)
	UAppartementSauvegarde* Sauvegarde = nullptr;

	struct FDalle
	{
		uint8 Type = 0;
		FVector2D Centre;
		FVector2D Taille;
		FString Mode;
		bool bArmee = true;
	};
	TArray<FDalle> Dalles;

	FString NomSauvegarde;
	FStreamableManager Chargeur;
	TSharedPtr<FStreamableHandle> Chargement;

	UPROPERTY(Transient)
	TArray<USceneComponent*> SoclesGardeRobe;

	UPROPERTY(Transient)
	TArray<USceneComponent*> SoclesGarage;

	int32 XPTotale = 0;
	double SecondesJouees = 0.0;
	bool bConstruit = false;
	bool bAAfficher = false;
	FString ModeApresSortie;
	float ProchainEssai = 0.f;
	float ProchaineVerif = 0.f;
	TWeakObjectPtr<APawn> DernierPion;
	float DepuisNouveauPion = 0.f;
	bool bPionNote = false;
	TSharedPtr<SWidget> Bandeau;
	TWeakObjectPtr<UGameViewportClient> VueBandeau;
	float FinBandeau = 0.f;

	// Serveur : pour revenir au meme endroit
	TWeakObjectPtr<APawn> PionDedans;
	FVector RetourLieu = FVector::ZeroVector;
	FRotator RetourRotation = FRotator::ZeroRotator;
	uint8 RetourMarche = 0;
	int32 DerniereVagueEnvoyee = 0;
};

/** Liste des appartements (qui a sa porte ouverte), envoyee a tous les joueurs pour la fenetre VISITER. */
UCLASS(NotPlaceable, Transient)
class CHELLESAPPARTEMENT_API AAppartementAnnuaire : public AActor
{
	GENERATED_BODY()

public:
	AAppartementAnnuaire();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated)
	TArray<FPorteAppartement> Portes;
};

/** Serveur (ou partie solo) : un appartement par joueur + ecoute des zombies, missions et vagues. */
UCLASS(NotPlaceable, Transient)
class CHELLESAPPARTEMENT_API AAppartementGestion : public AActor
{
	GENERATED_BODY()

public:
	AAppartementGestion();

	virtual void Tick(float DeltaSeconds) override;

	/** Evenement OnZombieTue de ChellesZombies (branche par son nom, sans lien entre plugins). */
	UFUNCTION()
	void QuandZombieTue(ACharacter* Zombie, AController* Tueur, bool bTete);

	AAppartementJoueur* AppartementDe(const AController* Joueur) const;

private:
	void Joueurs();
	void Ecouter();
	AActor* Trouver(const TCHAR* NomClasse, TWeakObjectPtr<AActor>& Cache, float& Prochain);

	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<AAppartementJoueur>> Appartements;
	TWeakObjectPtr<AAppartementAnnuaire> Annuaire;
	void MettreAJourAnnuaire();
	TWeakObjectPtr<AActor> Invasion;
	TWeakObjectPtr<AActor> InvasionBranchee;
	TWeakObjectPtr<AActor> Missions;
	TWeakObjectPtr<AActor> Survie;
	float ProchainInvasion = 0.f;
	float ProchainMissions = 0.f;
	float ProchainSurvie = 0.f;
	float ProchainTour = 0.f;
	int32 PhaseAvant = 0;
	int32 VagueAvant = 0;
};
