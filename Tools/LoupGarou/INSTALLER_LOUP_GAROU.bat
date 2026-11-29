@echo off
title CHELLES 3D - Installation du LOUP-GAROU
rem =====================================================================
rem  LOUP-GAROU (29/11/2026) - UN SEUL FICHIER A LANCER
rem  1. Fermez Unreal.   2. Double-cliquez ici.   3. Attendez "TERMINE".
rem  Ce fichier :
rem    a) importe le loup-garou du Bureau (Bureau\LOUP-GAROUP 3D) : corps avec
rem       squelette, couleurs, animations -> Content\Personnages\LoupGarou\Joueur
rem       (avec Tools\Personnages\creer_personnages.py, 2 passages)
rem    b) compile le plugin Plugins\ChellesLoupGarou
rem =====================================================================
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"
if not exist "%UE%\Engine\Binaries\Win64\UE4Editor-Cmd.exe" (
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
if not exist "C:\Users\CISCO\Desktop\LOUP-GAROUP 3D\Animations\base_basic_shaded.fbx" (
    echo Fichier introuvable : Bureau\LOUP-GAROUP 3D\Animations\base_basic_shaded.fbx
    pause
    exit /b 1
)
if not exist "%PROJET%\Tools\out" mkdir "%PROJET%\Tools\out"
set "CHELLES_SANS_FENETRE=1"
copy /y "%PROJET%\Tools\Personnages\creer_personnages.py" "%TEMP%\chelles_persos.py" >nul

for %%N in (1 2) do (
    echo.
    echo ===== IMPORT %%N/2 du loup-garou ^(5 a 20 minutes^) =====
    "%UE%\Engine\Binaries\Win64\UE4Editor-Cmd.exe" "%PROJET%\FPS_Chelles.uproject" -run=pythonscript -script="%TEMP%\chelles_persos.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nosplash -stdout > "%PROJET%\Tools\out\loup_garou_%%N.log" 2>&1
    findstr /L /C:"[Personnages] LoupGarou" /C:"[Personnages] TERMINE" "%PROJET%\Tools\out\loup_garou_%%N.log"
)

if not exist "%PROJET%\Content\Personnages\LoupGarou\Joueur\SK_LoupGarou.uasset" (
    echo.
    echo ATTENTION : le corps du loup-garou n'a pas ete importe.
    echo Envoyez a Claude le fichier : %PROJET%\Tools\out\loup_garou_1.log
)

echo.
echo ===== Compilation du plugin ChellesLoupGarou =====
call "%PROJET%\Plugins\ChellesLoupGarou\Compiler_le_plugin.bat"
