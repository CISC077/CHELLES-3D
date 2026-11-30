// CHELLES 3D - Caisses "BONUS SURVIE" (modele SM_box) dispersees sur la carte (30/11/2026) - UE 4.27
// Posees au lancement par le serveur / l'hote / le solo : la carte Rachid (.umap) n'est pas modifiee.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CaisseSurvie.generated.h"

class APawn;
class UPointLightComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UPrimitiveComponent;

/** Reglages lus dans Plugins\ChellesArmes\CaissesSurvie.txt */
struct FReglagesCaissesSurvie
{
	bool bActif = true;
	int32 Nombre = 30;
	float Attente = 90.f;          // secondes avant que la caisse revienne
	bool bBouger = true;           // la caisse revient a un AUTRE endroit
	float Rayon = 0.f;             // cm autour des points de depart (0 = toute la carte)
	float Ecart = 3000.f;          // cm minimum entre deux caisses bonus
	float EcartMunitions = 800.f;  // cm minimum avec les caisses de munitions
	float HauteurMax = 1000.f;     // cm au-dessus des points de depart (au-dela = toit, refuse)
	int32 PourcentMurs = 70;       // % de caisses posees au pied d'un mur (trottoirs)
	FString Modele;                // chemin du Static Mesh SM_box (ecrit par INSTALLER_CAISSES_SURVIE.bat)
	float Taille = 80.f;           // cm, plus grand cote de la caisse
	bool bLumiere = true;          // petite lumiere verte (visible la nuit)
	TArray<FString> Interdits;     // mots du sol refuse (routes...)
	TArray<FVector> Places;        // places choisies a la main (Place=X,Y,Z)

	// Ce que donne la caisse
	bool bVie = true;
	bool bMunitions = true;
	int32 Bouclier = 50;
	int32 KitsSurvie = 1;
	int32 XP = 10;
	int32 Flammes = 40;
	int32 Mitrailleuse = 60;
	FString Son;

	static const FReglagesCaissesSurvie& Lire(bool bRelire = false);
	static FString Chemin();
};

/**
 * Une caisse BONUS SURVIE. Repliquee : le serveur la pose, tous les joueurs la voient.
 * Passer dessus = vie au max, munitions pleines, bouclier, kit de survie (PvP), XP.
 * La caisse disparait puis revient apres Attente secondes (ailleurs si Bouger=Oui).
 */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESARMES_API ACaisseSurvie : public AActor
{
	GENERATED_BODY()

public:
	ACaisseSurvie();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	/** Place choisie a la main : la caisse ne bouge jamais. */
	bool bFixe = false;

private:
	UFUNCTION()
	void AuContact(UPrimitiveComponent* Composant, AActor* Autre, UPrimitiveComponent* AutreComposant, int32 Index, bool bBalayage, const FHitResult& Impact);

	UFUNCTION()
	void OnRep_Vide();

	void Revenir();
	void MontrerEtat();
	void Habiller();
	void Aviser(const FString& Texte) const;
	FString Donner(APawn* Pion, bool bServeur);

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	USphereComponent* Zone;

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	UStaticMeshComponent* Caisse;

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	UStaticMeshComponent* Bande;

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	UTextRenderComponent* Texte;

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	UTextRenderComponent* Texte2;

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	UPointLightComponent* Lumiere;

	UPROPERTY(ReplicatedUsing = OnRep_Vide)
	bool bVide = false;

	FTimerHandle Minuteur;
};

/** Pose les caisses bonus survie au debut de la partie (serveur, hote ou solo seulement). */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESARMES_API ACaissesSurvieGestion : public AActor
{
	GENERATED_BODY()

public:
	ACaissesSurvieGestion();
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.CaissesSurvie Nombre | Liste | Relire | Reposer | Ici */
	void Commande(const TArray<FString>& Arguments);

	/** Cherche un bon endroit libre (trottoir, parc...). false si rien trouve. */
	static bool TrouverEndroit(UWorld* W, FVector& Sortie, const AActor* Ignorer = nullptr);

private:
	int32 Poser();
	bool bPosees = false;
	int32 Essais = 0;
	float ProchainEssai = 6.f;
};
