// CHELLES 3D - Dimensions de la piece de l'appartement (partagees par AppartementJoueur.cpp, AppartementMeubles.cpp,
// AppartementDeco.cpp et AppartementVisite.cpp). Tout est en cm, dans le repere de l'appartement :
// le sol est a Z = 0, la porte en X = -1500, le garage au fond (X > 600), la garde-robe en Y < 0, les trophees en Y > 0.
#pragma once

#include "CoreMinimal.h"

namespace ChellesAppartPiece
{
	constexpr float Longueur = 3000.f; // X : de la porte (-1500) au garage (+1500)
	constexpr float Largeur = 1600.f;  // Y : garde-robe (-800) / trophees (+800)
	constexpr float HauteurPiece = 450.f;
	constexpr float Epaisseur = 40.f;
	constexpr float DebutGarage = 600.f;
	constexpr float ArriveeX = -1150.f;
	constexpr float ArriveeY = 0.f;
}
