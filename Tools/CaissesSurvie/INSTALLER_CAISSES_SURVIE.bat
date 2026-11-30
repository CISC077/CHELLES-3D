@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - CAISSES "BONUS SURVIE" (30/11/2026)
rem  Des caisses SM_box posees un peu partout au lancement de la partie.
rem  1) cherche SM_box dans Content et le note dans CaissesSurvie.txt
rem  2) recompile le plugin ChellesArmes
rem  La carte Rachid n'est pas modifiee.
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

if not exist "%PROJET%\Plugins\ChellesArmes\CaissesSurvie.txt" (
    echo Fichier introuvable : "%PROJET%\Plugins\ChellesArmes\CaissesSurvie.txt"
    pause
    exit /b 1
)

echo.
echo ===== 1/2 : recherche du modele SM_box =====
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0trouver_sm_box.ps1" -Projet "%PROJET%"

echo.
echo ===== 2/2 : compilation du plugin ChellesArmes (1 a 5 minutes) =====
echo (a la fin, appuyez sur une touche quand il affiche TERMINE)
call "%PROJET%\Plugins\ChellesArmes\Compiler_le_plugin.bat"
if errorlevel 1 (
    echo.
    echo ECHEC : le journal est dans "%PROJET%\Plugins\ChellesArmes\Journal_compilation.txt"
    pause
    exit /b 1
)

echo.
echo ==================================================================
echo  TERMINE. Ouvrez le projet CHELLES 3D et faites Play.
echo  Les caisses BONUS SURVIE apparaissent quelques secondes apres le
echo  debut de la partie. Passez dessus pour prendre le bonus.
echo.
echo  Console (touche au-dessus de Tab) :
echo      Chelles.CaissesSurvie Liste     ou sont les caisses
echo      Chelles.CaissesSurvie Ici       pose une caisse devant vous et la garde
echo  Reglages : %PROJET%\Plugins\ChellesArmes\CaissesSurvie.txt
echo.
echo  Pour le serveur VPS (Unreal et le jeu fermes) :
echo      %PROJET%\Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat
echo      puis %PROJET%\Tools\ServeurVPS\4_METTRE_A_JOUR_LE_VPS.bat
echo ==================================================================
pause
exit /b 0
