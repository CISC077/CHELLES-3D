// CHELLES 3D - Le LOUP-GAROU (creature ennemie de la nuit)
//
//  ALoupGarouChef : cree au lancement par le serveur (ou le jeu solo). Il regarde l'heure du jeu
//                   (plugin ChellesMeteo, sinon l'heure de Paris) et la lune, et fait apparaitre
//                   1 a 3 loups-garous pres des joueurs, dans les forets et les abris sombres.
//  ALoupGarou     : la creature. Le serveur decide de tout (deplacement, coups, vie) ;
//                   chaque PC ne fait que l'afficher (animations, sang, hurlement, messages).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "LoupGarouChelles.generated.h"

class UAnimSequence;
class UAudioComponent;
class APlayerState;

/** Reglages lus dans Plugins\ChellesLoupGarou\LoupGarou.txt (valeurs par defaut ci-dessous). */
struct FReglagesLoupGarou
{
	bool bActif = true;
	float HeureDebut = 22.f;        // il sort a 22 h...
	float HeureFin = 6.f;           // ... et rentre a 6 h
	FString PleineLune = TEXT("Auto"); // Auto = vraie lune du calendrier, Oui = toujours, Non = jamais
	float JoursAutourPleineLune = 1.f;

	int32 NombreLoups = 1;
	int32 NombreLoupsPleineLune = 2;
	float DistanceApparitionMin = 60.f;   // metres
	float DistanceApparitionMax = 180.f;  // metres
	float DistanceDisparition = 350.f;    // metres : plus loin que tous les joueurs = il s'en va
	float ReapparitionSecondes = 180.f;   // apres une fuite ou une mort

	float TailleCm = 215.f;
	float TaillePleineLune = 1.15f;       // x1.15 les soirs de pleine lune

	float VitesseMarche = 170.f;
	float VitesseCourse = 640.f;          // le joueur court a environ 600
	float VitesseCoursePleineLune = 780.f;
	float VitesseFuite = 900.f;

	float SecondesRegard = 3.f;
	float SecondesRegardPleineLune = 1.5f;
	float DistanceVue = 60.f;             // metres : au-dela, le regarder ne compte pas
	float DistanceSentir = 5.f;           // metres : trop pres = il attaque meme sans etre regarde
	float DistanceAbandon = 120.f;        // metres : il laisse tomber la poursuite

	float DegatsGriffePourcent = 34.f;    // 3 coups = mort
	float DegatsGriffePleineLune = 50.f;  // 2 coups = mort
	float ChanceCroc = 20.f;              // % de chances qu'une attaque soit un croc (mort tout de suite)
	float ChanceCrocPleineLune = 35.f;
	float AttaqueToutesLes = 1.4f;        // secondes entre deux attaques
	float AttaqueToutesLesPleineLune = 1.0f;

	int32 VieBalles = 24;                 // balles dans le corps pour le tuer
	int32 VieBallesPleineLune = 36;
	int32 TeteVaut = 3;                   // une balle dans la tete compte pour 3
	float SeuilFuitePourcent = 50.f;      // il s'enfuit quand il a perdu 50 % de sa vie

	bool bAttaquePassants = true;
	float DistanceProie = 25.f;           // metres
	int32 VictimesMaxParNuit = 8;
	TArray<FString> MotsVictimes;         // noms de classes des passants / citoyens

	TArray<FString> MotsForet;
	TArray<FString> MotsAbri;
	int32 ArbresPourForet = 4;

	int32 XPTue = 150;
	int32 XPFuite = 40;
	float VolumeHurlement = 1.f;
	bool bMessages = true;
	bool bBloquerAvance = true;           // animations "sur place" (evite les sauts en arriere)
};

UENUM()
enum class EEtatLoup : uint8
{
	Roder,
	Chasse,      // il court vers un passant
	Poursuite,   // il court vers un joueur
	Fuite,
	Mort,
	Guetter      // il s'arrete et fixe le joueur qui le regarde
};

UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESLOUPGAROU_API ALoupGarou : public ACharacter
{
	GENERATED_BODY()

public:
	ALoupGarou(const FObjectInitializer& ObjectInitializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Degats, struct FDamageEvent const& Evenement, AController* Auteur, AActor* Causeur) override;

	/** Appele par le chef juste apres l'apparition (serveur). */
	void Preparer(const FReglagesLoupGarou& InReglages, bool bInPleineLune, const FVector& InRepaire, class ALoupGarouChef* InChef);

	/** Le chef demande au loup de partir (le jour se leve...). */
	void Partir();

	bool EstMort() const { return Etat == EEtatLoup::Mort; }
	bool EstParti() const { return bParti; }
	FString Resume() const;

	/** Loup de test (console) : il reste meme le jour. */
	bool bTest = false;

	/** Pour tester (console) : il poursuit tout de suite ce joueur. */
	void PoursuivreTest(APawn* Joueur);

	UPROPERTY(Replicated)
	EEtatLoup Etat = EEtatLoup::Roder;

	UPROPERTY(ReplicatedUsing = OnRep_Apparence)
	bool bPleineLune = false;

	UPROPERTY(ReplicatedUsing = OnRep_Apparence)
	float TailleCm = 215.f;

	UPROPERTY(ReplicatedUsing = OnRep_Apparence)
	bool bAvanceBloquee = true;

protected:
	UFUNCTION()
	void OnRep_Apparence();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastAction(uint8 Action);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSang(FVector Lieu);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastDevorer(FVector Lieu);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastMort();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastMessage(APlayerState* Pour, const FString& Texte, FLinearColor Couleur, int32 XP);

private:
	// ---------- serveur ----------
	void TickServeur(float Dt);
	void Roder(float Dt);
	void Guetter(float Dt);
	void Chasser(float Dt);
	void Poursuivre(float Dt);
	void Fuir(float Dt);
	void SurveillerRegards(float Dt);
	ACharacter* ChercherProie() const;
	void CourirVers(const FVector& But, float Vitesse, float Dt);
	void Attaquer(APawn* Victime);
	void FrapperMaintenant();
	void CommencerPoursuite(APawn* Joueur, bool bCri);
	void CommencerFuite(AController* Auteur);
	void Mourir(AController* Tueur);
	float Maintenant() const;

	FReglagesLoupGarou Reglages;
	TWeakObjectPtr<class ALoupGarouChef> Chef;
	FVector Repaire = FVector::ZeroVector;
	FVector ButRoder = FVector::ZeroVector;
	float PauseJusqua = 0.f;
	float ActionJusquaServeur = 0.f;
	float ProchaineAttaque = 0.f;
	float CoupPrevuA = -1.f;
	bool bCoupEstCroc = false;
	TWeakObjectPtr<APawn> CibleDuCoup;
	TWeakObjectPtr<APawn> Cible;
	TWeakObjectPtr<ACharacter> Proie;
	TWeakObjectPtr<AController> DernierTireur;
	TMap<TWeakObjectPtr<APawn>, float> Regards;
	float CibleLoinDepuis = 0.f;
	float ProchaineProie = 0.f;
	float FuiteDepuis = 0.f;
	FVector ButFuite = FVector::ZeroVector;
	int32 Vie = 24;
	int32 VieMax = 24;
	bool bDejaFui = false;
	bool bParti = false;
	float Accumule = 0.f;
	// coince
	FVector DernierePosition = FVector::ZeroVector;
	float ProchainControle = 0.f;
	int32 Bloque = 0;
	float ContournerJusqua = 0.f;
	float CoteContournement = 1.f;

	// ---------- affichage (chaque PC) ----------
	void ChargerApparence();
	void TickAffichage(float Dt);
	void Jouer(UAnimSequence* A, bool bBoucle, float Vitesse = 1.f);
	UAnimSequence* Anim(const TCHAR* Nom) const;
	void Hurler(float Hauteur);
	void AfficherMessage(const FString& Texte, FLinearColor Couleur, float Duree);

	UPROPERTY(Transient)
	TMap<FName, UAnimSequence*> Anims;

	UPROPERTY(Transient)
	UAnimSequence* AnimEnCours = nullptr;

	float ActionJusqua = 0.f;
	bool bApparenceChargee = false;
	bool bMortJouee = false;
};

UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESLOUPGAROU_API ALoupGarouChef : public AActor
{
	GENERATED_BODY()

public:
	ALoupGarouChef();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	bool EstServeur() const;
	const FReglagesLoupGarou& LireReglages() const { return Reglages; }
	void RelireReglages();

	/** Heure du jeu (0-24). */
	float Heure() const;
	bool EstLaNuit() const;
	bool CalculerPleineLune() const;

	/** Console : un loup tout de suite pres du joueur (meme le jour). */
	void ForcerApparition(APawn* Pres, bool bPoursuivre);
	void ForcerPleineLune(int32 Mode) { PleineLuneForcee = Mode; }
	void Info() const;

	/** Appele par un loup qui s'enfuit / meurt : pas de nouveau loup tout de suite. */
	void SignalerDepart();
	bool PeutEncoreDevorer() { return VictimesCetteNuit < Reglages.VictimesMaxParNuit; }
	void CompterVictime() { ++VictimesCetteNuit; }

	UPROPERTY(Replicated)
	bool bNuit = false;

	UPROPERTY(ReplicatedUsing = OnRep_PleineLune)
	bool bPleineLuneCeSoir = false;

protected:
	UFUNCTION()
	void OnRep_PleineLune();

private:
	void ChercherRepaires();
	bool TrouverSol(const FVector& Autour, float DistMin, float DistMax, FVector& Resultat, const APawn* Joueur) const;
	ALoupGarou* FaireApparaitre(const FVector& Sol, const FVector& LeRepaire);
	void JoueursVivants(TArray<APawn*>& Resultat) const;

	FReglagesLoupGarou Reglages;
	TArray<FVector> Repaires;
	bool bRepairesCherches = false;
	float ProchaineApparition = 0.f;
	float LoinDepuis = 0.f;
	int32 VictimesCetteNuit = 0;
	int32 PleineLuneForcee = -1; // -1 auto, 0 non, 1 oui
	bool bAnnonceFaite = false;

	UPROPERTY(Transient)
	TArray<ALoupGarou*> Loups;
};
