// CHELLES 3D - 07/12/2026 : trottinette de Rachid (Bureau\TROTINETTE 3D), pilotable comme les autres vehicules poses sur une Horo.
// En plus de l'habillage (pieces dans /Game/Chelles/Trottinette/Pieces) :
//  - le joueur reste VISIBLE, debout sur le plateau (sur toutes les machines) ;
//  - camera en diagonale, au-dessus et derriere ;
//  - vitesse maximale (une trottinette ne roule pas comme une voiture).
// Reglages sans recompiler : Plugins\ChellesVolVoiture\Trottinette.txt
#pragma once

#include "CoreMinimal.h"

class AActor;
class APawn;
class UWorld;

namespace TrottinetteChelles
{
	/** Le vehicule est-il une trottinette (Blueprint dont le nom contient "Trottinette") ? */
	bool Est(const AActor* Vehicule);

	/** Camera : distance et hauteur (cm), angle (degres, negatif = on regarde vers le bas) */
	float DistanceCamera();
	float HauteurCamera();
	float AngleCamera();

	/** Chaque image, sur chaque machine : pose les joueurs en trottinette sur leur plateau, relache les autres. */
	void Gerer(UWorld* Monde);

	/** Le joueur descend : il n'est plus accroche a la trottinette (a appeler avant de le deplacer). */
	void Lacher(APawn* Pieton);

	/** Joueur local en trottinette : plus d'acceleration au-dela de la vitesse maximale. */
	void LimiterVitesse(UWorld* Monde);
}
