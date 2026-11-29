@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - CAISSE DU TEMPS DE JEU (29/11/2026)
rem  Une caisse de butin offerte toutes les 30 minutes de jeu.
rem  1) compile le nouveau plugin ChellesCaisseTemps
rem  2) recompile ChellesCommerces (les pieces de la caisse s'affichent "caisse")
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

if not exist "%PROJET%\Plugins\ChellesCaisseTemps\Compiler_le_plugin.bat" (
    echo Plugin introuvable : "%PROJET%\Plugins\ChellesCaisseTemps"
    pause
    exit /b 1
)

echo.
echo ===== 1/2 : plugin ChellesCaisseTemps (caisse toutes les 30 min) =====
call "%PROJET%\Plugins\ChellesCaisseTemps\Compiler_le_plugin.bat" SANSPAUSE
if errorlevel 1 (
    echo.
    echo ECHEC : le journal est dans "%PROJET%\Plugins\ChellesCaisseTemps\Journal_compilation.txt"
    pause
    exit /b 1
)

echo.
echo ===== 2/2 : plugin ChellesCommerces (pieces) =====
if exist "%PROJET%\Plugins\ChellesCommerces\Compiler_le_plugin.bat" (
    call "%PROJET%\Plugins\ChellesCommerces\Compiler_le_plugin.bat" SANSPAUSE
    if errorlevel 1 (
        echo.
        echo Commerces non recompile : pas grave, la caisse marche quand meme
        echo ^(les pieces s'afficheront juste "console" au lieu de "caisse"^).
    )
) else (
    echo ChellesCommerces absent : la caisse donnera l'XP mais pas de pieces.
)

echo.
echo ==================================================================
echo  TERMINE. Ouvrez le projet CHELLES 3D et faites Play.
echo  A droite, sous les pieces : "CAISSE DANS 30:00".
echo  Test tout de suite : console (touche au-dessus de Tab)
echo      Chelles.CaisseTemps Caisse
echo  Reglages : %PROJET%\Plugins\ChellesCaisseTemps\CaisseTemps.txt
echo.
echo  Pour le serveur VPS (Unreal et le jeu fermes) :
echo      %PROJET%\Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat
echo      puis %PROJET%\Tools\ServeurVPS\4_METTRE_A_JOUR_LE_VPS.bat
echo ==================================================================
pause
exit /b 0
