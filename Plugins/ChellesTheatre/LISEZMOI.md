# Chelles Théâtre

Une vraie ambiance de théâtre dans la salle en bois, à l'endroit du petit cube **Cube282** :

- **Entracte** : le public discute (murmure de la salle), quelques rires et toux.
- **Les trois coups** frappés sur le plancher : le public baisse la voix.
- **Musique** : un morceau tiré au hasard (jamais deux fois le même à la suite).
- **Applaudissements** après chaque morceau, plus longs à la fin de l'acte.
- Parfois un **rappel** : le public en redemande et un morceau de plus est joué.
- Puis nouvel entracte, de durée variable… et ça recommence, jamais pareil.

On n'entend le théâtre **que près du cube** : fort dans la salle (9 m), puis de plus en plus bas et étouffé jusqu'à 32 m (comme à travers les murs), et plus rien au-delà. Le cube devient invisible en jeu.

## Les sons

Tout est dans `Plugins\ChellesTheatre\Sons` (aucun son téléchargé, aucune marque) :

- `Public_Murmure.wav` : le public, fabriqué à partir des voix des passants mélangées.
- `Applaudissements_1..4.wav`, `TroisCoups.wav`.
- `Musique\` : 5 morceaux originaux (valse, galop, nocturne, marche, arpèges) joués au piano et aux cordes.

**Ajouter votre musique** : copiez un fichier `.wav` (16 bits) dans `Sons\Musique`. Il entre tout seul dans la liste.

Les rires et toux viennent des sons du projet (HumanVocalizations).

## Réglages

`Theatre.txt` (Bloc-notes) : position, distance, volumes, durée des entractes, nombre de morceaux, rappels… Pas besoin de recompiler : relancez la partie ou tapez `Chelles.Theatre Relire` dans la console.

## Console (touche ²)

| Commande | Effet |
|---|---|
| `Chelles.Theatre` | où en est le spectacle, à combien de mètres vous êtes |
| `Chelles.Theatre Suivant` | musique suivante tout de suite |
| `Chelles.Theatre Coups` | les trois coups, puis un acte commence |
| `Chelles.Theatre Applaudir` | applaudissements |
| `Chelles.Theatre Entracte` | le public discute |
| `Chelles.Theatre Ici` | déplace le théâtre là où vous êtes (affiche la ligne `Position=` à copier) |
| `Chelles.Theatre 0` / `1` | couper / remettre |

Rien n'est modifié dans la map ni dans les Blueprints. Pour retirer : supprimer le dossier `Plugins\ChellesTheatre`.

## Refaire les sons

`Outils\fabriquer_sons_theatre.py` (Python + numpy) refabrique tous les sons :
`python Outils\fabriquer_sons_theatre.py ..\ChellesParoles\Voix Sons`
