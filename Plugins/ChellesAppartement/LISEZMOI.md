# ChellesAppartement — l'appartement du joueur

**F1** : tu rentres chez toi. **F1** encore, ou la dalle rouge **SORTIE**, et tu reviens exactement où tu étais dans le quartier.

- **GARDE-ROBE** (mur de gauche) : chaque fois que tu rentres, le skin que tu portes est rangé sur un mannequin (6 places, le plus récent en premier). La dalle violette **HABILLAGE** ouvre le menu pour changer de skin.
- **GARAGE** (au fond) : chaque véhicule que tu conduis plus de 3 secondes (voiture volée, motoneige, drone…) est garé chez toi (4 places). Les dalles vertes **PARTIR EN MOTONEIGE / EN VOITURE / À CHEVAL** te font ressortir directement avec ce véhicule.
- **TROPHÉES** (mur de droite) : 6 coupes bronze / argent / or : zombies tués, missions réussies, meilleure vague du Refuge, XP, heures de jeu, collection (skins + véhicules rangés).

## Décorer (29/11)

- Dalle **bleue DÉCORER** (à droite en entrant) : une fenêtre s'ouvre avec la souris.
  - À gauche, le **catalogue** (`Meubles.txt`, 39 meubles) : **ACHETER** avec tes PIÈCES (plugin ChellesCommerces), **POSER** ce que tu as dans tes cartons, **VENDRE** (la moitié du prix rendue).
  - Les meubles **À GAGNER** arrivent tout seuls dans tes cartons quand tu gagnes le trophée demandé (statue d'or = 500 zombies, trône = 20 h de jeu...).
  - À droite, le **plan de l'appartement vu de dessus** : clic gauche = poser / prendre un meuble pour le déplacer, molette ou **R** = tourner, clic droit = annuler, **Suppr** = ranger, **Échap** = fermer. Vert = la place est libre, rouge = non.
  - Au premier passage, un canapé, une table basse et une lampe sont offerts.
- Dalle **orange VISITER UN AMI** (multijoueur) : la liste des appartements des autres joueurs. **VISITER** = tu es téléporté chez lui (il voit « X visite ton appartement »). Chez l'ami : porte **SORTIE** = retour chez toi, **F1** = retour dans le quartier. Bouton **OUVRIR / FERMER MA PORTE** : porte fermée = personne ne vient.
- Cadeaux : `Chelles.Appartement Meuble Hasard` (console ou autre plugin, ex. la caisse du temps de jeu) donne un meuble au hasard.

Multijoueur : chaque joueur a son appartement, invisible pour les autres (sauf les amis en visite). Sauvegarde sur le PC du joueur : `Saved\SaveGames\ChellesAppartement.sav`.

Réglages : `Appartement.txt` et `Meubles.txt` (Bloc-notes, sans recompiler). Console (touche ²) : `Chelles.Appartement Info | Vider | Test | Relire | Meuble <nom ou Hasard> | Deco | Visiter`.

Installation : Unreal fermé, double-clic sur `Tools\Appartement\INSTALLER_APPARTEMENT.bat` (la décoration : `Tools\Appartement\INSTALLER_DECORATION.bat`, même chose).
