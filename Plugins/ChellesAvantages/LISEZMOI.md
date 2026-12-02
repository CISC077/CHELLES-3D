# ChellesAvantages : cartes d'avantages (02/12/2026)

Niveau 2 de « rendre le jeu plus addictif » : une partie différente à chaque fois.

- Au début de chaque manche (arrivée en jeu, nouvelle manche PvP, nouvelle partie du DERNIER REFUGE) et après chaque mort,
  3 cartes tirées au hasard : on clique sur une (15 s, sinon la 1re). Elle dure jusqu'à la mort ou la manche suivante.
- Chaque mort = 1 point de compensation (3 au plus). Au tirage suivant, une carte par point est PUISSANTE ; les points sont utilisés.
- Cartes : SPRINTEUR (course), KANGOUROU (saut), BLINDÉ (dégâts réduits), RÉGÉNÉRATION, RAVITAILLÉ (munitions lourdes),
  SECOND SOUFFLE, PACTOLE (RUBIX), ÉRUDIT (XP). Valeurs dans `Avantages.txt`.
- Le serveur tire et applique (vitesse/saut aussi envoyés à la machine du joueur). RUBIX via `Chelles.Commerces`, XP via `PouvoirsChelles.GagnerXPBonus`.
- La fenêtre attend qu'aucun menu ne soit ouvert (souris cachée). Aucune touche ajoutée.
- Emplacements des caisses (munitions, bonus survie) et météo : déjà au hasard (ChellesArmes, cycle rapide).
- Console : `Chelles.Avantages`, `Chelles.Avantages Tirage`, `Chelles.Avantages Points 3`, `Chelles.Avantages Relire`. Journal `[Avantages]`.
- Installer : `Tools\Avantages\INSTALLER_AVANTAGES.bat` (Unreal fermé).
