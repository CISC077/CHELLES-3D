// CHELLES 3D - Reactions aux tirs (30/11/2026)
// Toutes les armes : un PASSANT touche est blesse, tombe, se releve en colere (il ne meurt jamais).
// Un VEHICULE touche prend des degats, fume, prend feu au 2e tir, brule de plus en plus puis EXPLOSE.
// Solo et multijoueur. Aucun lien de compilation avec les autres plugins : tout est reconnu par le nom des classes.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "ReactionsTypes.h"
#include "ReactionsChelles.generated.h"

class ACharacter;
class AController;
class APawn;
class APlayerController;
class APlayerState;
class UAudioComponent;
class UBoxComponent;
class UDamageType;
class UMaterialInterface;
class UParticleSystem;
class UParticleSystemComponent;
class USkeletalMeshComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;

/** Un coup, tel qu'il voyage sur le reseau. */
USTRUCT()
struct FImpactReaction
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Genre = 0;

	UPROPERTY()
	uint8 Origine = 0;

	UPROPERTY()
	FVector_NetQuantize Point = FVector::ZeroVector;

	UPROPERTY()
	FVector_NetQuantizeNormal Direction = FVector::ForwardVector;

	UPROPERTY()
	float Poids = 1.f;

	/** La cible si elle existe chez tout le monde (vehicule replique). Sinon on cherche la plus proche du point. */
	UPROPERTY()
	AActor* Cible = nullptr;

	/** Le joueur qui a tire (peut etre vide). */
	UPROPERTY()
	APlayerState* Tireur = nullptr;
};

/** Relais par joueur : envoie ses tirs au serveur, le serveur les redistribue a tout le monde. */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESREACTIONS_API ARelaisReactions : public AActor
{
	GENERATED_BODY()

public:
	ARelaisReactions();

	UFUNCTION(Server, Unreliable)
	void ServeurImpact(const FImpactReaction& Impact);

	UFUNCTION(NetMulticast, Unreliable)
	void MultiImpact(const FImpactReaction& Impact);

	/** Anti-abus : nombre de coups recus du joueur pendant la seconde en cours. */
	float DebutSeconde = 0.f;
	int32 CoupsSeconde = 0;
};

/** Copie immobile d'une voiture de la circulation touchee (la vraie continue sa route, cachee). */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class CHELLESREACTIONS_API AVoitureTouchee : public AActor
{
	GENERATED_BODY()

public:
	AVoitureTouchee();

	/** Recopie l'apparence de la voiture d'origine. */
	bool Copier(AActor* Origine);

	/** Materiau "carbonise" (fabrique au premier besoin). */
	UMaterialInterface* MateriauBrule();

	UPROPERTY(VisibleAnywhere)
	USceneComponent* Racine;

	UPROPERTY(VisibleAnywhere)
	UBoxComponent* Caisse;

	UPROPERTY()
	UMaterialInterface* MateriauBase = nullptr;

	UPROPERTY()
	UMaterialInterface* Brule = nullptr;

	TWeakObjectPtr<AActor> Originale;
};

/** Gestionnaire (un par machine). */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class CHELLESREACTIONS_API AReactionsChelles : public AActor
{
	GENERATED_BODY()

public:
	AReactionsChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.Reactions Info | Relire | 0 | 1 | Passant | Voiture */
	void Commande(const TArray<FString>& Arguments);

	/** Un coup arrive du reseau (MultiImpact) ou d'ici : on l'applique sur la cible locale. */
	void AppliquerImpact(const FImpactReaction& Impact);

	/** Le serveur recoit le tir d'un joueur : il l'applique chez lui puis le redistribue. */
	void ImpactRecuServeur(ARelaisReactions* Relais, const FImpactReaction& Impact);

	/** Est-ce le joueur de cette machine ? */
	bool EstMonTireur(const APlayerState* Tireur) const;

	FReglagesReactions Reglages;

protected:
	TArray<FEtatPassantReaction> Passants;
	TArray<FEtatVehiculeReaction> Vehicules;
	TArray<FVoitureCacheeReaction> Cachees;

	/** Acteurs surveilles (passants et vehicules connus de cette machine). */
	TArray<TWeakObjectPtr<AActor>> Connus;
	FDelegateHandle AbonnementApparition;

	// ---------------- Ressources
	UPROPERTY()
	UParticleSystem* PSFumee = nullptr;
	UPROPERTY()
	UParticleSystem* PSFeu = nullptr;
	UPROPERTY()
	UParticleSystem* PSExplosion = nullptr;
	UPROPERTY()
	UParticleSystem* PSEtincelles = nullptr;
	UPROPERTY()
	USoundBase* SImpact = nullptr;
	UPROPERTY()
	USoundBase* SFeu = nullptr;
	UPROPERTY()
	USoundBase* SExplosion = nullptr;
	UPROPERTY()
	USoundBase* SDouleur = nullptr;
	UPROPERTY()
	USoundBase* SColere = nullptr;
	UPROPERTY()
	USoundAttenuation* Attenuation = nullptr;
	UPROPERTY()
	UMaterialInterface* MatBrule = nullptr;

	// ---------------- Suivi du tir local (armes du kit FPS_Game)
	TWeakObjectPtr<AActor> ArmeSuivie;
	int64 MunitionsVues = -1;
	float DernierTirClic = 0.f;
	float ProchainRelais = 0.f;
	float ProchainMenage = 0.f;

	// ---------------- Reglages / ressources
	FString CheminReglages() const;
	void ChargerReglages();
	void ChargerRessources();

	// ---------------- Reconnaissance
	static bool ClasseContient(const UClass* Classe, const TArray<FString>& Noms);
	bool EstPassant(const AActor* A) const;
	bool EstVehicule(const AActor* A) const;
	bool EstVoitureCirculation(const AActor* A) const;
	void Surveiller(AActor* A);
	void QuandActeurApparait(AActor* A);

	UFUNCTION()
	void QuandDegats(AActor* Touche, float Degats, const UDamageType* Type, AController* Auteur, AActor* Cause);

	// ---------------- Reseau
	APlayerController* PCLocal() const;
	ARelaisReactions* RelaisDe(const APlayerController* PC) const;
	ARelaisReactions* UnRelais() const;
	void GererRelais();
	/** Un coup vient d'etre constate sur cette machine : appliquer ici et prevenir les autres. */
	void Signaler(const FImpactReaction& Impact);
	void Redistribuer(const FImpactReaction& Impact, const APlayerController* PCTireur);

	// ---------------- Tir local
	void SuivreTirLocal();
	void TirLocal(APlayerController* PC, APawn* Pion);

	// ---------------- Cibles
	AActor* CibleLocale(const FImpactReaction& Impact) const;
	bool AccepterCoup(float& DernierCoup, uint8& DerniereOrigine, uint8 Origine) const;

	// ---------------- Passants
	FEtatPassantReaction* EtatPassant(ACharacter* Perso, bool bCreer);
	void ToucherPassant(ACharacter* Perso, const FImpactReaction& Impact);
	void FaireTomber(FEtatPassantReaction& E, const FVector& Point, const FVector& Direction, float Force);
	void Relever(FEtatPassantReaction& E);
	void FinirColere(FEtatPassantReaction& E);
	void MettreTexte(FEtatPassantReaction& E, const FString& Texte, const FColor& Couleur);
	void AnimerPassants(float Maintenant);

	// ---------------- Vehicules
	FEtatVehiculeReaction* EtatVehicule(AActor* V, bool bCreer);
	AActor* RemplacerVoitureCirculation(AActor* Originale);
	void ToucherVehicule(AActor* V, const FImpactReaction& Impact);
	/** Ajoute des coups a un vehicule (sans controle de doublon). */
	void AjouterCoups(AActor* V, float Poids, const FVector& Point);
	/** La copie d'une voiture de la circulation deja remplacee (ou la voiture elle-meme). */
	AActor* VehiculeReel(AActor* V);
	void MettreAJourVehicule(FEtatVehiculeReaction& E, const FVector& Point);
	void Exploser(FEtatVehiculeReaction& E, bool bDepuisServeur);
	void Carboniser(AActor* V);
	void AnimerVehicules(float Maintenant, float DeltaSeconds);
	void GererVoituresCachees(float Maintenant);
	bool OccupeParJoueur(const AActor* V) const;

	// ---------------- Outils
	void JouerSon(USoundBase* Son, const FVector& Point, float Volume = 1.f, float Hauteur = 1.f);
	void Message(const FString& Texte) const;
};
