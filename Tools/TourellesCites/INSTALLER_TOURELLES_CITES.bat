@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - TOURELLES DEVANT LES GRANDES CITES (02/12/2026)
rem  Des tourelles de protection devant les grands ensembles d'immeubles :
rem  elles tirent sur le joueur qui s'approche, et explosent en flammes
rem  apres 3 coups de nos armes (elles reviennent 5 minutes plus tard).
rem  1) ajoute les sons d'explosion au jeu exporte (DefaultGame.ini, copie de securite faite)
rem  2) compile le plugin ChellesTourellesCites
rem  La carte Rachid n'est pas modifiee.
rem  Fermez Unreal avant de lancer ce fichier (double-clic).
rem ------------------------------------------------------------------
setlocal

set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "PLUGIN=%PROJET%\Plugins\ChellesTourellesCites"

tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)

if not exist "%PLUGIN%\ChellesTourellesCites.uplugin" (
    echo Dossier introuvable : "%PLUGIN%"
    pause
    exit /b 1
)

echo.
echo ===== 1/2 : sons d'explosion dans le jeu exporte =====
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0ajouter_cuisson.ps1" -Projet "%PROJET%"

echo.
echo ===== 2/2 : compilation du plugin ChellesTourellesCites (1 a 5 minutes) =====
echo (a la fin, appuyez sur une touche quand il affiche TERMINE)
call "%PLUGIN%\Compiler_le_plugin.bat"
if errorlevel 1 (
    echo.
    echo ECHEC : le journal est dans "%PLUGIN%\Journal_compilation.txt"
    pause
    exit /b 1
)

echo.
echo ==================================================================
echo  TERMINE. Ouvrez le projet CHELLES 3D et faites Play.
echo  Au 1er lancement, le jeu cherche les grandes cites (quelques
echo  secondes) puis pose les tourelles devant. Approchez-vous :
echo  son oeil devient rouge, elle se tourne vers vous... et tire !
echo  3 coups de vos armes = elle explose en flammes.
echo.
echo  Console (touche au-dessus de Tab) :
echo      Chelles.Tourelles Info       combien de tourelles, la plus proche
echo      Chelles.Tourelles Ici        pose une tourelle devant vous et la garde
echo      Chelles.Tourelles Retirer    enleve pour de bon la plus proche
echo  Reglages : %PLUGIN%\Tourelles.txt
echo.
echo  Pour le serveur VPS (Unreal et le jeu fermes) :
echo      %PROJET%\Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat
echo      puis %PROJET%\Tools\ServeurVPS\4_METTRE_A_JOUR_LE_VPS.bat
echo ==================================================================
pause
exit /b 0
