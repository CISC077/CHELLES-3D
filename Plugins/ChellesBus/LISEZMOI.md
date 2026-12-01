# Bus navette (CHELLES 3D)

Depuis le 01/12/2026, le plugin fait rouler **2 bus navettes** (pack Bus_sity) qui remplacent l'ancien tramway :

- **NAVETTE 1** tourne dans le quartier dans un sens, **NAVETTE 2** dans l'autre sens.
- Elles roulent **sur les routes** de la circulation (pas de rails, pas de chemin de fer).
- Elles s'arrêtent aux **vrais arrêts de bus de Chelles** (OpenStreetMap), seulement ceux qui sont dans la zone de la carte.
  Chaque navette dessert les arrêts du côté de la rue où elle roule.
- À l'arrêt, les portes s'ouvrent toutes seules ; départ après 20 s (10 s si un joueur est dedans). Touche **E** près d'une porte pour l'ouvrir / la fermer.
- Les voitures de la circulation juste devant une navette disparaissent le temps qu'elle passe (pas de collision).
- Pendant l'invasion zombie, toute la route est vidée et les navettes continuent de rouler.
- Solo et multijoueur : le serveur conduit les bus, chaque joueur les voit.

## Installation (une seule fois, Unreal FERMÉ)

Double-clic sur `Tools\Navette\INSTALLER_NAVETTE.bat` :

1. il télécharge les arrêts de bus de Chelles ;
2. il compile ce plugin ;
3. il ouvre Unreal, pose les arrêts dans la carte **Rachid** (dossier Outliner `Navette/Arrets`), enregistre et referme.

Une copie de Rachid est faite avant dans `Tools\Navette\sauvegarde\`. Les arrêts posés à la main avant sont **désactivés**, pas supprimés.
Annuler : `Tools\Navette\RETIRER_NAVETTE.bat`.

## Réglages : `Plugins\ChellesBus\Bus.txt` (pas besoin de recompiler)

`Navette=Non` remet l'ancien fonctionnement (un seul bus, seulement pendant l'invasion). `DeuxSens=Non` = une seule navette.
Vitesse, attente, portes automatiques, voitures cachées devant le bus, hauteur du plancher...

## En cas de souci

Journal `Saved\Logs\FPS_Chelles.log`, lignes `[Bus]` : `NAVETTE 1 - trajet : N arret(s), boucle de ... m`.

- *« Arret ignore : trop loin d'une route »* : arrêt hors de la carte, normal.
- Le bus roule de travers : `CorrectionOrientation=90` (ou -90, 180).
- On flotte ou on s'enfonce dans le bus : `HauteurPlancher`.

Console (touche ²) : `Chelles.Bus` vide la route (test de l'invasion), `Chelles.BusFin` arrête le test.
