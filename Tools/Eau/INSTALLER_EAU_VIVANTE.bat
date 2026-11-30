@echo off
title CHELLES 3D - Eau vivante (riviere + lac)
rem =====================================================================
rem  EAU VIVANTE - UN SEUL FICHIER A LANCER  (30/11/2026)
rem  1. Fermez Unreal.   2. Double-cliquez ici.   3. Attendez "TERMINE".
rem  - compile le plugin ChellesEau : les objets flottent, la riviere
rem    les emporte et les fait passer sous les rues (1 a 5 minutes)
rem  - remplace l'eau de la riviere et du lac par de l'eau low-poly
rem    qui bouge (Unreal s'ouvre puis se ferme tout seul)
rem    copie de la map avant : Tools\Eau\Sauvegardes\
rem  Pour remettre l'ancienne eau : RETIRER_EAU_VIVANTE.bat
rem =====================================================================
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"
set "ICI=%PROJET%\Tools\Eau"

if not exist "%UE%\Engine\Binaries\Win64\UE4Editor.exe" (
    echo Unreal 4.27 introuvable dans "%UE%".
    pause
    exit /b 1
)
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)
if not exist "%PROJET%\Plugins\ChellesEau\Compiler_le_plugin.bat" (
    echo Plugin introuvable : "%PROJET%\Plugins\ChellesEau"
    pause
    exit /b 1
)

echo.
echo ===== ETAPE 1/2 : plugin ChellesEau (flottaison + courant), 1 a 5 minutes =====
call "%PROJET%\Plugins\ChellesEau\Compiler_le_plugin.bat" SANSPAUSE
if errorlevel 1 (
    echo.
    echo ECHEC de la compilation. Le journal est dans :
    echo "%PROJET%\Plugins\ChellesEau\Journal_compilation.txt"
    echo Envoyez-le a Claude. La map n'a pas ete modifiee.
    pause
    exit /b 1
)

echo.
echo ===== ETAPE 2/2 : eau low-poly dans la map Rachid (2 a 5 minutes) =====
echo Unreal s'ouvre puis se ferme tout seul : ne touchez a rien.
rem Unreal lit mal un chemin avec des espaces : copie du script dans un dossier sans espace
copy /y "%ICI%\eau_vivante.py" "%TEMP%\chelles_eau_vivante.py" >nul
set "CHELLES_QUITTER=1"
set "CHELLES_EAU_MODE=INSTALLER"
start "" /wait "%UE%\Engine\Binaries\Win64\UE4Editor.exe" "%PROJET%\FPS_Chelles.uproject" -ExecutePythonScript="%TEMP%\chelles_eau_vivante.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -nosplash -log="eau_vivante_unreal.log"

echo.
echo ===== Resultat =====
type "%ICI%\eau_vivante.log"
echo.
echo ==================================================================
echo  Ouvrez CHELLES 3D et faites Play : des caisses, ballons, rondins
echo  et bouees descendent deja la riviere.
echo  Pour lancer vous-meme un objet : console (touche au-dessus de Tab)
echo      Chelles.Eau Aller       (vous pose au bord de la riviere)
echo      Chelles.Eau Objet       (lache un objet devant vous)
echo  Reglages : %PROJET%\Plugins\ChellesEau\Eau.txt
echo.
echo  Pour le serveur VPS (Unreal et le jeu fermes) :
echo      %PROJET%\Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat
echo      puis %PROJET%\Tools\ServeurVPS\4_METTRE_A_JOUR_LE_VPS.bat
echo ==================================================================
pause
exit /b 0
