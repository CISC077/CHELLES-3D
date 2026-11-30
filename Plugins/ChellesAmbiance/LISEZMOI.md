# Chelles Ambiance (plugin ChellesAmbiance)

Sons d'ambiance du quartier, joués tout seuls pendant la partie (aucun Blueprint ni niveau modifié) :

| Couche | Quand | Son utilisé (déjà dans le projet) |
|---|---|---|
| Ville | tout le temps, plus fort le jour | DV_Car_Horo `S_City_Ambience` |
| Oiseaux | le jour | Audio `Wind_Gentle_Birds02` + chants au hasard (`Ambient_NonLoop`) |
| Vent doux | tout le temps | Audio `Wind_Gentle_Breeze_Loop02` |
| Nuit | la nuit | Audio `Distant_Wind02Loop` |
| Neige | si la neige est posée sur la map | Audio `15_Howling_wind` |
| Rafales de vent | de temps en temps (35 à 90 s) : le vent monte puis retombe, les arbres bruissent le jour | Audio `Starter_Wind05/06`, `Camera_Cine_Pullout_Gust`, `Leaves_Wind_Swirl03` + `Tree_Rustle`, `Leaves_Swish_Long` |
| Invasion | pendant une invasion zombie | Audio `zapsplat_horror_landscape_drone_dark_night` |

Le jour et la nuit suivent le soleil du ciel GoodSky (`Tools\CycleJourNuit`) : les sons passent de l'un à l'autre
en fondu. Chaque joueur entend sa propre ambiance (multijoueur OK, rien ne passe sur le réseau).

- **Volume** : menu OPTIONS > AUDIO > **AMBIANCE** (enregistré tout seul).
- **Réglages** : `Ambiance.txt` (sons, volumes, durée des fondus, neige Auto/Oui/Non). Pas besoin de recompiler.
- **Console** (touche ²) :
  - `Chelles.Ambiance Info` : affiche l'état (jour %, neige, invasion, volumes)
  - `Chelles.Ambiance Nuit` / `Jour` / `Neige` / `Zombie` : écouter ce cas tout de suite ; `Chelles.Ambiance Auto` pour revenir
  - `Chelles.Ambiance Rafale` : un coup de vent tout de suite (réglages `Rafales...` dans Ambiance.txt)
  - `Chelles.Ambiance 0` / `1` : couper / remettre ; `Chelles.Ambiance Relire` : relire Ambiance.txt

## Installer

1. Fermer Unreal.
2. Double-cliquer `Plugins\ChellesMenu\Compiler_le_plugin.bat` (pour la ligne AMBIANCE du menu).
   Le plugin Ambiance est déjà compilé (sinon : `Plugins\ChellesAmbiance\Compiler_le_plugin.bat`).
3. Ouvrir le projet, Play.

Journal : lignes `[Ambiance]` dans `Saved\Logs\FPS_Chelles.log`.
Pour tout enlever : supprimer le dossier `Plugins\ChellesAmbiance` (la ligne AMBIANCE du menu ne fera alors plus rien).
Sauvegarde du menu avant modification : `Saved\Sauvegardes_Claude\ambiance_20261111_230610\`.
