# ChellesLoupGarou : le loup-garou de Chelles 3D

Créature ennemie de la nuit (demande de Rachid, 29/11/2026).

## Ce qu'il fait
- Il sort **la nuit, de 22 h à 6 h** (heure du ciel ChellesMeteo, sinon heure de Paris).
- Il apparaît dans les **forêts** (arbres serrés) et les **abris sombres**, entre 60 et 180 m d'un joueur, de préférence dans son dos.
- Il **dévore les passants et citoyens** qu'il croise (8 par nuit au plus).
- Si un joueur **le regarde plus de 3 secondes**, il hurle et le **poursuit**. Après 1 seconde de regard, il s'arrête et grogne : détourner les yeux à temps le calme.
- Trop près (5 m), il attaque même sans être regardé. Lui tirer dessus le met en colère aussi.
- Il tue en **3 coups de griffes** ou en **1 croc** (20 % de chances par attaque).
- À **50 % de vie perdue**, il **s'enfuit très vite** et disparaît (+40 XP). Si on l'abat quand même : +150 XP.
- **Pleine lune** (vraie lune du calendrier) : plus grand (x1,15), plus rapide, 2 coups de griffes suffisent, 35 % de croc, il voit plus loin et s'énerve après 1,5 s de regard, 2 loups au lieu d'1.

## Installation (Unreal fermé)
Double-cliquer : `C:\Users\CISCO\Documents\Unreal Projects\CHELLES 3D\Tools\LoupGarou\INSTALLER_LOUP_GAROU.bat`
1. importe le corps et les animations depuis `Bureau\LOUP-GAROUP 3D` vers `Content\Personnages\LoupGarou\Joueur` ;
2. compile le plugin.

## Réglages
`Plugins\ChellesLoupGarou\LoupGarou.txt` (Bloc-notes, pas besoin de recompiler).

## Tester (console, touche ²)
- `Chelles.LoupGarou` : un loup-garou à 12-25 m, même le jour.
- `Chelles.LoupGarou Poursuite` : il vous attaque tout de suite.
- `Chelles.LoupGarouPleineLune Oui` / `Non` / `Auto`
- `Chelles.LoupGarouInfo` : heure, lune, repaires, loups en cours (lignes `[LoupGarou]` du journal).

## Serveur VPS
Au plus 1 loup (2 à la pleine lune), cerveau 10 fois par seconde, aucune animation calculée sur le serveur,
aucun loup le jour. Les repaires sont cherchés une seule fois, à la première nuit.
