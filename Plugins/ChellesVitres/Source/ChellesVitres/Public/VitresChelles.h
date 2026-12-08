// CHELLES 3D - Vitres cassables (08/12/2026)
// Toutes les armes : une VITRE touchee (fenetre, vitrine, vitre de vehicule) se fissure puis se brise :
// eclats de verre qui tombent, bruit de verre casse. Les vitres se reparent seules plus tard, loin des joueurs.
// Solo et multijoueur. Aucun lien de compilation avec les autres plugins : tout est reconnu par le nom des classes.
// Ne touche JAMAIS aux Sprites (facades photo Paper2D) ni aux personnages.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/ObjectKey.h"
#include "Engine/NetSerialization.h"
#include "VitresChelles.generated.h"

class APawn;
class APlayerController;
class APlayerState;
class UMaterialInterface;
class UMeshComponent;
class UParticleSystem;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** Reglages lus dans Plugins\ChellesVitres\Vitres.txt */
struct FReglagesVitres
{
	bool bActif = true;
	TArray<FString> MotsVitre;
	TArray<FString> MotsExclus;
	bool bTranslucides = true;
	float TailleVitreMax = 4.f;      // metres : en dessous, la vitre entiere casse au 1er coup
	int32 CoupsGrandeVitre = 3;      // grandes vitres (facade entiere) : coups avant qu'elle casse
	bool bVehicules = true;
	int32 CoupsVehicule = 1;
	TArray<FString> ClassesVehicules;
	TArray<FString> ClassesExclues;
	bool bEclats = true;
	int32 NombreEclats = 14;
	float DureeEclats = 6.f;
	int32 MaxEclats = 120;
	bool bFissures = true;
	float TailleFissure = 45.f;      // cm
	int32 MaxFissures = 150;
	float ReparationMinutes = 5.f;   // 0 = jamais
	float DistanceReparation = 40.f; // metres
	float RayonExplosion = 6.f;      // metres
	TArray<FString> ProjectilesExplosifs;
	float PorteeTir = 150.f;         // metres
	FString SonsBrise;
	FString SonFissure;
	float VolumeSons = 1.f;
	float DistanceSons = 50.f;
	FString MateriauBrise;
	FString MateriauFissure;
	FString EffetBrise;
};

// ---------------- Etats (non reflechis : juste pour le gestionnaire)
struct FVitresCassee
{
	TWeakObjectPtr<UMeshComponent> Comp;
	int32 Slot = INDEX_NONE;     // INDEX_NONE = composant entier cache
	TWeakObjectPtr<UMaterialInterface> Origine;
	bool bCollisionCoupee = false;
	uint8 AncienneCollision = 0;
	float Heure = 0.f;
};
struct FVitresEclat
{
	TWeakObjectPtr<UStaticMeshComponent> Comp;
	float Fin = 0.f;
};
struct FVitresFissure
{
	TWeakObjectPtr<UStaticMeshComponent> Comp;
	TWeakObjectPtr<UMeshComponent> Support;
	float Heure = 0.f;
};
struct FVitresProjectile
{
	TWeakObjectPtr<AActor> Acteur;
	FVector Position = FVector::ZeroVector;
	FVector Vitesse = FVector::ZeroVector;
	bool bExplosif = false;
};
struct FVitresTirDiffere
{
	FVector Debut;
	FVector Fin;
	TWeakObjectPtr<const APlayerState> Tireur;
	float Heure = 0.f;
};

/** Relais par joueur : envoie ses tirs au serveur, le serveur les redistribue a tout le monde. */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESVITRES_API ARelaisVitres : public AActor
{
	GENERATED_BODY()

public:
	ARelaisVitres();

	UFUNCTION(Server, Unreliable)
	void ServeurTir(FVector_NetQuantize Debut, FVector_NetQuantize Fin);

	UFUNCTION(NetMulticast, Unreliable)
	void MultiTir(FVector_NetQuantize Debut, FVector_NetQuantize Fin, APlayerState* Tireur);

	float DebutSeconde = 0.f;
	int32 CoupsSeconde = 0;
};

/** Gestionnaire (un par machine). */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class CHELLESVITRES_API AVitresChelles : public AActor
{
	GENERATED_BODY()

public:
	AVitresChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.Vitres Info | Relire | 0 | 1 | Tester | Reparer */
	void Commande(const TArray<FString>& Arguments);

	/** Un tir (segment) : on cherche la premiere vitre sur le trajet et on la casse, sur cette machine. */
	void TraiterTir(const FVector& Debut, const FVector& Fin, const APlayerState* Tireur, bool bDiffere = false, const AActor* Ignorer = nullptr);

	/** Le serveur recoit le tir d'un joueur. */
	void TirRecuServeur(ARelaisVitres* Relais, const FVector& Debut, const FVector& Fin);

	bool EstMonTireur(const APlayerState* Tireur) const;

	FReglagesVitres Reglages;

protected:
	TArray<FVitresCassee> Cassees;
	TArray<FVitresEclat> Eclats;
	TArray<FVitresFissure> Fissures;
	TArray<FVitresProjectile> Projectiles;
	TArray<FVitresTirDiffere> Differes;
	TMap<FString, int32> Coups;               // "composant|slot" -> nombre de coups
	TMap<FObjectKey, bool> CacheMateriaux;     // materiau -> est-ce du verre ?
	TMap<FObjectKey, float> DernierCoupComp;   // anti-doublon
	FDelegateHandle AbonnementApparition;

	UPROPERTY()
	TArray<USoundBase*> SBrise;
	UPROPERTY()
	USoundBase* SFissure = nullptr;
	UPROPERTY()
	USoundAttenuation* Attenuation = nullptr;
	UPROPERTY()
	UMaterialInterface* MatBrise = nullptr;
	UPROPERTY()
	UMaterialInterface* MatFissure = nullptr;
	UPROPERTY()
	UParticleSystem* PSBrise = nullptr;
	UPROPERTY()
	UStaticMesh* MeshCube = nullptr;
	UPROPERTY()
	UStaticMesh* MeshPlan = nullptr;

	// Tir local (armes du kit FPS_Game)
	TWeakObjectPtr<AActor> ArmeSuivie;
	int64 MunitionsVues = -1;
	float DernierTirClic = 0.f;
	float ProchainRelais = 0.f;
	float ProchaineReparation = 0.f;

	// ---------------- Reglages / ressources
	FString CheminReglages() const;
	void ChargerReglages();
	void ChargerRessources();

	// ---------------- Reconnaissance
	static bool NomContient(const FString& Nom, const TArray<FString>& Mots);
	static bool ClasseContient(const UClass* Classe, const TArray<FString>& Noms);
	bool EstVerre(UMaterialInterface* M);
	bool ComposantInterdit(const UPrimitiveComponent* C) const;
	bool EstVehicule(const AActor* A) const;
	void SlotsVerre(UMeshComponent* C, TArray<int32>& Slots);
	bool EstPetite(const UMeshComponent* C) const;

	// ---------------- Casse
	/** Un coup sur une vitre. Renvoie vrai si c'etait bien du verre. */
	bool ToucherVitre(const FHitResult& Impact, const FVector& Direction, bool bDiffere, const APlayerState* Tireur);
	void ToucherVehicule(AActor* V, const FVector& Point, const FVector& Direction);
	void BriserSlot(UMeshComponent* C, int32 Slot, const FVector& Point, const FVector& Direction, bool bSon = true);
	void Fissurer(UMeshComponent* C, const FVector& Point, const FVector& Normale);
	void Exploser(const FVector& Point, float Rayon);
	void LancerEclats(UMeshComponent* C, UMaterialInterface* Verre, const FVector& Point, const FVector& Direction, int32 Nombre);
	void Reparer(bool bTout);
	bool PresDUnJoueur(const FVector& Point, float Distance) const;

	// ---------------- Reseau
	APlayerController* PCLocal() const;
	ARelaisVitres* RelaisDe(const APlayerController* PC) const;
	void GererRelais();
	void Signaler(const FVector& Debut, const FVector& Fin, APlayerState* Tireur);

	// ---------------- Tir local et projectiles
	void SuivreTirLocal();
	void QuandActeurApparait(AActor* A);
	void SuivreProjectiles(float DeltaSeconds);

	// ---------------- Outils
	void JouerSon(USoundBase* Son, const FVector& Point, float Volume = 1.f, float Hauteur = 1.f);
	void Message(const FString& Texte) const;
};
