// CHELLES 3D - Sons des monstres : zombies, boss COLOSSE, loup-garou et autres ennemis.
//
// Un seul acteur ASonsMonstres par partie (cree par le serveur, ou par le jeu solo).
//  - Sur chaque PC qui a un joueur : il regarde les monstres autour (toutes les 0,2 s) et joue
//    leurs sons : grognement au repos, cri quand ils se mettent a courir, cri d'attaque, morsure,
//    blessure, mort. Le monstre lui-meme n'est jamais modifie.
//  - Sur le serveur : il ecoute les degats (monstre touche, joueur frappe par un monstre) et
//    previent tous les PC (MulticastSon), car les degats ne sont connus que du serveur.
// Reglages : Plugins\ChellesSonsMonstres\SonsMonstres.txt (pas besoin de recompiler).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/SoftObjectPath.h"
#include "SonsMonstres.generated.h"

class ACharacter;
class AController;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;
class UDamageType;

/** Les sortes de monstres. */
enum ETypeMonstreChelles : uint8
{
	TypeAucun = 0,
	TypeZombie,
	TypeBoss,
	TypeLoup,
	TypeHomme,
	TypeFemme,
	NombreTypes
};

/** Les moments ou un monstre fait du bruit. */
enum ECategorieSonChelles : uint8
{
	CatRepos = 0,	// grognement de temps en temps
	CatAlerte,		// cri quand il se met a courir vers toi (hurlement du loup-garou)
	CatAttaque,		// cri au moment du coup
	CatMorsure,		// bruit du coup / de la morsure qui touche
	CatBlessure,	// il prend une balle
	CatMort,		// il meurt
	NombreCategories
};

/** Une liste de sons (chemins), chargee seulement quand on en a besoin. */
struct FListeSonsMonstre
{
	TArray<FSoftObjectPath> Chemins;
	TArray<TWeakObjectPtr<USoundBase>> Charges;
	int32 Dernier = -1;
};

struct FSonsTypeMonstre
{
	bool bActif = true;
	FListeSonsMonstre Sons[NombreCategories];
	float Volume = 1.f;
	float Hauteur = 1.f;
	float ReposMin = 6.f;
	float ReposMax = 14.f;
	float Portee = 1.f;
};

struct FReglagesSonsMonstres
{
	bool bActif = true;
	float VolumeGeneral = 1.f;
	float Volumes[NombreCategories] = { 0.7f, 1.f, 1.f, 0.9f, 0.9f, 1.f };
	float DistanceMaxMetres = 45.f;
	float PorteeMetres = 30.f;
	float Variation = 0.08f;
	int32 MaxVoix = 6;
	float VitesseCourse = 280.f;
	float AlerteToutesLesSecondes = 10.f;
	bool bJournal = false;
	TArray<FString> MotsFemmes;
	TArray<FString> MotsHumains;
	FSonsTypeMonstre Types[NombreTypes];
};

/** Ce que l'on sait d'un monstre vu par ce PC. */
struct FSuiviMonstre
{
	uint8 Type = TypeAucun;
	bool bVu = false;
	bool bMort = false;
	bool bCourait = false;
	bool bMontage = false;
	bool bLieServeur = false;
	FName AnimLoup;
	float ProchaineClasse = 0.f;
	float ProchainRepos = 0.f;
	float MorsurePrevueA = -1.f;
	float Derniers[NombreCategories] = { -100.f, -100.f, -100.f, -100.f, -100.f, -100.f };
	float Envois[NombreCategories] = { -100.f, -100.f, -100.f, -100.f, -100.f, -100.f };
	TWeakObjectPtr<UAudioComponent> Voix;
	uint8 PrioriteVoix = 0;
};

UCLASS(NotBlueprintable)
class CHELLESSONSMONSTRES_API ASonsMonstres : public AActor
{
	GENERATED_BODY()

public:
	ASonsMonstres(const FObjectInitializer& ObjectInitializer);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;

	/** Relit SonsMonstres.txt (console : Chelles.SonsMonstres Relire). */
	void RelireReglages();
	/** Ecrit dans le journal ce que le plugin voit (console : Chelles.SonsMonstres). */
	void Info() const;
	/** Joue toute la serie de sons d'un type pres du joueur (console : Chelles.SonsMonstresTest Zombie). */
	void Tester(const FString& NomType);

	/** Le serveur previent tous les PC : "ce monstre fait ce bruit". */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSon(AActor* Monstre, uint8 Categorie);

	static ASonsMonstres* Trouver(UWorld* Monde);

protected:
	UFUNCTION()
	void MonstreTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur);

	UFUNCTION()
	void JoueurTouche(AActor* Touche, float Degats, const UDamageType* TypeDegats, AController* Auteur, AActor* Causeur);

private:
	void Scanner();
	void LierJoueurs();
	uint8 Classer(ACharacter* C) const;
	bool EstMort(ACharacter* C, const FSuiviMonstre& S) const;
	bool EstJoueur(const ACharacter* C) const;
	bool LireOreille(FVector& Oreille) const;
	ACharacter* MonstreDe(AActor* Causeur, AController* Auteur) const;

	/** Joue un son de la categorie pour ce monstre (sur ce PC). */
	void Jouer(ACharacter* C, FSuiviMonstre& S, uint8 Categorie, bool bPrioritaire = false);
	USoundBase* Choisir(uint8 Type, uint8 Categorie);
	int32 VoixActives();

	FReglagesSonsMonstres Reglages;
	TMap<TWeakObjectPtr<ACharacter>, FSuiviMonstre> Suivis;
	TArray<TWeakObjectPtr<UAudioComponent>> Voix;
	TSet<TWeakObjectPtr<AActor>> JoueursLies;
	FTimerHandle Minuteur;

	/** Garde les sons charges en memoire. */
	UPROPERTY(Transient)
	TArray<USoundBase*> SonsGardes;

	/** La portee du son, une par sorte de monstre (le boss s'entend de plus loin). */
	UPROPERTY(Transient)
	TArray<USoundAttenuation*> Portees;

	/** Le serveur ne previent les PC qu'une fois par moment (pas une fois par balle). */
	bool PeutEnvoyer(FSuiviMonstre& S, uint8 Categorie);
};
