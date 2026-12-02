// CHELLES 3D - CANON FOUDRE : la chaine d'eclairs vue par tous (02/12/2026, agent Armements) - UE 4.27
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "EclairChelles.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Cree par le serveur pour chaque tir du CANON FOUDRE : un eclair en zigzag passe par tous les Points
 * (le bout du canon, puis chaque ennemi ou mur touche). Il crepite et disparait au bout d'une demi-seconde.
 */
UCLASS(NotBlueprintable, NotPlaceable)
class CHELLESARMES_API AEclairChelles : public AActor
{
	GENERATED_BODY()

public:
	AEclairChelles();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Serveur : cree l'eclair (Points[0] = depart). */
	static void Creer(UWorld* Monde, const TArray<FVector>& Points, const FLinearColor& Couleur, APawn* Auteur);

	UPROPERTY(Replicated)
	TArray<FVector_NetQuantize> Points;

	UPROPERTY(Replicated)
	FColor Couleur = FColor(120, 170, 255);

protected:
	virtual void BeginPlay() override;

private:
	void Dessiner();

	UPROPERTY()
	TArray<UStaticMeshComponent*> Morceaux;

	UPROPERTY()
	TArray<UPointLightComponent*> Lueurs;

	float Age = 0.f;
	float ProchainRedessin = 0.f;
};
