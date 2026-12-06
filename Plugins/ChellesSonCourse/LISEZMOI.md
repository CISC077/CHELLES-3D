# Son de voiture de course (CHELLES 3D)

Quand **un joueur conduit une voiture** (voiture volée avec F, auto garée, Bugatti, voitures des packs),
elle sonne comme une **monoplace de course** :

| Moment | Ce qu'on entend |
|---|---|
| On monte dans la voiture | le démarreur (rrr-rrr), puis l'allumage avec un gros coup de gaz « VROOOM », puis le ralenti |
| À l'arrêt, on accélère | le moteur hurle dans les tours |
| On roule à fond | le moteur monte jusqu'à 15 000 tours, passe les 8 vitesses (petite coupure à chaque passage), rupteur en haut |
| On lève le pied | le moteur redescend avec des pétarades à l'échappement |
| Dérapage, frein à main (Espace), gros freinage, départ arrêté à fond | crissement des pneus |
| On descend de la voiture | le moteur s'éteint |

- Le son est **fabriqué par le code** (aucun fichier son, aucune marque).
- Les sons d'origine de la voiture (moteur diesel, crissement du pack) sont mis en pause pendant qu'on conduit. Le **klaxon H** reste.
- Les **voitures de la circulation** ne changent pas. La motoneige et le bus non plus.
- En multijoueur, chacun entend la voiture de course des autres joueurs.
- Volume : **OPTIONS > AUDIO > VÉHICULES** (le même curseur que les autres véhicules).

## Installation

Unreal fermé, double-cliquez `Tools\SonCourse\INSTALLER_SON_COURSE.bat`. Rien à poser dans la carte.

## Réglages

`Plugins\ChellesSonCourse\SonCourse.txt` (Bloc-notes) : volume, régime, nombre de cylindres (aigu ou grave),
vitesses, pétarades, sifflement du turbo, force du crissement. Pas besoin de recompiler :
relancez le jeu ou tapez dans la console (touche ²) `Chelles.SonCourse Relire`.

## Console (touche ²)

- `Chelles.SonCourse` : état (voiture suivie, régime, rapport, dérapage)
- `Chelles.SonCourse 0` / `1` : couper / remettre
- Journal : lignes `[SonCourse]` dans `Saved\Logs\FPS_Chelles.log`

## Retirer

Supprimez le dossier `Plugins\ChellesSonCourse`. Aucun Blueprint ni autre plugin n'a été modifié.
