@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - SOUTIEN + RUBIX (02/12/2026)
rem  Niveau 1 de "rendre le jeu plus addictif" : des RUBIX (la monnaie,
rem  ex-"pieces") pour reanimer, soigner un ami, partager des munitions,
rem  rester sur l'objectif (x2) et marquer des ennemis.
rem  1) compile le nouveau plugin ChellesSoutien
rem  2) recompile ChellesAccessoires (le kit de soin soigne un ami tout pres)
rem  3) recompile ChellesCommerces (la monnaie s'affiche RUBIX)
rem  4) recompile ChellesCaisseTemps (RUBIX dans la caisse du temps de jeu)
rem  Fermez Unreal avant de lancer ce fichier (double-clic).
rem ------------------------------------------------------------------
setlocal

set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"

tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)

if not exist "%PROJET%\Plugins\ChellesSoutien\Compiler_le_plugin.bat" (
    echo Plugin introuvable : "%PROJET%\Plugins\ChellesSoutien"
    pause
    exit /b 1
)

set "RATES="

echo.
echo ===== 1/4 : plugin ChellesSoutien (RUBIX d'equipe) =====
call "%PROJET%\Plugins\ChellesSoutien\Compiler_le_plugin.bat" SANSPAUSE
if errorlevel 1 (
    echo.
    echo ECHEC : le journal est dans "%PROJET%\Plugins\ChellesSoutien\Journal_compilation.txt"
    pause
    exit /b 1
)

echo.
echo ===== 2/4 : plugin ChellesAccessoires (kit de soin pour un ami) =====
call "%PROJET%\Plugins\ChellesAccessoires\Compiler_le_plugin.bat" SANSPAUSE
if errorlevel 1 set "RATES=%RATES% ChellesAccessoires"

echo.
echo ===== 3/4 : plugin ChellesCommerces (monnaie RUBIX) =====
call "%PROJET%\Plugins\ChellesCommerces\Compiler_le_plugin.bat" SANSPAUSE
if errorlevel 1 set "RATES=%RATES% ChellesCommerces"

echo.
echo ===== 4/4 : plugin ChellesCaisseTemps (RUBIX dans la caisse) =====
call "%PROJET%\Plugins\ChellesCaisseTemps\Compiler_le_plugin.bat" SANSPAUSE
if errorlevel 1 set "RATES=%RATES% ChellesCaisseTemps"

echo.
echo ==================================================================
if defined RATES (
    echo  ATTENTION, pas recompile :%RATES%
    echo  Le journal est dans le dossier de chaque plugin : Journal_compilation.txt
    echo  Le reste marche quand meme.
    echo.
)
echo  TERMINE. Ouvrez le projet CHELLES 3D et faites Play.
echo  - la monnaie s'appelle maintenant RUBIX (compteur a droite) ;
echo  - releve un ami, soigne-le avec le kit (touche 0), prends une caisse
echo    de munitions pres de lui, reste sur l'objectif, vise un ennemi
echo    (clic droit maintenu) : des RUBIX tombent.
echo  Test tout de suite : console (touche au-dessus de Tab)
echo      Chelles.Soutien Test
echo  Reglages : %PROJET%\Plugins\ChellesSoutien\Soutien.txt
echo.
echo  Pour le serveur VPS (Unreal et le jeu fermes) :
echo      %PROJET%\Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat
echo      puis %PROJET%\Tools\ServeurVPS\4_METTRE_A_JOUR_LE_VPS.bat
echo ==================================================================
pause
exit /b 0
