// CHELLES 3D - Les SCIENTIFIQUES INFECTES (ennemis, demande de Rachid du 13/12/2026)
//
//  AInfectesChef        : cree au lancement par le serveur (ou le jeu solo). Il cherche les entrees
//                         d'immeubles et les coins de foret, et y fait roder quelques infectes
//                         pres des joueurs (de jour comme de nuit).
//  AScientifiqueInfecte : l'infecte (combinaison jaune ou noire, casque en feu). Il rode ; des qu'il
//                         voit un joueur il court vers lui et lui lance des boules de feu.
//                         Il meurt comme les zombies : une balle dans la tete, ou 3 dans le corps.
//  ABouleDeFeuInfecte   : la boule de feu. 3 boules = mort (34 % de la vie chacune).
//
// Le serveur decide de tout ; chaque PC ne fait qu'afficher (animations, flammes, messages).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "InfectesChelles.generated.h"

class UAnimSequence;
class UParticleSystemComponent;
class UPointLightComponent;
class USceneComponent;
class APlayerState;

/** Reglages lus dans Plugins\ChellesInfectes\Infectes.txt (valeurs par defaut ci-dessous). */
struct FReglagesInfectes
{
	bool bActif = true;
	int32 NombreInfectes = 6;             // en meme temps autour des joueurs
	float PartDevantImmeubles = 50.f;      // % devant les entrees d'immeubles (le reste dans les forets)
	float DistanceApparitionMin = 35.f;    // metres
	float DistanceApparitionMax = 140.f;   // metres
	float DistanceDisparition = 260.f;     // metres : plus loin de tous les joueurs = il s'en va
	float ReapparitionSecondes = 45.f;     // apres une mort
	float PartNoirs = 50.f;                // % de combinaisons noires (le reste jaunes)

	float TailleCm = 180.f;
	float VitesseMarche = 120.f;
	float VitesseCourse = 520.f;          // le joueur court a environ 600 : on peut le semer

	float DistanceVue = 35.f;             // metres : il voit un joueur devant lui jusqu'a cette distance
	float AngleVue = 140.f;               // degres (champ de vision)
	float DistanceSentir = 6.f;           // metres : plus pres, il le repere meme de dos
	float DistanceAbandon = 90.f;         // metres : il laisse tomber la poursuite apres 8 s

	float PorteeTir = 30.f;               // metres : il lance ses boules de feu a cette distance
	float TirToutesLes = 2.6f;            // secondes entre deux boules
	float VitesseBoule = 1700.f;          // cm/s (on peut l'esquiver)
	float DegatsBoulePourcent = 34.f;     // 34 = 3 boules pour mourir
	float PrecisionDegres = 4.f;          // ecart au hasard (0 = parfait)
	float BruleSecondes = 1.5f;           // le joueur touche brule un instant

	float DegatsCorpsPourcent = 33.4f;    // comme les zombies : 3 balles dans le corps
	bool bTeteTue = true;                 // comme les zombies : une balle dans la tete = mort

	float TailleFeuCasque = 0.55f;
	float DistanceEffets = 45.f;          // metres : flammes du casque coupees plus loin (fluidite)

	TArray<FString> MotsEntree;
	TArray<FString> MotsImmeuble;
	TArray<FString> MotsForet;
	int32 ArbresPourForet = 4;
	float HauteurImmeubleMin = 600.f;     // cm

	int32 XPTue = 60;
	int32 XPTete = 90;
	bool bMessages = true;
	bool bBloquerAvance = true;
};

UENUM()
enum class EEtatInfecte : uint8
{
	Roder,
	Alerte,     // il a vu un joueur : il hurle
	Poursuite,
	Mort
};

UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESINFECTES_API ABouleDeFeuInfecte : public AActor
{
	GENERATED_BODY()

public:
	ABouleDeFeuInfecte();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Serveur, juste apres l'apparition. */
	void Lancer(const FVector& InDepart, const FVector& InVitesse, float InDegatsPourcent, float InBrule, AActor* InLanceur);

	UPROPERTY(Replicated)
	FVector Depart = FVector::ZeroVector;

	UPROPERTY(Replicated)
	FVector Vitesse = FVector::ZeroVector;

protected:
	UFUNCTION(NetMulticast, Reliable)
	void MulticastExplosion(FVector Lieu, APawn* Brule, float Secondes, int32 Encore);

private:
	void Exploser(const FHitResult* Touche);

	UPROPERTY(VisibleAnywhere)
	USceneComponent* Racine;

	UPROPERTY(Transient)
	UParticleSystemComponent* Flammes = nullptr;

	UPROPERTY(Transient)
	UPointLightComponent* Lueur = nullptr;

	TWeakObjectPtr<AActor> Lanceur;
	float DegatsPourcent = 34.f;
	float Brule = 1.5f;
	float Age = 0.f;
	bool bExplosee = false;
};

UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESINFECTES_API AScientifiqueInfecte : public ACharacter
{
	GENERATED_BODY()

public:
	AScientifiqueInfecte(const FObjectInitializer& ObjectInitializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Degats, struct FDamageEvent const& Evenement, AController* Auteur, AActor* Causeur) override;

	/** Appele par le chef juste apres l'apparition (serveur). */
	void Preparer(const FReglagesInfectes& InReglages, bool bInNoir, const FVector& InRepaire, class AInfectesChef* InChef);
	void Partir();
	void PoursuivreTest(APawn* Joueur);

	bool EstMort() const { return Etat == EEtatInfecte::Mort; }
	bool EstParti() const { return bParti; }
	FString Resume() const;

	bool bTest = false;

	UPROPERTY(Replicated)
	EEtatInfecte Etat = EEtatInfecte::Roder;

	UPROPERTY(ReplicatedUsing = OnRep_Apparence)
	bool bNoir = false;

	UPROPERTY(ReplicatedUsing = OnRep_Apparence)
	float TailleCm = 180.f;

	UPROPERTY(ReplicatedUsing = OnRep_Apparence)
	float TailleFeu = 0.55f;

protected:
	UFUNCTION()
	void OnRep_Apparence();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastAction(uint8 Action);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSang(FVector Lieu);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastMort(bool bTete);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastMessage(APlayerState* Pour, const FString& Texte, FLinearColor Couleur, int32 XP);

private:
	// ---------- serveur ----------
	void TickServeur(float Dt);
	void Roder(float Dt);
	void Poursuivre(float Dt);
	bool Surveiller();
	bool Voit(APawn* Joueur, APlayerController* PC) const;
	void CourirVers(const FVector& But, float Vitesse);
	void CommencerPoursuite(APawn* Joueur, bool bCri);
	void LancerBoule(APawn* Victime);
	void LacherBouleMaintenant();
	void Mourir(AController* Tueur, bool bTete);
	float Maintenant() const;

	FReglagesInfectes Reglages;
	TWeakObjectPtr<class AInfectesChef> Chef;
	FVector Repaire = FVector::ZeroVector;
	FVector But = FVector::ZeroVector;
	float PauseJusqua = 0.f;
	float ActionJusquaServeur = 0.f;
	float ProchainTir = 0.f;
	float BoulePrevueA = -1.f;
	TWeakObjectPtr<APawn> CibleDuTir;
	TWeakObjectPtr<APawn> Cible;
	float LoinDepuis = 0.f;
	float Vie = 100.f;
	bool bParti = false;
	float Accumule = 0.f;
	FVector DernierePosition = FVector::ZeroVector;
	float ProchainControle = 0.f;
	int32 Bloque = 0;
	float ContournerJusqua = 0.f;
	float CoteContournement = 1.f;

	// ---------- affichage (chaque PC) ----------
	void ChargerApparence();
	void TickAffichage(float Dt);
	void AllumerCasque();
	void EteindreCasque();
	void Jouer(UAnimSequence* A, bool bBoucle, float Vitesse = 1.f);
	UAnimSequence* Anim(const TCHAR* Nom) const;
	FName OsTete() const;

	UPROPERTY(Transient)
	TMap<FName, UAnimSequence*> Anims;

	UPROPERTY(Transient)
	UAnimSequence* AnimEnCours = nullptr;

	UPROPERTY(Transient)
	UParticleSystemComponent* FeuCasque = nullptr;

	UPROPERTY(Transient)
	UPointLightComponent* LueurCasque = nullptr;

	float ActionJusqua = 0.f;
	bool bApparenceChargee = false;
	bool bMortJouee = false;
};

UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESINFECTES_API AInfectesChef : public AActor
{
	GENERATED_BODY()

public:
	AInfectesChef();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	bool EstServeur() const;
	const FReglagesInfectes& LireReglages() const { return Reglages; }
	void RelireReglages();

	/** Console : un infecte tout de suite pres du joueur. */
	void ForcerApparition(APawn* Pres, bool bPoursuivre);
	void Info() const;
	void SignalerMort();

private:
	void ChercherRepaires();
	bool TrouverSol(const FVector& Autour, float DistMin, float DistMax, FVector& Resultat, const APawn* Joueur) const;
	AScientifiqueInfecte* FaireApparaitre(const FVector& Sol, const FVector& LeRepaire);
	void JoueursVivants(TArray<APawn*>& Resultat) const;

	FReglagesInfectes Reglages;
	TArray<FVector> Entrees;
	TArray<FVector> Forets;
	bool bRepairesCherches = false;
	float ProchaineApparition = 0.f;
	int32 Compteur = 0;

	UPROPERTY(Transient)
	TArray<AScientifiqueInfecte*> Infectes;
};
