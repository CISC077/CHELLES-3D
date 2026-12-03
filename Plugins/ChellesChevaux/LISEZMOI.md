# Chevaux en liberté (plugin ChellesChevaux) — 30/11/2026

Six chevaux se promènent **seulement dans les parcs et les forêts** de la carte Rachid :

| Cheval | Robe | Vitesse |
|---|---|---|
| BLANC | blanc, crinière blanche | normale |
| NOIR | noir | normale |
| MARRON | marron foncé | normale |
| MARRON-BLANC | pie marron et blanc | normale |
| NOIR-BLANC | pie noir et blanc | normale |
| FEU | orange feu moucheté de noir | **x2** |

* Modèle : pack **HorseStarterKit** (déjà dans le projet), Blueprint `BP_Rideable_LightBrown_Horse`.
* **Touche E** près d'un cheval libre : on monte. **E** sur le cheval : on descend. Maj = galop.
* Rien n'est posé dans la carte : le plugin fait apparaître les chevaux au lancement.
* Multijoueur : le serveur (ou le jeu solo) décide de tout, les couleurs arrivent chez chaque joueur.

## Installer (Unreal FERMÉ)

`C:\Users\CISCO\Documents\Unreal Projects\CHELLES 3D\Tools\Chevaux\INSTALLER_CHEVAUX.bat`

1. crée le matériau des robes `/Game/Chelles/Chevaux/M_Cheval_Robe`
2. ajoute `/Game/Chelles/Chevaux` aux dossiers cuits (`Config\DefaultGame.ini`, copie `.avant_chevaux`)
3. compile le plugin

## Régler

`Plugins\ChellesChevaux\Chevaux.txt` (couleurs, vitesses, zones, nombre de chevaux).
Retirer les chevaux : `Actif=Non`.

## Console (touche ²)

* `Chelles.Chevaux` : liste des chevaux et des zones vertes dans le journal (`[Chevaux]`)
* `Chelles.Chevaux Relire` : relit Chevaux.txt
* `Chelles.ChevalIci` : le cheval libre le plus proche vient devant vous (test)

## Si ça ne va pas

Journal : `Saved\Logs\FPS_Chelles.log`, lignes `[Chevaux]`.
* « aucune verdure trouvée » : écrire une zone à la main (`Zone=X;Y;Rayon`).
* couleurs du pack au lieu des bonnes robes : relancer INSTALLER_CHEVAUX.bat, lire `Tools\out\chevaux_python.txt`.
* Avant d'ouvrir la roue (Tab), descendre du cheval avec E.
