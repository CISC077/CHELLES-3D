# Sons des monstres (plugin ChellesSonsMonstres)

Ce plugin donne une voix aux ennemis du jeu :

| Monstre | Sons |
|---|---|
| Zombies (invasion, zombies de feu) | grognement au repos, cri quand il court vers vous, cri d'attaque, morsure, blessure, mort |
| Boss COLOSSE | les memes, plus graves et plus forts, entendus de plus loin |
| Loup-garou | grognements graves, cri de griffe et de croc, blessure, mort (son hurlement de pleine lune reste) |
| Soldats ennemis (hommes et femmes) | cri quand ils prennent une balle, cri de mort, cri au corps a corps |

Les sons viennent des packs deja dans le projet (HumanVocalizations et FPS_Game), voix rendues plus graves.
Rien n'est change dans les autres plugins.

## Installer

1. Fermez Unreal.
2. Double-cliquez sur `C:\Users\CISCO\Documents\Unreal Projects\CHELLES 3D\Tools\SonsMonstres\INSTALLER_SONS_MONSTRES.bat`
3. Attendez "TERMINE".

## Regler les sons

Ouvrez `C:\Users\CISCO\Documents\Unreal Projects\CHELLES 3D\Plugins\ChellesSonsMonstres\SonsMonstres.txt` avec le Bloc-notes.
Tout est explique dedans : volume general, volume de chaque moment (repos, cri, attaque...), hauteur de la voix
de chaque monstre, distance d'ecoute, frequence des grognements, liste des sons.
Pas besoin de recompiler : relancez la partie, ou tapez dans la console (touche ²) `Chelles.SonsMonstres Relire`.

## Console (touche ²)

- `Chelles.SonsMonstresTest Zombie` : joue tous les sons du zombie devant vous (aussi `Boss`, `LoupGarou`, `Homme`, `Femme`).
- `Chelles.SonsMonstres` : ecrit dans le journal ce que le plugin entend (lignes `[SonsMonstres]`).
- `Chelles.SonsMonstres Relire` : relit SonsMonstres.txt.

## Multijoueur

Le serveur previent tous les joueurs quand un monstre est touche ou frappe.
Apres l'installation, refaites le serveur VPS (2_CREER_LE_SERVEUR puis 4_METTRE_A_JOUR).
