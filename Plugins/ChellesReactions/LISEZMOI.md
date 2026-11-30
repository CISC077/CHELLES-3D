# ChellesReactions - le monde reagit aux tirs (30/11/2026)

Avec **toutes les armes** (armes du kit FPS_Game, tirs speciaux, arsenal touche 3, armes lourdes, pouvoirs) :

- **Passant touche** : il crie ("AIE !"), tombe (physique "poupee de chiffon" si son personnage en a une,
  sinon il bascule), reste 2,5 s au sol, se releve, fixe le tireur en criant ("HE ! T'ES MALADE ?!")
  puis repart d'un pas rageur. **Il ne meurt jamais.**
- **Vehicule touche** (voitures de la circulation, voitures garees, volees, police) :
  1er coup = etincelles + fumee ; 2e coup = **il prend feu** ; plus on tire plus le feu grossit ;
  au 10e coup (ou si on le laisse bruler environ 1 min) = **EXPLOSION** : la voiture saute,
  devient une epave noire qui brule, les passants autour tombent, les voitures a cote prennent
  des degats (reaction en chaine). L'epave disparait apres 40 s.
  Une voiture avec un joueur au volant ne fait que bruler : elle explose quand il en sort.

Les voitures de la circulation roulent toutes seules : quand on en touche une, une copie immobile
la remplace (c'est elle qui brule et explose) et la vraie revient plus tard, hors de la vue du joueur.

## Installer
Double-clic sur `Tools\Reactions\INSTALLER_REACTIONS.bat` (Unreal ferme).

## Reglages
`Plugins\ChellesReactions\Reactions.txt` (Bloc-notes, pas besoin de recompiler) :
nombre de coups pour le feu / l'explosion, temps au sol, phrases, sons, rayon du souffle...

## Tester (console touche ²)
- `Chelles.Reactions Passant` : fait tomber le passant le plus proche
- `Chelles.Reactions Voiture` : un coup sur la voiture la plus proche (`Boum` = 5 coups)
- `Chelles.Reactions Info` / `0` / `1` / `Relire`

## Multijoueur
Le joueur qui tire voit la reaction tout de suite ; le serveur la renvoie aux autres joueurs.
Passants et circulation sont propres a chaque PC : chez les autres, c'est le passant / la voiture
la plus proche de l'endroit touche qui reagit. Les voitures partagees (volees, garees, police)
explosent chez tout le monde en meme temps.
Pour le serveur du VPS : refaire `Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat` puis
`Tools\ServeurVPS\4_METTRE_A_JOUR_LE_VPS.bat`.

## Retirer
Supprimer le dossier `Plugins\ChellesReactions`. Aucun autre plugin ni Blueprint n'est modifie.
