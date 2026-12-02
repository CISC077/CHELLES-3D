@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - CARTES D'AVANTAGES (02/12/2026)
rem  Niveau 2 de "rendre le jeu plus addictif" : 1 carte parmi 3 au debut
rem  de chaque manche et apres chaque mort ; points de compensation.
rem  Compile le nouveau plugin ChellesAvantages.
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

echo.
echo ===== Plugin ChellesAvantages (cartes d'avantages) =====
call "%PROJET%\Plugins\ChellesAvantages\Compiler_le_plugin.bat" SANSPAUSE
if errorlevel 1 (
    echo.
    echo ECHEC : le journal est dans "%PROJET%\Plugins\ChellesAvantages\Journal_compilation.txt"
    pause
    exit /b 1
)

echo.
echo ==================================================================
echo  TERMINE. Ouvrez le projet CHELLES 3D et faites Play :
echo  3 cartes apparaissent, cliquez sur celle que vous voulez.
echo  Test : console (touche au-dessus de Tab)
echo      Chelles.Avantages Points 3      puis      Chelles.Avantages Tirage
echo  Reglages : %PROJET%\Plugins\ChellesAvantages\Avantages.txt
echo.
echo  Pour le serveur VPS (Unreal et le jeu fermes) :
echo      %PROJET%\Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat
echo      puis %PROJET%\Tools\ServeurVPS\4_METTRE_A_JOUR_LE_VPS.bat
echo ==================================================================
pause
exit /b 0
