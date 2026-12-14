# ChellesInfectes - les scientifiques infectes (13/12/2026)

Ennemis (pas des personnages jouables) : des scientifiques infectes et contamines,
en combinaison JAUNE ou NOIRE, le casque en feu.

- Ils rodent devant les entrees d'immeubles et dans les forets, pres des joueurs, de jour comme de nuit.
- Des qu'ils voient un joueur (devant eux, a 35 m, ou a 6 m meme de dos), ils hurlent et courent vers lui.
- Ils lancent des boules de feu : 3 boules = mort (34 % de la vie chacune). Le joueur touche brule un instant.
- Ils meurent comme les zombies : une balle dans la tete, ou 3 balles dans le corps.
- Solo et multijoueur : le serveur decide de tout.

## Installer (Unreal ferme)

    C:\Users\CISCO\Documents\Unreal Projects\CHELLES 3D\Tools\Infectes\INSTALLER_SCIENTIFIQUES_INFECTES.bat

Il importe le corps et les animations de `C:\Users\CISCO\Pictures\COMBI PERSOS\CombiManJaune\ANIMATIONS`
dans `/Game/Personnages/Infectes/Joueur` (SK_Infecte, M_Infecte jaune, M_InfecteNoir noir),
puis compile ce plugin.

La combinaison NOIRE n'avait pas de squelette : ses couleurs ont ete recalculees sur le corps anime
de la jaune (dossier `CombiManNoir\TEXTURES_CORPS_ANIME`).

## Reglages

`Plugins\ChellesInfectes\Infectes.txt` (nombre, vitesse, portee et degats des boules de feu...).

## Console (touche ²)

- `Chelles.Infecte` : un infecte pres de vous ; `Chelles.Infecte Poursuite` : il vous attaque tout de suite.
- `Chelles.InfectesInfo` : entrees, forets et infectes en cours dans le journal ; `Chelles.InfectesInfo Relire` relit Infectes.txt.
- Journal : lignes `[Infectes]`.
