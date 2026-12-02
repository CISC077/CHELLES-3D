// CHELLES 3D - Equipements de survie et de mobilite (02/12/2026, agent Armements) - UE 4.27
//   AILE DE CHELLES       : combinaison ailee. ESPACE en l'air = decoller (pres du sol) ou ouvrir / fermer l'aile.
//   REANIMATEUR DE POCHE  : te releve tout seul au lieu de mourir (charges qui se rechargent).
//   FOURGON DE RELEVE     : touche F9 = deposer un fourgon ; apres une mort on reapparait a cote.
// Reglages : Plugins\ChellesArmes\Equipements.txt (Bloc-notes, sans recompiler). Console : Chelles.Equipements
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EquipementsChelles.generated.h"

class AArsenalRelais;
class ACharacter;
class APawn;
class APlayerController;
class UAudioComponent;
class UBoxComponent;
class UDamageType;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

namespace ChellesEquipements
{
	/** Ordres envoyes au serveur par AArsenalRelais::ServeurEquipement. */
	enum EOrdre : uint8 { OuvrirAile = 1, FermerAile = 2, Decoller = 3, PoserFourgon = 4 };
}

/** Reglages lus dans Plugins\ChellesArmes\Equipements.txt */
struct FReglagesEquipements
{
	// AILE DE CHELLES
	bool bAile = true;
	float AileVitesse = 1700.f;        // cm/s a l'horizontale
	float AileChute = 320.f;           // cm/s de descente (regard droit devant)
	float AileHauteurMin = 350.f;      // cm au-dessus du sol pour ouvrir l'aile
	float AileDecollage = 2300.f;      // force du decollage (2300 = environ 25 m)
	float AileAttenteDecollage = 12.f; // secondes entre deux decollages
	FLinearColor AileCouleur = FLinearColor(1.f, 0.55f, 0.08f);

	// REANIMATEUR DE POCHE
	bool bReanimateur = true;
	int32 ReanimateurDepart = 1;
	int32 ReanimateurMax = 2;
	float ReanimateurRecharge = 300.f; // secondes pour regagner une charge

	// FOURGON DE RELEVE
	bool bFourgon = true;
	FString ToucheFourgon = TEXT("F9");
	float FourgonAttente = 60.f;       // secondes entre deux deploiements
	float FourgonDuree = 0.f;          // secondes avant qu'il reparte (0 = reste jusqu'a la fin)
	float ForcerReapparition = 8.f;    // secondes apres la mort avant de forcer la reapparition (0 = jamais)

	void Lire();
};

/** Etat d'un joueur, garde par le serveur. */
struct FEtatEquipements
{
	TWeakObjectPtr<APawn> Pion;
	bool bMort = false;
	float HeureMort = -1.f;
	FVector LieuMort = FVector::ZeroVector;
	FVector DernierLieuVivant = FVector::ZeroVector;
	bool bReaEnAttente = false;        // mort sans pouvoir etre releve sur place : on le fera reapparaitre ici
	bool bPlane = false;
	bool bCorrectionsCoupees = false;
	float HeureDecollage = -100.f;
	float DernierFourgon = -1000.f;
	float ProchaineRecharge = 0.f;
	bool bChargesDonnees = false;
	float SoinJusqua = -1.f;           // apres une reanimation : vie ramenee au maximum
	float ProchainKit = 0.f;
};

/** Les ailes visibles par tous (creees par le serveur, accrochees au joueur). */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESARMES_API AAilesChelles : public AActor
{
	GENERATED_BODY()

public:
	AAilesChelles();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated)
	FColor Couleur = FColor(255, 140, 20);

protected:
	virtual void BeginPlay() override;
};

/** Le fourgon de releve (cree par le serveur, vu par tous). On reapparait a cote apres une mort. */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESARMES_API AFourgonChelles : public AActor
{
	GENERATED_BODY()

public:
	AFourgonChelles();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Fourgon")
	UBoxComponent* Boite;

	UPROPERTY(Replicated)
	FString NomProprietaire;

	/** Serveur : le joueur qui l'a pose. */
	TWeakObjectPtr<APlayerController> Proprietaire;

	/** Un point libre a cote du fourgon pour reapparaitre. */
	FVector PointDeReapparition(int32 Numero) const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	UTextRenderComponent* Panneau = nullptr;

	UPROPERTY()
	TArray<UStaticMeshComponent*> Gyrophares;

	float Age = 0.f;
};

/** Pose sur chaque machine par le module (serveur et joueurs). */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESARMES_API AEquipementsChelles : public AActor
{
	GENERATED_BODY()

public:
	AEquipementsChelles();
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.Equipements [Etat | Aile | Fourgon | Relire] */
	void Commande(const TArray<FString>& Arguments);

	/** Serveur : ordre recu d'un joueur (1 ouvrir l'aile, 2 fermer, 3 decoller, 4 fourgon). */
	void OrdreServeur(AArsenalRelais* Relais, uint8 Ordre, FVector Point, FRotator Regard);

	FReglagesEquipements Reglages;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;

private:
	// ---- Joueur de cette machine ----
	void LierClavier();
	void Espace();
	void ToucheFourgon();
	void Ouvrir();
	void Fermer(bool bAvecMessage);
	void Planer(ACharacter* Perso, float Dt);
	float HauteurSol(const APawn* Pion) const;
	APlayerController* GetPC() const;
	AArsenalRelais* MonRelais() const;
	void Avis(const FString& Texte) const;

	bool bLie = false;
	bool bPlaneLocal = false;
	bool bOuvrirEnRetombant = false;
	float ProchainDecollage = 0.f;
	float DebutPlane = 0.f;
	TWeakObjectPtr<UAudioComponent> SonVent;

	// ---- Serveur ----
	void TickServeur(float Maintenant);
	AArsenalRelais* RelaisDe(APlayerController* PC) const;
	void Brancher(APawn* Pion);
	void Releve(APawn* Pion, APlayerController* PC, const TCHAR* Comment);
	bool EssayerRelever(APawn* Pion, float Degats, AController* Auteur);
	void CouperCorrections(APawn* Pion, bool bCouper);
	void RangerAile(APlayerController* PC);
	AFourgonChelles* FourgonLePlusProche(const FVector& Ou) const;

	UFUNCTION()
	void DegatsPoint(AActor* Victime, float Degats, AController* Auteur, FVector Lieu, UPrimitiveComponent* Composant, FName Os,
		FVector Direction, const UDamageType* Type, AActor* Cause);

	UFUNCTION()
	void DegatsZone(AActor* Victime, float Degats, const UDamageType* Type, FVector Origine, FHitResult Impact, AController* Auteur, AActor* Cause);

	UFUNCTION()
	void DegatsTout(AActor* Victime, float Degats, const UDamageType* Type, AController* Auteur, AActor* Cause);

	TMap<TWeakObjectPtr<APlayerController>, FEtatEquipements> Etats;
	TSet<TWeakObjectPtr<APawn>> Branches;
	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<AAilesChelles>> Ailes;
	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<AFourgonChelles>> Fourgons;
	int32 NumeroReapparition = 0;
};
