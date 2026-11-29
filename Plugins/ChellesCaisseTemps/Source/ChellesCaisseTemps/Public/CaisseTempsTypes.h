// CHELLES 3D - Caisse du temps de jeu : reglages (CaisseTemps.txt) et raretes. UE 4.27.
#pragma once

#include "CoreMinimal.h"

namespace ChellesCaisseTemps
{
	enum ERarete : uint8
	{
		Commune = 0,
		Rare = 1,
		Legendaire = 2,
		NombreRaretes = 3
	};

	/** Contenu d'une caisse selon sa rarete. */
	struct FLotCaisse
	{
		int32 PiecesMin = 40;
		int32 PiecesMax = 80;
		int32 XP = 50;
		bool bVie = false;
		int32 Mitrailleuse = 0;
		int32 Flammes = 0;
	};

	struct FReglagesCaisseTemps
	{
		bool bActif = true;
		/** Secondes de jeu entre deux caisses (30 min). */
		float Intervalle = 1800.f;
		/** Sans bouger ni tourner la camera pendant ce temps (secondes), le compteur s'arrete. 0 = jamais. */
		float Absence = 180.f;
		/** La caisse s'ouvre quand le joueur passe a cette distance (cm). */
		float Distance = 250.f;
		/** Joueur plus loin que ca (cm) pendant 20 s : la caisse revient devant lui. */
		float Suivre = 8000.f;
		/** Chances (%) a chaque caisse. */
		int32 ChanceRare = 25;
		int32 ChanceLegendaire = 5;
		/** Toutes les N caisses (4 = 2 h de jeu), la caisse est LEGENDAIRE. 0 = jamais. */
		int32 LegendaireToutesLes = 4;
		FLotCaisse Lots[NombreRaretes];
		bool bAfficher = true;
		/** Rarete minimum qui offre aussi un meuble pour l'appartement (ChellesAppartement). 255 = jamais. */
		uint8 MeubleDes = 1;
		FString ModeleCaisse = TEXT("/Game/Low_Poly_Viking_World/Models/Props/Treasure_Chest/SM_Treasure_Chest_01_A.SM_Treasure_Chest_01_A");
		FString ModeleOuvert = TEXT("/Game/Low_Poly_Viking_World/Models/Props/Currency/SM_Coin_Treasure_Chest_01.SM_Coin_Treasure_Chest_01");
		FString SonArrivee = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_CountdownFinish_Cue.UI_CountdownFinish_Cue");
		FString SonOuverture = TEXT("/Game/Sounds/InterfaceAudio/Mono/UI_LapComplete_Cue.UI_LapComplete_Cue");
	};

	void ChargerReglagesCaisse(FReglagesCaisseTemps& R);
	FLinearColor CouleurCaisse(uint8 Rarete);
	const TCHAR* NomCaisse(uint8 Rarete);
}
