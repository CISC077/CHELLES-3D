// CHELLES 3D - POINGS DE FEU (VIPER, 01/12/2026, demande de Rachid :
// "il a le pouvoir d'envoyer avec ses poings des boules de feu")
//
// 1. Touche P (pouvoir BOULE DE FEU) : VIPER lance DEUX boules de feu, une de chaque poing
//    (droit puis gauche), la ou il vise. Les autres personnages gardent leur boule de feu normale.
// 2. Le reste du temps, ses deux poings brulent : petites flammes + lueur orange sur les mains.
// Personnages concernes : Plugins\ChellesPouvoirs\Pouvoirs.txt, ligne PoingsDeFeu= (mot cherche
// dans le nom du corps, ex. PoingsDeFeu=Viper). Le serveur VPS ne dessine rien (pas d'ecran).
#pragma once

#include "CoreMinimal.h"

class APawn;
class UWorld;

struct CHELLESPOUVOIRS_API FPoingsDeFeuChelles
{
	/** Ce personnage a-t-il les poings de feu ? (son corps visible contient un mot de PoingsDeFeu=) */
	static bool APoingsDeFeu(APawn* Pion);

	/**
	 * Serveur : VIPER lance ses boules de feu depuis ses poings (droit tout de suite, gauche 0,18 s apres).
	 * Origine/Direction = la visee de la camera. Vrai si au moins une boule est partie.
	 */
	static bool Lancer(APawn* Pion, const FVector& Origine, const FVector& Direction, bool bToucherJoueurs);

	/** Chaque machine (jamais le serveur VPS) : flammes sur les poings des personnages concernes. */
	static void SuivrePoings(UWorld* W, float DeltaSeconds);
};
