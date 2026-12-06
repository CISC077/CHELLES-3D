// CHELLES 3D - Son de voiture de course (UE 4.27)
// Quand un joueur conduit une voiture (vol de voiture touche F, autos garees, voitures des packs...),
// son moteur devient celui d'une monoplace de course : demarreur, coup de gaz a l'allumage,
// moteur aigu qui monte dans les tours avec 8 vitesses, petarades, rupteur, et crissement des pneus
// au derapage. Le son est fabrique par le code (aucun fichier son, aucune marque).
// Les voitures de la circulation ne sont pas touchees.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sound/SoundWaveProcedural.h"
#include "SynthF1.h"
#include "SonCourse.generated.h"

class UAudioComponent;
class USoundBase;
class APawn;

/** Son genere en continu pour une voiture (un par voiture conduite). */
UCLASS(Transient)
class CHELLESSONCOURSE_API USonCourseOnde : public USoundWaveProcedural
{
	GENERATED_BODY()

public:
	USonCourseOnde(const FObjectInitializer& ObjectInitializer);

	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;

	/** Valeurs envoyees par le jeu (regime, accelerateur, derapage...). */
	TUniquePtr<ChellesF1::FParamsF1> Params;

private:
	TUniquePtr<ChellesF1::FSynthF1> Synth;
	TArray<float> Tampon;
};

/** Reglages lus dans Plugins/ChellesSonCourse/SonCourse.txt */
struct FReglagesSonCourse
{
	bool bActif = true;
	float Volume = 1.f;
	float Distance = 9000.f;       // cm
	int32 VoituresMax = 6;
	TArray<FString> Exclure;       // morceaux de noms de classes ignores (motoneige, bus...)
	TArray<FString> SonsCoupes;    // sons du pack mis en pause pendant qu'on conduit
	ChellesF1::FReglagesF1 Moteur;

	// --- Son des jet-skis sur certaines voitures (06/12 : les Bugatti) ---
	TArray<FString> SonJetski;     // morceaux de noms de classes qui prennent le son du jet-ski
	FString CheminSonJetski = TEXT("/Game/DV_Snowmobile/Sounds/Cues/SC_Snowmobile_engine.SC_Snowmobile_engine");
	float JetskiVitesseRef = 2200.f; // cm/s : meme reference que VitesseMax du jet-ski (Jetski.txt)
	float JetskiVolume = 0.7f;       // meme volume que sur le jet-ski
};

/** Une voiture conduite (ou qui s'eteint apres que le joueur est descendu). */
struct FVoitureCourse
{
	TWeakObjectPtr<APawn> Voiture;
	TWeakObjectPtr<UActorComponent> Roues;
	TWeakObjectPtr<UAudioComponent> Audio;
	TWeakObjectPtr<USonCourseOnde> Onde;
	ChellesF1::FPiloteF1 Pilote;
	TArray<TWeakObjectPtr<UAudioComponent>> SonsEnPause;
	bool bConduite = false;
	float Distance = 0.f;
	/** Vrai = cette voiture a le son du jet-ski au lieu du moteur de course. */
	bool bJetski = false;
	/** Son du jet-ski en train de s'eteindre (joueur descendu). */
	bool bFondu = false;
};

UCLASS(NotPlaceable, Transient)
class CHELLESSONCOURSE_API ASonCourseChelles : public AActor
{
	GENERATED_BODY()

public:
	ASonCourseChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.SonCourse [Info|0|1|Relire] */
	void Commande(const TArray<FString>& Arguments);

private:
	void LireReglages();
	void Rechercher();
	void MettreAJour(FVoitureCourse& V, float Dt, const FVector& Ecoute, float VolumeGlobal);
	void CouperSonsDuPack(FVoitureCourse& V);
	void RendreSonsDuPack(FVoitureCourse& V);
	void Retirer(FVoitureCourse& V);
	void ToutRetirer();
	bool EstExclue(const APawn* P) const;
	bool PrendSonJetski(const APawn* P) const;
	void MettreAJourJetski(FVoitureCourse& V, const FVector& Ecoute, float VolumeGlobal);
	float VolumeOptions() const;
	FVoitureCourse* Trouver(const APawn* P);

	FReglagesSonCourse Reglages;
	TArray<FVoitureCourse> Voitures;

	/** Garde les sons generes en memoire tant qu'ils jouent. */
	UPROPERTY(Transient)
	TArray<USonCourseOnde*> OndesGardees;

	/** Son moteur du jet-ski (charge une fois). */
	UPROPERTY(Transient)
	USoundBase* SonJetskiCharge = nullptr;

	bool bCoupe = false;
	float ProchaineRecherche = 0.f;
	float ProchaineLectureOptions = 0.f;
	float VolumeOptionsCache = 1.f;
};
