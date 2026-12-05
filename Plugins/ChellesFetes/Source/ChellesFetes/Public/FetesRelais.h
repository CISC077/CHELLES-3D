// CHELLES 3D - Fetes : relais par joueur (05/12/2026).
// Les buches de Noel et le chocolat chaud rendent de la vie : la vie est sur le personnage, que seul le serveur
// a le droit de changer (sinon elle revient a l'ancienne valeur en multijoueur). Chaque joueur a donc un petit
// relais (cree par le serveur, appartenant a son PlayerController) qui demande au serveur "soigne-moi".
// En solo, le relais existe aussi et fait la meme chose sur place.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FetesRelais.generated.h"

class APlayerController;

UENUM()
enum class EBonusFete : uint8
{
	Buche,
	Chocolat
};

UCLASS(NotPlaceable, NotBlueprintable, Transient)
class CHELLESFETES_API AFetesRelais : public AActor
{
	GENERATED_BODY()

public:
	AFetesRelais();

	/** Joueur -> serveur : je viens de prendre une buche / un chocolat chaud. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServeurBonus(EBonusFete Type);

	/** Serveur -> joueur : combien de vie a ete rendue (0 = vie deja pleine). */
	UFUNCTION(Client, Reliable)
	void ClientBonus(EBonusFete Type, float VieRendue);

	/** Vie rendue par le dernier bonus (lu par AFetesChelles pour le message). -1 = pas encore de reponse. */
	float DerniereVieRendue = -1.f;
	EBonusFete DernierType = EBonusFete::Buche;

	/** Soigne le personnage du joueur (serveur). Renvoie la vie rendue. */
	static float Soigner(APawn* Pion, float Quantite);

	/** Lit la vie du personnage (n'importe quelle machine, valeur repliquee). */
	static bool LireVie(APawn* Pion, float& Vie, float& VieMax);

	/** Quantite rendue par chaque bonus (lue dans Fetes.txt sur le serveur, valeurs par defaut sinon). */
	static float VieBuche;
	static float VieChocolat;

private:
	float ProchainBonusServeur = 0.f;
};

/** Sur le serveur (ou en solo) : donne un relais a chaque joueur qui arrive. */
UCLASS(NotPlaceable, NotBlueprintable, Transient)
class CHELLESFETES_API AFetesServeur : public AActor
{
	GENERATED_BODY()

public:
	AFetesServeur();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<AFetesRelais>> Relais;
};
