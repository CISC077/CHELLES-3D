# ChellesSonsPouvoirs - un son pour chaque action de vol et de pouvoir

Plugin C++ (Unreal 4.27) ajoute tout seul au Play. Il ne modifie aucun autre plugin ni Blueprint.

## Ce qu'on entend

**Tous ceux qui volent** (ENVOL des pouvoirs, Spider / PANTERA / SuperheroFlight, vol de la roue TAB, JetPack, ennemis qui volent) :

| Action | Cle dans SonsPouvoirs.txt |
|---|---|
| Decollage | `Vol.Decollage` |
| En vol (bruit continu, plus fort avec la vitesse) | `Vol.Boucle` |
| Virage a gauche | `Vol.VirageGauche` |
| Virage a droite | `Vol.VirageDroite` |
| Monter / descendre (piquer) | `Vol.Monter` / `Vol.Descendre` |
| Looping | `Vol.Looping` |
| Mur du son (tres grande vitesse) | `Vol.Supersonique` |
| Atterrissage | `Vol.Atterrissage` |
| Atterrissage fort (chute rapide) | `Vol.AtterrissageFort` |

Effet cinema : chaque action peut superposer plusieurs sons avec `Nom.Couche=` et `Nom.Couche2=`.

Le JetPack a ses propres cles `JetPack.xxx` (il garde son bruit de moteur du pack).

**Tirs speciaux des armes (touche O) et flash electrique (X)** : `Laser`, `Feu`, `Glace`, `Foudre`, chacun avec `.Depart` et `.Impact`.

**Pouvoirs (touche J)** : `Pouvoir.BouleDeFeu.Depart/.Impact`, `Pouvoir.Verre` (+ `.Fin`), `Pouvoir.Cameleon` (+ `.Fin`), `Pouvoir.Gel` (lanceur), `Pouvoir.Gel.Cible`, `Pouvoir.Gel.Fin`.

Marche en solo et en multi : chaque machine regarde ce que font les autres joueurs (deja copie par le reseau) et joue les sons chez elle.

## Installer

1. Fermer Unreal.
2. Double-clic sur `Tools\SonsPouvoirs\INSTALLER_SONS_POUVOIRS.bat` (compile ce plugin, 1 a 5 minutes).
3. Ouvrir le projet et lancer Play.

## Regler

Bloc-notes sur `Plugins\ChellesSonsPouvoirs\SonsPouvoirs.txt` : `Nom=chemin | volume | hauteur`, ou `Aucun`.
Console (touche ²) :
- `Chelles.SonsPouvoirs` : etat
- `Chelles.SonsPouvoirs Relire` : relit le .txt sans relancer
- `Chelles.SonsPouvoirs Test Vol.VirageGauche` : ecouter un son
- `Chelles.SonsPouvoirs 0` / `1` : couper / remettre

## Notes

- Sons pris dans les packs deja presents : SuperPowers, MagicModule, Jet_Packs, Audio (SoundFX, Camera), Sounds/CarPhysics, StarterContent.
- Les anciens sons des tirs speciaux (laser du pack FPS_Game) et de la boule de feu jouent toujours : les nouveaux s'ajoutent par-dessus.
- Pour fabriquer le jeu (packaging) : les sons sont charges par leur chemin, ajouter leurs dossiers a
  "Additional Asset Directories to Cook" (Project Settings > Packaging) s'ils manquent dans le jeu fabrique.
- Journal : lignes `[SonsPouvoirs]` (un son introuvable y est signale avec sa cle).
