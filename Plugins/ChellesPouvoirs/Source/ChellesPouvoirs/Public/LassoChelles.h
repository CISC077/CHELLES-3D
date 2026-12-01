// CHELLES 3D - Pouvoir LASSO ELECTRIQUE (VENUSIA, 01/12/2026)
// VENUSIA lance une longue corde violette chargee d'electricite : elle s'enroule autour de l'ennemi
// (ou du joueur si le PVP est actif) et le PARALYSE quelques secondes.
// Le serveur choisit la cible et fait les degats ; chaque machine dessine la corde et les eclairs.
// En dehors du pouvoir, VENUSIA tient son lasso a la main : il pend et traine au sol (Pouvoirs.txt : Lassos=).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LassoChelles.generated.h"

class APawn;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESPOUVOIRS_API ALassoChelles : public AActor
{
	GENERATED_BODY()

public:
	ALassoChelles();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Qui lance le lasso (la corde part de sa main droite). */
	UPROPERTY(Replicated)
	APawn* Tireur = nullptr;

	/** Personnage attrape (nullptr = lasso rate). */
	UPROPERTY(Replicated)
	APawn* Cible = nullptr;

	/** Ou va la corde quand elle rate. */
	UPROPERTY(Replicated)
	FVector_NetQuantize Fin;

	/** Duree a l'ecran (secondes) : la paralysie si on attrape, tres court si on rate. */
	UPROPERTY(Replicated)
	float Duree = 4.f;

	/**
	 * Serveur : lance le lasso. Cible attrapee : petits degats puis l'acteur visible chez tous
	 * (la paralysie elle-meme est faite par APouvoirsChelles, comme le GEL). Cible nulle : lasso rate.
	 */
	static void Lancer(APawn* Pion, APawn* Attrape, const FVector& Origine, const FVector& Direction, float DureeParalysie);

	/** Main droite du personnage (os RightHand / hand_r), sinon devant lui. */
	static FVector MainDe(APawn* Pion);

	/**
	 * Chaque machine (jamais le serveur VPS) : le lasso que VENUSIA tient a la main, qui pend et
	 * traine par terre quand elle marche (personnages listes dans Pouvoirs.txt, ligne Lassos=).
	 */
	static void SuivreLassosPortes(UWorld* W, float DeltaSeconds);

protected:
	virtual void BeginPlay() override;

private:
	void Preparer();
	void Placer();
	UStaticMeshComponent* NouveauMorceau();

	UPROPERTY()
	TArray<UStaticMeshComponent*> Morceaux;

	UPROPERTY()
	UPointLightComponent* LumiereCible = nullptr;

	UPROPERTY()
	UPointLightComponent* LumiereMain = nullptr;

	UPROPERTY()
	UMaterialInstanceDynamic* Violet = nullptr;

	UPROPERTY()
	UMaterialInstanceDynamic* Blanc = nullptr;

	float Age = 0.f;
	float ProchainEclair = 0.f;
	float ProchaineEtincelle = 0.f;
	bool bPret = false;
	bool bSonAttrape = false;
	TArray<FVector> Zigzags;
};
