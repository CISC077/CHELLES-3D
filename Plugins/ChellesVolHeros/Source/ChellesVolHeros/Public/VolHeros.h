// CHELLES 3D - Vol des heros (06/12/2026, demande de Rachid)
// Quand n'importe quel joueur vole (ENVOL de ChellesPouvoirs : ESPACE en l'air), il recoit TOUT le pack
// SuperheroFlight : le vrai composant de vol du pack (BP_SuperheroFlightComponent : vol stationnaire, vol
// rapide, esquives, viser, 5 styles de vol, camera, effets Niagara, atterrissage de super-heros) et les
// animations du pack. Les animations tournent sur un mannequin invisible (ABP_Player du pack) et sont
// recopiees os par os sur le vrai corps du personnage (Mixamo, soldat, heros des packs...), quel que soit
// son squelette. Aucun Blueprint ni aucun autre plugin n'est modifie : tout passe par le nom (reflexion).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "VolHeros.generated.h"

class ACharacter;
class APlayerController;
class UActorComponent;
class USkeletalMeshComponent;
class USkinnedMeshComponent;
class UPoseableMeshComponent;
class USceneComponent;
class USoundBase;
class UAnimMontage;

/** Relais reseau, un par joueur (proprietaire = son PlayerController) : esquives et atterrissages vus par tous. */
UCLASS(NotPlaceable, Transient)
class CHELLESVOLHEROS_API AVolHerosRelais : public AActor
{
	GENERATED_BODY()

public:
	AVolHerosRelais();

	/** Le joueur demande une esquive (0 = haut, 1 = bas, 2 = gauche, 3 = droite). */
	UFUNCTION(Server, Reliable)
	void ServeurEsquive(uint8 Direction);

	/** Tout le monde joue l'animation du pack (0 = esquive, 1 = atterrissage de super-heros). */
	UFUNCTION(NetMulticast, Reliable)
	void MultiMontage(ACharacter* Perso, uint8 Quoi, uint8 Direction, uint8 Style);
};

/** Un corps du personnage remplace pendant le vol par sa copie animee avec les gestes du pack. */
struct FJumeauVolHeros
{
	TWeakObjectPtr<USkeletalMeshComponent> Source;
	TWeakObjectPtr<UPoseableMeshComponent> Copie;
	bool bSourceCacheeParMoi = false;
	/** Morceaux (habits, looks) qui suivaient la source : ils suivent la copie pendant le vol */
	TArray<TWeakObjectPtr<USkinnedMeshComponent>> Esclaves;
	/** Objets accroches a un os de la source (arme, cape...) : accroches au meme os de la copie */
	TArray<TPair<TWeakObjectPtr<USceneComponent>, FName>> Accroches;

	/** Pour chaque os du corps : os du mannequin du pack qui le pilote (INDEX_NONE = suit son parent) */
	TArray<int32> OsPack;
	/** Os enfant (corps / pack) pour orienter les membres (T-pose <-> A-pose) */
	TArray<int32> EnfantCorps;
	TArray<int32> EnfantPack;
	int32 Bassin = INDEX_NONE;
	int32 BassinPack = INDEX_NONE;
	TArray<FTransform> RefCorpsCS;
	TArray<FTransform> CalculCS;
	TArray<FQuat> Alignement;
};

/** Etat d'un personnage qui vole ou vient de voler. */
struct FVolantHeros
{
	TWeakObjectPtr<ACharacter> Perso;
	TWeakObjectPtr<UActorComponent> Composant;
	TWeakObjectPtr<USkeletalMeshComponent> Marionnette;
	TArray<FJumeauVolHeros> Jumeaux;
	float TempsInactif = 0.f;     // ni en vol ni en animation
	float TempsSansVolServeur = 0.f;
	bool bDemarreCeVol = false;   // StartFlight deja demande pour ce vol (machine du joueur)
	float TempsDepuisDemarrage = 0.f;
	bool bEtaitEnVolPack = false;
	bool bEtaitRapide = false;
	bool bSprintEnvoye = false;
	bool bViseEnvoye = false;
	bool bStyleApplique = false;
	float VitessePrecedente = 0.f;
	bool bEtaitEnVolServeur = false;
	bool bRapideServeur = false;
	float DerniereEsquive = -100.f;
	TArray<TPair<TWeakObjectPtr<USceneComponent>, FName>> EffetsDeplaces;
};

UCLASS(NotPlaceable, Transient)
class CHELLESVOLHEROS_API AVolHeros : public AActor
{
	GENERATED_BODY()

public:
	AVolHeros();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Console : Chelles.VolHeros [Info|0|1|Relire|Fonctions] */
	void Commande(const TArray<FString>& Arguments);

	/** Appele par le relais (sur chaque machine) : joue l'animation du pack sur le mannequin du personnage. */
	void JouerMontage(ACharacter* Perso, uint8 Quoi, uint8 Direction, uint8 Style);

	/** Appele par le relais sur le serveur : esquive demandee par un joueur. */
	void EsquiveDemandee(AVolHerosRelais* Relais, uint8 Direction);

	static AVolHeros* Trouver(UWorld* Monde);

	/** Composant de vol du pack ajoute par ce plugin (pas celui d'origine de BP_Player / BP_SpiderMan_Vol). */
	static UActorComponent* ComposantAjoute(ACharacter* Perso);
	static bool EnVolPack(UActorComponent* Composant);
	static bool EnVolRapide(UActorComponent* Composant);
	static uint8 StyleDe(UActorComponent* Composant);

private:
	void LireReglages();
	void Charger();
	bool EstServeur() const;
	APlayerController* PCLocal() const;
	AVolHerosRelais* MonRelais() const;
	void GererRelais();

	bool PeutRecevoirLePack(ACharacter* Perso) const;
	bool PorteUnJetPack(ACharacter* Perso) const;
	FVolantHeros& EtatDe(ACharacter* Perso);

	USkeletalMeshComponent* CreerMarionnette(ACharacter* Perso);
	UActorComponent* CreerComposant(ACharacter* Perso);
	void Retirer(FVolantHeros& E, bool bDetruireComposant);

	void SuivreJoueurLocal(FVolantHeros& E, float DeltaSeconds);
	void SuivreServeur(FVolantHeros& E, float DeltaSeconds);
	void SuivreApparence(FVolantHeros& E, float DeltaSeconds);
	void DeplacerEffets(FVolantHeros& E);

	void PreparerJumeaux(FVolantHeros& E);
	bool PreparerJumeau(FJumeauVolHeros& J, USkeletalMeshComponent* Source, USkeletalMeshComponent* Marionnette);
	void RetirerJumeaux(FVolantHeros& E);
	void RetirerJumeau(FJumeauVolHeros& J);
	void Recopier(FJumeauVolHeros& J, USkeletalMeshComponent* Marionnette, ACharacter* Perso);

	void FinirEnvolPouvoirs(APlayerController* PC);
	void JouerSon(const FString& Cle, const FVector& Lieu);
	UAnimMontage* MontagePack(uint8 Quoi, uint8 Direction, uint8 Style) const;
	void Afficher(const FString& Texte, float Duree = 3.f) const;

	// Reglages (VolHeros.txt)
	bool bActif = true;
	bool bCopierAnimations = true;
	bool bPourLesBots = false;
	FKey ToucheRapide;
	FKey ToucheEsquive;
	FKey ToucheViser;
	FKey ToucheStyleSuivant;
	FKey ToucheStylePrecedent;
	int32 StyleDepart = 0;
	float DelaiEsquive = 0.6f;
	TArray<FString> Exclus;
	TMap<FString, FString> Sons;

	// Assets du pack
	UPROPERTY(Transient)
	UClass* ClasseComposant = nullptr;
	UPROPERTY(Transient)
	UClass* ClasseAnim = nullptr;
	UPROPERTY(Transient)
	UClass* ClasseJoueurPack = nullptr;
	UPROPERTY(Transient)
	class USkeletalMesh* Mannequin = nullptr;
	TArray<FTransform> RefPackCS;
	bool bChargementFait = false;
	bool bPackManquant = false;

	/** Garde en vie les composants crees (le ramasse-miettes ne les voit pas autrement) */
	UPROPERTY(Transient)
	TArray<UObject*> Garde;

	TArray<FVolantHeros> Volants;
	float ProchaineRecherche = 0.f;
	float Horloge = 0.f;
	int32 StyleChoisi = 0;

	// Esquive (touche Alt seule : Alt+K, Alt+C... ne font pas d'esquive)
	float DebutAppuiEsquive = -1.f;
	bool bAutreToucheAvecEsquive = false;
};
