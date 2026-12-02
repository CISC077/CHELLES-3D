// CHELLES 3D - Tourelles de protection devant les grandes cites (02/12/2026)
//
//  - Au lancement, le serveur (ou le PC en solo) repere tout seul les GRANDES CITES de la carte :
//    des groupes d'immeubles hauts (sondage du decor depuis le ciel, une seule fois, puis garde dans
//    Places_automatiques.txt). Il pose des tourelles DEVANT chaque cite.
//  - Une tourelle repere le joueur qui s'approche, se tourne vers lui, son oeil passe au rouge, puis elle tire.
//  - On la detruit en 3 coups de nos armes : elle EXPLOSE et brule, puis elle revient apres quelques minutes.
//  - Tourelle en formes simples (tres legere : 6 morceaux, 3 couleurs), design CHELLES 3D.
//  - Solo et multijoueur (VPS). Reglages : Plugins\ChellesTourellesCites\Tourelles.txt (Bloc-notes).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "Sound/SoundWaveProcedural.h"
#include "TourellesCites.generated.h"

class AController;
class APawn;
class APlayerController;
class APlayerState;
class UMaterialInstanceDynamic;
class UParticleSystem;
class UParticleSystemComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** Une place de tourelle (trouvee automatiquement ou ecrite dans Tourelles.txt). */
struct FPlaceTourelleCite
{
	FVector Position = FVector::ZeroVector;
	/** Direction vers laquelle elle regarde au repos (degres). */
	float Cap = 0.f;
	bool bManuelle = false;
};

/** Zone ou il ne faut PAS de tourelle automatique (ligne Interdit=X,Y,Rayon). */
struct FInterditTourelleCite
{
	FVector2D Centre = FVector2D::ZeroVector;
	float Rayon = 1500.f;
};

/** Reglages lus dans Plugins\ChellesTourellesCites\Tourelles.txt (les memes pour tout le monde). */
struct FReglagesTourellesCites
{
	bool bActif = true;

	// ---- Ou les poser
	bool bAuto = true;
	float HauteurMin = 1300.f;          // cm : un immeuble de cite fait au moins ~R+4
	float SurfaceMin = 1500.f;          // m2 d'immeubles hauts pour parler de "grande cite"
	int32 ImmeublesMin = 2;
	int32 MaxCites = 8;
	int32 TourellesParCite = 2;
	float DistanceDevant = 800.f;       // cm devant la facade
	float EcartMin = 2000.f;            // cm entre deux tourelles
	float TailleCase = 600.f;           // cm : finesse du sondage
	float DistanceRegroupement = 2500.f;// cm : deux immeubles plus proches = meme cite
	float RayonRecherche = 150000.f;    // cm autour du point de depart si la carte n'a pas de NavMesh
	TArray<FString> NomsIgnores;        // arbres, lampadaires... ne sont pas des immeubles
	TArray<FPlaceTourelleCite> Places;  // places ecrites a la main
	TArray<FInterditTourelleCite> Interdits;

	// ---- Combat
	float PorteeMetres = 35.f;
	float AlerteMetres = 10.f;          // en plus de la portee : elle se tourne vers toi avant de tirer
	float DelaiAvantTir = 1.2f;
	float TirsParSeconde = 2.f;
	float Degats = 6.f;
	float Precision = 0.5f;             // 0..1 : chance qu'un tir touche
	float VitesseRotation = 5.f;
	float CoupsPourDetruire = 3.f;
	float DegatsReference = 50.f;       // une arme qui fait 2x plus de degats compte 2 coups (max 3)
	bool bCoupsDesEnnemis = false;      // Oui = les tirs des ennemis peuvent aussi la detruire
	float PorteeTirJoueur = 15000.f;    // cm : portee des armes du joueur pour la toucher
	float ReapparitionMinutes = 5.f;    // 0 = ne revient jamais

	// ---- Apparence / effets (legers)
	float Echelle = 1.f;
	FLinearColor CouleurCorps = FLinearColor(0.04f, 0.045f, 0.05f);
	FLinearColor CouleurAccent = FLinearColor(1.f, 0.35f, 0.02f);
	FLinearColor CouleurOeilRepos = FLinearColor(1.f, 0.5f, 0.f);
	FLinearColor CouleurOeilAlerte = FLinearColor(1.f, 0.f, 0.f);
	FLinearColor CouleurTraceur = FLinearColor(1.f, 0.1f, 0.05f);
	FString Modele;                     // vide = tourelle CHELLES 3D en formes simples
	float DureeFlammes = 12.f;
	float DistanceEffets = 10000.f;     // cm : au-dela, pas de particules (fluidite)
	float VolumeTir = 0.6f;
	float VolumeExplosion = 1.f;
	FString EffetExplosion = TEXT("/Game/StarterContent/Particles/P_Explosion");
	FString EffetFeu = TEXT("/Game/StarterContent/Particles/P_Fire");
	FString EffetFumee = TEXT("/Game/StarterContent/Particles/P_Smoke");
	FString EffetEtincelles = TEXT("/Game/FPS_Game/Particles/P_AssaultRifle_IH_SparksOnly ; /Game/StarterContent/Particles/P_Sparks");
	FString SonExplosion = TEXT("/Game/StarterContent/Audio/Explosion_Cue ; /Game/StarterContent/Audio/Explosion01");
};

CHELLESTOURELLESCITES_API const FReglagesTourellesCites& ReglagesTourellesCites();
CHELLESTOURELLESCITES_API void RelireReglagesTourellesCites();
CHELLESTOURELLESCITES_API FString DossierTourellesCites();

/** Charge le premier objet trouve parmi "chemin1 ; chemin2". "Aucun" = rien. */
UObject* ChargerObjetTourellesCites(const FString& Chemins, UClass* Classe);

/** Bruits fabriques par le code (aucun fichier son a importer). */
UCLASS()
class CHELLESTOURELLESCITES_API USonTourelleCite : public USoundWaveProcedural
{
	GENERATED_BODY()

public:
	USonTourelleCite(const FObjectInitializer& ObjectInitializer);
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;

	/** 0 = tir, 1 = alerte (bip-bip grave). */
	int32 Genre = 0;

private:
	float Phase = 0.f;
	int64 Echantillon = 0;
	uint32 Graine = 77500u;
	float Bruit = 0.f;
};

/** Une tourelle de protection de cite. Posee par le gestionnaire (ou glissee dans la carte depuis l'editeur). */
UCLASS(meta = (DisplayName = "Tourelle de cite Chelles"))
class CHELLESTOURELLESCITES_API ATourelleCite : public AActor
{
	GENERATED_BODY()

public:
	ATourelleCite();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float Degats, struct FDamageEvent const& Evenement, AController* Auteur, AActor* Causeur) override;

	/** Serveur : un coup recu (Origine 0 = degats de l'arme, 1 = tir vu par le joueur). */
	void RecevoirCoup(float Poids, uint8 Origine, APawn* Tireur);

	/** Serveur : explose tout de suite (console). */
	void Detruire();

	/** Serveur : remet la tourelle neuve. */
	void Reparer();

	bool EstDetruite() const { return bDetruite; }
	FString Resume() const;

	/** Point vise par les joueurs / centre de la tete (pour les tests de portee). */
	FVector Centre() const;

protected:
	UFUNCTION()
	void OnRep_Etat();

	UFUNCTION()
	void OnRep_Cible();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastTir(FVector_NetQuantize Fin, bool bTouche);

	/** Qui elle vise (tout le monde la voit se tourner vers lui). */
	UPROPERTY(ReplicatedUsing = OnRep_Cible)
	APawn* Cible = nullptr;

	/** Nombre de coups encaisses (0, 1, 2...). */
	UPROPERTY(ReplicatedUsing = OnRep_Etat)
	uint8 Coups = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Etat)
	bool bDetruite = false;

	UPROPERTY(VisibleAnywhere, Category = "Tourelle") USceneComponent* Racine = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Tourelle") UStaticMeshComponent* Socle = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Tourelle") UStaticMeshComponent* Colonne = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Tourelle") USceneComponent* Pivot = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Tourelle") UStaticMeshComponent* Tete = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Tourelle") UStaticMeshComponent* CanonGauche = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Tourelle") UStaticMeshComponent* CanonDroit = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Tourelle") UStaticMeshComponent* Oeil = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Tourelle") UStaticMeshComponent* Bande = nullptr;

private:
	void PreparerApparence();
	void TickServeur(float Maintenant);
	void Viser(float DeltaSeconds);
	APawn* ChoisirCible(float PorteeCm) const;
	bool JoueurVivant(APawn* Pion) const;
	bool PointVise(APawn* Pion, FVector& Point) const;
	bool EstVisible(APawn* Pion, const FVector& Point) const;
	FVector BoutDuCanon(bool bGauche) const;
	bool EffetsPermis() const;
	void MettreAJourVisuel(bool bAvecExplosion);
	void Teinter(const FLinearColor& Corps, const FLinearColor& Accent);
	void ArreterBoucle(UParticleSystemComponent*& Boucle);
	void JouerSon(int32 Genre, float Volume, const FVector& Ou);
	void AdapterCadence(float Maintenant);

	UPROPERTY(Transient) UMaterialInstanceDynamic* MatCorps = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* MatAccent = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* MatOeil = nullptr;
	UPROPERTY(Transient) UMaterialInstanceDynamic* MatTraceur = nullptr;
	UPROPERTY(Transient) UStaticMesh* FormeCylindre = nullptr;
	UPROPERTY(Transient) USoundAttenuation* Attenuation = nullptr;
	UPROPERTY(Transient) UParticleSystem* PSExplosion = nullptr;
	UPROPERTY(Transient) UParticleSystem* PSFeu = nullptr;
	UPROPERTY(Transient) UParticleSystem* PSFumee = nullptr;
	UPROPERTY(Transient) UParticleSystem* PSEtincelles = nullptr;
	UPROPERTY(Transient) USoundBase* SExplosion = nullptr;
	UPROPERTY(Transient) UParticleSystemComponent* BoucleFumee = nullptr;
	UPROPERTY(Transient) UParticleSystemComponent* BoucleFeu = nullptr;

	struct FTraceur
	{
		TWeakObjectPtr<UStaticMeshComponent> Forme;
		float Age = 0.f;
	};
	TArray<FTraceur> Traceurs;

	// Visee (lissee sur chaque machine)
	float Cap = 0.f;
	float Hausse = 0.f;
	float Temps = 0.f;
	bool bCanonGauche = true;

	// Etat visuel deja applique sur cette machine
	uint8 CoupsVus = 0;
	bool bDetruiteVue = false;
	/** Moment ou la tourelle est apparue sur cette machine (tres grand tant que BeginPlay n'est pas passe). */
	float NaissanceLocale = 1.0e9f;
	float FinFlammes = 0.f;
	float FinFumee = 0.f;

	// Serveur
	float CoupsRecus = 0.f;
	float ProchainChoix = 0.f;
	float ProchainTir = 0.f;
	float MomentRepere = 0.f;
	float MomentReapparition = 0.f;
	float RiposteJusqua = 0.f;
	float DernierCoup = -10.f;
	uint8 DerniereOrigine = 255;
	float ProchaineCadence = 0.f;
};

/** Relais par joueur : envoie au serveur les tirs que le joueur voit toucher une tourelle. */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESTOURELLESCITES_API ARelaisTourellesCites : public AActor
{
	GENERATED_BODY()

public:
	ARelaisTourellesCites();

	UFUNCTION(Server, Unreliable)
	void ServeurCoup(ATourelleCite* Tourelle, FVector_NetQuantize Point);

	float DebutSeconde = 0.f;
	int32 CoupsSeconde = 0;
};

/** Etapes de la recherche des grandes cites. */
enum class EEtapeTourellesCites : uint8
{
	Attente,
	Balayage,
	Fini
};

/** Gestionnaire (un par machine) : trouve les cites, pose les tourelles, voit les tirs du joueur local. */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class CHELLESTOURELLESCITES_API AGestionTourellesCites : public AActor
{
	GENERATED_BODY()

public:
	AGestionTourellesCites();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.Tourelles Info | Liste | Ici | Retirer | Rechercher | Relire | Boum | Reparer | 0 | 1 */
	void Commande(const TArray<FString>& Arguments);

	/** Le serveur recoit un tir vu par un joueur. */
	void CoupRecuServeur(ARelaisTourellesCites* Relais, ATourelleCite* Tourelle, const FVector& Point);

private:
	// ---- Recherche des cites (serveur / solo)
	EEtapeTourellesCites Etape = EEtapeTourellesCites::Attente;
	float DebutAttente = 0.f;
	FBox Zone = FBox(ForceInit);
	float Case = 600.f;
	int32 NX = 0;
	int32 NY = 0;
	int32 Prochaine = 0;
	TArray<float> Hauteurs;
	TArray<FString> RapportCites;

	bool CalculerZone();
	float Sonder(float X, float Y) const;
	bool AIgnorer(const struct FHitResult& Impact) const;
	void Analyser();
	bool LireCache(TArray<FPlaceTourelleCite>& Places) const;
	void EcrireCache(const TArray<FPlaceTourelleCite>& Places) const;
	FString CheminCache() const;
	FString NomCarte() const;
	void Poser(const TArray<FPlaceTourelleCite>& Auto);
	ATourelleCite* PoserUne(const FPlaceTourelleCite& Place);
	bool EstInterdit(const FVector& P) const;
	void LancerRecherche();

	// ---- Tirs du joueur local (armes du kit FPS_Game : munitions qui baissent)
	TWeakObjectPtr<AActor> ArmeSuivie;
	int64 MunitionsVues = -1;
	float DernierTirClic = 0.f;
	void SuivreTirLocal();
	void TirLocal(APlayerController* PC, APawn* Pion);

	// ---- Reseau
	float ProchainRelais = 0.f;
	float ProchainEntretien = 0.f;
	APlayerController* PCLocal() const;
	ARelaisTourellesCites* RelaisDe(const APlayerController* PC) const;
	void GererRelais();
	void Entretenir();

	void AjouterLigneReglages(const FString& Ligne) const;
	ATourelleCite* LaPlusProche(const FVector& Point, float RayonMax) const;
	void Message(const FString& Texte) const;
};
