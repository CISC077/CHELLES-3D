// CHELLES 3D - Ambiance de theatre (UE 4.27)
// Le public murmure, les trois coups, la musique, les applaudissements, des rires et des toux...
// Le spectacle change tout le temps (morceaux tires au hasard, entractes de duree variable, rappels).
// On ne l'entend que pres du repere (le petit cube pose dans la salle). Chaque joueur a son propre son (rien sur le reseau).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TheatreChelles.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;
class USoundWaveProcedural;

/** Un .wav lu depuis le dossier Sons du plugin (pas besoin de l'importer dans Unreal). */
struct FSonTheatre
{
	FString Nom;
	TArray<uint8> PCM;
	int32 Canaux = 1;
	int32 Frequence = 22050;
	float Duree = 0.f;
};

/** Un morceau de la liste de musique : un .wav du dossier Sons/Musique, ou un son du projet (/Game/...). */
struct FMorceauTheatre
{
	FString Nom;
	TSharedPtr<FSonTheatre> Wav;
	FString CheminProjet;
};

/** Les moments du spectacle. */
enum class EMomentTheatre : uint8 { Entracte, Coups, Morceau, Applaudissements, Pause };

/** Un son procedural en cours (il faut le couper soi-meme a la fin). */
struct FLectureTheatre
{
	TWeakObjectPtr<UAudioComponent> Audio;
	double Fin = 0.0;
};

/** Reglages lus dans Plugins/ChellesTheatre/Theatre.txt */
struct FReglagesTheatre
{
	bool bActif = true;
	FString Repere = TEXT("Cube282");
	bool bCacherRepere = true;
	FVector Position = FVector(-3330.5f, -26021.f, 1745.6f);
	float RayonPlein = 9.f;      // metres : tout fort a l'interieur
	float Portee = 32.f;         // metres : plus rien au-dela
	float Volume = 1.f;
	float VolumePublic = 0.7f;
	float VolumeMusique = 0.9f;
	float VolumeApplaudissements = 0.85f;
	float VolumeCoups = 0.9f;
	float VolumePonctuels = 0.55f;
	float EntracteMin = 35.f;
	float EntracteMax = 80.f;
	int32 MorceauxMin = 2;
	int32 MorceauxMax = 4;
	float ChanceRappel = 0.35f;
	bool bTroisCoups = true;
	float MorceauMax = 240.f;    // secondes, pour les sons du projet qui tournent en boucle
	float PonctuelsMin = 7.f;
	float PonctuelsMax = 22.f;
	TArray<FString> PonctuelsSons;
	TArray<FString> MusiqueEnPlus;
};

UCLASS(NotPlaceable, Transient)
class CHELLESTHEATRE_API ATheatreChelles : public AActor
{
	GENERATED_BODY()

public:
	ATheatreChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.Theatre [Info|0|1|Relire|Suivant|Applaudir|Coups|Entracte|Ici] */
	void Commande(const TArray<FString>& Arguments);

private:
	void LireReglages();
	void ChargerSons();
	void TrouverRepere();
	void PreparerAttenuations();
	TSharedPtr<FSonTheatre> LireFichierWav(const FString& Fichier) const;

	void Endormir();
	void Reveiller(double Maintenant);
	void Changer(EMomentTheatre Nouveau, double Maintenant);
	void LancerMorceau(double Maintenant);
	void LancerApplaudissements(double Maintenant, bool bLongs);
	void JouerPonctuel();
	void EntretenirMurmure();
	void ArreterTout();

	UAudioComponent* JouerWav(const FSonTheatre& Son, const FVector& Ou, float Volume, USoundAttenuation* Att, double& Fin);
	UAudioComponent* JouerProjet(USoundBase* Son, const FVector& Ou, float Volume, USoundAttenuation* Att);
	USoundBase* ChargerSonProjet(const FString& Chemin);

	float VolumeMenu(const TCHAR* Cle) const;
	bool EcouteurPres(float& DistanceMetres) const;
	void Afficher(const FString& Texte, float Duree = 5.f) const;
	FString NomMoment() const;

	FReglagesTheatre Reglages;
	FString DossierPlugin;

	TSharedPtr<FSonTheatre> Murmure;
	TSharedPtr<FSonTheatre> TroisCoups;
	TArray<TSharedPtr<FSonTheatre>> Applaudissements;
	TArray<FMorceauTheatre> Morceaux;
	TArray<int32> FileMorceaux;       // ordre de passage melange, sans repetition
	int32 DernierMorceau = -1;

	UPROPERTY(Transient)
	TArray<USoundBase*> SonsPonctuels;

	UPROPERTY(Transient)
	TArray<USoundBase*> SonsProjet;   // garde en memoire les sons du projet charges

	UPROPERTY(Transient)
	USoundAttenuation* AttenuationSalle = nullptr;   // public, musique : on l'entend partout dans la salle

	UPROPERTY(Transient)
	USoundAttenuation* AttenuationSpectateur = nullptr;   // un rire, une toux : vient d'un endroit precis

	TWeakObjectPtr<UAudioComponent> LecteurMurmure;
	TWeakObjectPtr<USoundWaveProcedural> OndeMurmure;
	TWeakObjectPtr<UAudioComponent> LecteurMusique;
	TArray<FLectureTheatre> Lectures;   // sons proceduraux a couper a la fin

	FVector Centre = FVector::ZeroVector;
	FString OrigineCentre;
	bool bEveille = false;
	bool bCoupe = false;
	EMomentTheatre Moment = EMomentTheatre::Entracte;
	double FinMoment = 0.0;
	double FinMusique = 0.0;
	int32 MorceauxRestants = 0;
	bool bRappelFait = false;
	double ProchainPonctuel = 0.0;
	double ProchainControle = 0.0;
	float MurmureCible = 1.f;
	float MurmureActuel = 0.f;
	float MusiqueCible = 1.f;
	float MusiqueActuelle = 1.f;
	float VolumeAmbianceMenu = 1.f;
	float VolumeMusiqueMenu = 1.f;
	FString TitreEnCours;
};
