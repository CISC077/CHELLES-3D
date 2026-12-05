# ChellesFetes : les fêtes du calendrier

Le plugin regarde la date du PC à chaque partie (carte Rachid).

## Le calendrier : une fête par mois (05/12/2026)
`Fetes.txt` a une section par mois, de `[JANVIER]` à `[DECEMBRE]`, avec `Fete=` (Noel, Halloween, 14Juillet, Musique ou Aucune)
et les jours `Du=` / `Au=`. Pour l'instant : **décembre = NOËL**, les autres mois = Aucune (en attendant que Rachid choisisse).
En jeu, console : `Chelles.Fetes Mois` affiche le calendrier.

## NOËL (tout le mois de décembre)
- **Sapins lumineux multicolores** : les sapins posés par ChellesMeteo (`SapinsAuto=` dans Meteo.txt) reçoivent des boules
  rouges, vertes, bleues, dorées, roses et cyan qui scintillent, et une étoile dorée. Tout en instances : 7 dessins seulement pour tous les sapins.
- **Ambiance un peu sombre et orangée** (post-process léger) ; le cycle jour/nuit rapide de ChellesMeteo continue de tourner.
- **Traîneau du Père Noël** et ses 4 rennes (le premier a le nez rouge) : il vole à 35 m au-dessus du **circuit des bus navettes**,
  on entend ses grelots, et il lâche un **cadeau coloré** toutes les 6 s. On passe dessus pour le ramasser : **+15 XP**.
  Il est au même endroit pour tous les joueurs.
- **Musique de Noël** tout le mois (4 airs du domaine public joués pour CHELLES 3D + le Jingle Bells du pack ChristmasHoliday).
  **Touche N = couper / remettre.**
- **Bûches de Noël** (12, au pied des sapins puis dans le quartier) : on passe dessus = **+40 VIE**. Elle revient au bout de 4 min.
- **Distributeurs de chocolat chaud aux marshmallows** (6, à côté des arrêts de bus) : on se met devant = **+25 VIE** (1 par minute).
- En multijoueur, la vie est rendue par le serveur (petit relais par joueur) : ça marche aussi sur le VPS.

Le reste de Noël (neige, bonnets des passants, cadeaux éparpillés) reste fait par le plugin ChellesNoel.

## Les autres fêtes

| Fête | Dates (Fetes.txt) | Ce qui se passe |
|---|---|---|
| **Halloween** | 25/10 → 02/11 | 40 citrouilles lumineuses sur l'herbe, 8 fantômes qui flottent, 35 % des passants et zombies avec une tête de citrouille, son qui fait peur la nuit |
| **14 juillet** | 13/07 → 15/07 | Feu d'artifice bleu blanc rouge devant le joueur : 70 s de spectacle avec bouquet final, puis 2 min de pause. Le « boum » arrive après l'éclair |
| **Fête de la musique** | 20/06 → 22/06 | Une scène (écran géant, projecteurs colorés, enceintes) sur une place libre près du départ, 12 danseurs, musique qu'on entend jusqu'à 70 m |

Rien n'est modifié dans la carte : tout apparaît au Play et disparaît à la fin.

## Installer (une seule fois, Unreal ET le jeu fermés)
Double-clic sur `C:\Users\CISCO\Documents\Unreal Projects\CHELLES 3D\Tools\Fetes\INSTALLER_NOEL_FETES.bat`.
Retour en arrière : `Tools\Fetes\RETIRER_NOEL_FETES.bat`.
Refaire les musiques : `python Tools\Fetes\fabriquer_musiques_noel.py Plugins\ChellesFetes\Musiques` puis relancer l'installateur.

## Essayer sans attendre la date
- `Tools\Fetes\TESTER_NOEL.bat`, `Tools\Fetes\TESTER_HALLOWEEN.bat`, `TESTER_14_JUILLET.bat`, `TESTER_FETE_MUSIQUE.bat`
- remettre la date : `FETES_SELON_LA_DATE.bat` ; tout couper : `COUPER_LES_FETES.bat`
- ou en jeu, console : `Chelles.Fetes Noel`, `Chelles.Fetes Mois`, `Chelles.Fetes Halloween`, `Chelles.Fetes Juillet`, `Chelles.Fetes Musique`, `Chelles.Fetes Auto`, `Chelles.Fetes Feux` (feu d'artifice tout de suite), `Chelles.Fetes PoserScene` (met la scène devant vous), `Chelles.Fetes Info`

## Réglages
Tout est dans `Plugins\ChellesFetes\Fetes.txt` (Bloc-notes, puis Play ou `Chelles.Fetes Relire`).

## Si ça ne marche pas
Journal du jeu : `Saved\Logs\FPS_Chelles.log`, lignes `[Fetes]`. Compilation : `Plugins\ChellesFetes\Journal_compilation.txt`.
