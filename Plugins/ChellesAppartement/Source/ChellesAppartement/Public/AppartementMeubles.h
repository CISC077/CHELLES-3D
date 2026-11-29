// CHELLES 3D - LES MEUBLES DE L'APPARTEMENT (29/11/2026, idee "Appartement a decorer")
//
// Le catalogue est dans Plugins\ChellesAppartement\Meubles.txt (Bloc-notes, sans recompiler) :
//   Meuble = Forme | Nom affiche | Prix en PIECES | Couleur R,G,B | Gagne avec
// - Forme : un des modeles faits par le code (CANAPE, LIT, ARCADE...) ou le chemin d'un StaticMesh (/Game/...).
// - Prix : en PIECES (plugin ChellesCommerces). 0 avec "Gagne avec" vide = gratuit.
// - Gagne avec (vide = a acheter) : "Zombies BRONZE", "Missions ARGENT", "Vague OR", "XP BRONZE", "Heures ARGENT",
//   "Collection OR", "Visites 10" ou "Cadeau" (donne seulement par la console / la caisse du temps de jeu).
#pragma once

#include "CoreMinimal.h"

/** Un meuble du catalogue (Meubles.txt). */
struct CHELLESAPPARTEMENT_API FMeubleCatalogue
{
	/** Nom en majuscules, sans espace : sert dans la sauvegarde. */
	FName Id;
	FString Nom;
	/** CANAPE, LIT... ou /Game/... (StaticMesh). */
	FString Forme;
	int32 Prix = 0;
	FLinearColor Couleur = FLinearColor(0.5f, 0.5f, 0.5f);
	/** Texte lisible de la condition ("3 bronze : Zombies"), vide = a acheter. */
	FString TexteCondition;
	/** Trophee a atteindre (0..5) et son rang (1 bronze, 2 argent, 3 or), -1 = aucun. */
	int32 Trophee = -1;
	int32 RangVoulu = 0;
	/** Nombre de visites chez soi, 0 = aucun. */
	int32 Visites = 0;
	/** Seulement en cadeau (console Chelles.Appartement Meuble ..., caisse du temps de jeu). */
	bool bCadeau = false;

	bool EstAGagner() const { return Trophee >= 0 || Visites > 0 || bCadeau; }
	bool EstMaillage() const { return Forme.StartsWith(TEXT("/")); }
};

/** Meubles.txt */
struct CHELLESAPPARTEMENT_API FReglagesMeubles
{
	bool bActif = true;
	/** Nombre de meubles poses en meme temps dans l'appartement. */
	int32 MaxMeubles = 40;
	/** Part du prix rendue quand on revend (0,5 = la moitie). */
	float PartRevente = 0.5f;
	/** Les meubles bloquent le passage (Oui) ou on passe au travers (Non). */
	bool bCollision = true;
	/** Les amis peuvent venir visiter (multijoueur). */
	bool bVisites = true;
	/** Meubles offerts au tout premier passage. */
	TArray<FName> Offerts;
	TArray<FMeubleCatalogue> Catalogue;
	FString SonAchat;
	FString SonPose;
};

CHELLESAPPARTEMENT_API const FReglagesMeubles& ReglagesMeubles();
CHELLESAPPARTEMENT_API void RechargerReglagesMeubles();
CHELLESAPPARTEMENT_API const FMeubleCatalogue* TrouverMeuble(FName Id);

/** Nom -> Id ("Canape rouge" -> CANAPE_ROUGE). */
CHELLESAPPARTEMENT_API FName IdMeuble(const FString& Nom);

/** Encombrement au sol du meuble (X profondeur, Y largeur, Z hauteur), en cm, sans rotation. */
CHELLESAPPARTEMENT_API FVector TailleMeuble(FName Id);

/** Le meuble est-il plat (tapis) : on peut poser d'autres meubles dessus. */
CHELLESAPPARTEMENT_API bool MeubleAuSol(FName Id);

/** Les formes faites par le code (pour la liste dans Meubles.txt et le journal). */
CHELLESAPPARTEMENT_API FString FormesDisponibles();
