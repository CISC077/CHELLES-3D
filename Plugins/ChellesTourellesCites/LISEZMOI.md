# CHELLES 3D - Tourelles devant les grandes cites

Des tourelles de protection gardent l'entree des grandes cites du quartier.

- **Approchez-vous** : a 45 m elle vous repere (deux bips, son oeil passe au rouge, elle se tourne vers vous).
  A 35 m elle tire (2 tirs par seconde, une balle sur deux touche).
- **Detruisez-la** : 3 coups de vos armes. Elle fait des etincelles, fume, puis **explose en flammes**.
  Si vous lui tirez dessus de loin, elle riposte.
- Elle **revient** 5 minutes plus tard.
- Solo et multijoueur (serveur VPS).

## Installation

Unreal ferme, double-clic sur :
`C:\Users\CISCO\Documents\Unreal Projects\CHELLES 3D\Tools\TourellesCites\INSTALLER_TOURELLES_CITES.bat`

## Ou sont-elles posees ?

Au premier lancement, le jeu sonde le decor depuis le ciel (quelques secondes) pour trouver les
**groupes d'immeubles hauts** (13 m et plus, au moins 1500 m2). Il pose 2 tourelles devant chacune
des 8 plus grandes cites, la premiere du cote d'ou arrivent les joueurs. Le resultat est garde dans
`Places_automatiques.txt` (supprimez-le pour refaire la recherche).

A la main, en jeu (console touche au-dessus de Tab) :

| Commande | Effet |
|---|---|
| `Chelles.Tourelles Info` | nombre de tourelles, distance de la plus proche |
| `Chelles.Tourelles Ici` | pose une tourelle devant vous et l'ajoute dans Tourelles.txt |
| `Chelles.Tourelles Retirer` | enleve pour de bon la tourelle la plus proche |
| `Chelles.Tourelles Boum` | fait exploser la plus proche (test) |
| `Chelles.Tourelles Reparer` | la remet a neuf |
| `Chelles.Tourelles Rechercher` | refait la recherche des cites |
| `Chelles.Tourelles Liste` | liste dans le journal (lignes `[TourellesCites]`) |

## Fluidite

- Tourelle en formes simples : 6 morceaux, sans ombre, invisible au-dela de 250 m.
- Une tourelle loin de tout joueur ne calcule que 2 fois par seconde.
- Particules seulement a moins de 100 m (`DistanceEffets`), flammes 12 s puis elles s'eteignent.
- Sons de tir fabriques par le code (aucun fichier a importer).

## Reglages

Tout est dans `Tourelles.txt` (Bloc-notes) : portee, degats, precision, nombre de coups, temps avant
de revenir, couleurs, nombre de cites et de tourelles...

Plugin independant : aucun autre plugin ni la carte Rachid ne sont modifies.
