// CHELLES 3D - Sons du vol et des pouvoirs (UE 4.27)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SonsPouvoirs.generated.h"

class ACharacter;
class UActorComponent;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/**
 * Un seul par machine, ajoute tout seul au Play (pas sur un serveur sans ecran).
 * Il ne modifie AUCUN autre plugin ni Blueprint : il regarde ce qui se passe et joue un son pour chaque action.
 *
 * VOL (tous les personnages : ENVOL des pouvoirs, Spider / PANTERA / SuperheroFlight, JetPack...)
 *   decollage, boucle "en vol" (plus forte avec la vitesse), virage a gauche, virage a droite, atterrissage.
 *   Le JetPack a ses propres sons (cles JetPack.xxx) car il a deja son moteur.
 * TIRS SPECIAUX (ChellesArmes) : laser, boule de feu, glace, foudre -> un son au depart et un a l'impact.
 * POUVOIRS (ChellesPouvoirs) : boule de feu, effet verre (debut + fin), cameleon, gel (lanceur + cible).
 *
 * Tous les sons, volumes et hauteurs sont dans Plugins\ChellesSonsPouvoirs\SonsPouvoirs.txt.
 */
UCLASS(NotBlueprintable, NotPlaceable, Transient, meta = (DisplayName = "Sons du vol et des pouvoirs Chelles"))
class CHELLESSONSPOUVOIRS_API ASonsPouvoirs : public AActor
{
	GENERATED_BODY()

public:
	ASonsPouvoirs();

	/** Console : Chelles.SonsPouvoirs Info / 0 / 1 / Relire / Test <cle> */
	void Commande(const TArray<FString>& Arguments);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	// ------------------------------------------------------------ reglages (SonsPouvoirs.txt)
	struct FSonReglage
	{
		FString Chemin;
		float Volume = 1.f;
		float Hauteur = 1.f;
		TWeakObjectPtr<USoundBase> Son;
		bool bCharge = false;
	};
	TMap<FString, FSonReglage> Sons;

	bool bActif = true;
	float VolumeGeneral = 1.f;
	float VolumeMenu = 1.f;
	float DistanceMax = 6000.f;       // cm
	int32 BouclesMax = 6;
	bool bVolPourTous = true;          // aussi les ennemis / passants qui volent
	float SeuilVirage = 75.f;         // degres par seconde
	float PauseVirage = 1.2f;         // secondes entre deux sons de virage du meme cote
	float VitesseMiniVirage = 300.f;  // cm/s
	float VitesseReference = 1500.f;  // cm/s : vitesse ou la boucle "en vol" est a son volume normal
	float DelaiAtterrissage = 4.f;    // secondes pour toucher le sol apres la fin du vol
	float VitesseAtterrissageFort = 1100.f; // cm/s vers le bas : atterrissage "fort"
	float IntervalleTirs = 0.07f;     // secondes mini entre deux sons de depart du meme tir (laser tres rapide)
	float VitesseMonter = 500.f;      // cm/s vers le haut : "monter"
	float VitesseDescendre = 600.f;   // cm/s vers le bas : "descendre" (pique)
	float PauseMonterDescendre = 1.5f;
	float AngleLooping = 280.f;       // degres de rotation (de haut en bas) pour un looping
	float DureeLooping = 3.f;         // ... en moins de ces secondes
	float VitesseSupersonique = 3333.f; // cm/s (120 km/h) : passage du "mur du son"

	void ChargerReglages();
	FString CheminReglages() const;
	USoundBase* SonPour(const FString& Cle, float& OutVolume, float& OutHauteur);
	/** Joue le son de la cle a cet endroit. Faux si la cle n'a pas de son. */
	bool Jouer(const FString& Cle, const FVector& Lieu, float FacteurVolume = 1.f, float FacteurHauteur = 1.f);
	/** Joue le son, puis ses couches ("Cle.Couche", "Cle.Couche2") pour un effet cinema. */
	bool JouerAvecCouches(const FString& Cle, const FVector& Lieu);
	/** Cle "JetPack.Decollage" absente du .txt -> on prend "Vol.Decollage". */
	FString CleVol(bool bJetPack, const TCHAR* Action) const;
	float LireVolumeMenu() const;

	/** Les sons des packs n'ont souvent pas de reglage de distance : on en donne un, sinon on entendrait tout le quartier. */
	UPROPERTY(Transient)
	USoundAttenuation* Attenuation = nullptr;

	/** Garde les sons charges en memoire. */
	UPROPERTY(Transient)
	TArray<USoundBase*> SonsCharges;

	// ------------------------------------------------------------ vol
	struct FVolant
	{
		TWeakObjectPtr<UActorComponent> CompVol; // BP_SuperheroFlightComponent (variable IsFlying)
		float ProchaineRechercheComp = 0.f;
		bool bVolait = false;
		bool bRetombe = false;
		float FinRetombe = 0.f;
		float PireChute = 0.f;
		float DernierCap = 0.f;
		bool bCapConnu = false;
		float Virage = 0.f;            // degres/s lisses (+ = droite)
		float ProchainGauche = 0.f;
		float ProchainDroite = 0.f;
		bool bGaucheArme = true;       // repasse a vrai quand le virage est fini
		bool bDroiteArme = true;
		bool bJetPack = false;
		// monter / descendre / looping / mur du son
		bool bMonterArme = true;
		bool bDescendreArme = true;
		float ProchainVertical = 0.f;
		FVector DerniereDirection = FVector::ZeroVector;
		float RotationCumulee = 0.f;   // degres, s'efface en DureeLooping secondes
		float PlusHautPique = 0.f;     // inclinaison maxi vers le haut pendant la rotation
		float PlusBasPique = 0.f;
		float ProchainLooping = 0.f;
		bool bSuperArme = true;
		TWeakObjectPtr<UAudioComponent> Boucle;
		float VolumeBoucle = 1.f;
		float HauteurBoucle = 1.f;
		float VuA = 0.f;
	};
	TMap<TWeakObjectPtr<ACharacter>, FVolant> Volants;
	float ProchaineRecherche = 0.f;
	TArray<TWeakObjectPtr<ACharacter>> Persos;

	void SuivreVols(float DeltaSeconds, const FVector& Ecoute);
	bool EstEnVol(ACharacter* Perso, FVolant& Etat) const;
	static bool PorteUnJetPack(ACharacter* Perso);
	void DemarrerBoucle(ACharacter* Perso, FVolant& Etat);
	void ArreterBoucle(FVolant& Etat, float Fondu);
	int32 BouclesActives() const;

	// ------------------------------------------------------------ tirs speciaux et boule de feu
	void ActeurApparu(AActor* Acteur);
	void TraiterNouveaux();
	FDelegateHandle PoigneeApparition;
	TArray<TWeakObjectPtr<AActor>> NouveauxActeurs;

	struct FProjectileSuivi
	{
		FString Prefixe; // "Laser", "Feu", "Glace", "Foudre", "Pouvoir.BouleDeFeu"
	};
	TMap<TWeakObjectPtr<AActor>, FProjectileSuivi> Projectiles;
	TMap<FString, float> DernierDepart;

	UFUNCTION()
	void ProjectileDetruit(AActor* Acteur);

	// ------------------------------------------------------------ pouvoirs (relais de ChellesPouvoirs)
	void SuivrePouvoirs();
	struct FRelaisSuivi
	{
		TArray<float> FinEffet;
		TArray<bool> Actif;
	};
	TMap<TWeakObjectPtr<AActor>, FRelaisSuivi> Relais;
	float ProchainPouvoirs = 0.f;

	UClass* ClasseRelais = nullptr;
	UClass* ClasseTirSpecial = nullptr;
	UClass* ClasseBouleDeFeu = nullptr;
	void TrouverClasses();

	float Horloge = 0.f;
	float ProchainMenu = 0.f;
	int32 SonsJoues = 0;
};
