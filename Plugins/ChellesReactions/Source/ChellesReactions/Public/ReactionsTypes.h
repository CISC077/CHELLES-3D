// CHELLES 3D - Reactions aux tirs : constantes et reglages (sans reflexion Unreal)
#pragma once

#include "CoreMinimal.h"
#include "Components/EngineTypes.h"

class AActor;
class ACharacter;
class AController;
class UAudioComponent;
class UParticleSystemComponent;
class UTextRenderComponent;

namespace ChellesReactions
{
	// Genre de cible
	constexpr uint8 GenrePassant = 0;
	constexpr uint8 GenreVehicule = 1;

	// D'ou vient le coup
	constexpr uint8 OrigineTir = 0;        // tir vu par le joueur qui tire (munitions qui baissent + visee)
	constexpr uint8 OrigineDegats = 1;     // degats recus (projectiles, pouvoirs, explosions...)
	constexpr uint8 OrigineExplosion = 2;  // le serveur dit "ce vehicule explose" (synchronisation)
}

/** Reglages lus dans Plugins\ChellesReactions\Reactions.txt */
struct FReglagesReactions
{
	bool bActif = true;

	// ---- Passants
	bool bPassants = true;
	bool bRagdoll = true;
	float TempsAuSol = 2.5f;
	float TempsColere = 7.f;
	float VitesseColere = 1.6f;
	float ForceChute = 350.f;
	TArray<FString> ClassesPassants;
	TArray<FString> PhrasesDouleur;
	TArray<FString> PhrasesColere;
	FString SonDouleur;
	FString SonColere;

	// ---- Vehicules
	bool bVehicules = true;
	float CoupsFumee = 1.f;
	float CoupsFeu = 2.f;
	float CoupsExplosion = 10.f;
	float BrulureParSeconde = 0.12f;
	float DegatsReference = 50.f;
	float RayonExplosion = 800.f;
	float DureeEpave = 40.f;
	TArray<FString> ClassesVehicules;
	TArray<FString> ClassesExclues;
	FString EffetFumee;
	FString EffetFeu;
	FString EffetExplosion;
	FString EffetEtincelles;
	FString SonImpact;
	FString SonFeu;
	FString SonExplosion;
	float VolumeSons = 1.f;
	float DistanceSons = 60.f;

	// ---- Tir des armes du kit FPS_Game
	float PorteeTir = 150.f; // metres
};

// ---------------- Etats (non reflechis : juste pour le gestionnaire)
struct FEtatPassantReaction
{
	TWeakObjectPtr<ACharacter> Perso;
	TWeakObjectPtr<AController> Controleur;
	TWeakObjectPtr<UTextRenderComponent> Texte;
	uint8 Phase = 0;         // 0 normal, 1 au sol, 2 se releve, 3 en colere
	float DebutPhase = 0.f;
	float FinSol = 0.f;
	bool bRagdoll = false;
	float AngleSol = -90.f;  // tangage du corps couche (-90 = sur le ventre)
	FTransform MeshRelatif;
	FName ProfilMesh;
	uint8 CollisionMesh = 0;
	uint8 TickAnim = 0;
	uint8 CollisionCapsule = 0;
	float VitesseOrigine = 0.f;
	bool bVitesseChangee = false;
	bool bRepossede = false;
	FVector PositionTireur = FVector::ZeroVector;
	float DernierCoup = -100.f;
	uint8 DerniereOrigine = 255;
};

struct FEtatVehiculeReaction
{
	TWeakObjectPtr<AActor> Acteur;
	float Coups = 0.f;
	bool bFumee = false;
	bool bFeu = false;
	bool bExplose = false;
	bool bExplosionEnAttente = false;
	float Explosion = 0.f;
	float FinEpave = 0.f;
	float DernierCoup = -100.f;
	float DernierTouche = 0.f;
	uint8 DerniereOrigine = 255;
	FVector PointFeu = FVector::ZeroVector; // dans le repere du vehicule
	float ZDepart = 0.f;
	TWeakObjectPtr<UParticleSystemComponent> Fumee;
	TWeakObjectPtr<UParticleSystemComponent> Feu;
	TWeakObjectPtr<UAudioComponent> SonFeu;
};

struct FVoitureCacheeReaction
{
	TWeakObjectPtr<AActor> Originale;
	TWeakObjectPtr<AActor> Copie;
	float AuPlusTot = 0.f;
};
