# ChellesVitres - vitres cassables (08/12/2026)

Quand on tire sur une VITRE (fenetre, vitrine, porte vitree, abribus, vitres des voitures / bus / police),
elle se fissure puis se brise : eclats de verre qui tombent, bruit de verre casse.
Toutes les armes : armes du kit FPS (balles), arsenal (blaster, bazooka, grenade...), explosions.

- Petite vitre (moins de 4 m) : casse au 1er coup. Grande facade vitree : fissures puis casse au 3e coup.
- Vehicule : un tir dans le haut (les vitres) casse toutes ses vitres.
- Les vitres se reparent seules 5 minutes plus tard, quand aucun joueur n'est a moins de 40 m.
- Jamais touche : les Sprites (facades photo), les personnages, les chevaux / jet-skis / trottinettes.
- Solo et multijoueur (VPS) : tout le monde voit la meme vitre cassee.

Installer : Tools\VitresCassables\INSTALLER_VITRES_CASSABLES.bat (Unreal ferme).
Il compile le plugin et cree les sons, la fissure et le materiau "vitre partie" dans Content\Chelles\Vitres.
Reglages : Plugins\ChellesVitres\Vitres.txt (Bloc-notes, sans recompiler).
Test en jeu (console touche ²) : Chelles.Vitres Quoi / Tester / Reparer / Info.
Retirer : supprimer le dossier Plugins\ChellesVitres (rien d'autre n'est modifie, sauf la ligne
/Game/Chelles/Vitres dans Config\DefaultGame.ini qui ne gene pas).
