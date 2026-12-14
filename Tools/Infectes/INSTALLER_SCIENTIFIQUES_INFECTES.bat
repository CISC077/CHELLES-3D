@echo off
title CHELLES 3D - Installation des SCIENTIFIQUES INFECTES
rem =====================================================================
rem  SCIENTIFIQUES INFECTES (13/12/2026) - UN SEUL FICHIER A LANCER
rem  1. Fermez Unreal.   2. Double-cliquez ici.   3. Attendez "TERMINE".
rem  Ce fichier :
rem    a) copie Tools\Infectes\ChellesInfectes dans Plugins\ChellesInfectes et le compile
rem    b) importe le scientifique infecte (Images\COMBI PERSOS\CombiManJaune\ANIMATIONS) :
rem       corps avec squelette, couleurs JAUNES + NOIRES, animations
rem       -> Content\Personnages\Infectes\Joueur
rem       (avec Tools\Personnages\creer_personnages.py, 2 passages)
rem =====================================================================
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"
set "COMBI=C:\Users\CISCO\Pictures\COMBI PERSOS"
if not exist "%UE%\Engine\Binaries\Win64\UE4Editor-Cmd.exe" (
    echo Unreal 4.27 introuvable dans "%UE%".
    pause
    exit /b 1
)
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    echo Si aucune fenetre Unreal n'est visible, fermez UE4Editor dans le Gestionnaire des taches.
    pause
    exit /b 1
)
if not exist "%COMBI%\CombiManJaune\ANIMATIONS\base_basic_shaded.fbx" (
    echo Fichier introuvable : %COMBI%\CombiManJaune\ANIMATIONS\base_basic_shaded.fbx
    pause
    exit /b 1
)
if not exist "%COMBI%\CombiManNoir\TEXTURES_CORPS_ANIME\texture_diffuse.png" (
    echo Fichier introuvable : %COMBI%\CombiManNoir\TEXTURES_CORPS_ANIME\texture_diffuse.png
    echo La combinaison noire sera absente : les infectes seront tous jaunes.
)
rem Le plugin attend ici (Tools\Infectes\ChellesInfectes) pour ne pas gener Unreal avant l'installation
if exist "%~dp0ChellesInfectes\ChellesInfectes.uplugin" (
    echo Copie du plugin dans Plugins\ChellesInfectes...
    xcopy /e /i /y "%~dp0ChellesInfectes" "%PROJET%\Plugins\ChellesInfectes" >nul
)
if not exist "%PROJET%\Plugins\ChellesInfectes\ChellesInfectes.uplugin" (
    echo Plugin introuvable : %~dp0ChellesInfectes
    pause
    exit /b 1
)
echo.
echo ===== Compilation du plugin ChellesInfectes (1 a 5 minutes) =====
set "CHELLES_SANS_PAUSE=1"
call "%PROJET%\Plugins\ChellesInfectes\Compiler_le_plugin.bat"
if errorlevel 1 (
    echo La compilation a echoue : rien n'a ete importe.
    echo Envoyez a Claude le fichier : %PROJET%\Plugins\ChellesInfectes\Journal_compilation.txt
    pause
    exit /b 1
)
if not exist "%PROJET%\Tools\out" mkdir "%PROJET%\Tools\out"
set "CHELLES_SANS_FENETRE=1"
set "CHELLES_SEUL=Infecte"
copy /y "%PROJET%\Tools\Personnages\creer_personnages.py" "%TEMP%\chelles_persos.py" >nul

for %%N in (1 2) do (
    echo.
    echo ===== IMPORT %%N/2 des scientifiques infectes ^(5 a 20 minutes^) =====
    "%UE%\Engine\Binaries\Win64\UE4Editor-Cmd.exe" "%PROJET%\FPS_Chelles.uproject" -run=pythonscript -script="%TEMP%\chelles_persos.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nosplash -stdout > "%PROJET%\Tools\out\infectes_%%N.log" 2>&1
    findstr /L /C:"[Personnages] Infecte" /C:"[Personnages] TERMINE" "%PROJET%\Tools\out\infectes_%%N.log"
)

if not exist "%PROJET%\Content\Personnages\Infectes\Joueur\SK_Infecte.uasset" (
    echo.
    echo ATTENTION : le corps du scientifique infecte n'a pas ete importe.
    echo Envoyez a Claude le fichier : %PROJET%\Tools\out\infectes_1.log
)
if not exist "%PROJET%\Content\Personnages\Infectes\Joueur\M_InfecteNoir.uasset" (
    echo ATTENTION : les couleurs de la combinaison noire n'ont pas ete creees.
)

echo.
echo ===== TERMINE : les scientifiques infectes sont installes. =====
echo Ouvrez CHELLES 3D : ils rodent devant les immeubles et dans les forets.
echo Pour en faire venir un tout de suite : console ^(touche sous Echap^) puis Chelles.Infecte Poursuite
pause
