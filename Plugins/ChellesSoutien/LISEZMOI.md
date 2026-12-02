# ChellesSoutien : les RUBIX d'équipe (02/12/2026)

Niveau 1 de la demande « rendre le jeu plus addictif » : on gagne des **RUBIX** (la monnaie du jeu,
ex-« pièces », tenue par ChellesCommerces et gardée d'une partie à l'autre) sans forcément tuer.

| Geste | Comment | RUBIX (Soutien.txt) |
|---|---|---|
| Réanimer un ami | DERNIER REFUGE (F7) ou PvP avec le kit de survie | 15 |
| Soigner un ami | kit de soin (touche 0) près d'un ami plus blessé que toi (3 m) | 8 |
| Partager des munitions | prendre une caisse de munitions avec des amis à 10 m : ils en reçoivent aussi | 6 par ami |
| Rester sur l'objectif | Mairie à défendre (F10), Refuge pendant une vague, zones taguées `ChellesObjectif` | 3 x2 toutes les 10 s |
| Marquer un ennemi | viser un ennemi (clic droit maintenu) 0,6 s : repère orange pour tout le monde ; un ami l'élimine | 4 |

- Aucune touche ajoutée. Le samedi et le dimanche, les RUBIX sont x2 (réglage de ChellesCommerces).
- Les compteurs de chaque joueur (soins, réanimations, munitions, temps sur l'objectif, marquages) sont gardés
  sur un relais vu par tous : ils serviront à l'écran de fin de manche (niveau 3).
- Porte d'entrée pour les autres plugins (par son nom) : `SoutienChelles.SignalerSoutien(Joueur, "Soin", 1)`.
- Console : `Chelles.Soutien` (compteurs), `Chelles.Soutien Relire`, `Chelles.Soutien Test`. Journal : `[Soutien]`.
- Installer : `Tools\Soutien\INSTALLER_SOUTIEN_RUBIX.bat` (Unreal fermé).
