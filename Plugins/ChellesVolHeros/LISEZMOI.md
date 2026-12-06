# ChellesVolHeros - le pack SuperheroFlight pour tous (06/12/2026)

Quand **n'importe quel joueur** vole (ESPACE en l'air, ou le pouvoir ENVOL), il recoit tout le pack
SuperheroFlight, quel que soit son personnage (soldat, LENA, SOFIA, LINDA, VIP, NOAH, MORTIKA...) :

- **Vol** : le vrai composant du pack (BP_SuperheroFlightComponent) est ajoute au personnage pendant le vol.
- **Animations** : un mannequin invisible du pack joue ABP_Player ; sa pose est recopiee os par os sur le vrai
  corps du personnage (Mixamo, Biped, UE4...), habits, looks, arme en main et cape compris.
- **Effets** : trainees, onde de choc supersonique, poussiere sous le personnage, atterrissage de super-heros,
  secousses et champ de vision de la camera : ceux du pack.
- **Sons** : ChellesSonsPouvoirs (decollage, vol, virages, supersonique, atterrissage) + esquive, vol rapide,
  changement de style et atterrissage de super-heros (VolHeros.txt).

## Touches en vol
| Touche | Action |
|---|---|
| ESPACE (maintenir) | monter |
| CTRL ou C (maintenir) | descendre ; pres du sol = se poser |
| MAJ GAUCHE (maintenir) | vol rapide (supersonique) |
| ALT GAUCHE (appui court) | esquive (direction des fleches) |
| CLIC DROIT (maintenir) | viser |
| PAGE HAUT / PAGE BAS | 5 styles de vol du pack (A a E) |
| P | atterrir (comme avant) |

Foncer vers le sol en vol rapide = **atterrissage de super-heros**.

## Reglages
`Plugins\ChellesVolHeros\VolHeros.txt` (Bloc-notes). `Actif=Non` = vol d'avant.

## Console (touche ²)
`Chelles.VolHeros` (etat) · `Chelles.VolHeros 0` / `1` · `Chelles.VolHeros Relire` · `Chelles.VolHeros Fonctions`

## Installation
`Tools\VolHeros\INSTALLER_VOL_HEROS.bat` (Unreal ferme) : compile ChellesVolHeros et ChellesPouvoirs
(petite retouche : le composant ajoute ne bloque plus l'ENVOL ; ancienne version gardee en
`PouvoirsChelles.cpp.avant_vol_heros`).

Personnages exclus d'office : Spider-Male / Spider-Femelle / PANTERA de la roue et BP_SpiderMan_Vol
(ils ont deja le pack d'origine), et celui qui porte un JetPack.
