@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - APPARTEMENT A DECORER (29/11/2026)
rem  Meubles a acheter avec les PIECES ou a gagner (dalle bleue DECORER)
rem  et visite des amis en multijoueur (dalle orange VISITER UN AMI).
rem  Recompile le plugin Plugins\ChellesAppartement (1 a 5 minutes).
rem  Fermez Unreal avant de lancer ce fichier (double-clic).
rem ------------------------------------------------------------------
setlocal
title CHELLES 3D - Installation de la decoration
echo Installation de la decoration de l'appartement...
echo.
set "PROJET=%~dp0..\.."
if not exist "%PROJET%\Plugins\ChellesAppartement\Meubles.txt" (
    echo Le fichier Plugins\ChellesAppartement\Meubles.txt est introuvable.
    echo Les nouveaux fichiers de la decoration ne sont pas encore copies.
    pause
    exit /b 1
)
if not exist "%PROJET%\Plugins\ChellesCommerces\ChellesCommerces.uplugin" (
    echo ATTENTION : le plugin ChellesCommerces - les PIECES - est absent.
    echo Les meubles a gagner marcheront, mais pas les achats.
    echo.
)
call "%PROJET%\Plugins\ChellesAppartement\Compiler_le_plugin.bat"
