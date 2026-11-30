// CHELLES 3D - Eau vivante : objet qui flotte (caisse, ballon, rondin, bouee). Replique pour le multijoueur.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObjetFlottantChelles.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

/** sortes d'objets qui flottent */
namespace ChellesSorte
{
	enum : uint8 { Caisse = 0, Ballon = 1, Rondin = 2, Bouee = 3, NombreSortes = 4 };
}

UCLASS()
class CHELLESEAU_API AObjetFlottantChelles : public AActor
{
	GENERATED_BODY()

public:
	AObjetFlottantChelles();

	/** A appeler sur le serveur juste apres l'apparition */
	void Choisir(uint8 NouvelleSorte);
	uint8 GetSorte() const { return Sorte; }
	UStaticMeshComponent* GetCorps() const { return Corps; }

	static uint8 SorteDepuisNom(const FString& Nom);
	static FString NomSorte(uint8 S);

	/** objet qui descend la riviere en boucle (pose par le plugin) */
	bool bAuto = false;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Chelles")
	UStaticMeshComponent* Corps;

	UPROPERTY(ReplicatedUsing = OnRep_Sorte)
	uint8 Sorte = 0;

	UFUNCTION()
	void OnRep_Sorte();

	void Appliquer();

	UPROPERTY(Transient)
	UStaticMesh* MeshCube;
	UPROPERTY(Transient)
	UStaticMesh* MeshSphere;
	UPROPERTY(Transient)
	UStaticMesh* MeshCylindre;
	UPROPERTY(Transient)
	UMaterialInterface* Materiau;
};
