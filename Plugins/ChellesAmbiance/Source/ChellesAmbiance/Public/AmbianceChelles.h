// CHELLES 3D - Sons d'ambiance du quartier (UE 4.27)
// Ville, oiseaux le jour, vent, ambiance de nuit, vent de neige, ambiance tendue pendant l'invasion zombie.
// Suit le soleil du cycle jour/nuit (GoodSky). Chaque joueur entend sa propre ambiance (rien sur le reseau).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AmbianceChelles.generated.h"

class UAudioComponent;
class USoundBase;
class UDirectionalLightComponent;

/** Une couche de son en boucle (ville, oiseaux, vent...). */
USTRUCT()
struct FCoucheAmbiance
{
	GENERATED_BODY()

	FString Nom;
	FString Chemin;
	float VolumeMax = 0.5f;
	float Cible = 0.f;
	float Actuel = 0.f;
	bool bChargementTente = false;

	UPROPERTY(Transient)
	USoundBase* Son = nullptr;

	UPROPERTY(Transient)
	UAudioComponent* Lecteur = nullptr;
};

/** Reglages lus dans Plugins/ChellesAmbiance/Ambiance.txt */
struct FReglagesAmbiance
{
	bool bActif = true;
	float Volume = 1.f;
	float FonduSecondes = 4.f;
	FString Neige = TEXT("Auto"); // Auto / Oui / Non
	bool bOiseauxPonctuels = true;
	float OiseauxIntervalleMin = 6.f;
	float OiseauxIntervalleMax = 18.f;
	float OiseauxVolume = 0.35f;
	TArray<FString> OiseauxSons;
	// Rafales de vent de temps en temps
	bool bRafales = true;
	float RafalesIntervalleMin = 35.f;
	float RafalesIntervalleMax = 90.f;
	float RafalesVolume = 0.6f;
	float RafalesBoostVent = 1.5f;     // le vent doux monte de +150 % pendant la rafale
	float RafalesDureeMin = 6.f;
	float RafalesDureeMax = 11.f;
	TArray<FString> RafalesSons;
	TArray<FString> FeuillesSons;     // bruissement des arbres pendant la rafale (le jour)
	TMap<FString, FString> Sons;     // Ville -> chemin
	TMap<FString, float> Volumes;    // Ville -> volume
};

UCLASS(NotPlaceable, Transient)
class CHELLESAMBIANCE_API AAmbianceChelles : public AActor
{
	GENERATED_BODY()

public:
	AAmbianceChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.Ambiance [0|1|Info|Jour|Nuit|Neige|Zombie|Auto|Relire] */
	void Commande(const TArray<FString>& Arguments);

private:
	void LireReglages();
	void PreparerCouches();
	void MettreAJourEtat();
	void JouerOiseauPonctuel();
	void JouerRafale();
	void MettreAJourRafale(float Maintenant);
	USoundBase* ChargerSon(const FString& Chemin, bool bBoucle);
	float VolumeOptions() const;
	float JourActuel();
	bool NeigePresente() const;
	bool InvasionEnCours() const;
	UDirectionalLightComponent* TrouverSoleil();
	FCoucheAmbiance* Couche(const TCHAR* Nom);

	FReglagesAmbiance Reglages;

	UPROPERTY(Transient)
	TArray<FCoucheAmbiance> Couches;

	UPROPERTY(Transient)
	TArray<USoundBase*> SonsOiseaux;

	UPROPERTY(Transient)
	TArray<USoundBase*> SonsRafales;

	UPROPERTY(Transient)
	TArray<USoundBase*> SonsFeuilles;

	TWeakObjectPtr<UAudioComponent> LecteurRafale;
	float ProchaineRafale = 30.f;
	float FinRafale = -1.f;           // > 0 : une rafale souffle jusqu'a ce moment
	bool bRafaleEnCours = false;

	TWeakObjectPtr<UDirectionalLightComponent> Soleil;
	TWeakObjectPtr<AActor> CielGoodSky;
	TArray<TWeakObjectPtr<AActor>> Invasions;

	float HeurePrecedente = -1.f;
	bool bHeureVivante = false;
	float IntensiteMax = 0.f;
	float Jour = 1.f;      // 1 = plein jour, 0 = nuit
	float Zombie = 0.f;    // 1 = invasion en cours (lisse)
	float NeigeFacteur = 0.f;
	bool bNeigeDetectee = false;
	bool bCoupe = false;
	FString Force;         // "", Jour, Nuit, Neige, Zombie
	float ProchainEtat = 0.f;
	float ProchainOiseau = 5.f;
	float ProchaineRecherche = 0.f;
};
