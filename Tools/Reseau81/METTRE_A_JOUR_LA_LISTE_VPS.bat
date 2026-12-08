@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - 08/12/2026 V8.1 : met a jour la LISTE DES SERVEURS sur le VPS
rem  (le serveur officiel s'affiche en tete, avec le nombre de spectateurs).
rem  1 minute. Ne touche pas au serveur de jeu, au chat ni au site.
rem  Il relance simplement Tools\ServeurVPS\12_LISTE_DES_PARTIES.bat
rem ------------------------------------------------------------------
call "%~dp0..\ServeurVPS\12_LISTE_DES_PARTIES.bat"
