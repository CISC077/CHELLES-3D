# ChellesEau - eau vivante (riviere + lac)

- La riviere (1,3 km, nord -> sud) et le lac de la map Rachid deviennent de la vraie eau low-poly :
  facettes qui bougent (petites vagues), reflets, courant visible sur la riviere.
- Tout objet physique qui tombe dans l'eau flotte ; dans la riviere, le courant l'emporte vers le sud,
  plus vite au milieu que pres des bords. Sous les rues (3 ponts), l'objet passe dessous et ressort de l'autre cote.
- 5 objets descendent la riviere en boucle (caisse, ballon, rondin, bouee) + 1 ballon tourne dans le lac.
- Les voitures, joueurs et passants ne sont jamais "emportes".
- Marche en solo et sur le serveur VPS (le serveur calcule, les joueurs voient la meme chose).

Console (touche ²) :
- `Chelles.Eau Objet` (ou `Objet caisse|ballon|rondin|bouee`) : lache un objet devant vous (solo).
- `Chelles.Eau Aller` : vous pose au bord de la riviere. `Chelles.Eau Lac` : au bord du lac.
- `Chelles.Eau Info`, `Chelles.Eau Relire` (relit Eau.txt), `Chelles.Eau Vitesse 300`, `Chelles.Eau Vider`.

Journal (Saved\Logs) : lignes `[Eau]`.
Installation : Tools\Eau\INSTALLER_EAU_VIVANTE.bat. Retour a l'ancienne eau : Tools\Eau\RETIRER_EAU_VIVANTE.bat.
