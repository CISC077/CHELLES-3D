# ChellesCaisseTemps : une caisse de butin toutes les 30 minutes de jeu

Ajouté le 29/11/2026 pour Rachid (idée « temps passé récompensé »).

## Ce que ça fait

- Toutes les **30 minutes de jeu**, une **caisse de butin** lumineuse apparaît devant le joueur.
  Il passe dessus : elle s'ouvre toute seule. **Aucune nouvelle touche.**
- À droite de l'écran, sous les pièces : `CAISSE DANS 12:34` avec une petite barre.
- Le temps ne compte que quand on joue vraiment : pas en pause, pas dans un menu (souris visible),
  pas si on reste **3 minutes sans bouger** (anti-AFK).
- Le temps déjà fait est **gardé d'une partie à l'autre** (`Saved\SaveGames\ChellesCaisseTemps.sav`).
  Une caisse gagnée mais pas ouverte revient à la partie suivante.
- Si le joueur part loin (voiture, jetpack), la caisse revient devant lui après 20 secondes.

| Caisse | Chance | Contenu |
|---|---|---|
| Commune (bleue) | 70 % | 40 à 80 pièces, +50 XP, 50 balles de mitrailleuse |
| Rare (violette) | 25 % | 100 à 150 pièces, +120 XP, vie au max, munitions |
| Légendaire (dorée) | 5 %, et **toujours la 4e** (2 h de jeu) | 250 à 350 pièces, +300 XP, vie au max, beaucoup de munitions |

Les caisses rares et légendaires donnent aussi **un meuble pour l'appartement** (plugin ChellesAppartement, ligne `Meuble.Des`).
Les pièces sont doublées le week-end (comme les autres pièces de ChellesCommerces).
Tout se règle dans `CaisseTemps.txt` (Bloc-notes, pas besoin de recompiler).

## Multijoueur (serveur VPS)

- Chaque joueur compte son temps sur son PC. Le **serveur** pose la caisse (seul son joueur la voit),
  tire la rareté et donne la vie et les munitions. Les pièces et l'XP sont ajoutées sur le PC du joueur,
  là où elles sont déjà sauvegardées.
- Le serveur refuse une 2e caisse demandée moins de 15 minutes après la précédente (anti-triche).

## Tester

Console (touche au-dessus de Tab) :
- `Chelles.CaisseTemps` : où en est le compteur
- `Chelles.CaisseTemps Caisse` : une caisse tout de suite (en solo)
- `Chelles.CaisseTemps Temps 29` : met le compteur à 29 minutes (la caisse arrive 1 minute après)
- `Chelles.CaisseTemps Relire` : relit `CaisseTemps.txt`

Journal : lignes `[CaisseTemps]`.
